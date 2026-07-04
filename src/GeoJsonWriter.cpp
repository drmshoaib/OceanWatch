#include "oceanwatchai/GeoJsonWriter.hpp"

#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oceanwatchai {
namespace {

void ensure_parent_directory(const std::filesystem::path& output_path)
{
    const auto parent = output_path.parent_path();
    if (!parent.empty()) {
        try {
            std::filesystem::create_directories(parent);
        } catch (const std::filesystem::filesystem_error& error) {
            throw OutputWriteError{"Unable to create GeoJSON output directory: " + std::string{error.what()}};
        }
    }
}

[[nodiscard]] const VesselAnalysisReport* find_report(
    const std::vector<VesselAnalysisReport>& reports,
    std::string_view vessel_id) noexcept
{
    for (const auto& report : reports) {
        if (report.features.vessel_id == vessel_id) {
            return &report;
        }
    }

    return nullptr;
}

[[nodiscard]] nlohmann::json coordinates_json(const VesselTrack& track)
{
    auto coordinates = nlohmann::json::array();
    for (const auto& point : track.points()) {
        coordinates.push_back(nlohmann::json::array({point.longitude, point.latitude}));
    }
    return coordinates;
}

[[nodiscard]] nlohmann::json coordinate_json(const GeoCoordinate& coordinate)
{
    return nlohmann::json::array({coordinate.longitude, coordinate.latitude});
}

[[nodiscard]] bool same_event_coordinate(const GeoCoordinate& lhs, const GeoCoordinate& rhs) noexcept
{
    return lhs.latitude == rhs.latitude && lhs.longitude == rhs.longitude;
}

[[nodiscard]] bool prefers_point_geometry(AnalysisEventType event_type) noexcept
{
    return event_type == AnalysisEventType::ProtectedAreaEntry ||
           event_type == AnalysisEventType::ProtectedAreaNearBoundary;
}

[[nodiscard]] nlohmann::json track_start_time_json(const VesselTrack& track)
{
    if (track.empty()) {
        return nullptr;
    }

    return nlohmann::json(track.points().front().timestamp);
}

[[nodiscard]] nlohmann::json track_end_time_json(const VesselTrack& track)
{
    if (track.empty()) {
        return nullptr;
    }

    return nlohmann::json(track.points().back().timestamp);
}

template <typename Accessor>
[[nodiscard]] nlohmann::json first_optional_string_json(const VesselTrack& track, Accessor accessor)
{
    for (const auto& point : track.points()) {
        const auto& value = accessor(point);
        if (value && !value->empty()) {
            return nlohmann::json(*value);
        }
    }

    return nullptr;
}

template <typename Accessor>
[[nodiscard]] nlohmann::json first_optional_double_json(const VesselTrack& track, Accessor accessor)
{
    for (const auto& point : track.points()) {
        const auto& value = accessor(point);
        if (value) {
            return nlohmann::json(*value);
        }
    }

    return nullptr;
}

[[nodiscard]] nlohmann::json optional_string_json(const std::optional<std::string>& value)
{
    if (!value) {
        return nullptr;
    }

    return nlohmann::json(*value);
}

[[nodiscard]] nlohmann::json optional_double_json(const std::optional<double>& value)
{
    if (!value) {
        return nullptr;
    }

    return nlohmann::json(*value);
}

[[nodiscard]] nlohmann::json optional_geometry_type_json(const std::optional<ProtectedAreaGeometryType>& value)
{
    if (!value) {
        return nullptr;
    }

    return nlohmann::json(std::string{geometry_type_to_string(*value)});
}

[[nodiscard]] std::size_t protected_area_entered_count(const ProtectedAreaProximityResult& result)
{
    std::size_t count = 0;
    for (const auto& visit : result.visits) {
        if (visit.entered) {
            ++count;
        }
    }
    return count;
}

[[nodiscard]] nlohmann::json protected_area_geometry_types_json(const ProtectedAreaProximityResult& result)
{
    std::vector<std::string> geometry_types;
    for (const auto& visit : result.visits) {
        const auto geometry_type = std::string{geometry_type_to_string(visit.geometry_type)};
        if (std::find(geometry_types.begin(), geometry_types.end(), geometry_type) == geometry_types.end()) {
            geometry_types.push_back(geometry_type);
        }
    }

    return geometry_types;
}

void add_protected_area_properties(nlohmann::json& properties, const VesselAnalysisReport& report)
{
    if (!report.protected_area_result) {
        properties["protected_area_total_time_inside_hours"] = nullptr;
        properties["protected_area_total_time_near_hours"] = nullptr;
        properties["protected_area_entered_count"] = nullptr;
        properties["protected_area_geometry_types"] = nullptr;
        return;
    }

    const auto& result = *report.protected_area_result;
    properties["protected_area_total_time_inside_hours"] = result.total_time_inside_hours();
    properties["protected_area_total_time_near_hours"] = result.total_time_near_hours();
    properties["protected_area_entered_count"] = protected_area_entered_count(result);
    properties["protected_area_geometry_types"] = protected_area_geometry_types_json(result);
    properties["protected_area_explanations"] = result.explanations;
}

[[nodiscard]] nlohmann::json properties_json(const VesselTrack& track, const VesselAnalysisReport* report)
{
    nlohmann::json properties{
        {"feature_type", "vessel_track"},
        {"vessel_id", track.vessel_id()},
        {"mmsi", first_optional_string_json(track, [](const AISPoint& point) -> const std::optional<std::string>& {
             return point.mmsi;
         })},
        {"imo", first_optional_string_json(track, [](const AISPoint& point) -> const std::optional<std::string>& {
             return point.imo;
         })},
        {"vessel_name", first_optional_string_json(track, [](const AISPoint& point) -> const std::optional<std::string>& {
             return point.vessel_name;
         })},
        {"vessel_type", first_optional_string_json(track, [](const AISPoint& point) -> const std::optional<std::string>& {
             return point.vessel_type;
         })},
        {"flag_state", first_optional_string_json(track, [](const AISPoint& point) -> const std::optional<std::string>& {
             return point.flag_state;
         })},
        {"heading_deg", first_optional_double_json(track, [](const AISPoint& point) -> const std::optional<double>& {
             return point.heading_deg;
         })},
        {"destination", first_optional_string_json(track, [](const AISPoint& point) -> const std::optional<std::string>& {
             return point.destination;
         })},
        {"navigational_status",
         first_optional_string_json(track, [](const AISPoint& point) -> const std::optional<std::string>& {
             return point.navigational_status;
         })},
        {"point_count", track.size()},
        {"start_time", track_start_time_json(track)},
        {"end_time", track_end_time_json(track)},
    };

    if (report == nullptr) {
        properties["risk_score"] = nullptr;
        properties["risk_band"] = nullptr;
        properties["total_distance_km"] = nullptr;
        properties["average_speed_knots"] = nullptr;
        properties["max_gap_hours"] = nullptr;
        properties["low_speed_fraction"] = nullptr;
        properties["turning_fraction"] = nullptr;
        properties["loitering_score"] = nullptr;
        properties["suspicious_manoeuvre_score"] = nullptr;
        return properties;
    }

    properties["risk_score"] = report->risk_score.total_score;
    properties["risk_band"] = risk_band_to_string(report->risk_score.risk_band);
    properties["total_distance_km"] = report->features.total_distance_km;
    properties["average_speed_knots"] = report->features.mean_speed_knots;
    properties["max_gap_hours"] = report->features.max_time_gap_hours;
    properties["low_speed_fraction"] = report->features.fraction_low_speed;
    properties["turning_fraction"] = report->features.fraction_high_turning;
    properties["loitering_score"] = report->features.loitering_score;
    properties["suspicious_manoeuvre_score"] = report->features.suspicious_manoeuvre_score;
    add_protected_area_properties(properties, *report);
    return properties;
}

[[nodiscard]] nlohmann::json vessel_track_feature_json(
    const VesselTrack& track,
    const std::vector<VesselAnalysisReport>& reports)
{
    const auto* report = find_report(reports, track.vessel_id());
    return nlohmann::json{
        {"type", "Feature"},
        {"geometry",
         {
             {"type", "LineString"},
             {"coordinates", coordinates_json(track)},
         }},
        {"properties", properties_json(track, report)},
    };
}

[[nodiscard]] nlohmann::json event_geometry_json(const AnalysisEvent& event)
{
    if (prefers_point_geometry(event.event_type) || same_event_coordinate(event.start_coordinate, event.end_coordinate)) {
        return nlohmann::json{
            {"type", "Point"},
            {"coordinates", coordinate_json(event.start_coordinate)},
        };
    }

    return nlohmann::json{
        {"type", "LineString"},
        {"coordinates",
         nlohmann::json::array({
             coordinate_json(event.start_coordinate),
             coordinate_json(event.end_coordinate),
         })},
    };
}

[[nodiscard]] nlohmann::json event_properties_json(const AnalysisEvent& event)
{
    return nlohmann::json{
        {"feature_type", "analysis_event"},
        {"event_id", event.event_id},
        {"event_type", std::string{analysis_event_type_to_string(event.event_type)}},
        {"severity", std::string{analysis_event_severity_to_string(event.severity)}},
        {"vessel_id", event.vessel_id},
        {"start_time", event.start_time},
        {"end_time", event.end_time},
        {"duration_hours", event.duration_hours},
        {"start_point_index", event.start_point_index},
        {"end_point_index", event.end_point_index},
        {"point_count", event.point_count},
        {"area_name", optional_string_json(event.area_name)},
        {"area_geometry_type", optional_geometry_type_json(event.area_geometry_type)},
        {"gap_hours", optional_double_json(event.gap_hours)},
        {"max_turning_angle_deg", optional_double_json(event.max_turning_angle_deg)},
        {"mean_speed_knots", optional_double_json(event.mean_speed_knots)},
        {"distance_to_boundary_km", optional_double_json(event.distance_to_boundary_km)},
        {"message", event.message},
    };
}

[[nodiscard]] nlohmann::json event_feature_json(const AnalysisEvent& event)
{
    return nlohmann::json{
        {"type", "Feature"},
        {"geometry", event_geometry_json(event)},
        {"properties", event_properties_json(event)},
    };
}

} // namespace

void write_geojson_report(
    const std::filesystem::path& output_path,
    const std::vector<VesselTrack>& tracks,
    const std::vector<VesselAnalysisReport>& reports)
{
    ensure_parent_directory(output_path);

    auto features = nlohmann::json::array();
    for (const auto& track : tracks) {
        if (track.size() < 2) {
            continue;
        }
        features.push_back(vessel_track_feature_json(track, reports));
    }

    for (const auto& report : reports) {
        for (const auto& event : report.events) {
            features.push_back(event_feature_json(event));
        }
    }

    const nlohmann::json root{
        {"type", "FeatureCollection"},
        {"features", std::move(features)},
    };

    std::ofstream output{output_path};
    if (!output) {
        throw OutputWriteError{"Unable to open GeoJSON output for writing: " + output_path.string()};
    }

    output << root.dump(2) << '\n';
    if (!output) {
        throw OutputWriteError{"Unable to write GeoJSON output: " + output_path.string()};
    }
}

} // namespace oceanwatchai
