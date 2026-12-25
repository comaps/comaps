#pragma once

#include "map/indoor_scan.hpp"

#include "drape_frontend/drape_engine_safe_ptr.hpp"

#include "drape/pointers.hpp"

#include "geometry/screenbase.hpp"

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class FeatureType;

namespace df
{
class DrapeEngine;
}  // namespace df

// Tracks the indoor complex under the viewport center.
//
// Every public method and all private methods run on the GUI thread (uiRunner)
// except RunScan, which runs on the File thread (backgroundRunner).
// We write to Drape by-value via SetIndoor, no further complexity there.
class IndoorManager final
{
public:
  using ForEachFeatureFn =
      std::function<void(m2::RectD const &, std::function<void(FeatureType &)> const &, int scale)>;
  using TaskRunnerFn = std::function<void(std::function<void()> &&)>;
  // Holds a listener callback to get an updated list of floors. Empty means no indoor data and the level selector should hide.
  using LevelsChangedFn = std::function<void(std::vector<double> const & levels, double activeLevel)>;

  /// Scans for any indoor building complexes under the viewport center.
  /// @param forEachFeature callback to read features within a rect
  /// @param backgroundRunner background scan task (only set inside tests)
  /// @param uiRunner UI result task (only set inside tests)
  /// @param pauseRunner UI task that runs after a pause (only set inside tests)
  explicit IndoorManager(ForEachFeatureFn forEachFeature, TaskRunnerFn backgroundRunner = {},
                         TaskRunnerFn uiRunner = {}, TaskRunnerFn pauseRunner = {});

  ~IndoorManager();

  void SetDrapeEngine(ref_ptr<df::DrapeEngine> engine);
  void SetLevelsListener(LevelsChangedFn const & fn);

  void UpdateViewport(ScreenBase const & screen);
  void Invalidate();
  // Set true to drop any active complex and refuses to scan until unsuspended.
  void SetSuspended(bool suspended);
  // Set false to entirely disable indoor mapping
  void SetEnabled(bool enabled);

  bool IsActive() const { return m_complex != nullptr; }
  std::vector<double> GetViewportLevels() const;
  // Returns false when the level isn't a floor of the active complex.
  bool SelectLevel(double level);
  bool ToggleLevel(double level);
  void ShowFloorOf(m2::PointD const & point, std::vector<double> const & levels);

  bool IsOutdoors() const { return m_outdoors; }
  double GetActiveLevelValue() const { return m_activeLevel; }
  std::shared_ptr<indoor::Complex const> GetComplex() const { return m_complex; }
  indoor::Active GetActive() const;

private:
  void ScheduleScan(m2::PointD const & center);
  void RunScan(m2::PointD const & center);
  void FinishPause();
  void ApplyScanResult(std::optional<indoor::Complex> && complex);
  bool ApplyPendingFloor();
  void PushToDrape();
  void NotifyListener();

  ForEachFeatureFn m_forEachFeature;
  TaskRunnerFn m_backgroundRunner;
  TaskRunnerFn m_uiRunner;
  TaskRunnerFn m_pauseRunner;
  LevelsChangedFn m_onLevelsChangedFn;

  df::DrapeEngineSafePtr m_drapeEngine;
  std::optional<ScreenBase> m_currentModelView;

  std::atomic<uint64_t> m_generation{0};
  // Scans run on a thread that outlives this object, so they hold a handle instead of "this."
  std::shared_ptr<IndoorManager *> m_alive;
  bool m_enabled = true;
  bool m_suspended = false;
  // Stays true even when paused
  bool m_scanInFlight = false;
  std::optional<m2::PointD> m_pendingScanCenter;

  std::shared_ptr<indoor::Complex const> m_complex;
  double m_activeLevel = 0.0;
  bool m_outdoors = false;

  struct PendingFloor
  {
    m2::PointD m_point;
    std::vector<double> m_levels;
  };
  std::optional<PendingFloor> m_pendingFloor;

  // The floor and outdoor state of the last (still nearby) complex we left
  struct RememberedFloor
  {
    FeatureID m_id;
    m2::RectD m_rect;
    double m_level = 0.0;
    bool m_outdoors = false;
  };
  std::optional<RememberedFloor> m_rememberedFloor;

  std::shared_ptr<indoor::Complex const> m_lastKnownComplex;
};
