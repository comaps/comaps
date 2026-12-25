#include "indexer/indoor.hpp"

#include "indexer/classificator.hpp"
#include "indexer/feature.hpp"
#include "indexer/feature_meta.hpp"
#include "indexer/ftypes_matcher.hpp"

#include "geometry/robust_orientation.hpp"
#include "geometry/segment2d.hpp"

#include "base/string_utils.hpp"

#include <algorithm>
#include <cmath>

namespace indoor
{
namespace
{
class IsWalkwayChecker : public ftypes::BaseChecker
{
  IsWalkwayChecker()
  {
    Classificator const & c = classif();
    for (char const * type : {"corridor", "elevator", "footway", "ladder", "path", "pedestrian", "steps"})
      m_types.push_back(c.GetTypeByPath({"highway", type}));
  }

public:
  DECLARE_CHECKER_INSTANCE(IsWalkwayChecker);
};

class IsTrackChecker : public ftypes::BaseChecker
{
  IsTrackChecker()
  {
    Classificator const & c = classif();
    for (char const * type : {"funicular", "light_rail", "monorail", "narrow_gauge", "rail", "subway", "tram"})
      m_types.push_back(c.GetTypeByPath({"railway", type}));
  }

public:
  DECLARE_CHECKER_INSTANCE(IsTrackChecker);
};

// Walkways and platforms with a level or layer other than ground (usually indoor footways)
bool OffTheGround(FeatureView const & f)
{
  if (!f.m_isWalkway && !f.m_isPlatform)
    return false;
  if (!f.m_isLeveled)
    return f.m_layer != 0;
  auto const levels = ParseLevels(f.m_level);
  return std::any_of(levels.begin(), levels.end(), [](double level) { return !LevelsEqual(level, 0.0); });
}
}  // namespace

FeatureView MakeFeatureView(FeatureType & ft, feature::TypesHolder const & types, int scale, bool withGeometry)
{
  FeatureView f;
  f.m_id = ft.GetID();
  f.m_isArea = ft.GetGeomType() == feature::GeomType::Area;
  f.m_isPoint = ft.GetGeomType() == feature::GeomType::Point;
  f.m_isPart = ftypes::IsBuildingPartChecker::Instance()(types);
  f.m_isBuilding = f.m_isPart || ftypes::IsBuildingChecker::Instance()(types);
  f.m_isIndoor = ftypes::IsIndoorChecker::Instance()(types);
  f.m_isMixed = f.m_isIndoor && std::any_of(types.begin(), types.end(), [&types](uint32_t t)
  {
    return !ftypes::IsIndoorChecker::Instance()(t) &&
           classif().GetObject(t)->IsDrawableLike(types.GetGeomType(), false /* emptyName */);
  });
  f.m_isCorridor = ftypes::IsCorridorChecker::Instance()(types);
  f.m_isPlatform = ftypes::IsPlatformChecker::Instance()(types);
  f.m_isWalkway = IsWalkwayChecker::Instance()(types);
  f.m_isStreet =
      f.m_isWalkway || ftypes::IsWayChecker::Instance()(types) || IsTrackChecker::Instance()(types);
  f.m_level = ft.GetMetadata(feature::Metadata::FMD_LEVEL);
  f.m_isLeveled = !f.m_level.empty();
  f.m_layer = ft.GetLayer();
  f.m_rect = ft.GetLimitRect(scale);

  // Only process the buildings, rooms and platforms that form an indoor complex.
  if (withGeometry && f.m_isArea && (f.m_isBuilding || f.m_isIndoor || f.m_isPlatform))
    ft.ForEachTriangle([&f](m2::PointD const & a, m2::PointD const & b, m2::PointD const & c)
    { f.m_triangles.emplace_back(a, b, c); }, scale);

  if (f.m_isArea && (f.m_isIndoor || f.m_isPlatform))
  {
    std::vector<m2::TriangleD> loaded;
    if (f.m_triangles.empty())
      ft.ForEachTriangle([&loaded](m2::PointD const & a, m2::PointD const & b, m2::PointD const & c)
      { loaded.emplace_back(a, b, c); }, scale);
    auto const & triangles = f.m_triangles.empty() ? loaded : f.m_triangles;
    if (!triangles.empty() && !m2::IsPointInsideTriangles(f.m_rect.Center(), triangles))
    {
      auto const largest = std::max_element(triangles.begin(), triangles.end(),
                                            [](m2::TriangleD const & a, m2::TriangleD const & b)
      { return m2::GetTriangleArea(a.p1(), a.p2(), a.p3()) < m2::GetTriangleArea(b.p1(), b.p2(), b.p3()); });
      f.m_anchor = (largest->p1() + largest->p2() + largest->p3()) / 3.0;
    }
  }

  return f;
}

bool Complex::IsMember(FeatureID const & id) const
{
  return std::find(m_members.begin(), m_members.end(), id) != m_members.end();
}

bool Complex::Contains(m2::PointD const & pt) const
{
  return m_rect.IsPointInside(pt) && m2::IsPointInsideTriangles(pt, m_triangles);
}

bool Complex::ContainsPolygon(std::vector<m2::TriangleD> const & triangles) const
{
  for (auto const & t : triangles)
    if (!Contains(t.p1()) || !Contains(t.p2()) || !Contains(t.p3()))
      return false;
  return true;
}

namespace
{
bool SegmentsCross(m2::PointD const & a, m2::PointD const & b, m2::PointD const & c, m2::PointD const & d)
{
  // Check actual crossing with OrientedS so shared walls and touching corners don't count
  return m2::robust::OrientedS(a, b, c) * m2::robust::OrientedS(a, b, d) < 0.0 &&
         m2::robust::OrientedS(c, d, a) * m2::robust::OrientedS(c, d, b) < 0.0;
}

// Check for crossing segments between two triangles
bool TrianglesCross(m2::TriangleD const & x, m2::TriangleD const & y)
{
  m2::PointD const xs[] = {x.p1(), x.p2(), x.p3()};
  m2::PointD const ys[] = {y.p1(), y.p2(), y.p3()};
  for (size_t i = 0; i < 3; ++i)
    for (size_t j = 0; j < 3; ++j)
      if (SegmentsCross(xs[i], xs[(i + 1) % 3], ys[j], ys[(j + 1) % 3]))
        return true;
  return false;
}

m2::RectD Bounds(m2::TriangleD const & t)
{
  m2::RectD box;
  box.Add(t.p1());
  box.Add(t.p2());
  box.Add(t.p3());
  return box;
}
}  // namespace

bool Complex::OverlapsPolygon(std::vector<m2::TriangleD> const & triangles) const
{
  if (triangles.empty())
    return false;

  std::vector<m2::RectD> boxes;
  boxes.reserve(triangles.size());
  m2::RectD other;
  for (auto const & t : triangles)
  {
    boxes.push_back(Bounds(t));
    other.Add(boxes.back());
  }
  if (!m_rect.IsIntersect(other))
    return false;

  for (auto const & t : triangles)
    if (Contains(t.p1()) || Contains(t.p2()) || Contains(t.p3()))
      return true;

  for (auto const & mine : m_triangles)
  {
    // Reject early if bounding boxes don't intersect, to avoid lag in big complexes
    m2::RectD const box = Bounds(mine);
    if (!box.IsIntersect(other))
      continue;

    for (size_t i = 0; i < triangles.size(); ++i)
    {
      if (!box.IsIntersect(boxes[i]))
        continue;
      auto const & t = triangles[i];
      // Cross-compare both shapes, so one sitting fully inside the other still gets counted
      if (m2::IsPointInsideTriangle(mine.p1(), t.p1(), t.p2(), t.p3()) ||
          m2::IsPointInsideTriangle(mine.p2(), t.p1(), t.p2(), t.p3()) ||
          m2::IsPointInsideTriangle(mine.p3(), t.p1(), t.p2(), t.p3()))
        return true;
      // Count shapes that cross edge to edge, like a corridor under a long platform roof
      if (TrianglesCross(mine, t))
        return true;
    }
  }
  return false;
}

bool Complex::Owns(FeatureView const & f) const
{
  return Contains(f.Anchor());
}

bool Complex::Reaches(m2::RectD const & probe) const
{
  if (!m_rect.IsIntersect(probe))
    return false;
  return std::any_of(m_triangles.begin(), m_triangles.end(), [&probe](m2::TriangleD const & t)
  {
    // Reject early if bounding boxes don't intersect, for speed
    if (!Bounds(t).IsIntersect(probe))
      return false;
    return m2::TriangleIntersectsRect(probe, t.p1(), t.p2(), t.p3());
  });
}

bool Complex::CrossedBy(std::vector<m2::PointD> const & line) const
{
  if (line.empty())
    return false;

  m2::RectD bounds;
  for (auto const & p : line)
    bounds.Add(p);
  if (!m_rect.IsIntersect(bounds))
    return false;

  for (auto const & p : line)
    if (Contains(p))
      return true;

  for (size_t i = 1; i < line.size(); ++i)
  {
    m2::RectD segment(line[i - 1], line[i]);
    if (!m_rect.IsIntersect(segment))
      continue;

    for (auto const & t : m_triangles)
    {
      if (!Bounds(t).IsIntersect(segment))
        continue;
      if (m2::SegmentsIntersect(line[i - 1], line[i], t.p1(), t.p2()) ||
          m2::SegmentsIntersect(line[i - 1], line[i], t.p2(), t.p3()) ||
          m2::SegmentsIntersect(line[i - 1], line[i], t.p3(), t.p1()))
        return true;
    }
  }
  return false;
}

bool Active::ShouldShow(FeatureView const & f) const
{
  // A plain room or wall. (A room that's also a shop still shows outside indoor mode)
  bool const onlyIndoor = f.m_isIndoor && !f.m_isMixed;

  if (!m_enabled)
    return !onlyIndoor && !f.m_isCorridor;

  // Non-ground-level indoor walkways are invisible outside indoor mode
  if (m_complex == nullptr)
    return !onlyIndoor && !(m_nearby && OffTheGround(f) && m_nearby->Reaches(f.m_rect));

  // Show building outlines in indoor mode
  if (f.m_isBuilding && !f.m_isIndoor)
    return true;

  // Points (like shops or benches) with no level tag are assumed to be level=0
  bool const grounded = f.m_isPoint && !f.m_isLeveled && m_complex->Contains(f.m_rect.Center());
  if (!f.BelongsToAFloor() && !grounded)
    return true;

  // Indoor content belongs to a complex, which can grow by proximity
  bool const mine = f.m_isIndoor ? m_complex->Owns(f) : m_complex->Reaches(f.m_rect);
  if (!mine)
    return !onlyIndoor;

  // Don't hide level-tagged features when there's only one level
  if (m_complex->m_levels.size() < kMinFilteredLevels)
    return true;

  return grounded ? LevelsEqual(m_level, 0.0) : LevelsContain(f.m_level, m_level);
}

bool Active::Flattens(std::vector<m2::TriangleD> const & triangles) const
{
  return m_complex != nullptr && m_complex->OverlapsPolygon(triangles);
}

bool Active::IgnoresLayer(FeatureView const & f) const
{
  if (m_complex == nullptr || (!f.m_isIndoor && !f.m_isLeveled && !f.m_isBuilding))
    return false;

  // Should match the logic of ShouldShow()
  return f.m_isIndoor ? m_complex->Owns(f) : m_complex->Reaches(f.m_rect);
}

bool Active::Sinks(FeatureView const & f) const
{
  // Nothing sinks while the ground floor is active, since streets and landuse are also usually ground level
  if (m_complex == nullptr || LevelsEqual(m_level, 0.0))
    return false;

  // No need to apply this logic to things that already have their own indoor layering logic
  if (f.m_isIndoor || f.m_isLeveled || f.m_isBuilding)
    return false;

  return m_complex->Reaches(f.m_rect);
}

bool Active::Covers(FeatureView const & f, std::vector<m2::PointD> const & line) const
{
  if (m_complex == nullptr || f.m_isIndoor || f.m_isLeveled || f.m_isBuilding)
    return false;
  if (!m_complex->CrossedBy(line))
    return false;
  // Assume streets and walkways are ground floor unless specified
  if (f.m_isStreet && f.m_layer == 0)
    return !LevelsEqual(m_level, 0.0);
  return true;
}

bool Active::DrawsAsFloor(FeatureView const & f) const
{
  return m_complex != nullptr && f.m_isArea && f.m_isPlatform && f.m_isLeveled &&
         m_complex->Reaches(f.m_rect);
}

double Normalize(double level)
{
  return std::round(level / kLevelStep) * kLevelStep;
}

namespace
{
bool InRange(double level)
{
  return std::isfinite(level) && std::fabs(level) <= kMaxLevel;
}

void AppendUnique(std::vector<double> & levels, double level)
{
  level = Normalize(level);
  if (std::find(levels.begin(), levels.end(), level) == levels.end())
    levels.push_back(level);
}

// Splits "0-2" or "-2--1" into a `from,to` range. (Parse whether '-' is negative or a range)
bool ParseRange(std::string_view token, double & from, double & to)
{
  size_t sepPos = std::string_view::npos;
  for (size_t i = 1; i < token.size(); ++i)
  {
    if (token[i] == '-')
    {
      sepPos = i;
      break;
    }
  }
  if (sepPos == std::string_view::npos)
    return false;

  return strings::to_double(token.substr(0, sepPos), from) && strings::to_double(token.substr(sepPos + 1), to) &&
         from <= to;
}
}  // namespace

std::vector<double> ParseLevels(std::string_view s)
{
  std::vector<double> levels;
  bool failed = false;

  strings::Tokenize(s, ";", [&](std::string_view token)
  {
    if (failed)
      return;

    strings::Trim(token);
    if (token.empty())
      return;

    double level;
    if (strings::to_double(token, level))
    {
      if (InRange(level))
        AppendUnique(levels, level);
      else
        failed = true;
      return;
    }

    double from, to;
    if (ParseRange(token, from, to) && InRange(from) && InRange(to))
    {
      double const first = Normalize(from), last = Normalize(to);
      // Avoid inventing half-levels
      AppendUnique(levels, first);
      for (double l = std::ceil(first); l < last; l += 1.0)
        AppendUnique(levels, l);
      AppendUnique(levels, last);
      return;
    }

    failed = true;
  });

  if (failed)
    return {};

  std::sort(levels.begin(), levels.end());
  return levels;
}

bool LevelsContain(std::string_view s, double level)
{
  auto const levels = ParseLevels(s);
  double const target = Normalize(level);
  return std::find(levels.begin(), levels.end(), target) != levels.end();
}
}  // namespace indoor
