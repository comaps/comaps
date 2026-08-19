#pragma once

#include "base/stable_id_table.hpp"
#include "base/thread_checker.hpp"
#include "drape/accessibility_data.hpp"
#include "drape/accessibility_node_context.hpp"
#include "drape/accessibility_node_info.hpp"
#include "geometry/point2d.hpp"

#include <unordered_set>

namespace dp
{
struct AccessibilityHomingInfo
{
  /**
   * The point that the user is being guided to.
   * This point may differ depending on the hover position.
   */
  m2::PointD nextTarget;
  /**
   * A score from 0 to 1 of how close to the next target the user is.
   * Note that even when the user is not exactly at the target point, the value may be 0.
   * The platform is responsible for indicating to the user when focus moves.
   * This should usually be presented through volume or vibration amplitude.
   */
  double closenessScore;
  /**
   * A score from 0 to 1 representing how far through the homing process the user is.
   * This should usually be presented through pitch or vibration frequency.
   */
  double progressionScore;
};

// only safe to use from the platform ui thread (Gui)
class AccessibilityPresenter
{
public:
  using TUpdateCallback =
      std::function<void(std::vector<TAccessibilityStableID> removed, std::vector<TAccessibilityStableID> updated,
                         std::vector<TAccessibilityStableID> added)>;

  [[nodiscard]] TAccessibilityStableID GetNodeAtPoint(m2::PointD) const;
  void GetAllNodes(TAccessibilityStableIDContainer &) const;
  [[nodiscard]] std::optional<ref_ptr<AccessibilityNodeContext>> GetNode(TAccessibilityStableID) const;

  std::optional<AccessibilityHomingInfo> GetHomingInfoForHover(m2::PointD) const;
  void UpdateHomingInfoForFocus(TAccessibilityStableID);
  // homing modes: routing, search, selection, discovery
  // void SetHomingMode(); // TODO do we need this or can we choose automatically?

  /*
  void GetTextureInfoAtPoint(m2::PointD); // TODO

  void SetPresentationMode(); // TODO eg read icons or just vibrate - currently that's hardcoded, should move to
  categories or sth
  */
  void Update(drape_ptr<AccessibilityData> && newData);

  /**
   * Set the callback, which is called immediately after every frame that modified the accessibility tree.
   * @param cb A callback that receives the (no longer valid) ID of removed overlays and the (still valid) ID of updated
   * or new overlays. The removed overlays' IDs may be immediately reused for new overlays, but this does not imply any
   * correlation.
   */
  void SetUpdateCallback(std::optional<TUpdateCallback> const & cb) { m_updateCallback = cb; }

private:
  DECLARE_THREAD_CHECKER(m_threadChecker);

  static std::pair<OverlayID, uint8_t> const s_tombstone;

  std::optional<drape_ptr<AccessibilityData>> m_data;
  base::StableIDTable<std::pair<OverlayID, uint8_t>, s_tombstone, TAccessibilityStableID, 1> m_stableIDTable;
  // The values are dangling unless the old m_data is still kept alive.
  // If you can guarantee the old m_data is alive, you can cast this safely.
  std::map<std::pair<OverlayID, uint8_t>, ref_ptr<void>> m_lastOverlays;
  std::map<std::pair<OverlayID, uint8_t>, ref_ptr<AccessibilityNodeContext>> m_overlays;

  void updateHomingInfoForOverlayRemoved(std::pair<OverlayID, uint8_t> const & id, ref_ptr<AccessibilityNodeContext> const & node);
  void updateHomingInfoForOverlayAdded(std::pair<OverlayID, uint8_t> const & id, ref_ptr<AccessibilityNodeContext> const & node);
  void updateHomingInfoForFrame();
  std::unordered_set<std::pair<OverlayID, uint8_t>> m_homingPending;
  std::unordered_map<HomingType, uint64_t> m_homingTypeCounts;
  HomingType m_homingMode;

  std::optional<TUpdateCallback> m_updateCallback;
};

}  // namespace dp
