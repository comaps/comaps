#pragma once

#include "indexer/feature_data.hpp"
#include "indexer/feature_decl.hpp"

#include "geometry/point2d.hpp"
#include "geometry/rect2d.hpp"
#include "geometry/triangle2d.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

class FeatureType;

// A shared model for indoor mapping, in libs/indexer so both libs/map and libs/drape_frontend can easily use it
namespace indoor
{
// Snapping to keep half floors but reduces noisy mapping like "-1.3;-1.7"
double constexpr kLevelStep = 0.5;
// Reject insane level= values
double constexpr kMaxLevel = 1000.0;
// Only show indoor mode at high zoom levels
int constexpr kMinZoom = 17;
// Faster than this we consider driving, and won't enter indoor mode
double constexpr kMaxFollowSpeedMps = 3.0;  // ~11 km/h
// Hysteresis, speed must fall this far back before indoor mode returns (prevent flickering)
double constexpr kResumeFollowSpeedMps = 2.0;  // ~7 km/h
// How long before a speed measurement is invalid (after losing GPS inside a building etc)
double constexpr kSpeedStaleSeconds = 10.0;
// Radius from viewport center that a building will still be considered active
double constexpr kActivationBufferMeters = 20.0;
// Complex search radius (a giant train station should still count as one complex)
double constexpr kSearchMeters = 500.0;
// If a polygon is this many lat/lng degrees tall/wide, it's a mistagged region, not a building
double constexpr kMaxBuildingRectDeg = 0.1;
// Below this fraction (5%) of indoor room coverage, we won't bother activating indoor mode (one bathroom in a mall)
double constexpr kMinIndoorCoverage = 0.05;
// Below this total area, we won't bother activating indoor mode (apx the size of one house)
double constexpr kMinComplexAreaM2 = 400.0;
// Below this share of the footprint above ground a complex is underground (Karlsplatz 0, Berlin Hbf 0.46)
double constexpr kMinAboveGroundCoverage = 0.25;
// Below this many floors the picker has nothing to hide, so all indoor content draws at once
size_t constexpr kMinFilteredLevels = 2;

// Rounds to the nearest kLevelStep
double Normalize(double level);

inline bool LevelsEqual(double lhs, double rhs)
{
  return Normalize(lhs) == Normalize(rhs);
}

/**
 * Parses level=* (like "0", "1.5", "0;1;2", "0-2", "-2--1") into rounded numbers
 * @return empty when unparseable
 */
std::vector<double> ParseLevels(std::string_view s);

// True if |s| contains |level|. An unparsable or absent value returns false.
bool LevelsContain(std::string_view s, double level);

// Canonical label with a period separator, so it's parseable by ParseLevels. Not for display.
std::string FormatLevel(double level);

// One description of a feature, so the scanner and the renderer always agree
struct FeatureView
{
  FeatureID m_id;
  // A building or building:part. Doesn't necessarily imply any indoor levels.
  bool m_isBuilding = false;
  // A building:part, which is always inside a building rather than standalone.
  bool m_isPart = false;
  bool m_isArea = false;
  bool m_isPoint = false;
  bool m_isIndoor = false;
  bool m_isWalkway = false;
  bool m_isStreet = false;
  // A transit platform. With a level=* it's considered indoor, even outside a building
  bool m_isPlatform = false;
  bool m_isLeveled = false;
  // layer=*. Buildings above layer 0 are usually treated as decorative
  int8_t m_layer = 0;
  m2::RectD m_rect;
  // An adjusted "center" when the normal center would be outside the feature
  std::optional<m2::PointD> m_anchor;
  std::string m_level;
  // Only populated when geometry is actually needed
  std::vector<m2::TriangleD> m_triangles;

  // Returns true when this feature names a floor, so complexes and rendering work
  bool NamesAFloor() const { return m_isIndoor || (m_isLeveled && !m_isBuilding); }

