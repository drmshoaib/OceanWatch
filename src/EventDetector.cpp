#include "oceanwatchai/EventDetector.hpp"

#include "oceanwatchai/GeospatialUtils.hpp"

#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace oceanwatchai {
namespace {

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

[[nodiscard]] std::string format_hours(double hours)
{
    std::ostringstream output;
    output << std::fixed << std::setprecision(1) << hours;
    return output.str();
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

    return events;
}

std::vector<AnalysisEvent> detect_analysis_events(const VesselTrack& track, const AnalysisConfig& config)
{
    return EventDetector{config}.detect_events(track);
}

} // namespace oceanwatchai
