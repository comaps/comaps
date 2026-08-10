#include "drape/accessibility_presenter.hpp"

namespace dp
{
std::pair<OverlayID, uint8_t> const AccessibilityPresenter::s_tombstone = std::make_pair(OverlayID{}, 0);

[[nodiscard]]
TAccessibilityStableID AccessibilityPresenter::GetNodeAtPoint(m2::PointD point) const
{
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
  try
  {
    return m_overlays.at(m_stableIDTable.At(id));
  }
  catch (std::out_of_range const &)
  {
    return {};
  }
}



std::optional<HomingInfo> AccessibilityPresenter::GetHomingInfoForHover(m2::PointD point) const
{
  double closestDistSoFar = std::numeric_limits<double>::infinity();
  std::optional<AccessibilityNodeContext> closestNodeSoFar;
  std::optional<m2::PointD> closestPointSoFar;
  for (const auto & id : m_homingPending)
  {
    const node = m_overlays.at(id);
    if (node.GetNodeInfo().m_explorationType & ExplorationType_MASK_HOMING < m_homingMode)
      continue;

    for (const auto & rect : node.GetShape())
    {
      const double dist;
      const m2::PointD targetPoint;
      if (rect.IsPointInside(point))
        dist = 0;
        targetPoint = point;
      else
      {
        targetPoint = ClosestBorderToExternalPoint(point);
        dist = (point - targetPoint).Length();
      }
      if (dist < closestDistSoFar)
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
  return HomingInfo(closestTargetSoFar, 0, 0);
}

void updateHomingInfoForOverlayRemoved(AccessibilityNodeContext const & node)
{
  const auto explorationType = node.GetNodeInfo().m_explorationType & ExplorationType_MASK_HOMING;
  if (explorationType)
  {
    m_homingPending.erase(node);
    --m_homingTypeCounts[explorationType];
    ASSERT(m_homingTypeCounts[explorationType] >= 0, (explorationType));
  }
}

void updateHomingInfoForOverlayAdded(AccessibilityNodeContext const & node)
  const auto explorationType = node.GetNodeInfo().m_explorationType & ExplorationType_MASK_HOMING;
  if (explorationType)
  {
    m_homingPending.insert(node);
    ++m_homingTypeCounts[explorationType];
  }
}

void updateHomingInfoForFrame()
{
  // select the highest homing mode of any visible overlay
  ExplorationType bestHomingMode = SIGNAL_HOMING_EXPLORATION;
  for (const auto & homingMode : m_homingModeCounts)
  {
    if (homingMode.second == 0)
      continue;
    if (homingMode > bestHomingMode)
      bestHomingMode = homingMode;
  }
  m_homingMode = bestHomingMode;
}

void AccessibilityPresenter::Update(drape_ptr<AccessibilityData> && newData)
{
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
      updateHomingInfoForOverlayAdded(context);
      added.push_back(id);
    }
    else if (context != lastOverlays.at(overlayID))
    {
      updateHomingInfoForOverlayRemoved(lastOverlays.at(overlayID));
      updateHomingInfoForOverlayAdded(context);
      updated.push_back(id);
    }
  });

  std::list<std::pair<OverlayID, uint8_t>> toRemove;
  auto lastOverlayIDs = std::views::keys(m_lastOverlays);
  auto overlayIDs = std::views::keys(m_overlays);
  std::ranges::set_difference(lastOverlayIDs, overlayIDs, std::back_insert_iterator(toRemove));
  for (auto const & overlayID : toRemove)
  {
    updateHomingInfoForOverlayRemoved(lastOverlays.at(overlayID));
    removed.push_back(m_stableIDTable.Remove(overlayID));
  }

  // Careful adding things after this point:
  // we can't reassign m_data until all references that point to m_data's members have been cleared
  m_data = std::move(newData);
  if (m_updateCallback)
    m_updateCallback->operator()(removed, updated, added);
}
}  // namespace dp
