#include "oceanwatchai/EventDetector.hpp"

#include "oceanwatchai/GeospatialUtils.hpp"

#include <algorithm>
#include <cstddef>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>

namespace oceanwatchai {
namespace {

constexpr double kLowSpeedMediumDurationHours = 1.0;
constexpr double kLowSpeedHighDurationHours = 3.0;
constexpr double kHighTurningHighDurationHours = 1.0;
constexpr double kVeryLargeTurningAngleDeg = 90.0;

[[nodiscard]] GeoCoordinate point_coordinate(const AISPoint& point) noexcept
{
    return GeoCoordinate{
        .latitude = point.latitude,
        .longitude = point.longitude,
    };
}

[[nodiscard]] AnalysisEventSeverity severity_for_gap(double gap_hours, const RiskScoringConfig& config) noexcept
{
    if (gap_hours >= 2.0 * config.severe_ais_gap_hours) {
        return AnalysisEventSeverity::Critical;
    }

    if (gap_hours >= config.severe_ais_gap_hours) {
        return AnalysisEventSeverity::High;
    }

    return AnalysisEventSeverity::Medium;
}

[[nodiscard]] AnalysisEventSeverity severity_for_low_speed_cluster(double duration_hours) noexcept
{
    if (duration_hours >= kLowSpeedHighDurationHours) {
        return AnalysisEventSeverity::High;
    }

    if (duration_hours >= kLowSpeedMediumDurationHours) {
        return AnalysisEventSeverity::Medium;
    }

    return AnalysisEventSeverity::Low;
}

[[nodiscard]] AnalysisEventSeverity severity_for_high_turning_cluster(
    double duration_hours,
    double max_turning_angle_deg) noexcept
{
    // Sustained turning or a very large course change is enough to raise the event to High.
    if (duration_hours >= kHighTurningHighDurationHours || max_turning_angle_deg >= kVeryLargeTurningAngleDeg) {
        return AnalysisEventSeverity::High;
    }

    return AnalysisEventSeverity::Medium;
}

[[nodiscard]] std::string format_hours(double hours)
{
    std::ostringstream output;
    output << std::fixed << std::setprecision(1) << hours;
    return output.str();
}

[[nodiscard]] bool is_low_speed_point(const AISPoint& point, const FeatureExtractionConfig& config) noexcept
{
    return point.speed_knots >= config.low_speed_min_knots && point.speed_knots <= config.low_speed_max_knots;
}

[[nodiscard]] double mean_speed_knots(
    const std::vector<AISPoint>& points,
    std::size_t start_index,
    std::size_t end_index) noexcept
{
    double total_speed = 0.0;
    for (std::size_t index = start_index; index <= end_index; ++index) {
        total_speed += points[index].speed_knots;
    }

    return total_speed / static_cast<double>(end_index - start_index + 1);
}

[[nodiscard]] AnalysisEvent make_ais_gap_event(
    const VesselTrack& track,
    std::size_t start_index,
    double gap_hours,
    const RiskScoringConfig& risk_config)
{
    const auto& points = track.points();
    const auto end_index = start_index + 1;
    const auto& start_point = points[start_index];
    const auto& end_point = points[end_index];

    return AnalysisEvent{
        .event_id = make_event_id(track.vessel_id(), AnalysisEventType::AISGap, start_index, end_index),
        .event_type = AnalysisEventType::AISGap,
        .severity = severity_for_gap(gap_hours, risk_config),
        .vessel_id = track.vessel_id(),
        .start_time = start_point.timestamp,
        .end_time = end_point.timestamp,
        .duration_hours = gap_hours,
        .start_point_index = start_index,
        .end_point_index = end_index,
        .point_count = 2,
        .start_coordinate = point_coordinate(start_point),
        .end_coordinate = point_coordinate(end_point),
        .gap_hours = gap_hours,
        .message = "AIS gap of " + format_hours(gap_hours) + " hours detected.",
    };
}

[[nodiscard]] AnalysisEvent make_low_speed_cluster_event(
    const VesselTrack& track,
    std::size_t start_index,
    std::size_t end_index)
{
    const auto& points = track.points();
    const auto& start_point = points[start_index];
    const auto& end_point = points[end_index];
    const auto duration_hours = time_difference_hours(start_point, end_point);
    const auto mean_speed = mean_speed_knots(points, start_index, end_index);

    return AnalysisEvent{
        .event_id = make_event_id(track.vessel_id(), AnalysisEventType::LowSpeedCluster, start_index, end_index),
        .event_type = AnalysisEventType::LowSpeedCluster,
        .severity = severity_for_low_speed_cluster(duration_hours),
        .vessel_id = track.vessel_id(),
        .start_time = start_point.timestamp,
        .end_time = end_point.timestamp,
        .duration_hours = duration_hours,
        .start_point_index = start_index,
        .end_point_index = end_index,
        .point_count = end_index - start_index + 1,
        .start_coordinate = point_coordinate(start_point),
        .end_coordinate = point_coordinate(end_point),
        .mean_speed_knots = mean_speed,
        .message = "Low-speed cluster of " + format_hours(duration_hours) +
                   " hours detected; mean speed " + format_hours(mean_speed) + " knots.",
    };
}

[[nodiscard]] AnalysisEvent make_high_turning_cluster_event(
    const VesselTrack& track,
    std::size_t start_index,
    std::size_t end_index,
    double max_turning_angle_deg)
{
    const auto& points = track.points();
    const auto& start_point = points[start_index];
    const auto& end_point = points[end_index];
    const auto duration_hours = time_difference_hours(start_point, end_point);

    return AnalysisEvent{
        .event_id = make_event_id(track.vessel_id(), AnalysisEventType::HighTurningCluster, start_index, end_index),
        .event_type = AnalysisEventType::HighTurningCluster,
        .severity = severity_for_high_turning_cluster(duration_hours, max_turning_angle_deg),
        .vessel_id = track.vessel_id(),
        .start_time = start_point.timestamp,
        .end_time = end_point.timestamp,
        .duration_hours = duration_hours,
        .start_point_index = start_index,
        .end_point_index = end_index,
        .point_count = end_index - start_index + 1,
        .start_coordinate = point_coordinate(start_point),
        .end_coordinate = point_coordinate(end_point),
        .max_turning_angle_deg = max_turning_angle_deg,
        .message = "High-turning cluster of " + format_hours(duration_hours) +
                   " hours detected; maximum turn " + format_hours(max_turning_angle_deg) + " degrees.",
    };
}

void append_low_speed_cluster_if_detected(
    std::vector<AnalysisEvent>& events,
    const VesselTrack& track,
    std::size_t start_index,
    std::size_t end_index)
{
    if (end_index > start_index) {
        events.push_back(make_low_speed_cluster_event(track, start_index, end_index));
    }
}

void detect_low_speed_clusters(
    const VesselTrack& track,
    const FeatureExtractionConfig& config,
    std::vector<AnalysisEvent>& events)
{
    const auto& points = track.points();
    std::size_t cluster_start = 0;
    bool in_cluster = false;

    for (std::size_t index = 0; index < points.size(); ++index) {
        if (is_low_speed_point(points[index], config)) {
            if (!in_cluster) {
                cluster_start = index;
                in_cluster = true;
            }
            continue;
        }

        if (in_cluster) {
            append_low_speed_cluster_if_detected(events, track, cluster_start, index - 1);
            in_cluster = false;
        }
    }

    if (in_cluster) {
        append_low_speed_cluster_if_detected(events, track, cluster_start, points.size() - 1);
    }
}

void append_high_turning_cluster_if_detected(
    std::vector<AnalysisEvent>& events,
    const VesselTrack& track,
    std::size_t start_index,
    std::size_t end_index,
    double max_turning_angle_deg)
{
    if (end_index >= start_index + 2) {
        events.push_back(make_high_turning_cluster_event(track, start_index, end_index, max_turning_angle_deg));
    }
}

void detect_high_turning_clusters(
    const VesselTrack& track,
    const FeatureExtractionConfig& config,
    std::vector<AnalysisEvent>& events)
{
    const auto& points = track.points();
    std::size_t cluster_start = 0;
    std::size_t cluster_end = 0;
    double max_turning_angle = 0.0;
    bool in_cluster = false;

    for (std::size_t index = 1; index < points.size(); ++index) {
        const auto turn_angle = turning_angle_deg(points[index - 1], points[index]);
        if (turn_angle > config.high_turning_threshold_deg) {
            if (!in_cluster) {
                cluster_start = index - 1;
                max_turning_angle = turn_angle;
                in_cluster = true;
            } else {
                max_turning_angle = std::max(max_turning_angle, turn_angle);
            }
            cluster_end = index;
            continue;
        }

        if (in_cluster) {
            append_high_turning_cluster_if_detected(events, track, cluster_start, cluster_end, max_turning_angle);
            in_cluster = false;
        }
    }

    if (in_cluster) {
        append_high_turning_cluster_if_detected(events, track, cluster_start, cluster_end, max_turning_angle);
    }
}

} // namespace

EventDetector::EventDetector(const AnalysisConfig& config)
    : config_{config}
{
    validate_analysis_config(config_);
}

std::vector<AnalysisEvent> EventDetector::detect_events(const VesselTrack& track) const
{
    std::vector<AnalysisEvent> events;
    const auto& points = track.points();
    if (points.size() < 2) {
        return events;
    }

    for (std::size_t index = 0; index + 1 < points.size(); ++index) {
        const auto gap_hours = time_difference_hours(points[index], points[index + 1]);
        if (gap_hours < 0.0) {
            throw std::invalid_argument{"track timestamps must be sorted in ascending order"};
        }

        if (gap_hours >= config_.feature_extraction.ais_gap_threshold_hours) {
            events.push_back(make_ais_gap_event(track, index, gap_hours, config_.risk_scoring));
        }
    }

    detect_low_speed_clusters(track, config_.feature_extraction, events);
    detect_high_turning_clusters(track, config_.feature_extraction, events);

    return events;
}

std::vector<AnalysisEvent> detect_analysis_events(const VesselTrack& track, const AnalysisConfig& config)
{
    return EventDetector{config}.detect_events(track);
}

} // namespace oceanwatchai