  // Use this instead of m_rect.Center() to decide which complex a feature belongs to
  m2::PointD Anchor() const { return m_anchor ? *m_anchor : m_rect.Center(); }
};

/**
 * Turn a map feature into a unified FeatureView for the scanner and renderer
 * @param withGeometry true only when we need triangle geometry to detect overlap during scan. Use false for speed
 */
FeatureView MakeFeatureView(FeatureType & ft, feature::TypesHolder const & types, int scale, bool withGeometry);

// A building complex and its children. Includes methods for checking how a feature should be handled.
struct Complex
{
  FeatureID m_id;
  m2::RectD m_rect;
  std::vector<m2::TriangleD> m_triangles;
  std::vector<double> m_levels;  // sorted, unique, normalized
  // The building outlines that comprise this complex, anything else is considered clutter
  std::vector<FeatureID> m_members;
  // Too little of the footprint has anything above ground, so the complex opens outdoors and draws as a shadow
  bool m_underground = false;

  // Check before hiding a building, since the complex's outlines still need to be visible
  bool IsMember(FeatureID const & id) const;
  // Check whether a point falls inside the footprint, like the map center or the corner of a shape
  bool Contains(m2::PointD const & pt) const;
  // Check before absorbing a shape, so we don't recompute the same geometry many times
  bool ContainsPolygon(std::vector<m2::TriangleD> const & triangles) const;
  // Check whether a shape's geometry actually intersects (not just the bounding boxes)
  bool OverlapsPolygon(std::vector<m2::TriangleD> const & triangles) const;
  // Check which complex |rect| belongs to, so neighboring rooms don't leak into our view
  bool Owns(m2::RectD const & rect) const;
  // Prefer this over Owns(rect) for indoor features, so a curved corridor belongs where it actually lies
  bool Owns(FeatureView const & f) const;
  // Check if |rect| is drawn over this complex at all, regardless of ownership
  bool Reaches(m2::RectD const & rect) const;
  // Check if a polyline enters or passes over this complex, even with no vertex inside it
  bool CrossedBy(std::vector<m2::PointD> const & line) const;
};

// The active complex and current floor, together. Includes methods for how to draw each feature.
struct Active
{
  Active() = default;
  // Tests and callers name the complex and floor, adding a shadow or a nearby complex only when there is one
  Active(std::shared_ptr<Complex const> complex, double level, std::shared_ptr<Complex const> shadow = nullptr,
         std::shared_ptr<Complex const> nearby = nullptr)
    : m_complex(std::move(complex)), m_level(level), m_shadow(std::move(shadow)), m_nearby(std::move(nearby))
  {}

  std::shared_ptr<Complex const> m_complex;
  double m_level = 0.0;
  // An underground complex, drawn as a faint footprint above the landuse and beneath its rooms
  std::shared_ptr<Complex const> m_shadow;
  // The complex under the viewport while indoor mode is off, whose raised and sunken walkways wait for it
  std::shared_ptr<Complex const> m_nearby;

  // Check first. The methods below shouldn't fail with indoor mode off, but this is faster.
  bool IsOn() const { return m_complex != nullptr; }

  // Check before drawing anything. True for other floors, other buildings, and overhead clutter.
  bool Hides(FeatureView const & f) const;

  // Check before drawing a building in 3D, since 3D objects would obscure the active indoor floor.
  bool Flattens(std::vector<m2::TriangleD> const & triangles) const;

  // Check before drawing a transit platform, which needs to be rendered as a floor rather than in the background.
  bool DrawsAsFloor(FeatureView const & f) const;

  // Check before applying layer=*, since the floor and the building outlines beneath it outrank layer tagging
  bool IgnoresLayer(FeatureView const & f) const;

  // Check for streets, sidewalks, and landuse, which might otherwise cover underground rooms.
  bool Sinks(FeatureView const & f) const;

  // Check for lines crossing the complex, hidden on every floor except street level roads and paths on the ground floor
  bool Covers(FeatureView const & f, std::vector<m2::PointD> const & line) const;
};
}  // namespace indoor
