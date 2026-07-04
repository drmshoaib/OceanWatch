#pragma once

#include "oceanwatchai/ProtectedArea.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace oceanwatchai {

enum class AnalysisEventType {
    AISGap,
    LowSpeedCluster,
    HighTurningCluster,
    ProtectedAreaEntry,
    LoiteringNearBoundary,
    ProtectedAreaNearBoundary = LoiteringNearBoundary,
    LowSpeedInsideProtectedArea,
    AISGapNearProtectedArea,
};

enum class AnalysisEventSeverity {
    Low,
    Medium,
    High,
    Critical,
};

struct AnalysisEvent {
    std::string event_id;
    AnalysisEventType event_type{AnalysisEventType::AISGap};
    AnalysisEventSeverity severity{AnalysisEventSeverity::Low};
    std::string vessel_id;

    std::string start_time;
    std::string end_time;
    double duration_hours{};

    std::size_t start_point_index{};
    std::size_t end_point_index{};
    std::size_t point_count{};

    GeoCoordinate start_coordinate;
    GeoCoordinate end_coordinate;

    std::optional<std::string> area_name;
    std::optional<ProtectedAreaGeometryType> area_geometry_type;

    std::optional<double> gap_hours;
    std::optional<double> max_turning_angle_deg;
    std::optional<double> mean_speed_knots;
    std::optional<double> distance_to_boundary_km;

    std::string message;
};

[[nodiscard]] inline std::string_view analysis_event_type_to_string(AnalysisEventType event_type) noexcept
{
    switch (event_type) {
    case AnalysisEventType::AISGap:
        return "AIS_GAP";
    case AnalysisEventType::LowSpeedCluster:
        return "LOW_SPEED_CLUSTER";
    case AnalysisEventType::HighTurningCluster:
        return "HIGH_TURNING_CLUSTER";
    case AnalysisEventType::ProtectedAreaEntry:
        return "PROTECTED_AREA_ENTRY";
    case AnalysisEventType::LoiteringNearBoundary:
        return "LOITERING_NEAR_BOUNDARY";
    case AnalysisEventType::LowSpeedInsideProtectedArea:
        return "LOW_SPEED_INSIDE_PROTECTED_AREA";
    case AnalysisEventType::AISGapNearProtectedArea:
        return "AIS_GAP_NEAR_PROTECTED_AREA";
    }

    return "UNKNOWN";
}

[[nodiscard]] inline std::string_view analysis_event_severity_to_string(
    AnalysisEventSeverity severity) noexcept
{
    switch (severity) {
    case AnalysisEventSeverity::Low:
        return "Low";
    case AnalysisEventSeverity::Medium:
        return "Medium";
    case AnalysisEventSeverity::High:
        return "High";
    case AnalysisEventSeverity::Critical:
        return "Critical";
    }

    return "Unknown";
}

[[nodiscard]] inline std::string make_event_id(
    std::string_view vessel_id,
    AnalysisEventType event_type,
    std::size_t start_point_index,
    std::size_t end_point_index)
{
    std::string event_id{vessel_id};
    event_id += ':';
    event_id += analysis_event_type_to_string(event_type);
    event_id += ':';
    event_id += std::to_string(start_point_index);
    event_id += ':';
    event_id += std::to_string(end_point_index);
    return event_id;
}

} // namespace oceanwatchai
