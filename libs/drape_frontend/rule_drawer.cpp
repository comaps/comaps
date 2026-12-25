#include "drape_frontend/rule_drawer.hpp"

#include "drape_frontend/apply_feature_functors.hpp"
#include "drape_frontend/area_shape.hpp"
#include "drape_frontend/color_constants.hpp"
#include "drape_frontend/engine_context.hpp"
#include "drape_frontend/metaline_manager.hpp"
#include "drape_frontend/stylist.hpp"
#include "drape_frontend/tile_key.hpp"
#include "drape_frontend/traffic_renderer.hpp"
#include "drape_frontend/visual_params.hpp"

#include "indexer/classificator.hpp"
#include "indexer/feature.hpp"
#include "indexer/feature_algo.hpp"
#include "indexer/feature_data.hpp"
#include "indexer/feature_decl.hpp"
#include "indexer/feature_meta.hpp"
#include "indexer/ftypes_matcher.hpp"
#include "indexer/mwm_set.hpp"
#include "indexer/scales.hpp"

#include "traffic/traffic_info.hpp"

#include "geometry/any_rect2d.hpp"
#include "geometry/clipping.hpp"
#include "geometry/mercator.hpp"
#include "geometry/point2d.hpp"
#include "geometry/polyline2d.hpp"
#include "geometry/screenbase.hpp"

#include "i18n/localisation.hpp"

#include "base/assert.hpp"
#include "base/macros.hpp"
#include "base/string_utils.hpp"

#ifdef DRAW_TILE_NET
#include "drape/drape_diagnostics.hpp"

#include "drape_frontend/line_shape.hpp"
#include "drape_frontend/text_shape.hpp"

#include "base/string_utils.hpp"
#endif

#include <array>
#include <functional>
#include <vector>

