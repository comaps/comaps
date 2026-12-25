#pragma once

#include "indexer/indoor.hpp"

#include "geometry/point2d.hpp"
#include "geometry/rect2d.hpp"

#include <functional>
#include <optional>

namespace indoor
{
using FeatureFn = std::function<void(FeatureView const &)>;
using ForEachFn = std::function<void(m2::RectD const &, FeatureFn const &)>;

/**
 * Finds the complex to show, or nullopt. Thread-safe and stateless.
 * @param center Where the user is looking
 * @param current The active complex, or nullptr
 */
std::optional<Complex> ScanForActiveComplex(m2::PointD const & center, ForEachFn const & forEach,
                                            Complex const * current);
}  // namespace indoor
