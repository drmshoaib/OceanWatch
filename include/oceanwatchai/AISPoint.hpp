#pragma once

#include <optional>
#include <string>

namespace oceanwatchai {

// A single AIS observation as reported by a vessel at a point in time.
// Timestamps are expected to use an ISO-8601 sortable representation.
struct AISPoint {
    std::string vessel_id;
    std::string timestamp;
    double latitude{};
    double longitude{};
    double speed_knots{};
    double course_deg{};
    std::optional<std::string> mmsi;
    std::optional<std::string> imo;
    std::optional<std::string> vessel_name;
    std::optional<std::string> vessel_type;
    std::optional<std::string> flag_state;
    std::optional<double> heading_deg;
    std::optional<std::string> destination;
    std::optional<std::string> navigational_status;
};

} // namespace oceanwatchai
