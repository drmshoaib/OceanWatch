#include "oceanwatchai/ProtectedAreaGeoJsonLoader.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <sstream>
#include <string>
#include <utility>

namespace {

std::istringstream make_stream(std::string geojson)
{
    return std::istringstream{std::move(geojson)};
}

std::string feature_collection(std::string features)
{
    return std::string{R"json({"type":"FeatureCollection","features":[)json"} + features + "]}";
}

std::string polygon_geometry()
{
    return R"json({"type":"Polygon","coordinates":[[[1.42,51.50],[1.46,51.50],[1.46,51.53],[1.42,51.53],[1.42,51.50]]]})json";
}

std::string polygon_feature(std::string properties, std::string id = {})
{
    std::string feature = R"json({"type":"Feature",)json";
    if (!id.empty()) {
        feature += R"json("id":")json" + id + R"json(",)json";
    }
    feature += R"json("properties":)json" + properties + R"json(,"geometry":)json" + polygon_geometry() + "}";
    return feature;
}

} // namespace

TEST_CASE("Protected area GeoJSON loader loads FeatureCollection with Polygon and MultiPolygon")
{
    auto input = make_stream(R"json(
{
  "type": "FeatureCollection",
  "features": [
    {
      "type": "Feature",
      "properties": {"name": "Polygon Reserve"},
      "geometry": {
        "type": "Polygon",
        "coordinates": [
          [
            [1.42, 51.50],
            [1.46, 51.50],
            [1.46, 51.53],
            [1.42, 51.53],
            [1.42, 51.50]
          ],
          [
            [1.43, 51.51],
            [1.44, 51.51],
            [1.44, 51.52],
            [1.43, 51.51]
          ]
        ]
      }
    },
    {
      "type": "Feature",
      "properties": {"name": "MultiPolygon Reserve"},
      "geometry": {
        "type": "MultiPolygon",
        "coordinates": [
          [
            [
              [1.36, 51.60],
              [1.42, 51.60],
              [1.42, 51.64],
              [1.36, 51.64],
              [1.36, 51.60]
            ]
          ],
          [
            [
              [1.48, 51.44],
              [1.54, 51.44],
              [1.54, 51.49],
              [1.48, 51.49],
              [1.48, 51.44]
            ]
          ]
        ]
      }
    }
  ]
}
)json");

    const auto areas = oceanwatchai::load_protected_areas_geojson(input);

    REQUIRE(areas.size() == 2);

    CHECK(areas[0].name == "Polygon Reserve");
    CHECK(areas[0].geometry_type == oceanwatchai::ProtectedAreaGeometryType::Polygon);
    REQUIRE(areas[0].polygons.size() == 1);
    CHECK(oceanwatchai::is_valid_ring(areas[0].polygons[0].exterior));
    REQUIRE(areas[0].polygons[0].holes.size() == 1);
    CHECK(oceanwatchai::is_valid_ring(areas[0].polygons[0].holes[0]));

    const auto& first_coordinate = areas[0].polygons[0].exterior.coordinates.front();
    CHECK(first_coordinate.longitude == Catch::Approx(1.42));
    CHECK(first_coordinate.latitude == Catch::Approx(51.50));

    CHECK(areas[1].name == "MultiPolygon Reserve");
    CHECK(areas[1].geometry_type == oceanwatchai::ProtectedAreaGeometryType::MultiPolygon);
    REQUIRE(areas[1].polygons.size() == 2);
    CHECK(oceanwatchai::is_valid_ring(areas[1].polygons[0].exterior));
    CHECK(oceanwatchai::is_valid_ring(areas[1].polygons[1].exterior));
}

TEST_CASE("Protected area GeoJSON loader applies name fallback order")
{
    auto input = make_stream(feature_collection(
        polygon_feature(R"json({"name":"Named Reserve","id":"Ignored Property Id"})json") + "," +
        polygon_feature(R"json({"id":"Property Id Reserve"})json") + "," +
        polygon_feature(R"json({})json", "Feature Id Reserve")));

    const auto areas = oceanwatchai::load_protected_areas_geojson(input);

    REQUIRE(areas.size() == 3);
    CHECK(areas[0].name == "Named Reserve");
    CHECK(areas[1].name == "Property Id Reserve");
    CHECK(areas[2].name == "Feature Id Reserve");
}

