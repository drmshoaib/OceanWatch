#include "oceanwatchai/ProtectedAreaGeoJsonLoader.hpp"

#include <cstddef>
#include <fstream>
#include <iomanip>
#include <istream>
#include <nlohmann/json.hpp>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace oceanwatchai {
namespace {

[[nodiscard]] std::string context_error(std::string_view context, std::string_view message)
{
    std::ostringstream output;
    output << context << ": " << message;
    return output.str();
}

[[nodiscard]] std::string generated_area_name(std::size_t feature_index)
{
    std::ostringstream output;
    output << "area_" << std::setfill('0') << std::setw(3) << (feature_index + 1);
    return output.str();
}

[[nodiscard]] std::optional<std::string> optional_string_member(
    const nlohmann::json& object,
    std::string_view key,
    std::string_view context)
{
    const auto key_string = std::string{key};
    if (!object.contains(key_string) || object.at(key_string).is_null()) {
        return std::nullopt;
    }

    if (!object.at(key_string).is_string()) {
        throw ProtectedAreaGeoJsonError{context_error(context, key_string + " must be a string")};
    }

    return object.at(key_string).get<std::string>();
}

[[nodiscard]] std::string feature_name(const nlohmann::json& feature, std::size_t feature_index)
{
    const auto context = "Feature " + std::to_string(feature_index + 1);

    if (feature.contains("properties") && !feature.at("properties").is_null()) {
        if (!feature.at("properties").is_object()) {
            throw ProtectedAreaGeoJsonError{context_error(context, "properties must be an object")};
        }

        const auto& properties = feature.at("properties");
        if (auto name = optional_string_member(properties, "name", context + " properties")) {
            return *name;
        }
        if (auto id = optional_string_member(properties, "id", context + " properties")) {
            return *id;
        }
    }

    if (auto id = optional_string_member(feature, "id", context)) {
        return *id;
    }

    return generated_area_name(feature_index);
}

[[nodiscard]] GeoCoordinate parse_position(const nlohmann::json& position, std::string_view context)
{
    if (!position.is_array() || position.size() < 2 || !position.at(0).is_number() || !position.at(1).is_number()) {
        throw ProtectedAreaGeoJsonError{context_error(context, "invalid coordinate array")};
    }

    GeoCoordinate coordinate{
        .latitude = position.at(1).get<double>(),
        .longitude = position.at(0).get<double>(),
    };

    if (!is_valid_coordinate(coordinate)) {
        throw ProtectedAreaGeoJsonError{context_error(context, "coordinate outside valid latitude/longitude range")};
    }

    return coordinate;
}

[[nodiscard]] ProtectedAreaRing parse_ring(const nlohmann::json& ring_json, std::string_view context)
{
    if (!ring_json.is_array()) {
        throw ProtectedAreaGeoJsonError{context_error(context, "linear ring must be an array")};
    }

    ProtectedAreaRing ring;
    ring.coordinates.reserve(ring_json.size());

    for (std::size_t index = 0; index < ring_json.size(); ++index) {
        const auto point_context = std::string{context} + " coordinate " + std::to_string(index + 1);
        ring.coordinates.push_back(parse_position(ring_json.at(index), point_context));
    }

    if (ring.coordinates.size() < 4) {
        throw ProtectedAreaGeoJsonError{context_error(context, "linear ring must contain at least 4 coordinates")};
    }

    if (!same_coordinate(ring.coordinates.front(), ring.coordinates.back())) {
        throw ProtectedAreaGeoJsonError{context_error(context, "linear ring must be closed")};
    }

    return ring;
}

[[nodiscard]] ProtectedAreaPolygon parse_polygon_coordinates(
    const nlohmann::json& polygon_json,
    std::string_view context)
{
    if (!polygon_json.is_array() || polygon_json.empty()) {
        throw ProtectedAreaGeoJsonError{context_error(context, "Polygon coordinates must contain at least one ring")};
    }

    ProtectedAreaPolygon polygon{
        .exterior = parse_ring(polygon_json.at(0), std::string{context} + " exterior"),
    };

    polygon.holes.reserve(polygon_json.size() - 1);
    for (std::size_t index = 1; index < polygon_json.size(); ++index) {
        const auto hole_context = std::string{context} + " hole " + std::to_string(index);
        polygon.holes.push_back(parse_ring(polygon_json.at(index), hole_context));
    }

    return polygon;
}

[[nodiscard]] std::vector<ProtectedAreaPolygon> parse_multipolygon_coordinates(
    const nlohmann::json& multipolygon_json,
    std::string_view context)
{
    if (!multipolygon_json.is_array() || multipolygon_json.empty()) {
        throw ProtectedAreaGeoJsonError{
            context_error(context, "MultiPolygon coordinates must contain at least one polygon")};
    }

    std::vector<ProtectedAreaPolygon> polygons;
    polygons.reserve(multipolygon_json.size());

    for (std::size_t index = 0; index < multipolygon_json.size(); ++index) {
        const auto polygon_context = std::string{context} + " polygon " + std::to_string(index + 1);
        polygons.push_back(parse_polygon_coordinates(multipolygon_json.at(index), polygon_context));
    }

    return polygons;
}

[[nodiscard]] ProtectedArea parse_feature(const nlohmann::json& feature, std::size_t feature_index)
{
    const auto context = "Feature " + std::to_string(feature_index + 1);

    if (!feature.is_object()) {
        throw ProtectedAreaGeoJsonError{context_error(context, "feature must be an object")};
    }

    if (feature.contains("type") && (!feature.at("type").is_string() || feature.at("type") != "Feature")) {
        throw ProtectedAreaGeoJsonError{context_error(context, "feature type must be Feature")};
    }

    if (!feature.contains("geometry") || feature.at("geometry").is_null()) {
        throw ProtectedAreaGeoJsonError{context_error(context, "missing geometry")};
    }

    const auto& geometry = feature.at("geometry");
    if (!geometry.is_object()) {
        throw ProtectedAreaGeoJsonError{context_error(context, "geometry must be an object")};
    }

    if (!geometry.contains("type") || !geometry.at("type").is_string()) {
        throw ProtectedAreaGeoJsonError{context_error(context, "missing geometry type")};
    }
    if (!geometry.contains("coordinates")) {
        throw ProtectedAreaGeoJsonError{context_error(context, "missing geometry coordinates")};
    }

    const auto geometry_type = geometry.at("type").get<std::string>();
    ProtectedArea area{
        .name = feature_name(feature, feature_index),
    };

    if (geometry_type == "Polygon") {
        area.geometry_type = ProtectedAreaGeometryType::Polygon;
        area.polygons.push_back(parse_polygon_coordinates(geometry.at("coordinates"), context + " Polygon"));
        return area;
    }

    if (geometry_type == "MultiPolygon") {
        area.geometry_type = ProtectedAreaGeometryType::MultiPolygon;
        area.polygons = parse_multipolygon_coordinates(geometry.at("coordinates"), context + " MultiPolygon");
        return area;
    }

    throw ProtectedAreaGeoJsonError{context_error(context, "unsupported geometry type: " + geometry_type)};
}

} // namespace

