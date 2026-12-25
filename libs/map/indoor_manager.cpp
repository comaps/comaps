#include "map/indoor_manager.hpp"

#include "drape_frontend/drape_engine.hpp"
#include "drape_frontend/visual_params.hpp"

#include "indexer/feature.hpp"
#include "indexer/feature_data.hpp"
#include "indexer/feature_meta.hpp"
#include "indexer/ftypes_matcher.hpp"
#include "indexer/scales.hpp"

#include "platform/platform.hpp"

#include "base/logging.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace
{
// How long to wait between indoor scans (saves CPU)
std::chrono::milliseconds constexpr kScanPause(300);

// The default runner for one of the platform threads. Tests use their own runner.
IndoorManager::TaskRunnerFn PlatformRunner(Platform::Thread thread)
{
  return [thread](std::function<void()> && task) { GetPlatform().RunTask(thread, std::move(task)); };
}

// Return to the UI thread after a pause
void PlatformPause(std::function<void()> && task)
{
  GetPlatform().RunDelayedTask(Platform::Thread::Background, kScanPause, [task = std::move(task)]() mutable
  { GetPlatform().RunTask(Platform::Thread::Gui, std::move(task)); });
}

// Complexes within two screen-sizes count as nearby
bool StillNearby(ScreenBase const & screen, m2::RectD const & rect)
{
  m2::RectD around = screen.ClipRect();
  around.Inflate(2.0 * around.SizeX(), 2.0 * around.SizeY());
  return around.IsIntersect(rect);
}

/// Return the level closest to ground (0); prefer above-ground if there's a tie
/// @param levels presorted list of level numbers
double ClosestToGround(std::vector<double> const & levels)
{
  if (levels.empty())
    return 0.0;
  return *std::min_element(levels.begin(), levels.end(), [](double a, double b)
  {
    double const aAbs = std::fabs(a), bAbs = std::fabs(b);
    // if we have a tie between -1 and 1, or -2 and 2, prefer the positive one
    return aAbs != bAbs ? aAbs < bAbs : a > b;
  });
}
}  // namespace

IndoorManager::IndoorManager(ForEachFeatureFn forEachFeature, TaskRunnerFn backgroundRunner, TaskRunnerFn uiRunner,
                             TaskRunnerFn pauseRunner)
  : m_forEachFeature(std::move(forEachFeature))
  , m_backgroundRunner(backgroundRunner ? std::move(backgroundRunner) : PlatformRunner(Platform::Thread::File))
  , m_uiRunner(uiRunner ? std::move(uiRunner) : PlatformRunner(Platform::Thread::Gui))
  , m_pauseRunner(pauseRunner ? std::move(pauseRunner) : PlatformPause)
{
  m_alive = std::make_shared<IndoorManager *>(this);
}

IndoorManager::~IndoorManager()
{
  // Any scan still queued or in progress sees a null and returns
  *m_alive = nullptr;
}

void IndoorManager::SetDrapeEngine(ref_ptr<df::DrapeEngine> engine)
{
  m_drapeEngine.Set(engine);

  if (!m_enabled)
    PushToDrape();
}

void IndoorManager::SetLevelsListener(LevelsChangedFn const & fn)
{
  m_onLevelsChangedFn = fn;
}

void IndoorManager::UpdateViewport(ScreenBase const & screen)
{
  m_currentModelView = screen;

  if (m_rememberedFloor && !StillNearby(screen, m_rememberedFloor->m_rect))
    m_rememberedFloor.reset();

  int const zoom = df::GetDrawTileScale(screen);
  if (!m_enabled || m_suspended || zoom < indoor::kMinZoom)
  {
    ++m_generation;
    m_pendingScanCenter.reset();
    if (m_complex)
      ApplyScanResult(std::nullopt);
    return;
  }

  // We use screen Center instead of GetOrg because 3D tilting skews the "center"
  ScheduleScan(screen.PtoG(screen.P3dtoP(screen.PixelRectIn3d().Center())));
}

void IndoorManager::SetSuspended(bool suspended)
{
  if (m_suspended == suspended)
    return;

  m_suspended = suspended;
  if (m_currentModelView)
    UpdateViewport(*m_currentModelView);
}