TEST_CASE("Protected area GeoJSON loader generates stable names when no name is available")
{
    auto input = make_stream(feature_collection(polygon_feature(R"json({})json")));

    const auto areas = oceanwatchai::load_protected_areas_geojson(input);

    REQUIRE(areas.size() == 1);
    CHECK(areas.front().name == "area_001");
}

TEST_CASE("Protected area GeoJSON loader rejects unsupported geometry type")
{
    auto input = make_stream(feature_collection(R"json({
      "type":"Feature",
      "properties":{"name":"Point Reserve"},
      "geometry":{"type":"Point","coordinates":[1.42,51.50]}
    })json"));

    CHECK_THROWS_AS(oceanwatchai::load_protected_areas_geojson(input), oceanwatchai::ProtectedAreaGeoJsonError);
}

TEST_CASE("Protected area GeoJSON loader rejects invalid coordinate ranges")
{
    auto input = make_stream(feature_collection(R"json({
      "type":"Feature",
      "properties":{"name":"Invalid Coordinate Reserve"},
      "geometry":{
        "type":"Polygon",
        "coordinates":[[[1.42,95.0],[1.46,51.50],[1.46,51.53],[1.42,95.0]]]
      }
    })json"));

    CHECK_THROWS_AS(oceanwatchai::load_protected_areas_geojson(input), oceanwatchai::ProtectedAreaGeoJsonError);
}

TEST_CASE("Protected area GeoJSON loader rejects malformed ring coordinates")
{
    auto too_short = make_stream(feature_collection(R"json({
      "type":"Feature",
      "properties":{"name":"Too Short Reserve"},
      "geometry":{"type":"Polygon","coordinates":[[[1.42,51.50],[1.46,51.50],[1.42,51.50]]]}
    })json"));
    auto unclosed = make_stream(feature_collection(R"json({
      "type":"Feature",
      "properties":{"name":"Unclosed Reserve"},
      "geometry":{"type":"Polygon","coordinates":[[[1.42,51.50],[1.46,51.50],[1.46,51.53],[1.42,51.53]]]}
    })json"));

    CHECK_THROWS_AS(oceanwatchai::load_protected_areas_geojson(too_short), oceanwatchai::ProtectedAreaGeoJsonError);
    CHECK_THROWS_AS(oceanwatchai::load_protected_areas_geojson(unclosed), oceanwatchai::ProtectedAreaGeoJsonError);
}

TEST_CASE("Protected area GeoJSON loader rejects malformed JSON and unsupported roots")
{
    auto malformed = make_stream(R"json({"type":"FeatureCollection","features":)json");
    auto unsupported_root = make_stream(R"json({"type":"Feature","geometry":null})json");

    CHECK_THROWS_AS(oceanwatchai::load_protected_areas_geojson(malformed), oceanwatchai::ProtectedAreaGeoJsonError);
    CHECK_THROWS_AS(
        oceanwatchai::load_protected_areas_geojson(unsupported_root),
        oceanwatchai::ProtectedAreaGeoJsonError);
}

TEST_CASE("Protected area GeoJSON loader rejects missing geometry")
{
    auto input = make_stream(feature_collection(R"json({
      "type":"Feature",
      "properties":{"name":"Missing Geometry Reserve"}
    })json"));

    CHECK_THROWS_AS(oceanwatchai::load_protected_areas_geojson(input), oceanwatchai::ProtectedAreaGeoJsonError);
}

TEST_CASE("Protected area GeoJSON loader rejects missing files")
{
    const auto missing_path =
        std::filesystem::temp_directory_path() / "oceanwatchai_missing_protected_areas.geojson";
    std::filesystem::remove(missing_path);

    CHECK_THROWS_AS(
        oceanwatchai::load_protected_areas_geojson(missing_path),
        oceanwatchai::ProtectedAreaGeoJsonError);
}

TEST_CASE("Protected area GeoJSON loader reads the checked-in sample file")
{
    const auto sample_path =
        std::filesystem::path{OCEANWATCHAI_SOURCE_DIR} / "data" / "sample" / "protected_areas.geojson";

    const auto areas = oceanwatchai::load_protected_areas_geojson(sample_path);

    REQUIRE(areas.size() == 2);
    CHECK(areas[0].geometry_type == oceanwatchai::ProtectedAreaGeometryType::Polygon);
    CHECK(areas[1].geometry_type == oceanwatchai::ProtectedAreaGeometryType::MultiPolygon);
}
