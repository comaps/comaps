#include "drape/accessibility_presenter.hpp"
#include "base/logging.hpp"

namespace dp
{
std::pair<OverlayID, uint8_t> const AccessibilityPresenter::s_tombstone = std::make_pair(OverlayID{}, 0);

[[nodiscard]]
TAccessibilityStableID AccessibilityPresenter::GetNodeAtPoint(m2::PointD point) const
{
  ASSERT_THREAD_CHECKER(m_threadChecker, ());

  TAccessibilityNodeContextContainer result;

  // empty rect will select only overlapping items
  auto rect = m2::RectD(point, point);

  if (!m_data)
    return 0;

  (*m_data)->GetTree().ForEachInRect(rect, [&result, point](ref_ptr<AccessibilityNodeContext> const & c)
  {
    if (!(c->GetNodeInfo().m_explorationType & ExplorationType_MASK_FOCUSABLE))
      return;
    for (m2::RectF shape : c->GetShape())
    {
      if (m2::RectD(shape).IsPointInside(point))
      {
        result.push_back(c);
        break;
      }
    }
  });

  if (result.empty())
    return 0;

  // TODO make sure this the last-drawn i.e. top. I think that will require manual sorting, by bucket-layer and priority
  // maybe.
  return m_stableIDTable.GetStableID(std::make_pair(result[0]->GetOverlayID(), result[0]->GetOverlaySubID()));
}

void AccessibilityPresenter::GetAllNodes(TAccessibilityStableIDContainer & out) const
{
  ASSERT(out.empty(), ());
  ASSERT_THREAD_CHECKER(m_threadChecker, ());

  if (!m_data)
    return;

  auto const tree = (*m_data)->GetTree();
  out.reserve(tree.GetSize());
  tree.ForEach([&out, this](ref_ptr<AccessibilityNodeContext> const & context)
  { out.push_back(m_stableIDTable.GetStableID(std::make_pair(context->GetOverlayID(), context->GetOverlaySubID()))); });
  // TODO sort by spiral shape from centre
}

std::optional<ref_ptr<AccessibilityNodeContext>> AccessibilityPresenter::GetNode(TAccessibilityStableID const id) const
{
  ASSERT_THREAD_CHECKER(m_threadChecker, ());

  try
  {
    return m_overlays.at(m_stableIDTable.At(id));
  }
  catch (std::out_of_range const &)
  {
    return {};
  }
}

std::optional<AccessibilityHomingInfo> AccessibilityPresenter::GetHomingInfoForHover(m2::PointD point) const
{
  LOG(LINFO, (point));
  ASSERT_THREAD_CHECKER(m_threadChecker, ());

  double closestDistSoFar = std::numeric_limits<double>::max();
  std::optional<ref_ptr<AccessibilityNodeContext>> closestNodeSoFar;
  std::optional<m2::PointD> closestPointSoFar;
  for (const auto & id : m_homingPending)
  {
    const auto node = m_overlays.at(id);
    if ((node->GetNodeInfo().m_explorationType & ExplorationType_MASK_HOMING) < m_homingMode)
      continue;

    LOG(LDEBUG, ("including node for homing", node->GetNodeInfo(), "level", DebugPrint(m_homingMode)));

    for (const auto & rectF : node->GetShape())
    {
      const auto rect = m2::RectD(rectF);
      double dist;
      m2::PointD targetPoint;
      if (rect.IsPointInside(point))
      {
        dist = 0;
        targetPoint = point;
      }
      else
      {
        targetPoint = rect.ClosestBorderToExternalPoint(point);
        dist = (point - targetPoint).Length();
      }
      if (dist <= closestDistSoFar)
      {
        closestDistSoFar = dist;
        closestNodeSoFar = node;
        closestPointSoFar = targetPoint;
      }
    }
  }
  // TODO map distance based on screen diagonal
  if (!closestNodeSoFar.has_value())
    return {};
//  double closenessScore = std::pow(closestDistSoFar / (*m_data)->GetDiagonal(), 0.5);
  double closenessScore = std::pow(closestDistSoFar / (*m_data)->GetDiagonal(), 0.25);
  LOG(LINFO, (closestPointSoFar, closenessScore, closestDistSoFar, point, *closestNodeSoFar, (*m_data)->GetDiagonal()));
  return AccessibilityHomingInfo{*closestPointSoFar, closenessScore, 0.5};
}

void AccessibilityPresenter::UpdateHomingInfoForFocus(TAccessibilityStableID const id)
{
  ASSERT_THREAD_CHECKER(m_threadChecker, ());

  std::pair<OverlayID, uint8_t> overlayId;
  ref_ptr<AccessibilityNodeContext> node;

  try
  {
    overlayId = m_stableIDTable.At(id);
    node = m_overlays.at(overlayId);
  }
  catch (std::out_of_range const &)
  {
    return;
  }

  updateHomingInfoForOverlayRemoved(overlayId, node);
}

void AccessibilityPresenter::updateHomingInfoForOverlayRemoved(std::pair<OverlayID, uint8_t> const & id, ref_ptr<AccessibilityNodeContext> const & node)
{
  const HomingType homingType = node->GetNodeInfo().m_explorationType & ExplorationType_MASK_HOMING;
  if (homingType)
  {
    if (!m_homingPending.erase(id))
      return;
    --m_homingTypeCounts[homingType];
    ASSERT(m_homingTypeCounts[homingType] >= 0, (homingType));
  }
}

void AccessibilityPresenter::updateHomingInfoForOverlayAdded(std::pair<OverlayID, uint8_t> const & id, ref_ptr<AccessibilityNodeContext> const & node)
{
  const HomingType homingType = node->GetNodeInfo().m_explorationType & ExplorationType_MASK_HOMING;
  if (homingType)
  {
    m_homingPending.insert(id);
    ++m_homingTypeCounts[homingType];
  }
}

void AccessibilityPresenter::updateHomingInfoForFrame()
{
  // select the highest homing mode of any visible overlay
  ExplorationType bestHomingMode = SIGNAL_HOMING_EXPLORATION;
  for (const auto & homingType : m_homingTypeCounts)
  {
    if (homingType.second == 0)
      continue;
    if (homingType.first == SIGNAL_HOMING_ALWAYS)
      // These are always enabled but don't affect the global mode
      continue;
    if (homingType.first > bestHomingMode)
      bestHomingMode = homingType.first;
  }
  m_homingMode = bestHomingMode;
}

void AccessibilityPresenter::Update(drape_ptr<AccessibilityData> && newData)
{
  ASSERT_THREAD_CHECKER(m_threadChecker, ());

  auto const tree = newData->GetTree();

  auto & lastOverlays =
      reinterpret_cast<std::map<std::pair<OverlayID, uint8_t>, ref_ptr<AccessibilityNodeContext>> &>(m_lastOverlays);
  std::swap(m_overlays, lastOverlays);
  m_overlays.clear();
  std::vector<TAccessibilityStableID> removed, updated, added;
  tree.ForEach([this, &updated, &added, &lastOverlays](ref_ptr<AccessibilityNodeContext> const & context)
  {
    auto const overlayID = std::make_pair(context->GetOverlayID(), context->GetOverlaySubID());

    auto const id = m_stableIDTable.EnsureStableID(overlayID);
    ASSERT(!m_overlays.contains(overlayID), (DebugPrint(*m_overlays[overlayID].get()), DebugPrint(*context.get())));
    m_overlays.insert_or_assign(overlayID, context);

    if (!lastOverlays.contains(overlayID))
    {
      updateHomingInfoForOverlayAdded(overlayID, context);
      added.push_back(id);
    }
    else if (context != lastOverlays.at(overlayID))
    {
      updateHomingInfoForOverlayRemoved(overlayID, lastOverlays.at(overlayID));
      updateHomingInfoForOverlayAdded(overlayID, context);
      updated.push_back(id);
    }
  });

  std::list<std::pair<OverlayID, uint8_t>> toRemove;
  auto lastOverlayIDs = std::views::keys(m_lastOverlays);
  auto overlayIDs = std::views::keys(m_overlays);
  ASSERT(std::ranges::is_sorted(lastOverlayIDs), ());
  ASSERT(std::ranges::is_sorted(overlayIDs), ());
  std::ranges::set_difference(lastOverlayIDs, overlayIDs, std::back_insert_iterator(toRemove));
  for (auto const & overlayID : toRemove)
  {
    updateHomingInfoForOverlayRemoved(overlayID, lastOverlays.at(overlayID));
    removed.push_back(m_stableIDTable.Remove(overlayID));
  }

  updateHomingInfoForFrame();

  // Careful adding things after this point:
  // we mustn't reassign m_data until all references that point to m_data's members have been cleared
  m_data = std::move(newData);
  if (m_updateCallback)
    m_updateCallback->operator()(removed, updated, added);
}
}  // namespace dp
