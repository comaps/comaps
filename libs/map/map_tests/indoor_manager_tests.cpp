#include "testing/testing.hpp"

#include "map/indoor_manager.hpp"

#include "drape_frontend/visual_params.hpp"

#include "indexer/classificator.hpp"
#include "indexer/classificator_loader.hpp"
#include "indexer/mwm_set.hpp"

#include "geometry/any_rect2d.hpp"

#include <deque>
#include <vector>

namespace indoor_manager_tests
{
// Test the manager's async by running tasks only when told to
class Queue
{
public:
  IndoorManager::TaskRunnerFn Runner()
  {
    return [this](std::function<void()> && task) { m_tasks.push_back(std::move(task)); };
  }

  bool Empty() const { return m_tasks.empty(); }

  void RunOne()
  {
    auto task = std::move(m_tasks.front());
    m_tasks.pop_front();
    task();
  }

  void RunAll()
  {
    while (!m_tasks.empty())
      RunOne();
  }

private:
  std::deque<std::function<void()>> m_tasks;
};

ScreenBase MakeScreen(m2::PointD const & center, int drawScale)
{
  df::VisualParams::Init(1.0, 1024);
  ScreenBase screen;
  screen.OnSize(0, 0, 1024, 768);
  screen.SetFromRect(m2::AnyRectD(df::GetRectForDrawScale(drawScale, center)));
  return screen;
}

// The indoor manager shouldn't crash when there's no features
IndoorManager::ForEachFeatureFn EmptySource()
{
  return [](m2::RectD const &, std::function<void(FeatureType &)> const &, int) {};
}

// Ensure that piled-up scans don't cause problems
UNIT_TEST(IndoorManager_StaleScanReleasesTheInFlightSlot)
{
  classificator::Load();

  Queue background, ui;
  IndoorManager manager(EmptySource(), background.Runner(), ui.Runner(), ui.Runner());

  manager.UpdateViewport(MakeScreen(m2::PointD(0.0, 0.0), 18));
  TEST(!background.Empty(), ("a scan should be queued"));

  // Zoom out to invalidate the queued scan
  manager.UpdateViewport(MakeScreen(m2::PointD(0.0, 0.0), 10));
  background.RunAll();
  ui.RunAll();

  // Zoom back in to queue up a new scan
  manager.UpdateViewport(MakeScreen(m2::PointD(0.0, 0.0), 18));
  TEST(!background.Empty(), ("stale scans shouldn't clog the scan pipeline"));
}

UNIT_TEST(IndoorManager_CoalescesWhileAScanIsInFlight)
{
  classificator::Load();

  Queue background, ui;
  IndoorManager manager(EmptySource(), background.Runner(), ui.Runner(), ui.Runner());

  manager.UpdateViewport(MakeScreen(m2::PointD(0.0, 0.0), 18));
  manager.UpdateViewport(MakeScreen(m2::PointD(0.001, 0.0), 18));
  manager.UpdateViewport(MakeScreen(m2::PointD(0.002, 0.0), 18));

  // Only one scan at a time
  TEST_EQUAL(1, [&background]() { int n = 0; while (!background.Empty()) { background.RunOne(); ++n; } return n; }(),
             ());

  ui.RunAll();
  background.RunAll();
  ui.RunAll();
  TEST(background.Empty() && ui.Empty(), ("the pipeline should drain"));
}

UNIT_TEST(IndoorManager_PausesBetweenScans)
{
  classificator::Load();

  std::vector<m2::PointD> scanned;
  auto const source = [&scanned](m2::RectD const & rect, std::function<void(FeatureType &)> const &, int)
  { scanned.push_back(rect.Center()); };

  Queue background, ui, pause;
  IndoorManager manager(source, background.Runner(), ui.Runner(), pause.Runner());

  manager.UpdateViewport(MakeScreen(m2::PointD(0.0, 0.0), 18));
  background.RunAll();
  ui.RunAll();
  TEST_EQUAL(scanned.size(), 1, ("the first scan doesn't wait"));

  m2::PointD const last(0.003, 0.0);
  manager.UpdateViewport(MakeScreen(m2::PointD(0.001, 0.0), 18));
  manager.UpdateViewport(MakeScreen(m2::PointD(0.002, 0.0), 18));
  manager.UpdateViewport(MakeScreen(last, 18));
  TEST(background.Empty(), ("no scan starts during the pause"));

  pause.RunAll();
  background.RunAll();
  TEST_EQUAL(scanned.size(), 2, ("only the last spot is scanned"));
  TEST(scanned.back().EqualDxDy(last, 1e-6), (scanned.back()));
}

UNIT_TEST(IndoorManager_InactiveWithoutIndoorData)
{
  classificator::Load();

  Queue background, ui;
  IndoorManager manager(EmptySource(), background.Runner(), ui.Runner(), ui.Runner());

  manager.UpdateViewport(MakeScreen(m2::PointD(0.0, 0.0), 18));
  background.RunAll();
  ui.RunAll();

  TEST(!manager.IsActive(), ());
  TEST(manager.GetViewportLevels().empty(), ());
  TEST(manager.GetComplex() == nullptr, ());
}

// Indoor Manager should suspend and resume appropriately as needed
UNIT_TEST(IndoorManager_SuspendedStopsScanningAndResumes)
{
  classificator::Load();

  Queue background, ui;
  IndoorManager manager(EmptySource(), background.Runner(), ui.Runner(), ui.Runner());

  manager.SetSuspended(true);
  manager.UpdateViewport(MakeScreen(m2::PointD(0.0, 0.0), 18));
  TEST(background.Empty(), ("no scan may be queued while suspended"));
  TEST(!manager.IsActive(), ());

  manager.SetSuspended(false);
  TEST(!background.Empty(), ("resuming should rescan the viewport it already has"));

  // Resuming when already running shouldn't change anything
  background.RunAll();
  ui.RunAll();
  manager.SetSuspended(false);
  TEST(background.Empty(), ("no rescan when nothing changed"));
}

UNIT_TEST(IndoorManager_DisabledStopsScanningAndResumes)
{
  classificator::Load();

  Queue background, ui;
  IndoorManager manager(EmptySource(), background.Runner(), ui.Runner(), ui.Runner());

  manager.SetEnabled(false);
  manager.UpdateViewport(MakeScreen(m2::PointD(0.0, 0.0), 18));
  manager.SetSuspended(true);
  manager.SetSuspended(false);
  manager.Invalidate();
  TEST(background.Empty(), ("no scan may be queued while disabled"));
  TEST(!manager.GetActive().m_enabled, ());

  manager.SetEnabled(true);
  TEST(!background.Empty(), ("enabling should scan the current viewport"));
  TEST(manager.GetActive().m_enabled, ());
}

// Ignore invalid levels
UNIT_TEST(IndoorManager_SelectLevelIgnoresUnknownLevels)
{
  classificator::Load();

  Queue background, ui;
  IndoorManager manager(EmptySource(), background.Runner(), ui.Runner(), ui.Runner());

  TEST(!manager.SelectLevel(42.0), ("no complex, so nothing to select"));
  TEST(!manager.IsActive(), ());
}

UNIT_TEST(IndoorManager_ToggleAndShowFloorWithoutAComplex)
{
  classificator::Load();

  Queue background, ui;
  IndoorManager manager(EmptySource(), background.Runner(), ui.Runner(), ui.Runner());

  TEST(!manager.ToggleLevel(0.0), ());
  TEST(!manager.IsOutdoors(), ());

  manager.ShowFloorOf(m2::PointD(0.0, 0.0), {1.0});
  manager.UpdateViewport(MakeScreen(m2::PointD(0.0, 0.0), 18));
  background.RunAll();
  ui.RunAll();
  TEST(!manager.IsActive(), ());
  TEST(!manager.GetActive().IsOn(), ());
}

indoor::FeatureView Room(FeatureID const & id, m2::RectD const & rect, std::string const & level)
{
  indoor::FeatureView f;
  f.m_id = id;
  f.m_rect = rect;
  f.m_level = level;
  f.m_isLeveled = !level.empty();
  f.m_isArea = true;
  f.m_isIndoor = true;
  return f;
}

indoor::FeatureView Poi(m2::RectD const & rect, std::string const & level)
{
  indoor::FeatureView f;
  f.m_rect = rect;
  f.m_level = level;
  f.m_isLeveled = !level.empty();
  return f;
}

indoor::FeatureView Outline(FeatureID const & id, m2::RectD const & rect, bool isPart)
{
  indoor::FeatureView f;
  f.m_id = id;
  f.m_rect = rect;
  f.m_isArea = true;
  f.m_isPart = isPart;
  f.m_isBuilding = true;
  return f;
}

std::shared_ptr<indoor::Complex> UnitComplex()
{
  auto c = std::make_shared<indoor::Complex>();
  c->m_rect = m2::RectD(-1.0, -1.0, 1.0, 1.0);
  c->m_triangles = {m2::TriangleD({-1.0, -1.0}, {1.0, -1.0}, {1.0, 1.0}),
                    m2::TriangleD({-1.0, -1.0}, {1.0, 1.0}, {-1.0, 1.0})};
  c->m_levels = {0.0, 1.0};
  return c;
}

UNIT_TEST(IndoorFilter_SkipsWrongFloorInsideActiveComplex)
{
  auto const complex = UnitComplex();
  m2::RectD const inside(-0.1, -0.1, 0.1, 0.1);
  m2::RectD const outside(5.0, 5.0, 5.1, 5.1);

  indoor::Active const onFloor1{complex, 1.0};
  indoor::Active const onFloor0{complex, 0.0};
  indoor::Active const off;

  TEST(onFloor1.ShouldShow(Room(FeatureID(), inside, "1")), ("visible on its own floor"));
  TEST(!onFloor0.ShouldShow(Room(FeatureID(), inside, "1")), ("hidden on another floor"));
  // Don't hide non-indoor leveled features outside the complex
  TEST(onFloor0.ShouldShow(Poi(outside, "1")), ());
  // Indoor content should be fully hidden when indoor mode is off
  TEST(!off.ShouldShow(Room(FeatureID(), inside, "1")), ());
  // ...even when it's a different building
  TEST(!onFloor1.ShouldShow(Room(FeatureID(), outside, "1")), ());
}

UNIT_TEST(IndoorFilter_CurvedCorridorBelongsByItsAnchor)
{
  auto const complex = UnitComplex();
  m2::RectD const bentAroundTheCorner(0.5, 0.5, 3.0, 3.0);
  auto corridor = Room(FeatureID(), bentAroundTheCorner, "1");
  indoor::Active const onFloor0{complex, 0.0};
  indoor::Active const onFloor1{complex, 1.0};

  TEST(!onFloor1.ShouldShow(corridor), ("without an anchor the box center falls outside"));
  corridor.m_anchor = m2::PointD(0.8, 0.8);
  TEST(onFloor1.ShouldShow(corridor), ());
  TEST(!onFloor0.ShouldShow(corridor), ());
}

UNIT_TEST(IndoorFilter_CorridorCrossingACanopyOverlaps)
{
  indoor::Complex canopy;
  canopy.m_rect = m2::RectD(-10.0, -1.0, 10.0, 1.0);
  canopy.m_triangles = {m2::TriangleD({-10.0, -1.0}, {10.0, -1.0}, {10.0, 1.0}),
                        m2::TriangleD({-10.0, -1.0}, {10.0, 1.0}, {-10.0, 1.0})};

  std::vector<m2::TriangleD> const corridor = {m2::TriangleD({-1.0, -10.0}, {1.0, -10.0}, {1.0, 10.0}),
                                               m2::TriangleD({-1.0, -10.0}, {1.0, 10.0}, {-1.0, 10.0})};
  TEST(canopy.OverlapsPolygon(corridor), ("neither shape has a corner inside the other"));

  std::vector<m2::TriangleD> const apart = {m2::TriangleD({-10.0, 2.0}, {10.0, 2.0}, {10.0, 3.0})};
  TEST(!canopy.OverlapsPolygon(apart), ());
}

UNIT_TEST(IndoorFilter_HidesLinesCrossingTheComplex)
{
  auto const complex = UnitComplex();
  indoor::Active const onFloor0{complex, 0.0};
  indoor::Active const off;
  indoor::FeatureView road;
  road.m_rect = m2::RectD(-5.0, 0.0, 5.0, 0.0);

  std::vector<m2::PointD> const overpass = {{-5.0, 0.0}, {5.0, 0.0}};
  std::vector<m2::PointD> const inside = {{-0.5, 0.5}, {0.5, 0.5}};
  std::vector<m2::PointD> const nearby = {{-5.0, 2.0}, {5.0, 2.0}};

  TEST(onFloor0.Covers(road, overpass), ("an overpass with no points inside still crosses"));
  TEST(onFloor0.Covers(road, inside), ());
  TEST(!onFloor0.Covers(road, nearby), ());
  TEST(!off.Covers(road, overpass), ());

  auto corridor = road;
  corridor.m_isLeveled = true;
  corridor.m_level = "0";
  TEST(!onFloor0.Covers(corridor, inside), ("leveled lines follow the floor filter instead"));

  auto steps = road;
  steps.m_isWalkway = true;
  steps.m_isStreet = true;
  TEST(!onFloor0.Covers(steps, overpass), ("street level walkways stay on the ground floor"));
  TEST(indoor::Active({complex, 1.0}).Covers(steps, overpass), ());
  steps.m_layer = 1;
  TEST(onFloor0.Covers(steps, overpass), ("a footbridge over the complex is still drawn beneath it"));

  auto driveway = road;
  driveway.m_isStreet = true;
  TEST(!onFloor0.Covers(driveway, overpass), ("so do streets, like a covered driveway"));
  TEST(indoor::Active({complex, 1.0}).Covers(driveway, overpass), ());
}

UNIT_TEST(IndoorFilter_SingleFloorComplexShowsEverything)
{
  auto complex = UnitComplex();
  complex->m_levels = {0.0};
  m2::RectD const inside(-0.1, -0.1, 0.1, 0.1);
  indoor::Active const active{complex, 0.0};

  TEST(active.ShouldShow(Room(FeatureID(), inside, "0")), ());
  TEST(active.ShouldShow(Room(FeatureID(), inside, "")), ());
  TEST(active.ShouldShow(Poi(inside, "")), ());

  complex->m_levels.clear();
  TEST(active.ShouldShow(Room(FeatureID(), inside, "")), ());
}

// Never show indoor features underneath a 3D building
UNIT_TEST(IndoorFilter_FlattensWhatSharesGroundWithTheComplex)
{
  auto complex = std::make_shared<indoor::Complex>();
  complex->m_rect = m2::RectD(0.0, 0.0, 0.002, 0.002);
  complex->m_triangles = {m2::TriangleD({0.0, 0.0}, {0.002, 0.0}, {0.002, 0.002}),
                          m2::TriangleD({0.0, 0.0}, {0.002, 0.002}, {0.0, 0.002})};
  indoor::Active const active{complex, 0.0};

  auto const square = [](m2::PointD const & lb, double size)
  {
    m2::PointD const rb(lb.x + size, lb.y), rt(lb.x + size, lb.y + size), lt(lb.x, lb.y + size);
    return std::vector<m2::TriangleD>{m2::TriangleD(lb, rb, rt), m2::TriangleD(lb, rt, lt)};
  };

  // A roof over the complex is flattened
  TEST(active.Flattens(square({0.0005, 0.0005}, 0.001)), ());
  // Friedrich-Busch-Haus has its center outside but covers the complex, so it can't be 3D
  TEST(active.Flattens(square({0.0015, 0.0015}, 0.004)), ());
  // The Edge Grand Central is close but not touching, so it should keep its 3D
  TEST(!active.Flattens(square({0.0021, 0.0021}, 0.002)), ());
  TEST(!active.Flattens(square({0.01, 0.01}, 0.001)), ());
  // Nothing is flattened when indoor mode is off
  TEST(!indoor::Active().Flattens(square({0.0005, 0.0005}, 0.001)), ());
}

// Berlin's level=2 Stadtbahn crosses the station with its center far outside, so Owns misses it
UNIT_TEST(IndoorFilter_HidesALeveledLineCrossingTheComplex)
{
  auto const complex = UnitComplex();
  // Spans the complex and reaches past both sides, with only part of it covering
  m2::RectD const crossing(-8.0, -0.2, 8.0, 0.2);
  m2::RectD const alongside(-8.0, 4.0, 8.0, 4.4);

  indoor::FeatureView line;
  line.m_rect = crossing;
  line.m_level = "2";
  line.m_isLeveled = true;

  TEST(!indoor::Active({complex, 0.0}).ShouldShow(line), ("a level=2 line must not draw on floor 0"));
  TEST(indoor::Active({complex, 2.0}).ShouldShow(line), ("but it belongs on floor 2"));

  line.m_rect = alongside;
  TEST(indoor::Active({complex, 0.0}).ShouldShow(line), ("a line clear of the complex is ordinary map content"));
}

// railway=platform is usually landuse (priority -1890) but treated as a floor indoors
UNIT_TEST(IndoorFilter_PlatformOfTheComplexDrawsAsAFloor)
{
  auto const complex = UnitComplex();

  indoor::FeatureView platform;
  platform.m_rect = m2::RectD(-0.5, -0.5, 0.5, 0.5);
  platform.m_isArea = true;
  platform.m_isPlatform = true;
  platform.m_isLeveled = true;
  platform.m_level = "-2";

  TEST(indoor::Active({complex, -2.0}).DrawsAsFloor(platform), ());
  // outside the complex it's just landuse again
  auto elsewhere = platform;
  elsewhere.m_rect = m2::RectD(5.0, 5.0, 5.5, 5.5);
  TEST(!indoor::Active({complex, -2.0}).DrawsAsFloor(elsewhere), ());
  // with indoor mode off, nothing is drawn as a floor
  TEST(!indoor::Active().DrawsAsFloor(platform), ());
  // a platform without a level doesn't count as indoors
  auto unleveled = platform;
  unleveled.m_isLeveled = false;
  unleveled.m_level.clear();
  TEST(!indoor::Active({complex, -2.0}).DrawsAsFloor(unleveled), ());
}

// a level=-2 rail would be massively deprioritized, so we need to ignore it
UNIT_TEST(IndoorFilter_IgnoresLayerOnTheShownFloor)
{
  auto const complex = UnitComplex();

  indoor::FeatureView rail;
  rail.m_rect = m2::RectD(-2.0, -0.2, 2.0, 0.2);
  rail.m_level = "-2";
  rail.m_isLeveled = true;
  rail.m_layer = -2;

  TEST(indoor::Active({complex, -2.0}).IgnoresLayer(rail), ("its level places it, not its layer"));
  TEST(!indoor::Active().IgnoresLayer(rail), ("indoor mode off leaves layer=* alone"));

  auto away = rail;
  away.m_rect = m2::RectD(5.0, 5.0, 6.0, 5.2);
  TEST(!indoor::Active({complex, -2.0}).IgnoresLayer(away), ("a line far from the complex keeps its layer"));

  // without a level tag we can just use the sink function, like other ground-level things
  auto street = rail;
  street.m_isLeveled = false;
  street.m_level.clear();
  TEST(!indoor::Active({complex, -2.0}).IgnoresLayer(street), ());
}

// make sure ground-level stuff sinks below other floors but not below floor 0
UNIT_TEST(IndoorFilter_SinksSurfaceDetailWhileBelowGround)
{
  auto const complex = UnitComplex();

  indoor::FeatureView street;
  street.m_rect = m2::RectD(-2.0, -0.2, 2.0, 0.2);

  TEST(indoor::Active({complex, -2.0}).Sinks(street), ("the street above must not cover level -2"));
  TEST(indoor::Active({complex, 2.0}).Sinks(street), ("nor a floor above the ground"));
  TEST(!indoor::Active({complex, 0.0}).Sinks(street), ("on the ground floor it keeps its priority"));
  TEST(!indoor::Active().Sinks(street), ("and indoor mode off changes nothing"));

  // an area far from the complex is treated as normal
  auto away = street;
  away.m_rect = m2::RectD(5.0, 5.0, 6.0, 5.2);
  TEST(!indoor::Active({complex, -2.0}).Sinks(away), ());

  // respect anything with a level tag, don't sink it
  auto leveled = street;
  leveled.m_isLeveled = true;
  leveled.m_level = "-2";
  TEST(!indoor::Active({complex, -2.0}).Sinks(leveled), ());
}

// overlapping buildings get drawn below indoor mode, and neighbors are untouched
UNIT_TEST(IndoorFilter_KeepsBuildingsBeneathTheFloor)
{
  auto const complex = UnitComplex();
  FeatureID const outline(MwmSet::MwmId(), 7);
  complex->m_id = outline;
  complex->m_members = {outline};
  indoor::Active const active{complex, 1.0};

  m2::RectD const over(-0.5, -0.5, 0.5, 0.5);
  m2::RectD const beside(5.0, 5.0, 5.5, 5.5);

  auto roof = Outline(FeatureID(MwmSet::MwmId(), 9), over, false);
  roof.m_layer = 1;
  TEST(active.ShouldShow(Outline(outline, over, false)), ("the complex outline stays"));
  TEST(active.ShouldShow(roof), ("a roof mapped as its own building stays too"));
  TEST(active.IgnoresLayer(roof), ("but beneath the floor rather than over it"));
  TEST(active.ShouldShow(Outline(FeatureID(MwmSet::MwmId(), 10), beside, false)), ());
  TEST(!active.IgnoresLayer(Outline(FeatureID(MwmSet::MwmId(), 10), beside, false)),
       ("a building beside the complex is left alone"));
}

// Indoor POIs without levels are assumed to be ground-level
UNIT_TEST(IndoorFilter_UnleveledPointsStandOnTheGroundFloor)
{
  auto const complex = UnitComplex();
  auto bench = Poi(m2::RectD(0.1, 0.1, 0.1, 0.1), "");
  bench.m_isPoint = true;
  auto away = bench;
  away.m_rect = m2::RectD(5.0, 5.0, 5.0, 5.0);

  TEST(indoor::Active({complex, 0.0}).ShouldShow(bench), ());
  TEST(!indoor::Active({complex, 1.0}).ShouldShow(bench), ("not repeated on every floor"));
  TEST(indoor::Active({complex, 1.0}).ShouldShow(away), ("outside the complex it's ordinary map content"));
  TEST(indoor::Active().ShouldShow(bench), ());
}

UNIT_TEST(IndoorFilter_KeepsMixedFeaturesOutsideTheComplex)
{
  auto part = Room(FeatureID(MwmSet::MwmId(), 9), m2::RectD(5.0, 5.0, 5.5, 5.5), "3;4");
  part.m_isBuilding = true;
  part.m_isPart = true;
  part.m_isMixed = true;

  TEST(indoor::Active().ShouldShow(part), ());
  TEST(indoor::Active(UnitComplex(), 1.0).ShouldShow(part), ("part of a building beside the active complex"));

  indoor::Active disabled;
  disabled.m_enabled = false;
  TEST(disabled.ShouldShow(part), ());
}

UNIT_TEST(IndoorFilter_DisabledHidesOnlyIndoorTypesAndCorridors)
{
  indoor::Active disabled;
  disabled.m_enabled = false;

  indoor::FeatureView corridor;
  corridor.m_isCorridor = true;
  TEST(!disabled.ShouldShow(corridor), ());
  TEST(indoor::Active().ShouldShow(corridor), ());

  indoor::FeatureView room;
  room.m_isIndoor = true;
  TEST(!disabled.ShouldShow(room), ());

  indoor::FeatureView leveledSteps;
  leveledSteps.m_isWalkway = true;
  leveledSteps.m_isLeveled = true;
  leveledSteps.m_level = "-1";
  TEST(disabled.ShouldShow(leveledSteps), ());
}

// In outdoor mode, nearby non-ground-level indoor walkways are hidden
UNIT_TEST(IndoorFilter_HidesWalkwaysOffTheGroundInsideTheComplex)
{
  auto const complex = UnitComplex();
  auto passage = Poi(m2::RectD(-0.5, 0.0, 0.5, 0.1), "-1");
  passage.m_isWalkway = true;
  auto stairs = passage;
  stairs.m_level = "-1;0";
  auto sidewalk = passage;
  sidewalk.m_level = "0";
  auto tunnel = passage;
  tunnel.m_level.clear();
  tunnel.m_isLeveled = false;
  tunnel.m_layer = -1;
  auto rail = passage;
  rail.m_isWalkway = false;
  auto underpass = passage;
  underpass.m_rect = m2::RectD(5.0, 5.0, 5.5, 5.1);

  indoor::Active const outdoors{nullptr, 0.0, nullptr, complex};
  TEST(!outdoors.ShouldShow(passage), ());
  TEST(!outdoors.ShouldShow(stairs), ());
  TEST(!outdoors.ShouldShow(tunnel), ("a sunken walkway without a level counts too"));
  TEST(outdoors.ShouldShow(sidewalk), ("the ground floor is the street"));
  TEST(outdoors.ShouldShow(rail), ("only walkways and platforms"));
  TEST(outdoors.ShouldShow(underpass), ("far from the complex it stays visible"));
  TEST(indoor::Active().ShouldShow(passage), ("with no complex around nothing is hidden"));
  TEST(indoor::Active({complex, -1.0}).ShouldShow(passage), ("shown on its own floor"));
  TEST(!indoor::Active({complex, 0.0}).ShouldShow(passage), ());
}
}  // namespace indoor_manager_tests