void IndoorManager::SetEnabled(bool enabled)
{
  if (m_enabled == enabled)
    return;

  m_enabled = enabled;
  Invalidate();
  if (!m_enabled)
  {
    m_pendingFloor.reset();
    m_rememberedFloor.reset();
    m_lastKnownComplex.reset();
  }
  PushToDrape();
}

void IndoorManager::Invalidate()
{
  if (m_currentModelView)
    UpdateViewport(*m_currentModelView);
}

std::vector<double> IndoorManager::GetViewportLevels() const
{
  std::vector<double> result;
  // A single floor still shows a level picker so indoor mode can be exited
  if (!m_complex || m_complex->m_levels.empty())
    return result;

  result.reserve(m_complex->m_levels.size());
  // Topmost floor first, just like in the level selector
  for (auto it = m_complex->m_levels.rbegin(); it != m_complex->m_levels.rend(); ++it)
    result.push_back(*it);
  return result;
}

bool IndoorManager::SelectLevel(double level)
{
  if (!m_complex)
    return false;

  level = indoor::Normalize(level);
  auto const & levels = m_complex->m_levels;
  if (std::find(levels.begin(), levels.end(), level) == levels.end())
    return false;

  m_pendingFloor.reset();
  if (!m_outdoors && indoor::LevelsEqual(m_activeLevel, level))
    return true;

  m_outdoors = false;
  m_activeLevel = level;
  PushToDrape();
  NotifyListener();
  return true;
}

bool IndoorManager::ToggleLevel(double level)
{
  if (m_complex && !m_outdoors && indoor::LevelsEqual(m_activeLevel, level))
  {
    m_pendingFloor.reset();
    m_outdoors = true;
    PushToDrape();
    NotifyListener();
    return true;
  }
  return SelectLevel(level);
}

void IndoorManager::ShowFloorOf(m2::PointD const & point, std::vector<double> const & levels)
{
  m_pendingFloor.reset();
  if (!m_enabled || levels.empty())
    return;

  m_pendingFloor = PendingFloor{point, levels};
  if (ApplyPendingFloor())
  {
    PushToDrape();
    NotifyListener();
  }
}

bool IndoorManager::ApplyPendingFloor()
{
  if (!m_pendingFloor || !m_complex || !m_complex->Contains(m_pendingFloor->m_point))
    return false;

  auto const & levels = m_complex->m_levels;
  std::vector<double> candidates;
  for (double const level : m_pendingFloor->m_levels)
    if (std::find(levels.begin(), levels.end(), level) != levels.end())
      candidates.push_back(level);
  m_pendingFloor.reset();

  if (candidates.empty())
    return false;
  if (!m_outdoors && std::find(candidates.begin(), candidates.end(), m_activeLevel) != candidates.end())
    return false;

  m_outdoors = false;
  m_activeLevel = ClosestToGround(candidates);
  return true;
}

void IndoorManager::ScheduleScan(m2::PointD const & center)
{
  // One scan at a time. If the user moves away the scan isn't wasted (see m_lastKnownComplex.)
  if (m_scanInFlight)
  {
    m_pendingScanCenter = center;
    return;
  }

  m_scanInFlight = true;
  RunScan(center);
}

void IndoorManager::RunScan(m2::PointD const & center)
{
  uint64_t const generation = ++m_generation;

  // Even if a scan gets superseded by a later one, we save it just in case the user is panning quickly (debounce/cache)
  auto const current = m_lastKnownComplex;

  m_backgroundRunner([alive = m_alive, generation, center, current]()
  {
    auto * const self = *alive;
    if (self == nullptr)
      return;

    bool const scanned = generation == self->m_generation;

    size_t featuresVisited = 0;
    std::optional<indoor::Complex> complex;
    if (scanned)
    {
      auto const source = [self, &featuresVisited](m2::RectD const & rect, indoor::FeatureFn const & fn)
      {
        self->m_forEachFeature(rect, [&fn, &featuresVisited](FeatureType & ft)
        {
          ++featuresVisited;
          feature::TypesHolder const types(ft);
          // We include withGeometry=true here so our triangle-based scanning works
          auto view = indoor::MakeFeatureView(ft, types, scales::GetUpperScale(), true /* withGeometry */);
          if (view.m_isBuilding || view.m_isIndoor || view.m_isLeveled)
            fn(view);
        }, scales::GetUpperScale());
      };
      complex = indoor::ScanForActiveComplex(center, source, current.get());
    }

    LOG(LDEBUG, ("Indoor scan visited", featuresVisited, "features, found", complex ? complex->m_triangles.size() : 0,
                 "triangles"));

    // Always run, so stale results don't hang around
    self->m_uiRunner([alive, generation, scanned, complex = std::move(complex)]() mutable
    {
      auto * const me = *alive;
      if (me == nullptr)
        return;

      // Record what we actually found whether it got shown or not, so the next scan can reuse it
      if (scanned)
        me->m_lastKnownComplex = complex ? std::make_shared<indoor::Complex const>(*complex) : nullptr;

      if (generation == me->m_generation)
        me->ApplyScanResult(std::move(complex));

      // Pause before the next scan so panning doesn't keep a whole CPU core busy
      me->m_pauseRunner([alive]()
      {
        if (auto * const rested = *alive)
          rested->FinishPause();
      });
    });
  });
}

