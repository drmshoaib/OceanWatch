#include "oceanwatchai/EventDetector.hpp"

#include "oceanwatchai/GeospatialUtils.hpp"
#include "oceanwatchai/PolygonGeometry.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <limits>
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

[[nodiscard]] bool point_inside_area(const AISPoint& point, const ProtectedArea& area)
{
    if (is_polygonal(area)) {
        return point_in_protected_area_polygons(point_coordinate(point), area);
    }

    return haversine_distance_km(point.latitude, point.longitude, area.centre_latitude, area.centre_longitude) <=
           area.radius_km;
}

[[nodiscard]] double distance_to_area_boundary_km(const AISPoint& point, const ProtectedArea& area)
{
    if (is_polygonal(area)) {
        return distance_to_protected_area_boundary_km(point_coordinate(point), area);
    }

    const auto distance_to_centre_km =
        haversine_distance_km(point.latitude, point.longitude, area.centre_latitude, area.centre_longitude);
    return std::abs(distance_to_centre_km - area.radius_km);
}

[[nodiscard]] bool point_near_area_boundary(
    const AISPoint& point,
    const ProtectedArea& area,
    const ProtectedAreaConfig& config)
{
    return !point_inside_area(point, area) && distance_to_area_boundary_km(point, area) <= config.near_buffer_km;
}

