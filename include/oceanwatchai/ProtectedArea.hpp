#pragma once

#include <cmath>
#include <string>
#include <string_view>
#include <vector>

namespace oceanwatchai {

struct GeoCoordinate {
    double latitude{};
    double longitude{};
};

struct ProtectedAreaRing {
    std::vector<GeoCoordinate> coordinates;
};

struct ProtectedAreaPolygon {
    ProtectedAreaRing exterior;
    std::vector<ProtectedAreaRing> holes;
};

enum class ProtectedAreaGeometryType {
    Circle,
    Polygon,
    MultiPolygon,
};

struct ProtectedArea {
    std::string name;
    double centre_latitude{};
    double centre_longitude{};
    double radius_km{};
    ProtectedAreaGeometryType geometry_type{ProtectedAreaGeometryType::Circle};
    std::vector<ProtectedAreaPolygon> polygons;
};

[[nodiscard]] inline bool is_circle(const ProtectedArea& area) noexcept
{
    return area.geometry_type == ProtectedAreaGeometryType::Circle;
}

[[nodiscard]] inline bool is_polygonal(const ProtectedArea& area) noexcept
{
    return area.geometry_type == ProtectedAreaGeometryType::Polygon ||
           area.geometry_type == ProtectedAreaGeometryType::MultiPolygon;
}

[[nodiscard]] inline bool is_valid_coordinate(const GeoCoordinate& coordinate) noexcept
{
    return std::isfinite(coordinate.latitude) && std::isfinite(coordinate.longitude) &&
           coordinate.latitude >= -90.0 && coordinate.latitude <= 90.0 &&
           coordinate.longitude >= -180.0 && coordinate.longitude <= 180.0;
}

[[nodiscard]] inline bool same_coordinate(const GeoCoordinate& lhs, const GeoCoordinate& rhs) noexcept
{
    return lhs.latitude == rhs.latitude && lhs.longitude == rhs.longitude;
}

[[nodiscard]] inline bool is_valid_ring(const ProtectedAreaRing& ring) noexcept
{
    if (ring.coordinates.size() < 4) {
        return false;
    }

    for (const auto& coordinate : ring.coordinates) {
        if (!is_valid_coordinate(coordinate)) {
            return false;
        }
    }

    return same_coordinate(ring.coordinates.front(), ring.coordinates.back());
}

[[nodiscard]] inline std::string_view geometry_type_to_string(ProtectedAreaGeometryType geometry_type) noexcept
{
    switch (geometry_type) {
    case ProtectedAreaGeometryType::Circle:
        return "Circle";
    case ProtectedAreaGeometryType::Polygon:
        return "Polygon";
    case ProtectedAreaGeometryType::MultiPolygon:
        return "MultiPolygon";
    }

    return "Unknown";
}

} // namespace oceanwatchai