void IndoorManager::FinishPause()
{
  m_scanInFlight = false;
  if (m_pendingScanCenter)
    ScheduleScan(*std::exchange(m_pendingScanCenter, std::nullopt));
}

void IndoorManager::ApplyScanResult(std::optional<indoor::Complex> && complex)
{
  bool const wasActive = m_complex != nullptr;
  auto const previousId = wasActive ? m_complex->m_id : FeatureID();
  auto const previousLevels = wasActive ? m_complex->m_levels : std::vector<double>();
  auto const previousRect = wasActive ? m_complex->m_rect : m2::RectD();
  size_t const previousTriangles = wasActive ? m_complex->m_triangles.size() : 0;

  m_complex = complex ? std::make_shared<indoor::Complex const>(std::move(*complex)) : nullptr;

  std::optional<RememberedFloor> const remembered = m_rememberedFloor;
  bool const left = wasActive && (!m_complex || previousId != m_complex->m_id);
  if (left && m_currentModelView && StillNearby(*m_currentModelView, previousRect))
    m_rememberedFloor = RememberedFloor{previousId, previousRect, m_activeLevel, m_outdoors};
  if (m_complex && m_rememberedFloor && m_rememberedFloor->m_id == m_complex->m_id)
    m_rememberedFloor.reset();

  if (!m_complex)
  {
    if (!wasActive)
      return;
    PushToDrape();
    NotifyListener();
    return;
  }

  // Remember the chosen floor while the same complex is nearby
  bool const sameComplex = wasActive && previousId == m_complex->m_id;
  auto const & levels = m_complex->m_levels;
  auto const hasLevel = [&levels](double level)
  { return std::find(levels.begin(), levels.end(), level) != levels.end(); };
  if (!sameComplex)
  {
    // Returning to the remembered complex restores its floor and indoor/outdoor status
    if (remembered && remembered->m_id == m_complex->m_id && hasLevel(remembered->m_level))
    {
      m_activeLevel = remembered->m_level;
      m_outdoors = remembered->m_outdoors;
    }
    else
    {
      m_activeLevel = ClosestToGround(levels);
      // Start in outdoor mode for underground complexes so panning over subways doesn't wipe out whole intersections
      m_outdoors = m_complex->m_underground;
    }
  }
  else if (!hasLevel(m_activeLevel))
  {
    m_activeLevel = ClosestToGround(levels);
  }
  bool const floorChanged = ApplyPendingFloor();

  bool const sameShape =
      previousRect == m_complex->m_rect && previousTriangles == m_complex->m_triangles.size();
  if (sameComplex && sameShape && previousLevels == levels && !floorChanged)
    return;

  PushToDrape();
  NotifyListener();
}

indoor::Active IndoorManager::GetActive() const
{
  bool const belowGround = !m_outdoors && m_activeLevel < 0.0;
  auto shadow = m_complex && (m_complex->m_underground || belowGround) ? m_complex : nullptr;
  indoor::Active active(m_outdoors ? nullptr : m_complex, m_activeLevel, std::move(shadow),
                        m_outdoors ? m_complex : nullptr);
  active.m_enabled = m_enabled;
  return active;
}

void IndoorManager::PushToDrape()
{
  m_drapeEngine.SafeCall(&df::DrapeEngine::SetIndoor, GetActive());
}

void IndoorManager::NotifyListener()
{
  if (m_onLevelsChangedFn)
    m_onLevelsChangedFn(GetViewportLevels(), m_activeLevel);
}