[[nodiscard]] bool point_inside_or_near_area(
    const AISPoint& point,
    const ProtectedArea& area,
    const ProtectedAreaConfig& config)
{
    return point_inside_area(point, area) || point_near_area_boundary(point, area, config);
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

[[nodiscard]] std::string make_area_event_id(
    std::string_view vessel_id,
    AnalysisEventType event_type,
    std::size_t start_index,
    std::size_t end_index,
    const ProtectedArea& area)
{
    auto event_id = make_event_id(vessel_id, event_type, start_index, end_index);
    event_id += ':';
    event_id += area.name;
    return event_id;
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

[[nodiscard]] AnalysisEvent make_protected_area_entry_event(
    const VesselTrack& track,
    const ProtectedArea& area,
    std::size_t point_index)
{
    const auto& point = track.points()[point_index];

    return AnalysisEvent{
        .event_id =
            make_area_event_id(track.vessel_id(), AnalysisEventType::ProtectedAreaEntry, point_index, point_index, area),
        .event_type = AnalysisEventType::ProtectedAreaEntry,
        .severity = AnalysisEventSeverity::High,
        .vessel_id = track.vessel_id(),
        .start_time = point.timestamp,
        .end_time = point.timestamp,
        .duration_hours = 0.0,
        .start_point_index = point_index,
        .end_point_index = point_index,
        .point_count = 1,
        .start_coordinate = point_coordinate(point),
        .end_coordinate = point_coordinate(point),
        .area_name = area.name,
        .area_geometry_type = area.geometry_type,
        .message = "Vessel entered protected area " + area.name + ".",
    };
}

[[nodiscard]] AnalysisEvent make_protected_area_near_boundary_event(
    const VesselTrack& track,
    const ProtectedArea& area,
    std::size_t start_index,
    std::size_t end_index,
    double min_distance_to_boundary_km)
{
    const auto& points = track.points();
    const auto& start_point = points[start_index];
    const auto& end_point = points[end_index];
    const auto duration_hours = time_difference_hours(start_point, end_point);

    return AnalysisEvent{
        .event_id =
            make_area_event_id(
                track.vessel_id(),
                AnalysisEventType::ProtectedAreaNearBoundary,
                start_index,
                end_index,
                area),
        .event_type = AnalysisEventType::ProtectedAreaNearBoundary,
        .severity = AnalysisEventSeverity::Medium,
        .vessel_id = track.vessel_id(),
        .start_time = start_point.timestamp,
        .end_time = end_point.timestamp,
        .duration_hours = duration_hours,
        .start_point_index = start_index,
        .end_point_index = end_index,
        .point_count = end_index - start_index + 1,
        .start_coordinate = point_coordinate(start_point),
        .end_coordinate = point_coordinate(end_point),
        .area_name = area.name,
        .area_geometry_type = area.geometry_type,
        .distance_to_boundary_km = min_distance_to_boundary_km,
        .message = "Vessel operated near protected area boundary " + area.name + ".",
    };
}

[[nodiscard]] AnalysisEvent make_low_speed_inside_protected_area_event(
    const VesselTrack& track,
    const ProtectedArea& area,
    std::size_t start_index,
    std::size_t end_index)
{
    const auto& points = track.points();
    const auto& start_point = points[start_index];
    const auto& end_point = points[end_index];
    const auto duration_hours = time_difference_hours(start_point, end_point);
    const auto mean_speed = mean_speed_knots(points, start_index, end_index);

    return AnalysisEvent{
        .event_id =
            make_area_event_id(
                track.vessel_id(),
                AnalysisEventType::LowSpeedInsideProtectedArea,
                start_index,
                end_index,
                area),
        .event_type = AnalysisEventType::LowSpeedInsideProtectedArea,
        .severity = AnalysisEventSeverity::High,
        .vessel_id = track.vessel_id(),
        .start_time = start_point.timestamp,
        .end_time = end_point.timestamp,
        .duration_hours = duration_hours,
        .start_point_index = start_index,
        .end_point_index = end_index,
        .point_count = end_index - start_index + 1,
        .start_coordinate = point_coordinate(start_point),
        .end_coordinate = point_coordinate(end_point),
        .area_name = area.name,
        .area_geometry_type = area.geometry_type,
        .mean_speed_knots = mean_speed,
        .message = "Low-speed movement detected inside protected area " + area.name + ".",
    };
}

[[nodiscard]] AnalysisEvent make_ais_gap_near_protected_area_event(
    const VesselTrack& track,
    const ProtectedArea& area,
    std::size_t start_index,
    std::size_t end_index,
    double gap_hours,
    const RiskScoringConfig& risk_config)
{
    const auto& points = track.points();
    const auto& start_point = points[start_index];
    const auto& end_point = points[end_index];

    return AnalysisEvent{
        .event_id =
            make_area_event_id(
                track.vessel_id(),
                AnalysisEventType::AISGapNearProtectedArea,
                start_index,
                end_index,
                area),
        .event_type = AnalysisEventType::AISGapNearProtectedArea,
        .severity =
            gap_hours >= risk_config.severe_ais_gap_hours ? AnalysisEventSeverity::Critical : AnalysisEventSeverity::High,
        .vessel_id = track.vessel_id(),
        .start_time = start_point.timestamp,
        .end_time = end_point.timestamp,
        .duration_hours = gap_hours,
        .start_point_index = start_index,
        .end_point_index = end_index,
        .point_count = 2,
        .start_coordinate = point_coordinate(start_point),
        .end_coordinate = point_coordinate(end_point),
        .area_name = area.name,
        .area_geometry_type = area.geometry_type,
        .gap_hours = gap_hours,
        .message = "AIS gap of " + format_hours(gap_hours) +
                   " hours detected inside or near protected area " + area.name + ".",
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

void detect_protected_area_entries(
    const VesselTrack& track,
    const ProtectedArea& area,
    std::vector<AnalysisEvent>& events)
{
    const auto& points = track.points();
    bool previous_inside = false;

    for (std::size_t index = 0; index < points.size(); ++index) {
        const auto inside = point_inside_area(points[index], area);
        if ((index == 0 && inside) || (index > 0 && !previous_inside && inside)) {
            events.push_back(make_protected_area_entry_event(track, area, index));
        }

        previous_inside = inside;
    }
}

void append_protected_area_near_boundary_cluster_if_detected(
    std::vector<AnalysisEvent>& events,
    const VesselTrack& track,
    const ProtectedArea& area,
    std::size_t start_index,
    std::size_t end_index,
    double min_distance_to_boundary_km)
{
    if (end_index > start_index) {
        events.push_back(
            make_protected_area_near_boundary_event(
                track,
                area,
                start_index,
                end_index,
                min_distance_to_boundary_km));
    }
}

void detect_protected_area_near_boundary_clusters(
    const VesselTrack& track,
    const ProtectedArea& area,
    const ProtectedAreaConfig& config,
    std::vector<AnalysisEvent>& events)
{
    const auto& points = track.points();
    std::size_t cluster_start = 0;
    double min_distance_to_boundary_km = std::numeric_limits<double>::infinity();
    bool in_cluster = false;

    for (std::size_t index = 0; index < points.size(); ++index) {
        if (point_near_area_boundary(points[index], area, config)) {
            const auto distance_to_boundary_km = distance_to_area_boundary_km(points[index], area);
            if (!in_cluster) {
                cluster_start = index;
                min_distance_to_boundary_km = distance_to_boundary_km;
                in_cluster = true;
            } else {
                min_distance_to_boundary_km =
                    std::min(min_distance_to_boundary_km, distance_to_boundary_km);
            }
            continue;
        }

        if (in_cluster) {
            append_protected_area_near_boundary_cluster_if_detected(
                events,
                track,
                area,
                cluster_start,
                index - 1,
                min_distance_to_boundary_km);
            in_cluster = false;
        }
    }

    if (in_cluster) {
        append_protected_area_near_boundary_cluster_if_detected(
            events,
            track,
            area,
            cluster_start,
            points.size() - 1,
            min_distance_to_boundary_km);
    }
}

void append_low_speed_inside_protected_area_cluster_if_detected(
    std::vector<AnalysisEvent>& events,
    const VesselTrack& track,
    const ProtectedArea& area,
    std::size_t start_index,
    std::size_t end_index)
{
    if (end_index > start_index) {
        events.push_back(make_low_speed_inside_protected_area_event(track, area, start_index, end_index));
    }
}

void detect_low_speed_inside_protected_area_clusters(
    const VesselTrack& track,
    const ProtectedArea& area,
    const FeatureExtractionConfig& config,
    std::vector<AnalysisEvent>& events)
{
    const auto& points = track.points();
    std::size_t cluster_start = 0;
    bool in_cluster = false;

    for (std::size_t index = 0; index < points.size(); ++index) {
        if (point_inside_area(points[index], area) && is_low_speed_point(points[index], config)) {
            if (!in_cluster) {
                cluster_start = index;
                in_cluster = true;
            }
            continue;
        }

        if (in_cluster) {
            append_low_speed_inside_protected_area_cluster_if_detected(
                events,
                track,
                area,
                cluster_start,
                index - 1);
            in_cluster = false;
        }
    }

    if (in_cluster) {
        append_low_speed_inside_protected_area_cluster_if_detected(
            events,
            track,
            area,
            cluster_start,
            points.size() - 1);
    }
}

void detect_ais_gap_near_protected_area_events(
    const VesselTrack& track,
    const ProtectedArea& area,
    const AnalysisConfig& config,
    const std::vector<AnalysisEvent>& detected_events,
    std::vector<AnalysisEvent>& events)
{
    const auto& points = track.points();
    for (const auto& event : detected_events) {
        if (event.event_type != AnalysisEventType::AISGap || event.start_point_index >= points.size() ||
            event.end_point_index >= points.size() || !event.gap_hours) {
            continue;
        }

        if (point_inside_or_near_area(points[event.start_point_index], area, config.protected_area) ||
            point_inside_or_near_area(points[event.end_point_index], area, config.protected_area)) {
            events.push_back(
                make_ais_gap_near_protected_area_event(
                    track,
                    area,
                    event.start_point_index,
                    event.end_point_index,
                    *event.gap_hours,
                    config.risk_scoring));
        }
    }
}

void detect_protected_area_events(
    const VesselTrack& track,
    const std::vector<ProtectedArea>& protected_areas,
    const AnalysisConfig& config,
    const std::vector<AnalysisEvent>& base_events,
    std::vector<AnalysisEvent>& events)
{
    for (const auto& area : protected_areas) {
        detect_protected_area_entries(track, area, events);
        detect_protected_area_near_boundary_clusters(track, area, config.protected_area, events);
        detect_low_speed_inside_protected_area_clusters(track, area, config.feature_extraction, events);
        detect_ais_gap_near_protected_area_events(track, area, config, base_events, events);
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

std::vector<AnalysisEvent> EventDetector::detect_events(
    const VesselTrack& track,
    const std::vector<ProtectedArea>& protected_areas) const
{
    auto events = detect_events(track);
    if (track.empty() || protected_areas.empty()) {
        return events;
    }

    const auto base_events = events;
    detect_protected_area_events(track, protected_areas, config_, base_events, events);
    return events;
}

std::vector<AnalysisEvent> detect_analysis_events(const VesselTrack& track, const AnalysisConfig& config)
{
    return EventDetector{config}.detect_events(track);
}

std::vector<AnalysisEvent> detect_analysis_events(
    const VesselTrack& track,
    const AnalysisConfig& config,
    const std::vector<ProtectedArea>& protected_areas)
{
    return EventDetector{config}.detect_events(track, protected_areas);
}

} // namespace oceanwatchai