std::vector<ProtectedArea> load_protected_areas_geojson(std::istream& input)
{
    nlohmann::json root;
    try {
        input >> root;
    } catch (const nlohmann::json::exception& error) {
        throw ProtectedAreaGeoJsonError{std::string{"Invalid protected-area GeoJSON: "} + error.what()};
    }

    if (!root.is_object() || !root.contains("type") || !root.at("type").is_string() ||
        root.at("type") != "FeatureCollection") {
        throw ProtectedAreaGeoJsonError{"Protected-area GeoJSON root must be a FeatureCollection"};
    }

    if (!root.contains("features") || !root.at("features").is_array()) {
        throw ProtectedAreaGeoJsonError{"Protected-area GeoJSON FeatureCollection must contain a features array"};
    }

    const auto& features = root.at("features");
    std::vector<ProtectedArea> areas;
    areas.reserve(features.size());

    for (std::size_t index = 0; index < features.size(); ++index) {
        areas.push_back(parse_feature(features.at(index), index));
    }

    return areas;
}

std::vector<ProtectedArea> load_protected_areas_geojson(const std::filesystem::path& file_path)
{
    std::ifstream input{file_path};
    if (!input) {
        throw ProtectedAreaGeoJsonError{"Unable to open protected-area GeoJSON file: " + file_path.string()};
    }

    return load_protected_areas_geojson(input);
}

} // namespace oceanwatchai
