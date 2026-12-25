#include "map/indoor_scan.hpp"

#include "geometry/mercator.hpp"
#include "geometry/triangle2d.hpp"

#include "base/logging.hpp"

#include <algorithm>

namespace indoor
{
namespace
{
m2::RectD ProbeRect(m2::PointD const & center)
{
  return mercator::RectByCenterXYAndSizeInMeters(center, kActivationBufferMeters);
}

double PolygonArea(std::vector<m2::TriangleD> const & triangles)
{
  double area = 0.0;
  for (auto const & t : triangles)
    area += m2::GetTriangleArea(t.p1(), t.p2(), t.p3());
  return area;
}

double SquareMeters(std::vector<m2::TriangleD> const & triangles)
{
  double area = 0.0;
  for (auto const & t : triangles)
    area += mercator::AreaOnEarth(t.p1(), t.p2(), t.p3());
  return area;
}

struct Candidate
{
  Complex m_complex;
  double m_area = 0.0;
  // A building above layer 0, like a fancy 3D roof. Extends the complex but isn't counted as a normal building
  bool m_stacked = false;
  // The center of the shape, see FeatureView::Anchor()
  m2::PointD m_anchor;
  // True for buildings that have no indoor areas of their own, but are crossed by one
  bool m_onlyCrossed = false;
  // An indoor area with any level>=0
  bool m_aboveGround = false;
};

// The amount of `inside.m_area` inside `building`
double AreaInside(Complex const & building, Candidate const & inside)
{
  if (building.Contains(inside.m_anchor))
    return inside.m_area;
  // Subway passages shouldn't activate the buildings above them
  if (!inside.m_aboveGround)
    return 0.0;

  double covered = 0.0;
  for (auto const & t : inside.m_complex.m_triangles)
    if (building.Contains((t.p1() + t.p2() + t.p3()) / 3.0))
      covered += m2::GetTriangleArea(t.p1(), t.p2(), t.p3());
  return covered;
}

// Buildings with indoor areas, and "indoor" areas outside any building (like subway stations)
struct Candidates
{
  std::vector<Candidate> m_buildings;
  std::vector<Candidate> m_insides;
};

// Buildings with indoor rooms inside. A building:part is never a candidate.
Candidates FindCandidates(m2::PointD const & center, ForEachFn const & forEach)
{
  std::vector<Candidate> found;
  std::vector<Candidate> insides;

  forEach(mercator::RectByCenterXYAndSizeInMeters(center, kSearchMeters), [&](FeatureView const & f)
  {
    // A transit station made of only level-tagged platforms still counts as indoors
    if (f.m_isArea && (f.m_isIndoor || (f.m_isPlatform && f.m_isLeveled)))
    {
      double const area = PolygonArea(f.m_triangles);
      if (area > 0.0)
      {
        auto const levels = ParseLevels(f.m_level);
        insides.push_back({.m_complex = {.m_id = f.m_id,
                                         .m_rect = f.m_rect,
                                         .m_triangles = f.m_triangles,
                                         .m_levels = {},
                                         .m_members = {}},
                           .m_area = area,
                           .m_anchor = f.Anchor(),
                           .m_aboveGround = !levels.empty() && levels.back() >= 0.0});
      }
    }

    if (!f.m_isBuilding || !f.m_isArea || f.m_isPart)
      return;
    if (f.m_rect.SizeX() > kMaxBuildingRectDeg || f.m_rect.SizeY() > kMaxBuildingRectDeg)
      return;

    double const area = PolygonArea(f.m_triangles);
    if (area <= 0.0)
      return;

    // Higher-layer features usually aren't actually part of a building, but floating above
    bool const stacked = f.m_layer > 0;
    std::vector<FeatureID> members;
    if (!stacked)
      members.push_back(f.m_id);
    found.push_back({.m_complex = {.m_id = f.m_id,
                                   .m_rect = f.m_rect,
                                   .m_triangles = f.m_triangles,
                                   .m_levels = {},
                                   .m_members = std::move(members)},
                     .m_area = area,
                     .m_stacked = stacked,
                     .m_anchor = f.Anchor()});
  });

  std::vector<Candidate> result;
  for (auto & candidate : found)
  {
    double covered = 0.0, centered = 0.0;
    for (auto const & inside : insides)
    {
      double const area = AreaInside(candidate.m_complex, inside);
      covered += area;
      if (candidate.m_complex.Contains(inside.m_anchor))
        centered += area;
    }

    double const needed = kMinIndoorCoverage * candidate.m_area;
    candidate.m_onlyCrossed = centered < needed;
    if (covered > 0.0 && covered >= needed)
      result.push_back(candidate);
  }

  size_t const indoorAreas = insides.size();
  // Indoor areas inside a building don't need to be their own candidate
  std::erase_if(insides, [&found](Candidate const & inside)
  {
    m2::PointD const c = inside.m_anchor;
    return std::any_of(found.begin(), found.end(), [&c](Candidate const & b) { return b.m_complex.Contains(c); });
  });

  LOG(LDEBUG, ("Found", found.size(), "building candidates and", indoorAreas, "indoor sub-areas;", result.size(),
               "candidates passed the coverage check"));
  return {std::move(result), std::move(insides)};
}

// Largest, not smallest, so we make a complex from big mall buildings, not little mall kiosks
std::optional<Candidate> FindSeed(m2::PointD const & center, std::vector<Candidate> const & pool)
{
  std::optional<Candidate> best;
  m2::RectD const probe = ProbeRect(center);

  for (auto const & candidate : pool)
  {
    if (!candidate.m_complex.Contains(center) && !candidate.m_complex.Reaches(probe))
      continue;
    if (!best || candidate.m_area > best->m_area)
      best = candidate;
  }
  return best;
}

// Grow the complex by merging every indoor building that overlaps it
void AbsorbOverlapping(Complex & complex, std::vector<Candidate> const & pool)
{
  std::vector<bool> taken(pool.size(), false);
  for (size_t i = 0; i < pool.size(); ++i)
    taken[i] = pool[i].m_complex.m_id == complex.m_id;

  for (bool grew = true; grew;)
  {
    grew = false;
    for (size_t i = 0; i < pool.size(); ++i)
    {
      auto const & other = pool[i].m_complex;
      if (taken[i] || !complex.OverlapsPolygon(other.m_triangles))
        continue;

      taken[i] = true;
      grew = true;
      complex.m_rect.Add(other.m_rect);
      complex.m_triangles.insert(complex.m_triangles.end(), other.m_triangles.begin(), other.m_triangles.end());
      if (!pool[i].m_stacked)
        complex.m_members.push_back(other.m_id);
    }
  }
}

// Complexes can form from multiple indoor areas; identify it by the largest for consistency
void Connect(Complex & complex, std::vector<Candidate> const & pool)
{
  std::vector<bool> taken(pool.size(), false);
  std::vector<size_t> frontier;
  for (size_t i = 0; i < pool.size(); ++i)
  {
    if (pool[i].m_complex.m_id == complex.m_id)
    {
      taken[i] = true;
      frontier.push_back(i);
    }
  }

  double largest = 0.0;
  while (!frontier.empty())
  {
    size_t const i = frontier.back();
    frontier.pop_back();
    auto const & from = pool[i].m_complex;
    if (pool[i].m_area > largest)
    {
      largest = pool[i].m_area;
      complex.m_id = from.m_id;
    }

    for (size_t j = 0; j < pool.size(); ++j)
    {
      auto const & to = pool[j].m_complex;
      if (taken[j] || !from.m_rect.IsIntersect(to.m_rect) || !from.OverlapsPolygon(to.m_triangles))
        continue;

      taken[j] = true;
      frontier.push_back(j);
      complex.m_rect.Add(to.m_rect);
      complex.m_triangles.insert(complex.m_triangles.end(), to.m_triangles.begin(), to.m_triangles.end());
    }
  }
}

// A complex might reach past its outlines, like a platform running beyond the building above it.
void AbsorbIndoorGeometry(Complex & complex, ForEachFn const & forEach)
{
  std::vector<FeatureView> absorbed;
  forEach(complex.m_rect, [&](FeatureView const & f)
  {
    bool const isInside = f.m_isIndoor || (f.m_isPlatform && f.m_isLeveled);
    // Check overlap not ownership, since the whole point is to reach the parts hanging outside
    if (isInside && f.m_isArea && !f.m_triangles.empty() && complex.OverlapsPolygon(f.m_triangles) &&
        !complex.ContainsPolygon(f.m_triangles))
      absorbed.push_back(f);
  });

  for (auto const & f : absorbed)
  {
    complex.m_rect.Add(f.m_rect);
    complex.m_triangles.insert(complex.m_triangles.end(), f.m_triangles.begin(), f.m_triangles.end());
  }
}

// Grid-sample a complex to see how much of the area is above ground (transit hubs vs subway stations)
bool MostlyUnderground(Complex const & complex, std::vector<m2::TriangleD> const & aboveGround)
{
  size_t constexpr kGrid = 32;
  size_t inside = 0, covered = 0;
  m2::RectD const & r = complex.m_rect;
  for (size_t i = 0; i < kGrid; ++i)
  {
    for (size_t j = 0; j < kGrid; ++j)
    {
      m2::PointD const p(r.minX() + (i + 0.5) * r.SizeX() / kGrid, r.minY() + (j + 0.5) * r.SizeY() / kGrid);
      if (!complex.Contains(p))
        continue;
      ++inside;
      if (std::any_of(aboveGround.begin(), aboveGround.end(),
                      [&p](m2::TriangleD const & t) { return m2::IsPointInsideTriangle(p, t.p1(), t.p2(), t.p3()); }))
        ++covered;
    }
  }
  return inside > 0 && covered < kMinAboveGroundCoverage * inside;
}

// Get levels of indoor content owned by this complex, and whether it's mostly underground
void CollectLevels(Complex & complex, ForEachFn const & forEach)
{
  std::vector<double> levels;
  std::vector<m2::TriangleD> aboveGround;

  forEach(complex.m_rect, [&](FeatureView const & f)
  {
    // Assume that buildings are above-ground unless specified
    if (f.m_isBuilding && f.m_isArea && f.m_layer >= 0 && complex.IsMember(f.m_id))
    {
      aboveGround.insert(aboveGround.end(), f.m_triangles.begin(), f.m_triangles.end());
      return;
    }

    // Like Active::ShouldShow, but without assuming ground floor for unleveled POIs
    if (!f.BelongsToAFloor())
      return;

    auto const parsed = ParseLevels(f.m_level);
    if (parsed.empty())
      return;  // No usable level, it doesn't belong to a floor. Don't assume ground floor here

    if (!complex.Owns(f))
      return;

    for (double const level : parsed)
      if (std::find(levels.begin(), levels.end(), level) == levels.end())
        levels.push_back(level);

    if (f.m_isArea && parsed.back() >= 0.0)
      aboveGround.insert(aboveGround.end(), f.m_triangles.begin(), f.m_triangles.end());
  });

  std::sort(levels.begin(), levels.end());
  complex.m_levels = std::move(levels);
  complex.m_underground = MostlyUnderground(complex, aboveGround);
}
}  // namespace

std::optional<Complex> ScanForActiveComplex(m2::PointD const & center, ForEachFn const & forEach,
                                            Complex const * current)
{
  // Re-use the current complex while still nearby
  if (current != nullptr && (current->Contains(center) || current->Reaches(ProbeRect(center))))
    return *current;

  std::optional<Complex> complex;
  auto const candidates = FindCandidates(center, forEach);
  auto const building = FindSeed(center, candidates.m_buildings);
  if (building)
  {
    complex = building->m_complex;
    AbsorbOverlapping(*complex, candidates.m_buildings);
    AbsorbIndoorGeometry(*complex, forEach);
    // Do another absorb round just in case we found a new building
    size_t const absorbed = complex->m_triangles.size();
    AbsorbOverlapping(*complex, candidates.m_buildings);
    if (complex->m_triangles.size() != absorbed)
      AbsorbIndoorGeometry(*complex, forEach);
  }

  // No building, so seed from indoor areas like subway stations, and any buildings they cross
  if (!building || building->m_onlyCrossed)
  {
    if (auto inside = FindSeed(center, candidates.m_insides))
    {
      Connect(inside->m_complex, candidates.m_insides);
      auto & station = inside->m_complex;
      if (complex && station.OverlapsPolygon(complex->m_triangles))
      {
        // Skip shapes already in the complex
        std::vector<m2::TriangleD> outside;
        for (auto const & t : station.m_triangles)
          if (!complex->ContainsPolygon({t}))
            outside.push_back(t);
        complex->m_id = station.m_id;
        complex->m_rect.Add(station.m_rect);
        complex->m_triangles.insert(complex->m_triangles.end(), outside.begin(), outside.end());
      }
      else if (!complex || PolygonArea(station.m_triangles) > PolygonArea(complex->m_triangles))
      {
        complex = std::move(station);
      }
    }
  }

  if (!complex)
    return std::nullopt;

  // Reduce noise by setting a minimum complex area
  double const areaM2 = SquareMeters(complex->m_triangles);
  if (areaM2 < kMinComplexAreaM2)
  {
    LOG(LDEBUG, ("Rejected complex, area =", areaM2, "m2, need >=", kMinComplexAreaM2));
    return std::nullopt;
  }

  CollectLevels(*complex, forEach);

  LOG(LDEBUG, ("Activated complex, area =", areaM2, "m2, levels =", complex->m_levels, "underground =",
               complex->m_underground));
  return complex;
}
}  // namespace indoor