namespace df
{

namespace
{
// The first zoom level in kAverageSegmentsCount.
int constexpr kFirstZoomInAverageSegments = 10;
std::array<size_t, 11> constexpr kAverageSegmentsCount = {
    // 10  11    12     13    14    15    16    17    18   19   20
    10000, 5000, 10000, 5000, 2500, 5000, 2000, 1000, 500, 500, 500};

double constexpr kMetersPerLevel = 3.0;

double GetBuildingHeightInMeters(FeatureType & f)
{
  double constexpr kDefaultHeightInMeters = 3.0;

  double heightInMeters = kDefaultHeightInMeters;

  auto value = f.GetMetadata(feature::Metadata::FMD_HEIGHT);
  if (!value.empty())
  {
    if (!strings::to_double(value, heightInMeters))
      heightInMeters = kDefaultHeightInMeters;
  }
  else
  {
    value = f.GetMetadata(feature::Metadata::FMD_BUILDING_LEVELS);
    if (!value.empty())
    {
      if (strings::to_double(value, heightInMeters))
        heightInMeters *= kMetersPerLevel;
    }
  }
  return heightInMeters;
}

double GetBuildingMinHeightInMeters(FeatureType & f)
{
  double minHeightInMeters = 0.0;

  auto value = f.GetMetadata(feature::Metadata::FMD_MIN_HEIGHT);
  if (!value.empty())
  {
    if (!strings::to_double(value, minHeightInMeters))
      minHeightInMeters = 0.0;
  }
  else
  {
    value = f.GetMetadata(feature::Metadata::FMD_BUILDING_MIN_LEVEL);
    if (!value.empty())
    {
      if (!strings::to_double(value, minHeightInMeters))
        minHeightInMeters = 0.0;
      else
        minHeightInMeters *= kMetersPerLevel;
    }
  }

  return minHeightInMeters;
}

void ExtractTrafficGeometry(FeatureType const & f, df::RoadClass const & roadClass, m2::PolylineD const & polyline,
                            bool oneWay, int zoomLevel, double pixelToGlobalScale,
                            df::TrafficSegmentsGeometry & geometry)
{
  if (polyline.GetSize() < 2)
    return;

  auto const & regionData = f.GetID().m_mwmId.GetInfo()->GetRegionData();
  bool const isLeftHandTraffic = regionData.Get(feature::RegionData::RD_DRIVING) == "l";

  // Calculate offset between road lines in mercator for two-way roads.
  double twoWayOffset = 0.0;
  if (!oneWay)
    twoWayOffset = pixelToGlobalScale * df::TrafficRenderer::GetTwoWayOffset(roadClass, zoomLevel);

  static std::array<uint8_t, 2> const directions = {traffic::TrafficInfo::RoadSegmentId::kForwardDirection,
                                                    traffic::TrafficInfo::RoadSegmentId::kReverseDirection};
  auto & segments = geometry[f.GetID().m_mwmId];

  int const index = zoomLevel - kFirstZoomInAverageSegments;
  ASSERT_GREATER_OR_EQUAL(index, 0, ());
  ASSERT_LESS(index, static_cast<int>(kAverageSegmentsCount.size()), ());
  segments.reserve(kAverageSegmentsCount[index]);

  for (uint16_t segIndex = 0; segIndex + 1 < static_cast<uint16_t>(polyline.GetSize()); ++segIndex)
  {
    for (size_t dirIndex = 0; dirIndex < directions.size(); ++dirIndex)
    {
      if (oneWay && dirIndex > 0)
        break;

      auto const sid = traffic::TrafficInfo::RoadSegmentId(f.GetID().m_index, segIndex, directions[dirIndex]);
      bool isReversed = (directions[dirIndex] == traffic::TrafficInfo::RoadSegmentId::kReverseDirection);

      auto const segment = polyline.ExtractSegment(segIndex, isReversed);
      ASSERT_EQUAL(segment.size(), 2, ());

      // Skip zero-length segments.
      double constexpr kEps = 1e-5;
      if (segment[0].EqualDxDy(segment[1], kEps))
        break;

      if (!oneWay)
      {
        m2::PointD const tangent = (segment[1] - segment[0]).Normalize();
        m2::PointD const normal =
            isLeftHandTraffic ? m2::PointD(-tangent.y, tangent.x) : m2::PointD(tangent.y, -tangent.x);
        m2::PolylineD segmentPolyline(
            std::vector<m2::PointD>{segment[0] + normal * twoWayOffset, segment[1] + normal * twoWayOffset});
        segments.emplace_back(sid, df::TrafficSegmentGeometry(std::move(segmentPolyline), roadClass));
      }
      else
      {
        m2::PolylineD segmentPolyline(std::vector<m2::PointD>{segment[0], segment[1]});
        segments.emplace_back(sid, df::TrafficSegmentGeometry(std::move(segmentPolyline), roadClass));
      }
    }
  }
}

// Returns true if `types` contains a boundary (administrative, etc)
bool IsBoundary(feature::TypesHolder const & types)
{
  static uint32_t const boundary = classif().GetTypeByPath({"boundary"});
  return std::any_of(types.begin(), types.end(), [](uint32_t t)
  {
    ftype::TruncValue(t, 1);
    return t == boundary;
  });
}
}  // namespace

RuleDrawer::RuleDrawer(TCheckCancelledCallback const & checkCancelled, TIsCountryLoadedByNameFn const & isLoadedFn,
                       ref_ptr<EngineContext> engineContext, int8_t deviceLang)
  : m_checkCancelled(checkCancelled)
  , m_isLoadedFn(isLoadedFn)
  , m_context(engineContext)
  , m_customFeaturesContext(engineContext->GetCustomFeaturesContext().lock())
  , m_deviceLang(deviceLang)
{
  ASSERT(m_checkCancelled != nullptr, ());

  auto const & tileKey = m_context->GetTileKey();
  m_globalRect = tileKey.GetGlobalRect();
  m_zoomLevel = tileKey.m_zoomLevel;

  auto & vparams = df::VisualParams::Instance();
  int32_t tileSize = vparams.GetTileSize();
  m2::RectD const r = tileKey.GetGlobalRect(false /* clipByDataMaxZoom */);
  ScreenBase geometryConvertor;
  geometryConvertor.OnSize(0, 0, tileSize, tileSize);
  geometryConvertor.SetFromRect(m2::AnyRectD(r));
  m_currentScaleGtoP = 1.0 / geometryConvertor.GetScale();

  // Here we support only two virtual tile size: 2048 px for high resolution and 1024 px for others.
  // It helps to render traffic the same on wide range of devices.
  uint32_t const kTrafficTileSize = vparams.GetVisualScale() < df::VisualParams::kXxhdpiScale ? 1024 : 2048;
  geometryConvertor.OnSize(0, 0, kTrafficTileSize, kTrafficTileSize);
  geometryConvertor.SetFromRect(m2::AnyRectD(r));
  m_trafficScalePtoG = geometryConvertor.GetScale();

  int constexpr kAverageOverlaysCount = 200;
  m_mapShapes[df::OverlayType].reserve(kAverageOverlaysCount);
}

RuleDrawer::~RuleDrawer()
{
  if (m_wasCancelled)
    return;

  for (auto const & shape : m_mapShapes[df::OverlayType])
    shape->Prepare(m_context->GetTextureManager());

  if (!m_mapShapes[df::OverlayType].empty())
  {
    TMapShapes overlayShapes;
    overlayShapes.swap(m_mapShapes[df::OverlayType]);
    m_context->FlushOverlays(std::move(overlayShapes));
  }

  m_context->FlushTrafficGeometry(std::move(m_trafficGeometry));
}

bool RuleDrawer::CheckCancelled()
{
  m_wasCancelled = m_checkCancelled();
  return m_wasCancelled;
}

bool RuleDrawer::IsDiscardCustomFeature(FeatureID const & id) const
{
  return m_customFeaturesContext && m_customFeaturesContext->NeedDiscardGeometry(id);
}

bool RuleDrawer::IsHiddenChristmasFeature(FeatureType & f) const
{
  if (!ftypes::IsChristmasChecker::Instance()(feature::TypesHolder(f)))
    return false;

  time_t time = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
  tm local_time = *localtime(&time);
  return !((local_time.tm_mon == 11 && local_time.tm_mday >= 6) || (local_time.tm_mon == 0 && local_time.tm_mday <= 6));
}

bool RuleDrawer::CheckCoastlines(FeatureType & f)
{
  if (m_zoomLevel > scales::GetUpperWorldScale() && f.GetID().m_mwmId.GetInfo()->GetType() == MwmInfo::COASTS)
  {
    std::string_view const name = f.GetName(localisation::kDefaultNameIndex);
    if (!name.empty())
    {
      strings::SimpleTokenizer iter(name, ";");
      while (iter)
      {
        if (m_isLoadedFn(*iter))
          return false;
        ++iter;
      }
    }
  }
  return true;
}

void RuleDrawer::ProcessAreaAndPointStyle(FeatureType & f, Stylist const & s, TInsertShapeFn const & insertShape)
{
  bool isBuilding = false;
  bool is3dBuilding = false;
  bool buildings3d = false;
  bool isBuildingOutline = false;
  if (f.GetLayer() >= 0)
  {
    feature::TypesHolder const types(f);
    using namespace ftypes;

    bool const hasParts =
        IsBuildingHasPartsChecker::Instance()(types);  // possible to do this checks beforehand in stylist?
    bool const isPart = IsBuildingPartChecker::Instance()(types);

    // Looks like nonsense, but there are some osm objects with types
    // highway-path-bridge and building (sic!) at the same time (pedestrian crossing).
    isBuilding = (isPart || IsBuildingChecker::Instance()(types)) && !IsBridgeOrTunnelChecker::Instance()(types);

    isBuildingOutline = isBuilding && hasParts && !isPart;

    // In indoor mode, only specified (active) buildings should be flattened
    buildings3d = m_context->Is3dBuildingsEnabled() && !m_indoorRules.m_flattened;
    is3dBuilding = isBuilding && !isBuildingOutline && buildings3d;
  }

  m2::PointD featureCenter;

  float areaHeight = 0.0f;
  float areaMinHeight = 0.0f;
  if (is3dBuilding)
  {
    double const heightInMeters = GetBuildingHeightInMeters(f);
    double const minHeightInMeters = GetBuildingMinHeightInMeters(f);
    // Loads geometry of the feature.
    featureCenter = feature::GetCenter(f, m_zoomLevel);
    double const lon = mercator::XToLon(featureCenter.x);
    double const lat = mercator::YToLat(featureCenter.y);

    m2::RectD rectMercator = mercator::MetersToXY(lon, lat, heightInMeters);
    areaHeight = static_cast<float>((rectMercator.SizeX() + rectMercator.SizeY()) * 0.5);

    rectMercator = mercator::MetersToXY(lon, lat, minHeightInMeters);
    areaMinHeight = static_cast<float>((rectMercator.SizeX() + rectMercator.SizeY()) * 0.5);
  }

  bool applyPointStyle = s.m_symbolRule || s.m_captionRule || s.m_houseNumberRule;
  if (applyPointStyle)
  {
    if (!is3dBuilding)
    {
      // Loads geometry of the feature.
      featureCenter = feature::GetCenter(f, m_zoomLevel);
    }
    applyPointStyle = m_globalRect.IsPointInside(featureCenter);
  }

  bool const skipTriangles = isBuildingOutline && buildings3d;
  // Both the building path and the outline algorithm assume relatively small polygons
  bool const tooManyVertices = f.GetTrgVerticesCount(m_zoomLevel) >= 10000;
  if (!skipTriangles && isBuilding && tooManyVertices)
    isBuilding = false;

  bool const generateOutline =
      !tooManyVertices && ApplyAreaFeature::NeedOutline(s.m_areaRule) &&
      (isBuilding || ftypes::IsIndoorChecker::Instance()(feature::TypesHolder(f)));
  ApplyAreaFeature apply(m_context->GetTileKey(), insertShape, f, m_currentScaleGtoP, isBuilding, generateOutline,
                         areaMinHeight /* minPosZ */, areaHeight /* posZ */, s.GetCaptionDescription());
  apply.SetIndoorPlacement(m_indoorRules.m_placement, m_indoorRules.m_aboveBackdrop);

  if (!skipTriangles && (s.m_areaRule || s.m_hatchingRule))
  {
    f.ForEachTriangle(apply, m_zoomLevel);
    if (apply.HasGeometry())
      apply.ProcessAreaRules(s.m_areaRule, s.m_hatchingRule);
  }

  /// @todo Can we put this check in the beginning of this function?
  if (applyPointStyle && !IsDiscardCustomFeature(f.GetID()) && !IsHiddenChristmasFeature(f))
  {
    apply.ProcessPointRules(s.m_symbolRule, s.m_captionRule, s.m_houseNumberRule, featureCenter,
                            m_context->GetTextureManager());
  }
}

void RuleDrawer::ProcessLineStyle(FeatureType & f, Stylist const & s, TInsertShapeFn const & insertShape)
{
  ApplyLineFeatureGeometry applyGeom(m_context->GetTileKey(), insertShape, f, m_currentScaleGtoP);
  applyGeom.SetIndoorPlacement(m_indoorRules.m_placement, m_indoorRules.m_aboveBackdrop);
  f.ForEachPoint(applyGeom, m_zoomLevel);

  if (applyGeom.HasGeometry())
    applyGeom.ProcessLineRules(s.m_lineRules);

  if (s.m_pathtextRule || s.m_shieldRule)
  {
    std::vector<m2::SharedSpline> clippedSplines;

    auto const metalineSpline = m_context->GetMetalineManager()->GetMetaline(f.GetID());
    if (metalineSpline.IsNull())
    {
      // There is no metaline for this feature.
      clippedSplines = applyGeom.GetClippedSplines();
    }
    else if (m_usedMetalines.insert(metalineSpline.Get()).second)
    {
      // Generate additional by metaline, mark metaline spline as used.
      clippedSplines = m2::ClipSplineByRect(m_globalRect, metalineSpline);
    }

    if (!clippedSplines.empty())
    {
      ApplyLineFeatureAdditional applyAdditional(m_context->GetTileKey(), insertShape, f, m_currentScaleGtoP,
                                                 s.GetCaptionDescription(), std::move(clippedSplines));
      applyAdditional.ProcessAdditionalLineRules(s.m_pathtextRule, s.m_shieldRule, m_context->GetTextureManager(),
                                                 s.m_roadShields, m_generatedRoadShields);
    }
  }

  if (m_context->IsTrafficEnabled() && m_zoomLevel >= kRoadClass0ZoomLevel)
  {
    using ftypes::HighwayClass;
    struct Checker
    {
      std::vector<HighwayClass> m_highwayClasses;
      int m_zoomLevel;
      df::RoadClass m_roadClass;
    };
    static Checker const checkers[] = {
        {{HighwayClass::Motorway, HighwayClass::Trunk, HighwayClass::Primary},
         kRoadClass0ZoomLevel,
         df::RoadClass::Class0},
        {{HighwayClass::Secondary, HighwayClass::Tertiary}, kRoadClass1ZoomLevel, df::RoadClass::Class1},
        {{HighwayClass::LivingStreet, HighwayClass::Service, HighwayClass::ServiceMinor},
         kRoadClass2ZoomLevel,
         df::RoadClass::Class2}};

    bool const oneWay = ftypes::IsOneWayChecker::Instance()(f);
    auto const highwayClass = ftypes::GetHighwayClass(feature::TypesHolder(f));
    for (size_t i = 0; i < ARRAY_SIZE(checkers); ++i)
    {
      auto const & classes = checkers[i].m_highwayClasses;
      if (find(classes.begin(), classes.end(), highwayClass) != classes.end() && m_zoomLevel >= checkers[i].m_zoomLevel)
      {
        // Need reset, because (possible) simplified geometry was cached before.
        f.ResetGeometry();
        std::vector<m2::PointD> points;
        assign_range(points, f.GetPoints(FeatureType::BEST_GEOMETRY));

        ExtractTrafficGeometry(f, checkers[i].m_roadClass, m2::PolylineD(std::move(points)), oneWay, m_zoomLevel,
                               m_trafficScalePtoG, m_trafficGeometry);
        break;
      }
    }
  }
}

void RuleDrawer::ProcessPointStyle(FeatureType & f, Stylist const & s, TInsertShapeFn const & insertShape)
{
  if (IsDiscardCustomFeature(f.GetID()) || IsHiddenChristmasFeature(f))
    return;

  ApplyPointFeature apply(m_context->GetTileKey(), insertShape, f, s.GetCaptionDescription());
  apply.ProcessPointRules(s.m_symbolRule, s.m_captionRule, s.m_houseNumberRule, f.GetCenter(),
                          m_context->GetTextureManager());
}

bool RuleDrawer::FlattenedByIndoor(FeatureType & f)
{
  auto const & indoor = m_context->GetIndoor();
  if (!indoor.IsOn() || f.GetGeomType() != feature::GeomType::Area)
    return false;
  if (!indoor.m_complex->m_rect.IsIntersect(f.GetLimitRect(m_zoomLevel)))
    return false;

  std::vector<m2::TriangleD> triangles;
  f.ForEachTriangle([&triangles](m2::PointD const & p1, m2::PointD const & p2, m2::PointD const & p3)
  { triangles.emplace_back(p1, p2, p3); }, m_zoomLevel);
  return indoor.Flattens(triangles);
}

RuleDrawer::IndoorRules RuleDrawer::GetIndoorRules(FeatureType & f, feature::TypesHolder const & types)
{
  IndoorRules rules;
  auto const & activeIndoor = m_context->GetIndoor();

  if (!activeIndoor.IsOn())
  {
    // Only corridors and nearby walkways need checking, since the Stylist already skips plain rooms in outdoor mode
    bool const isNearby = activeIndoor.m_nearby != nullptr &&
                          activeIndoor.m_nearby->m_rect.IsIntersect(f.GetLimitRect(m_zoomLevel));
    if (!activeIndoor.m_enabled && ftypes::IsCorridorChecker::Instance()(types))
      rules.m_hidden = true;
    else if (isNearby)
      rules.m_hidden =
          !activeIndoor.ShouldShow(indoor::MakeFeatureView(f, types, m_zoomLevel, false /* withGeometry */));
    return rules;
  }

  auto const view = indoor::MakeFeatureView(f, types, m_zoomLevel, false /* withGeometry */);
  if (!activeIndoor.ShouldShow(view))
  {
    rules.m_hidden = true;
    return rules;
  }

  // Hide non-indoor areas that overlap an active indoor complex (overpasses, canopies, etc)
  bool const raised = view.m_layer > 0 && !view.m_isIndoor && !view.m_isLeveled && !view.m_isBuilding;
  rules.m_flattened = (raised || (view.m_isBuilding && m_context->Is3dBuildingsEnabled())) && FlattenedByIndoor(f);
  if (raised && rules.m_flattened)
  {
    rules.m_hidden = true;
    return rules;
  }

  // Outside the active complex, draw a room as whatever else it is, like a shop or building part
  rules.m_useIndoorStyle = view.m_isIndoor && activeIndoor.m_complex->Owns(view);
  rules.m_aboveBackdrop = activeIndoor.m_shadow != nullptr;

  // If a path intersects an active indoor complex, draw it beneath the complex
  bool covered = false;
  if (f.GetGeomType() == feature::GeomType::Line && !ftypes::IsIsolineChecker::Instance()(types) &&
      !IsBoundary(types) && activeIndoor.m_complex->m_rect.IsIntersect(f.GetLimitRect(m_zoomLevel)))
  {
    std::vector<m2::PointD> line;
    f.ForEachPoint([&line](m2::PointD const & p) { line.push_back(p); }, m_zoomLevel);
    covered = activeIndoor.Covers(view, line);
  }

  if (activeIndoor.DrawsAsFloor(view))
    rules.m_placement = IndoorPlacement::Floor;
  else if (covered || activeIndoor.Sinks(view))
    rules.m_placement = IndoorPlacement::Beneath;
  else if (rules.m_flattened || activeIndoor.IgnoresLayer(view))
    rules.m_placement = IndoorPlacement::IgnoreLayer;
  return rules;
}

void RuleDrawer::operator()(FeatureType & f)
{
  if (CheckCancelled())
    return;

  feature::TypesHolder const types(f);

  m_indoorRules = GetIndoorRules(f, types);
  if (m_indoorRules.m_hidden)
    return;

  bool const buildings3d = m_context->Is3dBuildingsEnabled() && !m_indoorRules.m_flattened;
  if ((!m_context->IsolinesEnabled() && ftypes::IsIsolineChecker::Instance()(types)) ||
      (!buildings3d && ftypes::IsBuildingPartChecker::Instance()(types) &&
       !ftypes::IsBuildingChecker::Instance()(types) && !m_indoorRules.m_useIndoorStyle))
    return;

  if (ftypes::IsCoastlineChecker::Instance()(types) && !CheckCoastlines(f))
    return;

  Stylist const s(f, m_zoomLevel, m_deviceLang, m_indoorRules.m_useIndoorStyle);

  // No drawing rules.
  if (!s.m_symbolRule && !s.m_captionRule && !s.m_houseNumberRule && s.m_lineRules.empty() && !s.m_areaRule &&
      !s.m_hatchingRule)
    return;

#ifdef DEBUG
  // Validate mixing of feature styles.
  bool const hasLine = !s.m_lineRules.empty();
  bool const hasLineAdd = s.m_shieldRule || s.m_pathtextRule;
  bool const hasPoint = s.m_symbolRule || s.m_captionRule || s.m_houseNumberRule;
  bool const hasArea = s.m_areaRule || s.m_hatchingRule;

  ASSERT(!((hasLine || hasLineAdd) && (hasPoint || hasArea)),
         ("Line drules mixed with point/area ones", f.DebugString()));
  ASSERT(!hasLineAdd || hasLine, ("Pathtext/shield without a line drule", f.DebugString()));
#endif

  // FeatureType::GetLimitRect call invokes full geometry reading and decoding.
  // That's why this code follows after all lightweight return options.
  m2::RectD const limitRect = f.GetLimitRect(m_zoomLevel);
  if (!m_globalRect.IsIntersect(limitRect))
    return;

  auto insertShape = [this](drape_ptr<MapShape> && shape)
  {
    size_t const index = shape->GetType();
    ASSERT_LESS(index, m_mapShapes.size(), ());

    // TODO(pastk) : MinZoom was used for optimization in RenderGroup::UpdateCanBeDeletedStatus(), but is long time
    // broken. See https://github.com/organicmaps/organicmaps/pull/5903 for details.
    shape->SetFeatureMinZoom(0);
    m_mapShapes[index].push_back(std::move(shape));
  };

  feature::GeomType const geomType = f.GetGeomType();
  if (geomType == feature::GeomType::Area)
  {
    ProcessAreaAndPointStyle(f, s, insertShape);
  }
  else if (!s.m_lineRules.empty())
  {
    ASSERT(geomType == feature::GeomType::Line, ());
    ProcessLineStyle(f, s, insertShape);
  }
  else
  {
    ASSERT(s.m_symbolRule || s.m_captionRule || s.m_houseNumberRule, ());
    ASSERT(geomType == feature::GeomType::Point, ());
    ProcessPointStyle(f, s, insertShape);
  }

  if (CheckCancelled())
    return;

  for (auto const & shape : m_mapShapes[df::GeometryType])
    shape->Prepare(m_context->GetTextureManager());

  if (!m_mapShapes[df::GeometryType].empty())
  {
    TMapShapes geomShapes;
    geomShapes.swap(m_mapShapes[df::GeometryType]);
    m_context->Flush(std::move(geomShapes));
  }
}

void RuleDrawer::DrawIndoorShadow()
{
  // Draw a translucent shadow above subway stations. Use it as an opaque backdrop in indoor mode.
  auto const & indoor = m_context->GetIndoor();
  auto const & shadow = indoor.m_shadow;
  if (!shadow || !shadow->m_rect.IsIntersect(m_globalRect) || CheckCancelled())
    return;

  std::vector<m2::PointD> triangles;
  auto const addClipped = [&triangles](m2::PointD const & p1, m2::PointD const & p2, m2::PointD const & p3)
  {
    triangles.push_back(p1);
    triangles.push_back(p2);
    triangles.push_back(p3);
  };
  for (auto const & t : shadow->m_triangles)
  {
    // Use the same triangle order as ApplyAreaFeature (back-face culling makes the shadow disappear otherwise)
    double const cross = m2::CrossProduct(t.p2() - t.p1(), t.p3() - t.p1());
    if (cross < 0)
      m2::ClipTriangleByRect(m_globalRect, t.p1(), t.p2(), t.p3(), addClipped);
    else if (cross > 0)
      m2::ClipTriangleByRect(m_globalRect, t.p1(), t.p3(), t.p2(), addClipped);
  }
  if (triangles.empty())
    return;

  double constexpr kIndoorShadowDepth = -10000.0;
  df::ColorConstant const color = indoor.IsOn() ? "IndoorUnderground" : "IndoorShadow";
  AreaViewParams params;
  params.m_tileCenter = m_globalRect.Center();
  params.m_depth = indoor.IsOn() ? kIndoorBackdropDepth : kIndoorShadowDepth;
  params.m_color = df::GetColorConstant(color);
  params.m_baseGtoPScale = m_currentScaleGtoP;
  params.m_depthFunction = dp::TestFunction::Less;

  auto shape = make_unique_dp<AreaShape>(std::move(triangles), BuildingOutline(), params);
  shape->Prepare(m_context->GetTextureManager());
  TMapShapes shapes;
  shapes.push_back(std::move(shape));
  m_context->Flush(std::move(shapes));
}

#ifdef DRAW_TILE_NET
void RuleDrawer::DrawTileNet()
{
  if (CheckCancelled())
    return;

  auto const key = m_context->GetTileKey();

  std::vector<m2::PointD> path;
  path.reserve(4);
  path.push_back(m_globalRect.LeftBottom());
  path.push_back(m_globalRect.LeftTop());
  path.push_back(m_globalRect.RightTop());
  path.push_back(m_globalRect.RightBottom());

  m2::SharedSpline spline(path);
  df::LineViewParams p;
  p.m_tileCenter = m_globalRect.Center();
  p.m_baseGtoPScale = 1.0;
  p.m_cap = dp::ButtCap;
  p.m_color = dp::Color::Blue();
  p.m_depth = dp::kMaxDepth;
  p.m_depthLayer = DepthLayer::GeometryLayer;
  p.m_width = 1;
  p.m_join = dp::RoundJoin;

  auto lineShape = make_unique_dp<LineShape>(spline, p);
  lineShape->Prepare(m_context->GetTextureManager());
  TMapShapes shapes;
  shapes.push_back(std::move(lineShape));
  m_context->Flush(std::move(shapes));

  df::TextViewParams tp;
  tp.m_markId = kml::kDebugMarkId;
  tp.m_tileCenter = m_globalRect.Center();
  tp.m_titleDecl.m_anchor = dp::Center;
  tp.m_depth = dp::kMaxDepth;
  tp.m_depthLayer = DepthLayer::OverlayLayer;
  tp.m_titleDecl.m_primaryText = key.Coord2String();

  tp.m_titleDecl.m_primaryTextFont = dp::FontDecl(dp::Color::Red(), 30);
  tp.m_titleDecl.m_primaryOffset = {0.0f, 0.0f};
  auto textShape =
      make_unique_dp<TextShape>(m_globalRect.Center(), tp, key, m2::PointF(0.0f, 0.0f) /* symbolSize */,
                                m2::PointF(0.0f, 0.0f) /* symbolOffset */, dp::Anchor::Center, 0 /* textIndex */);
  textShape->DisableDisplacing();

  textShape->Prepare(m_context->GetTextureManager());
  TMapShapes overlayShapes;
  overlayShapes.push_back(std::move(textShape));
  m_context->FlushOverlays(std::move(overlayShapes));
}
#endif
}  // namespace df
