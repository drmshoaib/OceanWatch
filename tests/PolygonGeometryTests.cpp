#include "oceanwatchai/PolygonGeometry.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

namespace {

oceanwatchai::ProtectedAreaRing square_ring(double min_latitude, double min_longitude, double max_latitude, double max_longitude)
{
    return oceanwatchai::ProtectedAreaRing{
        .coordinates = {
            oceanwatchai::GeoCoordinate{.latitude = min_latitude, .longitude = min_longitude},
            oceanwatchai::GeoCoordinate{.latitude = min_latitude, .longitude = max_longitude},
            oceanwatchai::GeoCoordinate{.latitude = max_latitude, .longitude = max_longitude},
            oceanwatchai::GeoCoordinate{.latitude = max_latitude, .longitude = min_longitude},
            oceanwatchai::GeoCoordinate{.latitude = min_latitude, .longitude = min_longitude},
        },
    };
}

oceanwatchai::ProtectedAreaPolygon square_polygon()
{
    return oceanwatchai::ProtectedAreaPolygon{
        .exterior = square_ring(0.0, 0.0, 1.0, 1.0),
    };
}

} // namespace

TEST_CASE("Polygon geometry detects points inside and outside a simple square")
{
    const auto polygon = square_polygon();

    CHECK(oceanwatchai::point_in_ring(oceanwatchai::GeoCoordinate{.latitude = 0.5, .longitude = 0.5}, polygon.exterior));
    CHECK(oceanwatchai::point_in_polygon(oceanwatchai::GeoCoordinate{.latitude = 0.5, .longitude = 0.5}, polygon));
    CHECK_FALSE(oceanwatchai::point_in_polygon(oceanwatchai::GeoCoordinate{.latitude = 1.5, .longitude = 0.5}, polygon));
}

TEST_CASE("Polygon geometry treats boundary points as inside")
{
    const auto polygon = square_polygon();

    CHECK(oceanwatchai::point_in_polygon(oceanwatchai::GeoCoordinate{.latitude = 0.0, .longitude = 0.5}, polygon));
    CHECK(oceanwatchai::point_in_polygon(oceanwatchai::GeoCoordinate{.latitude = 1.0, .longitude = 1.0}, polygon));
}

TEST_CASE("Polygon geometry treats points inside holes as outside")
{
    const oceanwatchai::ProtectedAreaPolygon polygon{
        .exterior = square_ring(0.0, 0.0, 4.0, 4.0),
        .holes = {square_ring(1.0, 1.0, 2.0, 2.0)},
    };

    CHECK(oceanwatchai::point_in_polygon(oceanwatchai::GeoCoordinate{.latitude = 0.5, .longitude = 0.5}, polygon));
    CHECK_FALSE(oceanwatchai::point_in_polygon(oceanwatchai::GeoCoordinate{.latitude = 1.5, .longitude = 1.5}, polygon));
}

TEST_CASE("Polygon geometry supports MultiPolygon protected areas")
{
    const oceanwatchai::ProtectedArea area{
        .name = "Two Squares",
        .geometry_type = oceanwatchai::ProtectedAreaGeometryType::MultiPolygon,
        .polygons = {
            oceanwatchai::ProtectedAreaPolygon{.exterior = square_ring(0.0, 0.0, 1.0, 1.0)},
            oceanwatchai::ProtectedAreaPolygon{.exterior = square_ring(10.0, 10.0, 11.0, 11.0)},
        },
    };

    CHECK(oceanwatchai::point_in_protected_area_polygons(
        oceanwatchai::GeoCoordinate{.latitude = 10.5, .longitude = 10.5},
        area));
    CHECK_FALSE(oceanwatchai::point_in_protected_area_polygons(
        oceanwatchai::GeoCoordinate{.latitude = 5.0, .longitude = 5.0},
        area));
}

TEST_CASE("Polygon geometry distance to square boundary is approximately correct")
{
    const auto ring = square_ring(0.0, 0.0, 1.0, 1.0);
    const auto distance = oceanwatchai::distance_to_ring_km(
        oceanwatchai::GeoCoordinate{.latitude = 0.5, .longitude = 2.0},
        ring);

    CHECK(distance == Catch::Approx(111.19).epsilon(0.01));
}

TEST_CASE("Polygon geometry distance from an inside point to boundary is finite")
{
    const auto polygon = square_polygon();
    const auto distance = oceanwatchai::distance_to_polygon_boundary_km(
        oceanwatchai::GeoCoordinate{.latitude = 0.5, .longitude = 0.5},
        polygon);

    CHECK(std::isfinite(distance));
    CHECK(distance == Catch::Approx(55.6).epsilon(0.02));
}

TEST_CASE("Polygon geometry handles invalid rings safely")
{
    const oceanwatchai::ProtectedAreaRing invalid_ring{
        .coordinates = {
            oceanwatchai::GeoCoordinate{.latitude = 0.0, .longitude = 0.0},
            oceanwatchai::GeoCoordinate{.latitude = 0.0, .longitude = 1.0},
            oceanwatchai::GeoCoordinate{.latitude = 0.0, .longitude = 0.0},
        },
    };

    CHECK_FALSE(oceanwatchai::point_in_ring(oceanwatchai::GeoCoordinate{.latitude = 0.0, .longitude = 0.5}, invalid_ring));
    CHECK(std::isinf(oceanwatchai::distance_to_ring_km(
        oceanwatchai::GeoCoordinate{.latitude = 0.0, .longitude = 0.5},
        invalid_ring)));
}

TEST_CASE("Polygon geometry uses internal latitude longitude coordinate order")
{
    const oceanwatchai::ProtectedAreaPolygon polygon{
        .exterior = square_ring(50.0, 10.0, 51.0, 11.0),
    };

    CHECK(oceanwatchai::point_in_polygon(oceanwatchai::GeoCoordinate{.latitude = 50.5, .longitude = 10.5}, polygon));
    CHECK_FALSE(oceanwatchai::point_in_polygon(oceanwatchai::GeoCoordinate{.latitude = 10.5, .longitude = 50.5}, polygon));
}
