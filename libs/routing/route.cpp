#include "routing/route.hpp"
#include "platform/distance.hpp"
#include "platform/measurement_utils.hpp"
#include "routing/route_step.hpp"

#include "indexer/road_shields_parser.hpp"

#include "geometry/latlon.hpp"
#include "geometry/mercator.hpp"
#include "geometry/rect2d.hpp"

#include "platform/location.hpp"

#include "geometry/angles.hpp"
#include "geometry/point2d.hpp"
#include "routing/turns.hpp"
#include "routing/turns_sound_settings.hpp"
#include "routing/turns_tts_text.hpp"

#include <algorithm>

namespace routing
{
using namespace routing::turns;
using namespace std;

namespace
{
double constexpr kOnEndToleranceM = 10.0;
double constexpr kSteetNameLinkMeters = 400.0;
}  //  namespace

std::string DebugPrint(RouteSegment::RoadNameInfo const & rni)
{
  stringstream out;
  out << "RoadNameInfo "
      << "{ m_name = " << rni.m_name << ", m_ref = " << rni.m_ref << ", m_junction_ref = " << rni.m_junction_ref
      << ", m_destination_ref = " << rni.m_destination_ref << ", m_destination = " << rni.m_destination
      << ", m_isLink = " << rni.m_isLink << " }";
  return out.str();
}

std::string DebugPrint(RouteSegment::SpeedCamera const & rhs)
{
  return "SpeedCamera{ " + std::to_string(rhs.m_coef) + ", " + std::to_string(int(rhs.m_maxSpeedKmPH)) + " }";
}

Route::Route(string const & router, vector<m2::PointD> const & points, uint64_t routeId, string const & name)
  : m_router(router)
  , m_routingSettings(GetRoutingSettings(VehicleType::Car))
  , m_name(name)
  , m_poly(points.begin(), points.end())
  , m_routeId(routeId)
{}

double Route::GetTotalDistanceMeters() const
{
  if (!IsValid())
    return 0.0;
  return m_poly.GetTotalDistanceMeters();
}

double Route::GetDistanceFromBeginToSegmentMeters(size_t segIdx) const
{
  if (!IsValid())
    return 0.0;

  return m_routeSegments[segIdx].GetDistFromBeginningMeters();
}

double Route::GetCurrentDistanceFromBeginMeters() const
{
  if (!IsValid())
    return 0.0;
  return m_poly.GetDistanceFromStartMeters();
}

double Route::GetCurrentDistanceToEndMeters() const
{
  if (!IsValid())
    return 0.0;
  return m_poly.GetDistanceToEndMeters();
}

double Route::GetCurrentDistanceToSegmentMeters(size_t segIdx) const
{
  if (!IsValid())
    return 0.0;

  double const endDistance = m_routeSegments[segIdx].GetDistFromBeginningMeters();
  double const passedDistance = GetCurrentDistanceFromBeginMeters();

  return endDistance - passedDistance;
}

double Route::GetMercatorDistanceFromBegin() const
{
  auto const & curIter = m_poly.GetCurrentIter();
  if (!IsValid())
    return 0;

  CHECK_LESS(curIter.m_ind, m_routeSegments.size(), ());

  double const distMerc = curIter.m_ind == 0 ? 0.0 : m_routeSegments[curIter.m_ind - 1].GetDistFromBeginningMerc();
  return distMerc + m_poly.GetDistFromCurPointToRoutePointMerc();
}

double Route::GetTotalTimeSec() const
{
  return m_routeSegments.empty() ? 0 : m_routeSegments.back().GetTimeFromBeginningSec();
}

double Route::GetCurrentTimeToEndSec() const
{
  return GetCurrentTimeToSegmentSec(m_routeSegments.size() - 1);
}

double Route::GetCurrentTimeToNearestTurnSec() const
{
  double distance;
  TurnItem turn;
  GetNearestTurn(distance, turn);

  // |turn.m_index| - 1 is the index of |turn| segment.
  CHECK_LESS_OR_EQUAL(turn.m_index, m_routeSegments.size(), ());
  CHECK_GREATER(turn.m_index, 0, ());

  return GetCurrentTimeToSegmentSec(turn.m_index - 1);
}

//           |     curSegLenMeters          |
//           |                              |
//           | passedSegMeters |            |
// ----------*-----------------*------------*----> x
//           |                 |            |
//           LastPoint     CurrentPoint     NextPoint
//
//           | fromLastPassedPointToEndSec
// ----------*-----------------*------------*----> t
//           |                 |            |
//           toLastPointSec    currentTime  toNextPointSec
//
// CurrentTime is calculated using equal proportions for distance and time at any segment.
double Route::GetCurrentTimeFromBeginSec() const
{
  if (!IsValid())
    return 0.0;

  auto const & curIter = m_poly.GetCurrentIter();
  CHECK_LESS(curIter.m_ind, m_routeSegments.size(), ());

  double const toLastPointSec =
      (curIter.m_ind == 0) ? 0.0 : m_routeSegments[curIter.m_ind - 1].GetTimeFromBeginningSec();
  double const toNextPointSec = m_routeSegments[curIter.m_ind].GetTimeFromBeginningSec();

  double const curSegLenMeters = GetSegLenMeters(curIter.m_ind);

  if (curSegLenMeters < 1.0)
    return toLastPointSec;

  double const passedSegMeters = m_poly.GetDistFromCurPointToRoutePointMeters();

  return toLastPointSec + passedSegMeters / curSegLenMeters * (toNextPointSec - toLastPointSec);
}

double Route::GetCurrentTimeToSegmentSec(size_t segIdx) const
{
  if (!IsValid())
    return 0.0;

  double const endTimeSec = m_routeSegments[segIdx].GetTimeFromBeginningSec();
  double const passedTimeSec = GetCurrentTimeFromBeginSec();

  return endTimeSec - passedTimeSec;
}

void Route::GetCurrentSpeedLimit(SpeedInUnits & speedLimit) const
{
  if (!IsValid())
  {
    speedLimit = {};
    return;
  }

  auto const idx = m_poly.GetCurrentIter().m_ind;
  if (idx < m_routeSegments.size())
    speedLimit = m_routeSegments[idx].GetSpeedLimit();
}

void Route::GetCurrentStreetName(RouteSegment::RoadNameInfo & roadNameInfo) const
{
  GetClosestStreetNameAfterIdx(m_poly.GetCurrentIter().m_ind, roadNameInfo);
}

void Route::GetNextTurnStreetName(RouteSegment::RoadNameInfo & roadNameInfo) const
{
  double distance;
  TurnItem turn;
  GetNearestTurn(distance, turn);
  GetClosestStreetNameAfterIdx(turn.m_index, roadNameInfo);
}

void Route::GetNextNextTurnStreetName(RouteSegment::RoadNameInfo & roadNameInfo) const
{
  double distance;
  TurnItem turn;
  GetNextTurn(distance, turn);
  GetClosestStreetNameAfterIdx(turn.m_index, roadNameInfo);
}

// If exit is false, returns ref and name.
// If exit is true, returns m_junction_ref, m_destination_ref, m_destination, m_name.
// Handling of incomplete data or non-standard data:
// - We go trough 400m to find first segment with existing data.
// But for link we go through all segments till we reach non-link segment,
// This is for really long links (e.g. 1km+ in USA) which have no tags.
// - Normally for link both destination and destination:ref tags exist together.
// But sometimes only |destination| tag exists for link. And |destination:ref| can be calculated
// by checking next segments of route until link will end and normal road will start.
// Hopefully it will have |ref| tag. So we can use it instead of |destination:ref|.
// Also we can use info about it's |name|. It can be useful if no |destination| tag.
// - Sometimes exit is not tagged as link (e.g. if new road starts here).
// At the same time they can have all useful tags just like link.
// Usually |destination:ref| = |ref| in such cases, or only 1st part of |destination:ref| can match.
void Route::GetClosestStreetNameAfterIdx(size_t segIdx, RouteSegment::RoadNameInfo & roadNameInfo) const
{
  roadNameInfo = {};

  if (!IsValid())
    return;

  // Info about 1st segment with existing basic (non-link) info after link.
  RouteSegment::RoadNameInfo roadNameInfoNext;

  // Note. curIter.m_ind == 0 means route iter at zero point.
  // No corresponding route segments at |m_routeSegments| in this case.
  for (size_t i = segIdx; i < m_routeSegments.size(); ++i)
  {
    auto const & r = m_routeSegments[i].GetRoadNameInfo();

    if (r.HasBasicTextInfo())
    {
      if (roadNameInfo.HasExitInfo())
        roadNameInfoNext = r;
      else
        roadNameInfo = r;
      break;
    }
    else if (r.HasExitTextInfo() || i == segIdx)
    {
      ASSERT(!roadNameInfo.HasBasicTextInfo(), ());
      if (!roadNameInfo.HasExitTextInfo())
        roadNameInfo = r;
    }

    // For exit wait for non-exit.
    if (roadNameInfo.HasExitInfo() && r.m_isLink)
      continue;

    // For non-exits check only during first |kSteetNameLinkMeters|.
    // Note. |m_poly.GetCurrentIter().m_ind| is a point index of last passed point at |m_poly|.
    auto const startIter = m_poly.GetIterToIndex(segIdx);
    auto const furtherIter = m_poly.GetIterToIndex(i);
    if (m_poly.GetDistanceM(startIter, furtherIter) > kSteetNameLinkMeters)
      break;
  }

  if (roadNameInfo.HasExitInfo())
  {
    // Use basic info from |roadNameInfoNext| to update |roadNameInfo|.
    if (roadNameInfo.m_destination_ref.empty())
      roadNameInfo.m_destination_ref = roadNameInfoNext.m_ref;
    if (roadNameInfo.m_destination.empty() && !roadNameInfoNext.m_destination.empty())
      roadNameInfo.m_destination = roadNameInfoNext.m_destination;
    if (!roadNameInfoNext.m_name.empty())
      roadNameInfo.m_name = roadNameInfoNext.m_name;
  }
}

void Route::GetClosestTurnAfterIdx(size_t segIdx, TurnItem & turn) const
{
  if (!IsValid())
  {
    turn = {};
    return;
  }

  CHECK_LESS(segIdx, m_routeSegments.size(), ());

  for (size_t i = segIdx; i < m_routeSegments.size(); ++i)
  {
    if (IsNormalTurn(m_routeSegments[i].GetTurn()))
    {
      turn = m_routeSegments[i].GetTurn();
      return;
    }
  }
  CHECK(false, ("The last turn should be ReachedYourDestination."));
}

void Route::GetNearestTurn(double & distanceToTurnMeters, TurnItem & turn) const
{
  // Note. |m_poly.GetCurrentIter().m_ind| is a point index of last passed point at |m_poly|.
  GetClosestTurnAfterIdx(m_poly.GetCurrentIter().m_ind, turn);
  CHECK_LESS(m_poly.GetCurrentIter().m_ind, turn.m_index, ());

  distanceToTurnMeters = m_poly.GetDistanceM(m_poly.GetCurrentIter(), m_poly.GetIterToIndex(turn.m_index));
}

optional<turns::TurnItem> Route::GetCurrentIteratorTurn() const
{
  if (!IsValid())
    return nullopt;

  auto const & iter = m_poly.GetCurrentIter();

  CHECK_LESS(iter.m_ind, m_routeSegments.size(), ());
  return m_routeSegments[iter.m_ind].GetTurn();
}

bool Route::GetNextTurn(double & distanceToTurnMeters, TurnItem & nextTurn) const
{
  TurnItem curTurn;
  // Note. |m_poly.GetCurrentIter().m_ind| is a zero based index of last passed point at |m_poly|.
  size_t const curIdx = m_poly.GetCurrentIter().m_ind;
  // Note. First param of GetClosestTurnAfterIdx() is a segment index at |m_routeSegments|.
  // |curIdx| is an index of last passed point at |m_poly|.
  // |curIdx| + 1 is an index of next point.
  // |curIdx| + 1 - 1 is an index of segment to start look for the closest turn.
  GetClosestTurnAfterIdx(curIdx, curTurn);
  CHECK_LESS(curIdx, curTurn.m_index, ());
  if (curTurn.IsTurnReachedYourDestination())
  {
    nextTurn = TurnItem();
    return false;
  }

  // Note. |curTurn.m_index| is an index of the point of |curTurn| at polyline |m_poly|.
  // |curTurn.m_index| + 1 is an index of the next point after |curTurn|.
  // |curTurn.m_index| + 1 - 1 is an index of the segment next to the |curTurn| segment.
  CHECK_LESS(curTurn.m_index, m_routeSegments.size(), ());
  GetClosestTurnAfterIdx(curTurn.m_index, nextTurn);
  CHECK_LESS(curTurn.m_index, nextTurn.m_index, ());
  distanceToTurnMeters = m_poly.GetDistanceM(m_poly.GetCurrentIter(), m_poly.GetIterToIndex(nextTurn.m_index));
  return true;
}

bool Route::GetNextTurns(vector<TurnItemDist> & turns) const
{
  TurnItemDist currentTurn;
  GetNearestTurn(currentTurn.m_distMeters, currentTurn.m_turnItem);

  turns.clear();
  turns.emplace_back(std::move(currentTurn));

  // Turn notifications chain a roundabout onto the turn before it, and announce it by its exit
  // ("Then. At the roundabout. Take the second exit."). That needs the exit turn as well as the
  // entrance, and for two roundabouts in a row it needs both pairs, so look ahead up to four turns.
  size_t constexpr kMaxTurns = 4;

  size_t lastTurnIdx = turns.back().m_turnItem.m_index;
  while (turns.size() < kMaxTurns && lastTurnIdx < m_routeSegments.size())
  {
    // GetClosestTurnAfterIdx() asserts that a route ends with ReachedYourDestination, so there is
    // nothing to look for past it.
    if (turns.back().m_turnItem.IsTurnReachedYourDestination())
      break;

    TurnItem nextTurn;
    GetClosestTurnAfterIdx(lastTurnIdx, nextTurn);
    if (nextTurn.m_index <= lastTurnIdx)
      break;

    double const distMeters = m_poly.GetDistanceM(m_poly.GetCurrentIter(), m_poly.GetIterToIndex(nextTurn.m_index));
    lastTurnIdx = nextTurn.m_index;
    turns.emplace_back(TurnItemDist{nextTurn, distMeters});
  }

  return true;
}

void Route::GetCurrentDirectionPoint(m2::PointD & pt) const
{
  m_poly.GetCurrentDirectionPoint(pt, kOnEndToleranceM);
}

void Route::SetRouteSegments(vector<RouteSegment> && routeSegments)
{
  vector<size_t> fakeSegmentIndexes;
  m_routeSegments = std::move(routeSegments);
  m_haveAltitudes = true;
  for (size_t i = 0; i < m_routeSegments.size(); ++i)
  {
    if (m_haveAltitudes && m_routeSegments[i].GetJunction().GetAltitude() == geometry::kInvalidAltitude)
      m_haveAltitudes = false;

    if (!m_routeSegments[i].GetSegment().IsRealSegment())
      fakeSegmentIndexes.push_back(i);
  }

  m_poly.SetFakeSegmentIndexes(std::move(fakeSegmentIndexes));

  m_stepSegIdxs.clear();
  for (size_t i = 0; i < m_routeSegments.size(); ++i)
    if (IsDisplayableTurn(i))
      m_stepSegIdxs.push_back(i);
}

bool Route::MoveIterator(location::GpsInfo const & info)
{
  m2::RectD const rect = mercator::MetersToXY(info.m_longitude, info.m_latitude,
                                              max(m_routingSettings.m_matchingThresholdM, info.m_horizontalAccuracy));

  return m_poly.UpdateMatchingProjection(rect);
}

double Route::GetPolySegAngle(size_t ind) const
{
  size_t const polySz = m_poly.GetPolyline().GetSize();

  if (ind + 1 >= polySz)
  {
    ASSERT(false, ());
    return 0;
  }

  m2::PointD const p1 = m_poly.GetPolyline().GetPoint(ind);
  m2::PointD p2;
  size_t i = ind + 1;
  do
  {
    p2 = m_poly.GetPolyline().GetPoint(i);
  }
  while (AlmostEqualULPs(p1, p2) && ++i < polySz);
  return (i == polySz) ? 0 : math::RadToDeg(ang::AngleTo(p1, p2));
}

bool Route::MatchLocationToRoute(location::GpsInfo & location, location::RouteMatchingInfo & routeMatchingInfo) const
{
  if (!IsValid())
    return false;

  auto const & iter = m_poly.GetCurrentIter();
  routeMatchingInfo.Set(iter.m_pt, iter.m_ind, GetMercatorDistanceFromBegin());

  auto const locationMerc = mercator::FromLatLon(location.m_latitude, location.m_longitude);
  auto const distFromRouteM = mercator::DistanceOnEarth(iter.m_pt, locationMerc);

  if (distFromRouteM < m_routingSettings.m_matchingThresholdM)
  {
    if (!m_poly.IsFakeSegment(iter.m_ind))
    {
      location.m_latitude = mercator::YToLat(iter.m_pt.y);
      location.m_longitude = mercator::XToLon(iter.m_pt.x);
      if (m_routingSettings.m_matchRoute)
        location.m_bearing = location::AngleToBearing(GetPolySegAngle(iter.m_ind));
      return true;
    }
  }
  return false;
}

size_t Route::GetSubrouteCount() const
{
  return m_subrouteAttrs.size();
}

void Route::GetSubrouteInfo(size_t subrouteIdx, vector<RouteSegment> & segments) const
{
  segments.clear();
  SubrouteAttrs const & attrs = GetSubrouteAttrs(subrouteIdx);

  CHECK_LESS_OR_EQUAL(attrs.GetEndSegmentIdx(), m_routeSegments.size(), ());

  for (size_t i = attrs.GetBeginSegmentIdx(); i < attrs.GetEndSegmentIdx(); ++i)
    segments.push_back(m_routeSegments[i]);
}

Route::SubrouteAttrs const & Route::GetSubrouteAttrs(size_t subrouteIdx) const
{
  CHECK(IsValid(), ());
  CHECK_LESS(subrouteIdx, m_subrouteAttrs.size(), ());
  return m_subrouteAttrs[subrouteIdx];
}

Route::SubrouteSettings const Route::GetSubrouteSettings(size_t segmentIdx) const
{
  CHECK_LESS(segmentIdx, GetSubrouteCount(), ());
  return SubrouteSettings(m_routingSettings, m_router, m_subrouteUid);
}

bool Route::IsSubroutePassed(size_t subrouteIdx) const
{
  size_t const endSegmentIdx = GetSubrouteAttrs(subrouteIdx).GetEndSegmentIdx();
  // If all subroutes up to subrouteIdx are empty.
  if (endSegmentIdx == 0)
    return true;

  size_t const segmentIdx = endSegmentIdx - 1;
  CHECK_LESS(segmentIdx, m_routeSegments.size(), ());
  double const lengthMeters = m_routeSegments[segmentIdx].GetDistFromBeginningMeters();
  double const passedDistanceMeters = m_poly.GetDistanceFromStartMeters();
  double const finishToleranceM =
      segmentIdx == m_routeSegments.size() - 1 ? m_routingSettings.m_finishToleranceM : kOnEndToleranceM;
  return lengthMeters - passedDistanceMeters < finishToleranceM;
}

void Route::SetSubrouteUid(size_t segmentIdx, SubrouteUid subrouteUid)
{
  CHECK_LESS(segmentIdx, GetSubrouteCount(), ());
  m_subrouteUid = subrouteUid;
}

void Route::GetAltitudes(geometry::Altitudes & altitudes) const
{
  altitudes.clear();

  CHECK(!m_subrouteAttrs.empty(), ());
  altitudes.push_back(m_subrouteAttrs.front().GetStart().GetAltitude());

  for (auto const & s : m_routeSegments)
    altitudes.push_back(s.GetJunction().GetAltitude());
}

traffic::SpeedGroup Route::GetTraffic(size_t segmentIdx) const
{
  CHECK_LESS(segmentIdx, m_routeSegments.size(), ());
  return m_routeSegments[segmentIdx].GetTraffic();
}

void Route::GetTurnsForTesting(vector<TurnItem> & turns) const
{
  turns.clear();
  for (auto const & s : m_routeSegments)
    if (IsNormalTurn(s.GetTurn()))
      turns.push_back(s.GetTurn());
}

double Route::GetSegLenMeters(size_t segIdx) const
{
  CHECK_LESS(segIdx, m_routeSegments.size(), ());
  return m_routeSegments[segIdx].GetDistFromBeginningMeters() -
         (segIdx == 0 ? 0.0 : m_routeSegments[segIdx - 1].GetDistFromBeginningMeters());
}

void Route::SetMwmsPartlyProhibitedForSpeedCams(vector<platform::CountryFile> && mwms)
{
  m_speedCamPartlyProhibitedMwms = std::move(mwms);
}

bool Route::CrossMwmsPartlyProhibitedForSpeedCams() const
{
  return !m_speedCamPartlyProhibitedMwms.empty();
}

vector<platform::CountryFile> const & Route::GetMwmsPartlyProhibitedForSpeedCams() const
{
  return m_speedCamPartlyProhibitedMwms;
}

std::string Route::DebugPrintTurns() const
{
  std::string res;

  for (size_t i = 0; i < m_routeSegments.size(); ++i)
  {
    auto const & turn = m_routeSegments[i].GetTurn();

    // Always print first element as Start.
    if (i == 0 || !turn.IsTurnNone())
    {
      res += DebugPrint(mercator::ToLatLon(m_routeSegments[i].GetJunction()));
      res += "\n";

      res += DebugPrint(turn);
      res += "\n";

      RouteSegment::RoadNameInfo rni;
      GetClosestStreetNameAfterIdx(turn.m_index, rni);
      res += DebugPrint(rni);
      res += "\n";
    }
  }

  return res;
}

std::vector<RouteStepInfo> Route::GetTurnsForDisplay(std::optional<std::string> const & locale) const
{
  std::vector<RouteStepInfo> steps;
  if (!IsValid() || m_routeSegments.empty())
    return steps;

  turns::sound::GetTtsText getTtsText;
  if (locale.has_value())
    getTtsText.SetLocale(locale.value());

  double totalDistance = 0.0;
  for (size_t k = 0; k < m_stepSegIdxs.size(); ++k)
  {
    size_t const i = m_stepSegIdxs[k];
    auto const & segment = m_routeSegments[i];
    auto const & turn = segment.GetTurn();

    double distance = segment.GetDistFromBeginningMeters() - totalDistance;

    RouteSegment::RoadNameInfo rni;
    GetClosestStreetNameAfterIdx(turn.m_index, rni);

    RouteStepInfo step;
    step.m_index = i;
    step.m_sequence = k;
    step.m_turn = segment.GetTurn().m_turn;
    step.m_pedestrianTurn = segment.GetTurn().m_pedestrianTurn;
    step.m_exitNum = segment.GetTurn().m_exitNum;
    step.m_distMeters = distance;
    step.m_distFromStartMeters = totalDistance + distance;
    step.m_fromStreetName = segment.GetRoadNameInfo().m_name;
    step.m_toRoad = GetRoadInfo(rni);
    step.m_lanes = GetStepLanes(i);
    step.m_formattedDistance = platform::Distance::CreateFormatted(step.m_distMeters);

    sound::Notification notification(0, step.m_exitNum, false, true, true, step.m_turn, step.m_pedestrianTurn,
                                     measurement_utils::Units::Metric, step.m_toRoad.m_name);

    if (locale.has_value())
      step.m_textualInstruction = getTtsText.GetTurnNotification(notification);
    else
      step.m_textualInstruction = "";

    totalDistance += step.m_distMeters;
    steps.push_back(std::move(step));
  }

  return steps;
}

bool Route::IsDisplayableTurn(size_t segIdx) const
{
  auto const & turn = m_routeSegments[segIdx].GetTurn();
  if (turn.IsTurnNone())
    return false;
  // Only include EnterRoundAbout step if there's no matching LeaveRoundAbout instruction
  if (turn.m_turn == CarDirection::EnterRoundAbout)
  {
    auto const nextTurn = std::find_if(m_routeSegments.cbegin() + segIdx + 1, m_routeSegments.cend(),
                                       [](RouteSegment const & s) { return IsNormalTurn(s.GetTurn()); });
    if (nextTurn != m_routeSegments.cend() && nextTurn->GetTurn().m_turn == CarDirection::LeaveRoundAbout)
      return false;
  }
  return true;
}

turns::lanes::LanesInfo const & Route::GetStepLanes(size_t segIdx) const
{
  auto const & turn = m_routeSegments[segIdx].GetTurn();
  if (turn.m_turn != CarDirection::LeaveRoundAbout)
    return turn.m_lanes;

  for (size_t i = segIdx; i > 0; --i)
  {
    auto const & prevTurn = m_routeSegments[i - 1].GetTurn();
    if (!IsNormalTurn(prevTurn))
      continue;
    if (prevTurn.m_turn == CarDirection::EnterRoundAbout && !prevTurn.m_lanes.empty())
      return prevTurn.m_lanes;
    break;
  }
  return turn.m_lanes;
}

std::optional<size_t> Route::GetStepSegIdx(uint32_t sequence) const
{
  if (sequence >= m_stepSegIdxs.size())
    return {};
  return m_stepSegIdxs[sequence];
}

std::optional<uint32_t> Route::GetStepSequenceForTurn(uint32_t turnIndex) const
{
  auto const it = std::lower_bound(m_stepSegIdxs.cbegin(), m_stepSegIdxs.cend(), turnIndex,
                                   [this](size_t segIdx, uint32_t index)
  { return m_routeSegments[segIdx].GetTurn().m_index < index; });
  if (it == m_stepSegIdxs.cend())
    return {};
  return static_cast<uint32_t>(std::distance(m_stepSegIdxs.cbegin(), it));
}

std::optional<uint32_t> Route::GetNextStepSequence(uint32_t sequence, double maxDistM) const
{
  auto const segIdx = GetStepSegIdx(sequence);
  auto const nextSegIdx = GetStepSegIdx(sequence + 1);
  if (!segIdx || !nextSegIdx)
    return {};

  double const distM = m_routeSegments[*nextSegIdx].GetDistFromBeginningMeters() -
                       m_routeSegments[*segIdx].GetDistFromBeginningMeters();
  if (distM > maxDistM)
    return {};
  return sequence + 1;
}

std::optional<uint32_t> Route::GetTurnIndexForStepSequence(uint32_t sequence) const
{
  auto const segIdx = GetStepSegIdx(sequence);
  if (!segIdx)
    return {};
  return m_routeSegments[*segIdx].GetTurn().m_index;
}

m2::PointD Route::GetJunctionPointForTurn(uint32_t segmentIndex) const
{
  if (segmentIndex >= m_routeSegments.size())
    return {};
  return m_routeSegments[segmentIndex].GetJunction().GetPoint();
}

double Route::GetDirectionForTurn(uint32_t segmentIndex) const
{
  if (segmentIndex >= m_routeSegments.size())
    return 0.0;

  auto const & turnPoint = m_routeSegments[segmentIndex].GetJunction().GetPoint();
  // calculate from a point far back enough
  for (size_t i = segmentIndex; i > 0; --i)
  {
    auto const & previousPoint = m_routeSegments[i - 1].GetJunction().GetPoint();
    if (!AlmostEqualULPs(previousPoint, turnPoint))
      return ang::Azimuth(previousPoint, turnPoint);
  }

  // first turn only
  for (size_t i = segmentIndex + 1; i < m_routeSegments.size(); ++i)
  {
    auto const & nextPoint = m_routeSegments[i].GetJunction().GetPoint();
    if (!AlmostEqualULPs(turnPoint, nextPoint))
      return ang::Azimuth(turnPoint, nextPoint);
  }

  return 0.0;
}

bool IsNormalTurn(TurnItem const & turn)
{
  CHECK_NOT_EQUAL(turn.m_turn, CarDirection::Count, ());
  CHECK_NOT_EQUAL(turn.m_pedestrianTurn, PedestrianDirection::Count, ());

  return !turn.IsTurnNone();
}

namespace
{
void GetRoadShieldsInfo(RouteSegment::RoadNameInfo const & road, RoadShieldInfo & info)
{
  std::string const & mwmName = road.m_mwmId.GetMwmName();
  if (road.HasExitInfo())
  {
    info.m_targetRoadShields =
        ftypes::GetRoadShields(mwmName, road.m_destination_ref, ftypes::HighwayClass::Undefined);
    info.m_junctionRoadShields =
        ftypes::GetRoadShields(mwmName, road.m_junction_ref, ftypes::HighwayClass::Undefined);
  }
  else
  {
    info.m_targetRoadShields = ftypes::GetRoadShields(mwmName, road.m_ref, road.m_highwayClass);
  }
}

std::string GetRoadShieldsText(ftypes::RoadShieldsSetT const & roadShields, bool const withBraces = true)
{
  std::string text;
  for (size_t i = 0; i < roadShields.size(); ++i)
  {
    text += (withBraces ? "[" : "") + roadShields[i].m_name + (withBraces ? "]" : "");
    if (i < roadShields.size() - 1)
      text += " ";
  }
  return text;
}
}  // namespace

// For next street returns "[ref] name" .
// For highway exits (or main roads with exit info) returns "[junction:ref]: [target:ref] > target".
// If no |target| - it will be replaced by |name| of next street.
// If no |target:ref| - it will be replaced by |ref| of next road.
// So if link has no info at all, "[ref] name" of next will be returned (as for next street).
void GetFullRoadName(RouteSegment::RoadNameInfo const & road, RoadShieldInfo & roadShields,
                     std::string & name)
{
  GetRoadShieldsInfo(road, roadShields);

  name.clear();
  if (road.HasExitInfo())
  {
    if (!roadShields.m_junctionRoadShields.empty())
      name += GetRoadShieldsText(roadShields.m_junctionRoadShields, /* withBraces */ false);

    if (!roadShields.m_targetRoadShields.empty())
    {
      std::string const & shieldsText = GetRoadShieldsText(roadShields.m_targetRoadShields);
      if (!name.empty())
        name += " : ";
      name += shieldsText;
    }

    if (!road.m_destination.empty())
      name += std::string(name.empty() ? "" : " ") + "> " + road.m_destination;
    else if (!road.m_name.empty())
      name += (roadShields.m_targetRoadShields.empty() ? std::string(name.empty() ? "" : " ") : " : ") + road.m_name;
  }
  else
  {
    if (!roadShields.m_targetRoadShields.empty())
      name = GetRoadShieldsText(roadShields.m_targetRoadShields);
    if (!road.m_name.empty())
      name += (name.empty() ? "" : " ") + road.m_name;
  }
}

RoadInfo GetRoadInfo(RouteSegment::RoadNameInfo const & road)
{
  RoadInfo info;
  GetFullRoadName(road, info.m_shields, info.m_formattedName);
  if (road.m_isLink && !road.HasExitTextInfo())
    info.m_shields.m_targetRoadShields =
        ftypes::GetRoadShields(road.m_mwmId.GetMwmName(), road.m_ref, road.m_highwayClass);
  info.m_name = road.m_name;
  info.m_ref = ftypes::GetRoadShieldDisplayRef(road.m_ref);
  info.m_junctionRef = road.m_junction_ref;
  info.m_destinationRef = ftypes::GetRoadShieldDisplayRef(road.m_destination_ref);
  info.m_destination = road.m_destination;
  info.m_isLink = road.m_isLink;
  return info;
}

string DebugPrint(Route const & r)
{
  return DebugPrint(r.m_poly.GetPolyline());
}
}  // namespace routing
