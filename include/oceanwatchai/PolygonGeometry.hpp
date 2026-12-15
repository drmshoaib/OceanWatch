#pragma once

#include "oceanwatchai/ProtectedArea.hpp"

namespace oceanwatchai {

// Boundary points are treated as inside. Distances use a lightweight local
// equirectangular projection and are approximate for MVP-scale proximity checks.
[[nodiscard]] bool point_in_ring(const GeoCoordinate& point, const ProtectedAreaRing& ring) noexcept;
[[nodiscard]] bool point_in_polygon(const GeoCoordinate& point, const ProtectedAreaPolygon& polygon) noexcept;
[[nodiscard]] bool point_in_protected_area_polygons(const GeoCoordinate& point, const ProtectedArea& area) noexcept;

// Fraction of a straight coordinate segment inside polygon exteriors, excluding holes.
[[nodiscard]] double segment_inside_polygon_fraction(
    const GeoCoordinate& first,
    const GeoCoordinate& second,
    const ProtectedArea& area);

[[nodiscard]] double distance_to_ring_km(const GeoCoordinate& point, const ProtectedAreaRing& ring) noexcept;
[[nodiscard]] double distance_to_polygon_boundary_km(
    const GeoCoordinate& point,
    const ProtectedAreaPolygon& polygon) noexcept;
[[nodiscard]] double distance_to_protected_area_boundary_km(
    const GeoCoordinate& point,
    const ProtectedArea& area) noexcept;

} // namespace oceanwatchai
