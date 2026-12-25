#include "testing/testing.hpp"

#include "map/indoor_scan.hpp"

#include <algorithm>
#include <vector>

namespace indoor_scan_tests
{
using indoor::FeatureView;

std::vector<m2::TriangleD> SquareTriangles(m2::PointD const & c, double half)
{
  m2::PointD const lb(c.x - half, c.y - half), rb(c.x + half, c.y - half);
  m2::PointD const rt(c.x + half, c.y + half), lt(c.x - half, c.y + half);
  return {m2::TriangleD(lb, rb, rt), m2::TriangleD(lb, rt, lt)};
}

FeatureView MakeBuilding(uint32_t index, m2::PointD const & c, double half)
{
  FeatureView f;
  f.m_id = FeatureID(MwmSet::MwmId(), index);
  f.m_isBuilding = true;
  f.m_isArea = true;
  f.m_rect = m2::RectD(c.x - half, c.y - half, c.x + half, c.y + half);
  f.m_triangles = SquareTriangles(c, half);
  return f;
}

FeatureView MakeRoom(uint32_t index, m2::PointD const & c, double half, std::string const & level)
{
  FeatureView f;
  f.m_id = FeatureID(MwmSet::MwmId(), index);
  f.m_isIndoor = true;
  f.m_isArea = true;
  f.m_level = level;
  f.m_isLeveled = !level.empty();
  f.m_rect = m2::RectD(c.x - half, c.y - half, c.x + half, c.y + half);
  f.m_triangles = SquareTriangles(c, half);
  return f;
}

FeatureView MakePoi(uint32_t index, m2::PointD const & c, std::string const & level)
{
  FeatureView f;
  f.m_id = FeatureID(MwmSet::MwmId(), index);
  f.m_isLeveled = true;
  f.m_rect = m2::RectD(c, c);
  f.m_level = level;
  return f;
}

indoor::ForEachFn Source(std::vector<FeatureView> const & features)
{
  return [&features](m2::RectD const &, indoor::FeatureFn const & fn)
  {
    for (auto const & f : features)
      fn(f);
  };
}

UNIT_TEST(IndoorScan_BuildingWithFloorsActivates)
{
  m2::PointD const c(0.0, 0.0);
  std::vector<FeatureView> const features = {
      MakeBuilding(1, c, 0.001),
      MakeRoom(2, c, 0.0004, "0"),
      MakeRoom(3, c, 0.0004, "1"),
  };

  auto const b = indoor::ScanForActiveComplex(c, Source(features), nullptr);
  TEST(b.has_value(), ());
  TEST_EQUAL(b->m_levels, std::vector<double>({0.0, 1.0}), ());
  TEST_EQUAL(b->m_id.m_index, 1, ());
}

// A lone room at the edge of the viewport shouldn't activate indoor mode
UNIT_TEST(IndoorScan_RoomAwayFromCenterDoesNotActivate)
{
  m2::PointD const center(0.0, 0.0);
  m2::PointD const faraway(0.05, 0.05);
  std::vector<FeatureView> const features = {
      MakeBuilding(1, faraway, 0.0005),
      MakeRoom(2, faraway, 0.0002, "0"),
      MakeRoom(3, faraway, 0.0002, "3"),
  };

  TEST(!indoor::ScanForActiveComplex(center, Source(features), nullptr).has_value(), ());
  // It should activate when you pan to it
  TEST(indoor::ScanForActiveComplex(faraway, Source(features), nullptr).has_value(), ());
}

UNIT_TEST(IndoorScan_RescanKeepsTheFootprint)
{
  m2::PointD const c(0.0, 0.0);
  std::vector<FeatureView> const features = {
      MakeBuilding(1, c, 0.001),
      MakeRoom(2, c, 0.0004, "0"),
      MakeRoom(3, m2::PointD(0.0012, 0.0), 0.0004, "-1"),
      MakeRoom(4, m2::PointD(0.0019, 0.0), 0.0004, "-1"),
      MakeRoom(5, m2::PointD(0.0026, 0.0), 0.0004, "-1"),
  };

  auto const first = indoor::ScanForActiveComplex(c, Source(features), nullptr);
  TEST(first.has_value(), ());
  auto current = *first;
  auto const noReads = [](m2::RectD const &, indoor::FeatureFn const &)
  { TEST(false, ("reusing a complex shouldn't read the map again")); };
  for (int i = 0; i < 3; ++i)
  {
    auto const again = indoor::ScanForActiveComplex(c, noReads, &current);
    TEST(again.has_value(), ());
    TEST_EQUAL(again->m_triangles.size(), first->m_triangles.size(), ("a rescan must not creep outward"));
    TEST_EQUAL(again->m_rect, first->m_rect, ());
    current = *again;
  }
}

UNIT_TEST(IndoorScan_UndergroundWithoutABuildingActivates)
{
  m2::PointD const c(0.0, 0.0);
  std::vector<FeatureView> const features = {
      MakeRoom(1, c, 0.0004, "-1"),
      MakeRoom(2, m2::PointD(0.0008, 0.0), 0.0004, "-1"),
      MakeRoom(3, m2::PointD(0.0016, 0.0), 0.0004, "-2"),
      MakeRoom(4, m2::PointD(0.01, 0.0), 0.0004, "-3"),
  };

  auto const complex = indoor::ScanForActiveComplex(c, Source(features), nullptr);
  TEST(complex.has_value(), ());
  TEST_EQUAL(complex->m_levels, std::vector<double>({-2.0, -1.0}), ("connected passages join, a distant one doesn't"));
  TEST(complex->Contains(m2::PointD(0.0016, 0.0)), ());
  TEST(!complex->Contains(m2::PointD(0.01, 0.0)), ());

  auto const fromTheOtherEnd = indoor::ScanForActiveComplex(m2::PointD(0.0016, 0.0), Source(features), nullptr);
  TEST(fromTheOtherEnd.has_value(), ());
  TEST_EQUAL(fromTheOtherEnd->m_id, complex->m_id, ("the same passages are the same complex"));
}

UNIT_TEST(IndoorScan_RoomInsideAnUnmappedBuildingDoesNotActivate)
{
  m2::PointD const c(0.0, 0.0);
  std::vector<FeatureView> const features = {
      MakeBuilding(1, c, 0.01),
      MakeRoom(2, c, 0.0004, "0"),
  };

  TEST(!indoor::ScanForActiveComplex(c, Source(features), nullptr).has_value(), ());
}

UNIT_TEST(IndoorScan_SingleFloorActivates)
{
  m2::PointD const c(0.0, 0.0);
  std::vector<FeatureView> const features = {
      MakeBuilding(1, c, 0.001),
      MakeRoom(2, c, 0.0004, "0"),
  };

  auto const complex = indoor::ScanForActiveComplex(c, Source(features), nullptr);
  TEST(complex.has_value(), ());
  TEST_EQUAL(complex->m_levels, std::vector<double>({0.0}), ());
}

UNIT_TEST(IndoorScan_UntaggedRoomsContributeNoFloor)
{
  m2::PointD const c(0.0, 0.0);
  std::vector<FeatureView> const features = {
      MakeBuilding(1, c, 0.001),
      MakeRoom(2, c, 0.0004, ""),
      MakeRoom(3, c, 0.0004, "G"),
  };

  // No phantom ground floor (unparsable or absent levels don't count as 0.)
  auto const complex = indoor::ScanForActiveComplex(c, Source(features), nullptr);
  TEST(complex.has_value(), ());
  TEST(complex->m_levels.empty(), ());
}

UNIT_TEST(IndoorScan_RoomOutsideBuildingIsNotCounted)
{
  m2::PointD const c(0.0, 0.0);
  std::vector<FeatureView> const features = {
      MakeBuilding(1, c, 0.001),
      MakeRoom(2, c, 0.0004, "0"),
      MakeRoom(3, c, 0.0004, "1"),
      // Inside the building's bbox but outside its polygon
      MakeRoom(4, m2::PointD(0.01, 0.01), 0.0001, "7"),
  };

  auto const b = indoor::ScanForActiveComplex(c, Source(features), nullptr);
  TEST(b.has_value(), ());
  TEST_EQUAL(b->m_levels, std::vector<double>({0.0, 1.0}), ());
}

// Berlin Hbf shape, where we need to anchor on the overall building not minor parts to stay consistent when panning
UNIT_TEST(IndoorScan_LargestBuildingUnderCenterWins)
{
  m2::PointD const c(0.0, 0.0);
  std::vector<FeatureView> const features = {
      MakeBuilding(1, c, 0.002),
      MakeBuilding(2, c, 0.0005),
      MakeRoom(3, c, 0.0008, "0"),
      MakeRoom(4, c, 0.0008, "2"),
  };

  auto const b = indoor::ScanForActiveComplex(c, Source(features), nullptr);
  TEST(b.has_value(), ());
  TEST_EQUAL(b->m_id.m_index, 1, ());
}

// Panning across parts of a complex must keep resolving the same building.
UNIT_TEST(IndoorScan_StableAcrossPartsOfTheSameComplex)
{
  std::vector<FeatureView> const features = {
      MakeBuilding(1, m2::PointD(0.0, 0.0), 0.002),
      MakeBuilding(2, m2::PointD(-0.001, 0.0), 0.0004),
      MakeBuilding(3, m2::PointD(0.001, 0.0), 0.0004),
      MakeRoom(4, m2::PointD(0.0, 0.0), 0.0008, "0"),
      MakeRoom(5, m2::PointD(0.0, 0.0), 0.0008, "1"),
  };

  for (auto const & center : {m2::PointD(-0.001, 0.0), m2::PointD(0.0, 0.0), m2::PointD(0.001, 0.0)})
  {
    auto const b = indoor::ScanForActiveComplex(center, Source(features), nullptr);
    TEST(b.has_value(), (center));
    TEST_EQUAL(b->m_id.m_index, 1, (center));
  }
}

// High rises are often just POIs on the upper floors
UNIT_TEST(IndoorScan_LevelTaggedPoisContributeFloors)
{
  m2::PointD const c(0.0, 0.0);
  std::vector<FeatureView> const features = {
      MakeBuilding(1, c, 0.001),
      MakeRoom(2, c, 0.0005, "0"),
      MakePoi(3, m2::PointD(0.0002, 0.0), "1"),
      MakePoi(4, m2::PointD(-0.0002, 0.0), "2"),
      // Outside the building
      MakePoi(5, m2::PointD(0.5, 0.5), "9"),
  };

  auto const b = indoor::ScanForActiveComplex(c, Source(features), nullptr);
  TEST(b.has_value(), ());
  TEST_EQUAL(b->m_levels, std::vector<double>({0.0, 1.0, 2.0}), ());
}

// Activate near indoor buildings as users generally won't fully center what they're looking at
UNIT_TEST(IndoorScan_ActivatesJustOutsideTheBuilding)
{
  m2::PointD const c(0.0, 0.0);
  double const half = 0.0005;  // ~55 m across
  std::vector<FeatureView> const features = {
      MakeBuilding(1, c, half),
      MakeRoom(2, c, 0.0002, "0"),
      MakeRoom(3, c, 0.0002, "1"),
  };

  // A few meters outside the wall
  m2::PointD const justOutside(half + 0.00008, 0.0);
  TEST(indoor::ScanForActiveComplex(justOutside, Source(features), nullptr).has_value(), ());

  // Far away it doesn't count (a building across the street can't take over.)
  m2::PointD const farAway(half + 0.004, 0.0);
  TEST(!indoor::ScanForActiveComplex(farAway, Source(features), nullptr).has_value(), ());
}

// A building under kMinComplexAreaM2 doesn't activate, even with floors
UNIT_TEST(IndoorScan_TinyFootprintDoesNotActivate)
{
  m2::PointD const c(0.0, 0.0);
  std::vector<FeatureView> const features = {
      MakeBuilding(1, c, 0.00003),
      MakeRoom(2, c, 0.00001, "0"),
      MakeRoom(3, c, 0.00001, "-1"),
  };

  TEST(!indoor::ScanForActiveComplex(c, Source(features), nullptr).has_value(), ());
}

// A transit platform running past a building doesn't count as an indoor floor
UNIT_TEST(IndoorScan_PassingLineDoesNotDonateItsLevel)
{
  m2::PointD const c(0.0, 0.0);
  FeatureView platform;
  platform.m_id = FeatureID(MwmSet::MwmId(), 4);
  platform.m_isLeveled = true;
  platform.m_rect = m2::RectD(0.0005, 0.0005, 0.02, 0.02);
  platform.m_level = "5";

  std::vector<FeatureView> const features = {
      MakeBuilding(1, c, 0.001),
      MakeRoom(2, c, 0.0004, "0"),
      MakeRoom(3, c, 0.0004, "1"),
      platform,
  };

  auto const b = indoor::ScanForActiveComplex(c, Source(features), nullptr);
  TEST(b.has_value(), ());
  TEST_EQUAL(b->m_levels, std::vector<double>({0.0, 1.0}), ());
}

// An elevator shaft does not make an office block walkable
UNIT_TEST(IndoorScan_StrayRoomDoesNotMakeABuildingIndoor)
{
  m2::PointD const c(0.0, 0.0);
  std::vector<FeatureView> const features = {
      MakeBuilding(1, c, 0.002),
      MakeRoom(2, c, 0.00005, "0"),
      MakeRoom(3, c, 0.00005, "1"),
  };

  TEST(!indoor::ScanForActiveComplex(c, Source(features), nullptr).has_value(), ());
}

// Utrecht's Hoog Catharijne shape, where one mapped corridor runs through many buildings
UNIT_TEST(IndoorScan_CorridorCountsTowardEveryBuildingItCrosses)
{
  m2::PointD const west(0.0, 0.0), east(0.004, 0.0);
  FeatureView corridor = MakeRoom(3, m2::PointD(0.002, 0.0), 0.0025, "1");
  corridor.m_rect = m2::RectD(-0.0005, -0.0002, 0.0045, 0.0002);
  corridor.m_triangles.clear();
  for (int i = 0; i < 10; ++i)
  {
    auto const piece = SquareTriangles(m2::PointD(-0.00025 + i * 0.0005, 0.0), 0.00025);
    corridor.m_triangles.insert(corridor.m_triangles.end(), piece.begin(), piece.end());
  }
  std::vector<FeatureView> const features = {MakeBuilding(1, west, 0.001), MakeBuilding(2, east, 0.001), corridor};

  auto const fromWest = indoor::ScanForActiveComplex(west, Source(features), nullptr);
  auto const fromEast = indoor::ScanForActiveComplex(east, Source(features), nullptr);
  TEST(fromWest.has_value(), ());
  TEST(fromEast.has_value(), ());
  TEST_EQUAL(fromWest->m_members.size(), 2, ("the corridor joins both buildings"));
  TEST_EQUAL(fromEast->m_members.size(), 2, ());
}

// An underground passage that runs below a building shouldn't activate it
UNIT_TEST(IndoorScan_PassageUnderABuildingDoesNotActivateIt)
{
  m2::PointD const building(0.0, 0.0);
  FeatureView passage = MakeRoom(2, m2::PointD(0.002, 0.0), 0.0, "-1");
  passage.m_rect = m2::RectD(-0.0005, -0.0005, 0.0045, 0.0005);
  passage.m_triangles.clear();
  for (int i = 0; i < 5; ++i)
  {
    auto const piece = SquareTriangles(m2::PointD(i * 0.001, 0.0), 0.0005);
    passage.m_triangles.insert(passage.m_triangles.end(), piece.begin(), piece.end());
  }
  std::vector<FeatureView> const features = {MakeBuilding(1, building, 0.001), passage};

  auto const complex = indoor::ScanForActiveComplex(building, Source(features), nullptr);
  TEST(complex.has_value(), ());
  TEST_EQUAL(complex->m_id.m_index, 2, ("the passage is the complex, not the building above it"));
  TEST(complex->m_underground, ());
}

// Sydney shape, where a raised building inside a larger station shouldn't replace it
UNIT_TEST(IndoorScan_CrossedBuildingDoesNotReplaceALargerStation)
{
  m2::PointD const c(0.0, 0.0);
  FeatureView concourse = MakeRoom(2, c, 0.002, "0");
  // The concourse is centered outside the building
  concourse.m_anchor = m2::PointD(0.0015, 0.0);
  auto const pieces = SquareTriangles(c, 0.0004);
  concourse.m_triangles.insert(concourse.m_triangles.end(), pieces.begin(), pieces.end());
  FeatureView raised = MakeBuilding(1, c, 0.0005);
  raised.m_layer = 1;
  std::vector<FeatureView> const features = {raised, concourse, MakeRoom(3, m2::PointD(0.003, 0.0), 0.0015, "-3")};

  auto const complex = indoor::ScanForActiveComplex(c, Source(features), nullptr);
  TEST(complex.has_value(), ());
  TEST_EQUAL(complex->m_levels, std::vector<double>({-3.0, 0.0}), ("the station keeps its lower floor"));
}

// Sydney Central, where a building larger than the station joins the complex without losing any floors
UNIT_TEST(IndoorScan_LargerCrossedBuildingJoinsTheStation)
{
  m2::PointD const c(0.0, 0.0);
  FeatureView concourse = MakeRoom(2, m2::PointD(0.0022, 0.0), 0.0012, "0");
  // The concourse is centered outside the building
  concourse.m_anchor = m2::PointD(0.0025, 0.0);
  std::vector<FeatureView> const features = {MakeBuilding(1, c, 0.002), concourse,
                                             MakeRoom(3, m2::PointD(0.004, 0.0), 0.0008, "-3"),
                                             MakeRoom(4, m2::PointD(0.0052, 0.0), 0.0005, "-4")};

  auto const complex = indoor::ScanForActiveComplex(m2::PointD(0.0019, 0.0), Source(features), nullptr);
  TEST(complex.has_value(), ());
  TEST_EQUAL(complex->m_levels, std::vector<double>({-4.0, -3.0, 0.0}), ());
  TEST_EQUAL(complex->m_members.size(), 1, ("the building outline still belongs to the complex"));
}

// Avoid flattening a whole district: don't let an ordinary neighbor extend the complex.
UNIT_TEST(IndoorScan_OrdinaryNeighborIsNotGlobbed)
{
  m2::PointD const c(0.0, 0.0);
  m2::PointD const neighbor(0.0019, 0.0);
  std::vector<FeatureView> const features = {
      MakeBuilding(1, c, 0.001),
      MakeBuilding(2, neighbor, 0.001),
      MakeRoom(3, c, 0.0004, "0"),
      MakeRoom(4, c, 0.0004, "1"),
  };

  auto const b = indoor::ScanForActiveComplex(c, Source(features), nullptr);
  TEST(b.has_value(), ());
  TEST(!b->Contains(neighbor), ("the neighbor has no indoor content of its own"));
}

// Hbf is several overlapping polygons full of rooms, make sure they combine into one complex
UNIT_TEST(IndoorScan_OverlappingIndoorBuildingsGlobIntoOneComplex)
{
  m2::PointD const c(0.0, 0.0);
  m2::PointD const half2(0.0015, 0.0);
  std::vector<FeatureView> const features = {
      MakeBuilding(1, c, 0.001),
      MakeBuilding(2, half2, 0.001),
      MakeRoom(3, c, 0.0004, "0"),
      MakeRoom(4, c, 0.0004, "1"),
      MakeRoom(5, half2, 0.0004, "2"),
      MakeRoom(6, half2, 0.0004, "3"),
  };

  auto const b = indoor::ScanForActiveComplex(c, Source(features), nullptr);
  TEST(b.has_value(), ());
  TEST(b->Contains(half2), ("both halves belong to the same complex"));
  TEST_EQUAL(b->m_levels, std::vector<double>({0.0, 1.0, 2.0, 3.0}), ());
}

// Hbf's building=roof at layer 3-5 affect the footprint but don't count as above-ground coverage
UNIT_TEST(IndoorScan_StackedRoofShapesTheComplexButIsNotAMember)
{
  m2::PointD const c(0.0, 0.0);
  auto roof = MakeBuilding(2, m2::PointD(0.0015, 0.0), 0.001);
  roof.m_layer = 4;

  std::vector<FeatureView> const features = {
      MakeBuilding(1, c, 0.001),
      roof,
      MakeRoom(3, c, 0.0004, "0"),
      MakeRoom(4, c, 0.0004, "1"),
      MakeRoom(5, m2::PointD(0.0015, 0.0), 0.0004, "2"),
  };

  auto const b = indoor::ScanForActiveComplex(c, Source(features), nullptr);
  TEST(b.has_value(), ());
  TEST(b->Contains(m2::PointD(0.0015, 0.0)), ("the roof still shapes the footprint"));
  TEST(b->IsMember(FeatureID(MwmSet::MwmId(), 1)), ("the ground building is a member"));
  TEST(!b->IsMember(FeatureID(MwmSet::MwmId(), 2)), ("the raised roof isn't one"));
}

// Denns BioMarkt sticks out of the complex, make sure it's still part of the complex
UNIT_TEST(IndoorScan_ProtrudingRoomJoinsTheComplex)
{
  m2::PointD const c(0.0, 0.0);
  m2::PointD const jutting(0.0012, 0.0);  // center outside the building, body overlapping it
  std::vector<FeatureView> const features = {
      MakeBuilding(1, c, 0.001),
      MakeRoom(2, c, 0.0004, "0"),
      MakeRoom(3, c, 0.0004, "1"),
      MakeRoom(4, jutting, 0.0004, "0"),
  };

  auto const b = indoor::ScanForActiveComplex(c, Source(features), nullptr);
  TEST(b.has_value(), ());
  TEST(b->Contains(m2::PointD(0.0015, 0.0)), ("the protruding room is covered by the complex"));
}

// Hbf's level=-2 platform runs far past the building, make sure it still counts as part of the complex
UNIT_TEST(IndoorScan_LeveledPlatformExtendsTheComplex)
{
  m2::PointD const c(0.0, 0.0);
  m2::PointD const beyond(0.0018, 0.0);

  FeatureView platform;
  platform.m_id = FeatureID(MwmSet::MwmId(), 4);
  platform.m_isPlatform = true;
  platform.m_isArea = true;
  platform.m_isLeveled = true;
  platform.m_level = "-2";
  platform.m_rect = m2::RectD(-0.0005, -0.0003, 0.0025, 0.0003);
  platform.m_triangles = SquareTriangles(m2::PointD(0.001, 0.0), 0.0012);

  std::vector<FeatureView> const features = {
      MakeBuilding(1, c, 0.001),
      MakeRoom(2, c, 0.0004, "0"),
      MakeRoom(3, c, 0.0004, "1"),
      platform,
  };

  auto const b = indoor::ScanForActiveComplex(c, Source(features), nullptr);
  TEST(b.has_value(), ());
  TEST(b->Contains(beyond), ("the complex includes the platform"));
  TEST(std::find(b->m_levels.begin(), b->m_levels.end(), -2.0) != b->m_levels.end(),
       ("the platform belongs to a floor of the station"));
}

// A station mapped with no indoor=* at all, just leveled platforms, still counts as indoors
UNIT_TEST(IndoorScan_PlatformsAloneMakeAStationIndoor)
{
  m2::PointD const c(0.0, 0.0);
  auto platform = [](uint32_t index, m2::PointD const & at, double half, std::string const & level)
  {
    FeatureView f;
    f.m_id = FeatureID(MwmSet::MwmId(), index);
    f.m_isPlatform = true;
    f.m_isArea = true;
    f.m_isLeveled = true;
    f.m_level = level;
    f.m_rect = m2::RectD(at.x - half, at.y - half, at.x + half, at.y + half);
    f.m_triangles = SquareTriangles(at, half);
    return f;
  };

  std::vector<FeatureView> const features = {
      MakeBuilding(1, c, 0.001),
      platform(2, c, 0.0004, "-2"),
      platform(3, c, 0.0004, "0"),
  };

  auto const b = indoor::ScanForActiveComplex(c, Source(features), nullptr);
  TEST(b.has_value(), ("platforms alone are enough to have an inside"));
  TEST_EQUAL(b->m_levels, std::vector<double>({-2.0, 0.0}), ());
}

UNIT_TEST(IndoorScan_TinyRoomsWithoutABuildingDoNotActivate)
{
  m2::PointD const c(0.0, 0.0);
  std::vector<FeatureView> const features = {
      MakeRoom(1, c, 0.00005, "0"),
      MakeRoom(2, c, 0.00005, "1"),
  };

  TEST(!indoor::ScanForActiveComplex(c, Source(features), nullptr).has_value(), ());
}

// A subway station with a small ground-floor entrance counts as underground
UNIT_TEST(IndoorScan_StationBelowTheStreetIsUnderground)
{
  m2::PointD const c(0.0, 0.0);
  std::vector<FeatureView> const features = {
      MakeRoom(1, c, 0.001, "-1"),
      MakeRoom(2, c, 0.0008, "-2"),
      MakeRoom(3, m2::PointD(0.0009, 0.0009), 0.0001, "0"),
  };

  auto const b = indoor::ScanForActiveComplex(c, Source(features), nullptr);
  TEST(b.has_value(), ());
  TEST(b->m_underground, ());
}

// A building with many huge floors underground still doesn't count as underground
UNIT_TEST(IndoorScan_BuildingWithBasementsIsNotUnderground)
{
  m2::PointD const c(0.0, 0.0);
  std::vector<FeatureView> const features = {
      MakeBuilding(1, c, 0.001),
      MakeRoom(2, c, 0.0009, "-1"),
      MakeRoom(3, c, 0.0009, "-2"),
      MakeRoom(4, c, 0.0009, "-3"),
      MakeRoom(5, c, 0.0002, "0"),
  };

  auto const b = indoor::ScanForActiveComplex(c, Source(features), nullptr);
  TEST(b.has_value(), ());
  TEST(!b->m_underground, ());
}

// A half-underground room covering most of a building-less complex is not underground
UNIT_TEST(IndoorScan_GroundHallWithoutABuildingIsNotUnderground)
{
  m2::PointD const c(0.0, 0.0);
  std::vector<FeatureView> const features = {
      MakeRoom(1, c, 0.001, "-1"),
      MakeRoom(2, c, 0.0009, "-1;0"),
  };

  auto const b = indoor::ScanForActiveComplex(c, Source(features), nullptr);
  TEST(b.has_value(), ());
  TEST(!b->m_underground, ());
}
}  // namespace indoor_scan_tests
