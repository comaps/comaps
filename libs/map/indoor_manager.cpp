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
#include "base/timer.hpp"

#include <algorithm>
#include <cmath>

namespace
{
// The default runner for one of the platform threads. Tests supply their own.
IndoorManager::TaskRunnerFn PlatformRunner(Platform::Thread thread)
{
  return [thread](std::function<void()> && task) { GetPlatform().RunTask(thread, std::move(task)); };
}

/// Return the level closest to ground (0); prefer above-ground if there's a tie
/// @param levels presorted list of level numbers
double ClosestToGround(std::vector<double> const & levels)
{
  return *std::min_element(levels.begin(), levels.end(), [](double a, double b)
  {
    double const aAbs = std::fabs(a), bAbs = std::fabs(b);
    // if we have a tie between -1 and 1, or -2 and 2, prefer the positive one
    return aAbs != bAbs ? aAbs < bAbs : a > b;
  });
}
}  // namespace

IndoorManager::IndoorManager(ForEachFeatureFn forEachFeature, TaskRunnerFn backgroundRunner, TaskRunnerFn uiRunner)
  : m_forEachFeature(std::move(forEachFeature))
  , m_backgroundRunner(backgroundRunner ? std::move(backgroundRunner) : PlatformRunner(Platform::Thread::File))
  , m_uiRunner(uiRunner ? std::move(uiRunner) : PlatformRunner(Platform::Thread::Gui))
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
}

void IndoorManager::SetLevelsListener(LevelsChangedFn const & fn)
{
  m_onLevelsChangedFn = fn;
}

void IndoorManager::UpdateViewport(ScreenBase const & screen)
{
  m_currentModelView = screen;

  int const zoom = df::GetDrawTileScale(screen);
  if (m_suspended || zoom < indoor::kMinZoom)
  {
    ++m_generation;
    m_pendingScanCenter.reset();
    if (m_complex)
      ApplyScanResult(std::nullopt);
    return;
  }

  ScheduleScan(screen.GetOrg());
}

void IndoorManager::SetSuspended(bool suspended)
{
  if (m_suspended == suspended)
    return;

  m_suspended = suspended;
  if (m_currentModelView)
    UpdateViewport(*m_currentModelView);
}

void IndoorManager::Invalidate()
{
  if (m_currentModelView)
    UpdateViewport(*m_currentModelView);
}

std::vector<double> IndoorManager::GetViewportLevels() const
{
  std::vector<double> result;
  if (!m_complex)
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
  if (levels.empty())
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

  auto scanStart = std::make_shared<base::Timer>();
  m_backgroundRunner([alive = m_alive, generation, center, current, scanStart]()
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

    LOG(LDEBUG, ("Indoor scan took", scanStart->ElapsedSeconds() * 1000, "ms, visited", featuresVisited, "features, found",
                complex ? complex->m_triangles.size() : 0, "triangles"));

    // Always run, so stale results don't hang around
    self->m_uiRunner([alive, generation, scanned, complex = std::move(complex)]() mutable
    {
      auto * const me = *alive;
      if (me == nullptr)
        return;

      me->m_scanInFlight = false;

      // Record what we actually found whether it got shown or not, so the next scan can reuse it
      if (scanned)
        me->m_lastKnownComplex = complex ? std::make_shared<indoor::Complex const>(*complex) : nullptr;

      if (generation == me->m_generation)
        me->ApplyScanResult(std::move(complex));

      if (me->m_pendingScanCenter)
      {
        m2::PointD const next = *me->m_pendingScanCenter;
        me->m_pendingScanCenter.reset();
        me->ScheduleScan(next);
      }
    });
  });
}

void IndoorManager::ApplyScanResult(std::optional<indoor::Complex> && complex)
{
  bool const wasActive = m_complex != nullptr;
  auto const previousId = wasActive ? m_complex->m_id : FeatureID();
  auto const previousLevels = wasActive ? m_complex->m_levels : std::vector<double>();
  auto const previousRect = wasActive ? m_complex->m_rect : m2::RectD();
  size_t const previousTriangles = wasActive ? m_complex->m_triangles.size() : 0;

  m_complex = complex ? std::make_shared<indoor::Complex const>(std::move(*complex)) : nullptr;

  if (!m_complex)
  {
    if (!wasActive)
      return;
    PushToDrape();
    NotifyListener();
    return;
  }

  // Keep the chosen floor while the same building stays in focus.
  bool const sameComplex = wasActive && previousId == m_complex->m_id;
  auto const & levels = m_complex->m_levels;
  if (!sameComplex)
    m_outdoors = false;
  if (!sameComplex || std::find(levels.begin(), levels.end(), m_activeLevel) == levels.end())
    m_activeLevel = ClosestToGround(levels);
  bool const floorChanged = ApplyPendingFloor();

  // The footprint too, not just the floors
  bool const sameShape =
      previousRect == m_complex->m_rect && previousTriangles == m_complex->m_triangles.size();
  if (sameComplex && sameShape && previousLevels == levels && !floorChanged)
    return;

  PushToDrape();
  NotifyListener();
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
