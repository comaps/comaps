#include "testing/testing.hpp"

#include "drape_frontend/apply_feature_functors.hpp"
#include "drape_frontend/stylist.hpp"

#include "indexer/classificator.hpp"
#include "indexer/classificator_loader.hpp"
#include "indexer/map_style_reader.hpp"

UNIT_TEST(Stylist_IsHatching)
{
  classificator::Load();
  auto const & cl = classif();

  auto const & checker = df::IsHatchingTerritoryChecker::Instance();

  TEST(checker(cl.GetTypeByPath({"boundary", "protected_area", "1"})), ());
  TEST(!checker(cl.GetTypeByPath({"boundary", "protected_area", "2"})), ());
  TEST(!checker(cl.GetTypeByPath({"boundary", "protected_area"})), ());

  TEST(checker(cl.GetTypeByPath({"boundary", "national_park"})), ());

  TEST(checker(cl.GetTypeByPath({"landuse", "military", "danger_area"})), ());

  TEST(checker(cl.GetTypeByPath({"amenity", "prison"})), ());
}

// Transit platforms draw at kIndoorFloorDepth, test that it's between level and room
UNIT_TEST(Stylist_IndoorFloorDepthFitsBetweenIndoorStyles)
{
  auto const priority = [](char const * type)
  {
    drule::KeysT keys;
    classif().GetObject(classif().GetTypeByPath({"indoor", type}))->GetSuitable(17, feature::GeomType::Area, keys);
    TEST_EQUAL(keys.size(), 1, (type));
    return keys[0].m_priority;
  };

  for (int i = 0; i < MapStyleCount; ++i)
  {
    auto const style = static_cast<MapStyle>(i);
    // The vehicle style has no indoor rules
    if (style == MapStyleMerged || style == MapStyleVehicleLight || style == MapStyleVehicleDark)
      continue;

    GetStyleReader().SetCurrentStyle(style);
    classificator::Load();
    TEST_LESS(priority("level"), df::kIndoorFloorDepth, (style));
    for (char const * type : {"room", "area", "corridor"})
      TEST_GREATER(priority(type), df::kIndoorFloorDepth, (style, type));
  }

  GetStyleReader().SetCurrentStyle(kDefaultMapStyle);
  classificator::Load();
}
