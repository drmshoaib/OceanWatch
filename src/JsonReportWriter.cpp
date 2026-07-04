#include "oceanwatchai/JsonReportWriter.hpp"

#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>

namespace oceanwatchai {
namespace {

void ensure_parent_directory(const std::filesystem::path& output_path)
{
    const auto parent = output_path.parent_path();
    if (!parent.empty()) {
        try {
            std::filesystem::create_directories(parent);
        } catch (const std::filesystem::filesystem_error& error) {
            throw OutputWriteError{"Unable to create JSON report output directory: " + std::string{error.what()}};
        }
    }
}

[[nodiscard]] nlohmann::json optional_path_json(const std::optional<std::filesystem::path>& path)
{
    if (!path) {
        return nullptr;
    }

    return nlohmann::json(path->string());
}

[[nodiscard]] nlohmann::json optional_string_json(const std::optional<std::string>& value)
{
    if (!value) {
        return nullptr;
    }

    return nlohmann::json(*value);
}

[[nodiscard]] nlohmann::json optional_size_json(const std::optional<std::size_t>& value)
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

[[nodiscard]] nlohmann::json run_metadata_json(const RunMetadata& metadata)
{
    return nlohmann::json{
        {"run_id", metadata.run_id},
        {"generated_at", metadata.generated_at},
        {"software_version", metadata.software_version},
        {"model_version", metadata.model_version},
        {"command_line_arguments", metadata.command_line_arguments},
        {"reproducibility_command", metadata.reproducibility_command},
        {"ais_input_file", metadata.ais_input_file.string()},
        {"ais_input_hash", metadata.ais_input_hash},
        {"protected_areas_file", optional_path_json(metadata.protected_areas_file)},
        {"protected_areas_hash", optional_string_json(metadata.protected_areas_hash)},
        {"config_file", optional_path_json(metadata.config_file)},
        {"config_hash", optional_string_json(metadata.config_hash)},
        {"total_rows_read", metadata.total_rows_read},
        {"valid_rows", metadata.valid_rows},
        {"skipped_rows", metadata.skipped_rows},
        {"vessel_count", metadata.vessel_count},
        {"protected_area_count", metadata.protected_area_count},
        {"warning_count", metadata.warning_count},
        {"error_count", metadata.error_count},
    };
}

[[nodiscard]] nlohmann::json config_json(const AnalysisConfig& config)
{
    return nlohmann::json{
        {"feature_extraction",
         {
             {"low_speed_min_knots", config.feature_extraction.low_speed_min_knots},
             {"low_speed_max_knots", config.feature_extraction.low_speed_max_knots},
             {"high_turning_threshold_deg", config.feature_extraction.high_turning_threshold_deg},
             {"ais_gap_threshold_hours", config.feature_extraction.ais_gap_threshold_hours},
             {"suspicious_manoeuvre_turning_weight", config.feature_extraction.suspicious_manoeuvre_turning_weight},
             {"suspicious_manoeuvre_gap_weight", config.feature_extraction.suspicious_manoeuvre_gap_weight},
         }},
        {"risk_scoring",
         {
             {"loitering_weight", config.risk_scoring.loitering_weight},
             {"ais_gap_weight", config.risk_scoring.ais_gap_weight},
             {"low_speed_weight", config.risk_scoring.low_speed_weight},
             {"turning_weight", config.risk_scoring.turning_weight},
             {"route_anomaly_weight", config.risk_scoring.route_anomaly_weight},
             {"ais_gap_threshold_hours", config.risk_scoring.ais_gap_threshold_hours},
             {"severe_ais_gap_hours", config.risk_scoring.severe_ais_gap_hours},
             {"max_gap_scale_hours", config.risk_scoring.max_gap_scale_hours},
             {"gap_count_scale", config.risk_scoring.gap_count_scale},
             {"elevated_component_threshold", config.risk_scoring.elevated_component_threshold},
         }},
        {"risk_bands",
         {
             {"low_upper_bound", config.risk_bands.low_upper_bound},
             {"medium_upper_bound", config.risk_bands.medium_upper_bound},
             {"high_upper_bound", config.risk_bands.high_upper_bound},
         }},
        {"protected_area",
         {
             {"near_buffer_km", config.protected_area.near_buffer_km},
             {"loitering_time_threshold_hours", config.protected_area.loitering_time_threshold_hours},
             {"inside_score_per_hour", config.protected_area.inside_score_per_hour},
             {"near_score_per_hour", config.protected_area.near_score_per_hour},
         }},
    };
}

[[nodiscard]] nlohmann::json coordinate_json(const GeoCoordinate& coordinate)
{
    return nlohmann::json{
        {"latitude", coordinate.latitude},
        {"longitude", coordinate.longitude},
    };
}

[[nodiscard]] nlohmann::json event_json(const AnalysisEvent& event)
{
    return nlohmann::json{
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
        {"start_coordinate", coordinate_json(event.start_coordinate)},
        {"end_coordinate", coordinate_json(event.end_coordinate)},
        {"area_name", optional_string_json(event.area_name)},
        {"area_geometry_type", optional_geometry_type_json(event.area_geometry_type)},
        {"gap_hours", optional_double_json(event.gap_hours)},
        {"max_turning_angle_deg", optional_double_json(event.max_turning_angle_deg)},
        {"mean_speed_knots", optional_double_json(event.mean_speed_knots)},
        {"distance_to_boundary_km", optional_double_json(event.distance_to_boundary_km)},
        {"message", event.message},
    };
}

[[nodiscard]] nlohmann::json event_ids_json(const std::vector<AnalysisEvent>& events)
{
    auto event_ids = nlohmann::json::array();
    for (const auto& event : events) {
        event_ids.push_back(event.event_id);
    }
    return event_ids;
}

[[nodiscard]] const VesselTrack* find_track(
    const std::vector<VesselTrack>& tracks,
    std::string_view vessel_id) noexcept
{
    for (const auto& track : tracks) {
        if (track.vessel_id() == vessel_id) {
            return &track;
        }
    }

    return nullptr;
}

[[nodiscard]] nlohmann::json track_point_count_json(const VesselTrack* track)
{
    if (track == nullptr) {
        return nullptr;
    }

    return nlohmann::json(track->size());
}

[[nodiscard]] nlohmann::json track_start_time_json(const VesselTrack* track)
{
    if (track == nullptr || track->empty()) {
        return nullptr;
    }

    return nlohmann::json(track->points().front().timestamp);
}

[[nodiscard]] nlohmann::json track_end_time_json(const VesselTrack* track)
{
    if (track == nullptr || track->empty()) {
        return nullptr;
    }

    return nlohmann::json(track->points().back().timestamp);
}

template <typename Accessor>
[[nodiscard]] nlohmann::json first_optional_string_json(const VesselTrack* track, Accessor accessor)
{
    if (track == nullptr) {
        return nullptr;
    }

    for (const auto& point : track->points()) {
        const auto& value = accessor(point);
        if (value && !value->empty()) {
            return nlohmann::json(*value);
        }
    }

    return nullptr;
}

template <typename Accessor>
[[nodiscard]] nlohmann::json first_optional_double_json(const VesselTrack* track, Accessor accessor)
{
    if (track == nullptr) {
        return nullptr;
    }

    for (const auto& point : track->points()) {
        const auto& value = accessor(point);
        if (value) {
            return nlohmann::json(*value);
        }
    }

    return nullptr;
}

[[nodiscard]] nlohmann::json risk_components_json(const RiskComponentScores& scores)
{
    return nlohmann::json{
        {"loitering", scores.loitering},
        {"ais_gap", scores.AIS_gap},
        {"low_speed", scores.low_speed},
        {"turning", scores.turning},
        {"route_anomaly", scores.route_anomaly},
    };
}

[[nodiscard]] nlohmann::json protected_area_summary_json(const ProtectedAreaProximityResult& result)
{
    nlohmann::json visits = nlohmann::json::array();
    for (const auto& visit : result.visits) {
        visits.push_back({
            {"area_name", visit.area_name},
            {"geometry_type", geometry_type_to_string(visit.geometry_type)},
            {"time_inside_hours", visit.time_inside_hours},
            {"time_near_hours", visit.time_near_hours},
            {"points_inside", visit.points_inside},
            {"points_near", visit.points_near},
            {"entered", visit.entered},
            {"explanations", visit.explanations},
        });
    }

    return nlohmann::json{
        {"total_time_inside_hours", result.total_time_inside_hours()},
        {"total_time_near_hours", result.total_time_near_hours()},
        {"explanations", result.explanations},
        {"visits", std::move(visits)},
    };
}

[[nodiscard]] nlohmann::json vessel_json(
    const VesselAnalysisReport& report,
    const std::vector<VesselTrack>& tracks)
{
    const auto* track = find_track(tracks, report.features.vessel_id);

    nlohmann::json vessel{
        {"vessel_id", report.features.vessel_id},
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
        {"point_count", track_point_count_json(track)},
        {"start_time", track_start_time_json(track)},
        {"end_time", track_end_time_json(track)},
        {"total_duration_hours", report.features.duration_hours},
        {"total_distance_km", report.features.total_distance_km},
        {"average_speed_knots", report.features.mean_speed_knots},
        {"max_speed_knots", report.features.max_speed_knots},
        {"max_gap_hours", report.features.max_time_gap_hours},
        {"ais_gap_count", report.features.number_of_ais_gaps},
        {"low_speed_fraction", report.features.fraction_low_speed},
        {"turning_fraction", report.features.fraction_high_turning},
        {"mean_turning_angle", report.features.mean_turning_angle},
        {"loitering_score", report.features.loitering_score},
        {"suspicious_manoeuvre_score", report.features.suspicious_manoeuvre_score},
        {"risk_score", report.risk_score.total_score},
        {"risk_band", risk_band_to_string(report.risk_score.risk_band)},
        {"risk_explanation", report.risk_score.explanations},
        {"risk_components", risk_components_json(report.risk_score.component_scores)},
        {"event_count", report.events.size()},
        {"event_ids", event_ids_json(report.events)},
    };

    if (report.protected_area_result) {
        vessel["protected_area_summary"] = protected_area_summary_json(*report.protected_area_result);
    } else {
        vessel["protected_area_summary"] = nullptr;
    }

    return vessel;
}

[[nodiscard]] nlohmann::json warnings_json(const std::vector<CsvWarning>& warnings)
{
    auto output = nlohmann::json::array();
    for (const auto& warning : warnings) {
        output.push_back({
            {"code", warning.code},
            {"warning_type", warning.warning_type},
            {"severity", warning.severity},
            {"row_number", optional_size_json(warning.row_number)},
            {"vessel_id", optional_string_json(warning.vessel_id)},
            {"message", warning.message},
            {"raw_line", optional_string_json(warning.raw_line)},
        });
    }

    return output;
}

[[nodiscard]] nlohmann::json events_json(const std::vector<VesselAnalysisReport>& reports)
{
    auto output = nlohmann::json::array();
    for (const auto& report : reports) {
        for (const auto& event : report.events) {
            output.push_back(event_json(event));
        }
    }

    return output;
}

[[nodiscard]] nlohmann::json vessels_json(
    const std::vector<VesselAnalysisReport>& reports,
    const std::vector<VesselTrack>& tracks)
{
    auto vessels = nlohmann::json::array();
    for (const auto& report : reports) {
        vessels.push_back(vessel_json(report, tracks));
    }

    return vessels;
}

[[nodiscard]] std::size_t event_count(const std::vector<VesselAnalysisReport>& reports) noexcept
{
    std::size_t count = 0;
    for (const auto& report : reports) {
        count += report.events.size();
    }
    return count;
}

[[nodiscard]] nlohmann::json summary_json(
    const RunMetadata& metadata,
    const std::vector<VesselAnalysisReport>& reports)
{
    double highest_score = 0.0;
    RiskBand highest_band = RiskBand::Low;
    std::size_t high_or_critical_count = 0;

    for (const auto& report : reports) {
        if (report.risk_score.total_score > highest_score || reports.size() == 1) {
            highest_score = report.risk_score.total_score;
            highest_band = report.risk_score.risk_band;
        }

        if (report.risk_score.risk_band == RiskBand::High || report.risk_score.risk_band == RiskBand::Critical) {
            ++high_or_critical_count;
        }
    }

    return nlohmann::json{
        {"total_rows_read", metadata.total_rows_read},
        {"valid_rows", metadata.valid_rows},
        {"skipped_rows", metadata.skipped_rows},
        {"vessel_count", metadata.vessel_count},
        {"warning_count", metadata.warning_count},
        {"highest_risk_score", reports.empty() ? nlohmann::json(nullptr) : nlohmann::json(highest_score)},
        {"highest_risk_band",
         reports.empty() ? nlohmann::json(nullptr) : nlohmann::json(risk_band_to_string(highest_band))},
        {"high_or_critical_vessel_count", high_or_critical_count},
        {"protected_area_count", metadata.protected_area_count},
        {"event_count", event_count(reports)},
    };
}

} // namespace

void write_json_report(
    const std::filesystem::path& output_path,
    const RunMetadata& run_metadata,
    const AnalysisConfig& config,
    const std::vector<VesselTrack>& tracks,
    const std::vector<VesselAnalysisReport>& reports,
    const std::vector<CsvWarning>& warnings)
{
    ensure_parent_directory(output_path);

    std::ofstream output{output_path};
    if (!output) {
        throw OutputWriteError{"Unable to open JSON report for writing: " + output_path.string()};
    }

    const nlohmann::json root{
        {"run_metadata", run_metadata_json(run_metadata)},
        {"config", config_json(config)},
        {"vessels", vessels_json(reports, tracks)},
        {"events", events_json(reports)},
        {"warnings", warnings_json(warnings)},
        {"summary", summary_json(run_metadata, reports)},
    };

    output << root.dump(2) << '\n';
    if (!output) {
        throw OutputWriteError{"Unable to write JSON report: " + output_path.string()};
    }
}

} // namespace oceanwatchai
