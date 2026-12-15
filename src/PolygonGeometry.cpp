#include "oceanwatchai/PolygonGeometry.hpp"

#include "oceanwatchai/GeospatialUtils.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

namespace oceanwatchai {
namespace {

constexpr double kPi = 3.141592653589793238462643383279502884;
constexpr double kBoundaryToleranceDegrees = 1.0e-12;

[[nodiscard]] double degrees_to_radians(double degrees) noexcept
{
    return degrees * kPi / 180.0;
}

[[nodiscard]] bool point_on_segment_degrees(
    const GeoCoordinate& point,
    const GeoCoordinate& first,
    const GeoCoordinate& second) noexcept
{
    const auto cross = (point.longitude - first.longitude) * (second.latitude - first.latitude) -
                       (point.latitude - first.latitude) * (second.longitude - first.longitude);
    if (std::abs(cross) > kBoundaryToleranceDegrees) {
        return false;
    }

    const auto min_latitude = std::min(first.latitude, second.latitude) - kBoundaryToleranceDegrees;
    const auto max_latitude = std::max(first.latitude, second.latitude) + kBoundaryToleranceDegrees;
    const auto min_longitude = std::min(first.longitude, second.longitude) - kBoundaryToleranceDegrees;
    const auto max_longitude = std::max(first.longitude, second.longitude) + kBoundaryToleranceDegrees;

    return point.latitude >= min_latitude && point.latitude <= max_latitude &&
           point.longitude >= min_longitude && point.longitude <= max_longitude;
}

struct ProjectedCoordinate {
    double x_km{};
    double y_km{};
};

[[nodiscard]] ProjectedCoordinate project_near_point(
    const GeoCoordinate& coordinate,
    const GeoCoordinate& origin) noexcept
{
    const auto origin_latitude_rad = degrees_to_radians(origin.latitude);
    return ProjectedCoordinate{
        .x_km = degrees_to_radians(coordinate.longitude - origin.longitude) * kMeanEarthRadiusKm *
                std::cos(origin_latitude_rad),
        .y_km = degrees_to_radians(coordinate.latitude - origin.latitude) * kMeanEarthRadiusKm,
    };
}

[[nodiscard]] double point_to_segment_distance_km(
    const ProjectedCoordinate& point,
    const ProjectedCoordinate& first,
    const ProjectedCoordinate& second) noexcept
{
    const auto dx = second.x_km - first.x_km;
    const auto dy = second.y_km - first.y_km;
    const auto length_squared = (dx * dx) + (dy * dy);

    if (length_squared <= 0.0) {
        const auto point_dx = point.x_km - first.x_km;
        const auto point_dy = point.y_km - first.y_km;
        return std::hypot(point_dx, point_dy);
    }

    const auto t = std::clamp(
        ((point.x_km - first.x_km) * dx + (point.y_km - first.y_km) * dy) / length_squared,
        0.0,
        1.0);
    const auto nearest = ProjectedCoordinate{
        .x_km = first.x_km + (t * dx),
        .y_km = first.y_km + (t * dy),
    };

    return std::hypot(point.x_km - nearest.x_km, point.y_km - nearest.y_km);
}

[[nodiscard]] double cross_degrees(double first_x, double first_y, double second_x, double second_y) noexcept
{
    return first_x * second_y - first_y * second_x;
}

void add_segment_ring_intersections(
    const GeoCoordinate& first,
    const GeoCoordinate& second,
    const ProtectedAreaRing& ring,
    std::vector<double>& cuts)
{
    if (!is_valid_ring(ring)) {
        return;
    }
    const auto dx = second.longitude - first.longitude;
    const auto dy = second.latitude - first.latitude;
    for (std::size_t index = 1; index < ring.coordinates.size(); ++index) {
        const auto& edge_start = ring.coordinates[index - 1];
        const auto& edge_end = ring.coordinates[index];
        const auto edge_dx = edge_end.longitude - edge_start.longitude;
        const auto edge_dy = edge_end.latitude - edge_start.latitude;
        const auto denominator = cross_degrees(dx, dy, edge_dx, edge_dy);
        if (std::abs(denominator) <= kBoundaryToleranceDegrees) {
            const auto offset_x = edge_start.longitude - first.longitude;
            const auto offset_y = edge_start.latitude - first.latitude;
            if (std::abs(cross_degrees(offset_x, offset_y, dx, dy)) <= kBoundaryToleranceDegrees) {
                const auto length_squared = dx * dx + dy * dy;
                if (length_squared > 0.0) {
                    for (const auto& endpoint : {edge_start, edge_end}) {
                        const auto t = ((endpoint.longitude - first.longitude) * dx +
                                        (endpoint.latitude - first.latitude) * dy) / length_squared;
                        if (t > 0.0 && t < 1.0) {
                            cuts.push_back(t);
                        }
                    }
                }
            }
            continue;
        }
        const auto offset_x = edge_start.longitude - first.longitude;
        const auto offset_y = edge_start.latitude - first.latitude;
        const auto t = cross_degrees(offset_x, offset_y, edge_dx, edge_dy) / denominator;
        const auto u = cross_degrees(offset_x, offset_y, dx, dy) / denominator;
        if (t >= 0.0 && t <= 1.0 && u >= 0.0 && u <= 1.0) {
            cuts.push_back(t);
        }
    }
}

} // namespace

bool point_in_ring(const GeoCoordinate& point, const ProtectedAreaRing& ring) noexcept
{
    if (!is_valid_coordinate(point) || !is_valid_ring(ring)) {
        return false;
    }

    bool inside = false;
    for (std::size_t index = 0, previous_index = ring.coordinates.size() - 1; index < ring.coordinates.size();
         previous_index = index++) {
        const auto& current = ring.coordinates[index];
        const auto& previous = ring.coordinates[previous_index];

        if (point_on_segment_degrees(point, previous, current)) {
            return true;
        }

        const auto crosses_horizontal_ray =
            (current.latitude > point.latitude) != (previous.latitude > point.latitude);
        if (!crosses_horizontal_ray) {
            continue;
        }

        const auto intersection_longitude =
            ((previous.longitude - current.longitude) * (point.latitude - current.latitude) /
             (previous.latitude - current.latitude)) +
            current.longitude;

        if (point.longitude < intersection_longitude) {
            inside = !inside;
        }
    }

    return inside;
}

bool point_in_polygon(const GeoCoordinate& point, const ProtectedAreaPolygon& polygon) noexcept
{
    if (!point_in_ring(point, polygon.exterior)) {
        return false;
    }

    for (const auto& hole : polygon.holes) {
        if (point_in_ring(point, hole)) {
            return false;
        }
    }

    return true;
}

bool point_in_protected_area_polygons(const GeoCoordinate& point, const ProtectedArea& area) noexcept
{
    if (!is_polygonal(area)) {
        return false;
    }

    for (const auto& polygon : area.polygons) {
        if (point_in_polygon(point, polygon)) {
            return true;
        }
    }

    return false;
}

double segment_inside_polygon_fraction(
    const GeoCoordinate& first,
    const GeoCoordinate& second,
    const ProtectedArea& area)
{
    if (!is_polygonal(area) || !is_valid_coordinate(first) || !is_valid_coordinate(second)) {
        return 0.0;
    }
    std::vector<double> cuts{0.0, 1.0};
    for (const auto& polygon : area.polygons) {
        add_segment_ring_intersections(first, second, polygon.exterior, cuts);
        for (const auto& hole : polygon.holes) {
            add_segment_ring_intersections(first, second, hole, cuts);
        }
    }
    std::sort(cuts.begin(), cuts.end());
    cuts.erase(std::unique(cuts.begin(), cuts.end(), [](double a, double b) {
        return std::abs(a - b) <= 1.0e-12;
    }), cuts.end());

    double fraction = 0.0;
    for (std::size_t index = 1; index < cuts.size(); ++index) {
        const auto middle = (cuts[index - 1] + cuts[index]) / 2.0;
        const GeoCoordinate midpoint{
            .latitude = first.latitude + middle * (second.latitude - first.latitude),
            .longitude = first.longitude + middle * (second.longitude - first.longitude),
        };
        if (point_in_protected_area_polygons(midpoint, area)) {
            fraction += cuts[index] - cuts[index - 1];
        }
    }
    return fraction;
}

double distance_to_ring_km(const GeoCoordinate& point, const ProtectedAreaRing& ring) noexcept
{
    if (!is_valid_coordinate(point) || !is_valid_ring(ring)) {
        return std::numeric_limits<double>::infinity();
    }

    const auto projected_point = ProjectedCoordinate{};
    auto min_distance = std::numeric_limits<double>::infinity();

    for (std::size_t index = 1; index < ring.coordinates.size(); ++index) {
        const auto first = project_near_point(ring.coordinates[index - 1], point);
        const auto second = project_near_point(ring.coordinates[index], point);
        min_distance = std::min(min_distance, point_to_segment_distance_km(projected_point, first, second));
    }

    return min_distance;
}

double distance_to_polygon_boundary_km(const GeoCoordinate& point, const ProtectedAreaPolygon& polygon) noexcept
{
    auto min_distance = distance_to_ring_km(point, polygon.exterior);
    for (const auto& hole : polygon.holes) {
        min_distance = std::min(min_distance, distance_to_ring_km(point, hole));
    }
    return min_distance;
}

double distance_to_protected_area_boundary_km(const GeoCoordinate& point, const ProtectedArea& area) noexcept
{
    if (!is_polygonal(area)) {
        return std::numeric_limits<double>::infinity();
    }

    auto min_distance = std::numeric_limits<double>::infinity();
    for (const auto& polygon : area.polygons) {
        min_distance = std::min(min_distance, distance_to_polygon_boundary_km(point, polygon));
    }

    return min_distance;
}

} // namespace oceanwatchai
