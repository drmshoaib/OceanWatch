#include "oceanwatchai/ProtectedArea.hpp"

#include <catch2/catch_test_macros.hpp>

#include <string>

namespace {

oceanwatchai::ProtectedAreaRing make_closed_ring()
{
    return oceanwatchai::ProtectedAreaRing{
        .coordinates = {
            oceanwatchai::GeoCoordinate{.latitude = 0.0, .longitude = 0.0},
            oceanwatchai::GeoCoordinate{.latitude = 0.0, .longitude = 1.0},
            oceanwatchai::GeoCoordinate{.latitude = 1.0, .longitude = 1.0},
            oceanwatchai::GeoCoordinate{.latitude = 0.0, .longitude = 0.0},
        },
    };
}

} // namespace

TEST_CASE("Protected area defaults to circular geometry")
{
    const oceanwatchai::ProtectedArea area;

    CHECK(area.geometry_type == oceanwatchai::ProtectedAreaGeometryType::Circle);
    CHECK(oceanwatchai::is_circle(area));
    CHECK_FALSE(oceanwatchai::is_polygonal(area));
    CHECK(area.polygons.empty());
}

TEST_CASE("Protected area preserves existing circle fields")
{
    const oceanwatchai::ProtectedArea area{
        .name = "Circle Reserve",
        .centre_latitude = 51.5,
        .centre_longitude = 1.4,
        .radius_km = 6.0,
    };

    CHECK(area.name == "Circle Reserve");
    CHECK(area.centre_latitude == 51.5);
    CHECK(area.centre_longitude == 1.4);
    CHECK(area.radius_km == 6.0);
    CHECK(oceanwatchai::is_circle(area));
}

TEST_CASE("Polygon protected area can be constructed")
{
    const oceanwatchai::ProtectedArea area{
        .name = "Polygon Reserve",
        .geometry_type = oceanwatchai::ProtectedAreaGeometryType::Polygon,
        .polygons = {
            oceanwatchai::ProtectedAreaPolygon{
                .exterior = make_closed_ring(),
            },
        },
    };

    REQUIRE(area.polygons.size() == 1);
    CHECK(area.geometry_type == oceanwatchai::ProtectedAreaGeometryType::Polygon);
    CHECK_FALSE(oceanwatchai::is_circle(area));
    CHECK(oceanwatchai::is_polygonal(area));
    CHECK(oceanwatchai::is_valid_ring(area.polygons.front().exterior));
}

TEST_CASE("MultiPolygon protected area can be constructed")
{
    const auto first = oceanwatchai::ProtectedAreaPolygon{.exterior = make_closed_ring()};
    const auto second = oceanwatchai::ProtectedAreaPolygon{.exterior = oceanwatchai::ProtectedAreaRing{
                                                               .coordinates = {
                                                                   oceanwatchai::GeoCoordinate{
                                                                       .latitude = 2.0,
                                                                       .longitude = 2.0,
                                                                   },
                                                                   oceanwatchai::GeoCoordinate{
                                                                       .latitude = 2.0,
                                                                       .longitude = 3.0,
                                                                   },
                                                                   oceanwatchai::GeoCoordinate{
                                                                       .latitude = 3.0,
                                                                       .longitude = 3.0,
                                                                   },
                                                                   oceanwatchai::GeoCoordinate{
                                                                       .latitude = 2.0,
                                                                       .longitude = 2.0,
                                                                   },
                                                               },
                                                           }};

    const oceanwatchai::ProtectedArea area{
        .name = "MultiPolygon Reserve",
        .geometry_type = oceanwatchai::ProtectedAreaGeometryType::MultiPolygon,
        .polygons = {first, second},
    };

    REQUIRE(area.polygons.size() == 2);
    CHECK(area.geometry_type == oceanwatchai::ProtectedAreaGeometryType::MultiPolygon);
    CHECK(oceanwatchai::is_polygonal(area));
    CHECK(oceanwatchai::is_valid_ring(area.polygons[0].exterior));
    CHECK(oceanwatchai::is_valid_ring(area.polygons[1].exterior));
}

TEST_CASE("Protected area ring validation requires closed rings with at least four coordinates")
{
    const auto valid_ring = make_closed_ring();
    const oceanwatchai::ProtectedAreaRing too_short{
        .coordinates = {
            oceanwatchai::GeoCoordinate{.latitude = 0.0, .longitude = 0.0},
            oceanwatchai::GeoCoordinate{.latitude = 0.0, .longitude = 1.0},
            oceanwatchai::GeoCoordinate{.latitude = 0.0, .longitude = 0.0},
        },
    };
    const oceanwatchai::ProtectedAreaRing unclosed{
        .coordinates = {
            oceanwatchai::GeoCoordinate{.latitude = 0.0, .longitude = 0.0},
            oceanwatchai::GeoCoordinate{.latitude = 0.0, .longitude = 1.0},
            oceanwatchai::GeoCoordinate{.latitude = 1.0, .longitude = 1.0},
            oceanwatchai::GeoCoordinate{.latitude = 1.0, .longitude = 0.0},
        },
    };

    CHECK(oceanwatchai::is_valid_ring(valid_ring));
    CHECK_FALSE(oceanwatchai::is_valid_ring(too_short));
    CHECK_FALSE(oceanwatchai::is_valid_ring(unclosed));
}

TEST_CASE("Protected area geometry type converts to stable strings")
{
    CHECK(std::string{oceanwatchai::geometry_type_to_string(oceanwatchai::ProtectedAreaGeometryType::Circle)} == "Circle");
    CHECK(
        std::string{oceanwatchai::geometry_type_to_string(oceanwatchai::ProtectedAreaGeometryType::Polygon)} ==
        "Polygon");
    CHECK(
        std::string{oceanwatchai::geometry_type_to_string(oceanwatchai::ProtectedAreaGeometryType::MultiPolygon)} ==
        "MultiPolygon");
}
