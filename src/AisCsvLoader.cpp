#include "oceanwatchai/AisCsvLoader.hpp"

#include "oceanwatchai/GeospatialUtils.hpp"

#include <array>
#include <charconv>
#include <cmath>
#include <fstream>
#include <initializer_list>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_set>
#include <unordered_map>
#include <utility>
#include <vector>

namespace oceanwatchai {
namespace {

constexpr std::array<std::string_view, 6> kRequiredColumns{
    "vessel_id",
    "timestamp",
    "latitude",
    "longitude",
    "speed_knots",
    "course_deg",
};

constexpr double kUnrealisticSpeedWarningKnots = 80.0;

[[nodiscard]] std::string trim(std::string_view value)
{
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) {
        return {};
    }

    const auto last = value.find_last_not_of(" \t\r\n");
    return std::string{value.substr(first, last - first + 1)};
}

[[nodiscard]] std::string line_error(std::size_t line_number, std::string_view message)
{
    std::ostringstream output;
    output << "Line " << line_number << ": " << message;
    return output.str();
}

[[nodiscard]] std::vector<std::string> parse_csv_line(std::string_view line, std::size_t line_number)
{
    std::vector<std::string> fields;
    std::string field;
    bool in_quotes = false;

    for (std::size_t index = 0; index < line.size(); ++index) {
        const char ch = line[index];

        if (in_quotes) {
            if (ch == '"') {
                if ((index + 1) < line.size() && line[index + 1] == '"') {
                    field.push_back('"');
                    ++index;
                } else {
                    in_quotes = false;
                }
            } else {
                field.push_back(ch);
            }
            continue;
        }

        if (ch == ',') {
            fields.push_back(trim(field));
            field.clear();
        } else if (ch == '"') {
            if (!trim(field).empty()) {
                throw CsvLoadError{
                    line_error(line_number, "unexpected quote inside unquoted field"),
                    "ais_malformed_row",
                    "malformed_ais_row"};
            }
            in_quotes = true;
        } else {
            field.push_back(ch);
        }
    }

    if (in_quotes) {
        throw CsvLoadError{
            line_error(line_number, "unterminated quoted field"),
            "ais_malformed_row",
            "malformed_ais_row"};
    }

    fields.push_back(trim(field));
    return fields;
}

[[nodiscard]] std::unordered_map<std::string, std::size_t> build_header_index(
    const std::vector<std::string>& headers,
    std::size_t line_number)
{
    std::unordered_map<std::string, std::size_t> index_by_name;
    index_by_name.reserve(headers.size());

    for (std::size_t index = 0; index < headers.size(); ++index) {
        if (headers[index].empty()) {
            throw CsvLoadError{line_error(line_number, "empty column name in header")};
        }

        const auto insert_result = index_by_name.emplace(headers[index], index);
        if (!insert_result.second) {
            throw CsvLoadError{line_error(line_number, "duplicate column in header: " + headers[index])};
        }
    }

    for (const auto required_column : kRequiredColumns) {
        if (!index_by_name.contains(std::string{required_column})) {
            throw CsvLoadError{line_error(line_number, "missing required column: " + std::string{required_column})};
        }
    }

    return index_by_name;
}

[[nodiscard]] double parse_double(
    const std::string& value,
    std::string_view column_name,
    std::size_t line_number)
{
    const auto trimmed = trim(value);
    if (trimmed.empty()) {
        throw CsvLoadError{
            line_error(line_number, "empty numeric field: " + std::string{column_name}),
            "ais_missing_required_field",
            "missing_required_field"};
    }

    double result = 0.0;
    const auto* begin = trimmed.data();
    const auto* end = begin + trimmed.size();
    const auto [next, error] = std::from_chars(begin, end, result);

    if (error != std::errc{} || next != end || !std::isfinite(result)) {
        throw CsvLoadError{
            line_error(line_number, "invalid numeric field: " + std::string{column_name}),
            "ais_invalid_numeric_value",
            "invalid_numeric_value"};
    }

    return result;
}

void require_range(
    double value,
    double min_value,
    double max_value,
    std::string_view column_name,
    std::size_t line_number,
    std::string code,
    std::string warning_type)
{
    if (value < min_value || value > max_value) {
        std::ostringstream message;
        message << column_name << " outside expected range [" << min_value << ", " << max_value << "]";
        throw CsvLoadError{line_error(line_number, message.str()), std::move(code), std::move(warning_type)};
    }
}

[[nodiscard]] const std::string& field_for(
    const std::vector<std::string>& fields,
    const std::unordered_map<std::string, std::size_t>& header_index,
    std::string_view column_name)
{
    return fields.at(header_index.at(std::string{column_name}));
}

[[nodiscard]] std::optional<std::string> optional_field_for_any(
    const std::vector<std::string>& fields,
    const std::unordered_map<std::string, std::size_t>& header_index,
    std::initializer_list<std::string_view> column_names)
{
    for (const auto column_name : column_names) {
        const auto iterator = header_index.find(std::string{column_name});
        if (iterator == header_index.end() || iterator->second >= fields.size()) {
            continue;
        }

        auto value = trim(fields[iterator->second]);
        if (!value.empty()) {
            return value;
        }
    }

    return std::nullopt;
}

[[nodiscard]] std::optional<double> parse_optional_double(
    const std::vector<std::string>& fields,
    const std::unordered_map<std::string, std::size_t>& header_index,
    std::initializer_list<std::string_view> column_names,
    std::size_t line_number)
{
    for (const auto column_name : column_names) {
        const auto iterator = header_index.find(std::string{column_name});
        if (iterator == header_index.end() || iterator->second >= fields.size()) {
            continue;
        }

        const auto value = trim(fields[iterator->second]);
        if (value.empty()) {
            continue;
        }

        return parse_double(value, column_name, line_number);
    }

    return std::nullopt;
}

[[nodiscard]] AISPoint parse_point(
    const std::vector<std::string>& fields,
    const std::unordered_map<std::string, std::size_t>& header_index,
    std::size_t line_number)
{
    AISPoint point{
        .vessel_id = field_for(fields, header_index, "vessel_id"),
        .timestamp = field_for(fields, header_index, "timestamp"),
        .latitude = parse_double(field_for(fields, header_index, "latitude"), "latitude", line_number),
        .longitude = parse_double(field_for(fields, header_index, "longitude"), "longitude", line_number),
        .speed_knots = parse_double(field_for(fields, header_index, "speed_knots"), "speed_knots", line_number),
        .course_deg = parse_double(field_for(fields, header_index, "course_deg"), "course_deg", line_number),
        .mmsi = optional_field_for_any(fields, header_index, {"mmsi"}),
        .imo = optional_field_for_any(fields, header_index, {"imo"}),
        .vessel_name = optional_field_for_any(fields, header_index, {"vessel_name", "name"}),
        .vessel_type = optional_field_for_any(fields, header_index, {"vessel_type", "ship_type"}),
        .flag_state = optional_field_for_any(fields, header_index, {"flag_state", "flag"}),
        .heading_deg = parse_optional_double(fields, header_index, {"heading_deg", "heading"}, line_number),
        .destination = optional_field_for_any(fields, header_index, {"destination"}),
        .navigational_status =
            optional_field_for_any(fields, header_index, {"navigational_status", "nav_status"}),
    };

    if (point.vessel_id.empty()) {
        throw CsvLoadError{
            line_error(line_number, "vessel_id is required"),
            "ais_missing_required_field",
            "missing_required_field"};
    }

    if (point.timestamp.empty()) {
        throw CsvLoadError{
            line_error(line_number, "timestamp is required"),
            "ais_missing_required_field",
            "missing_required_field"};
    }

    require_range(point.latitude, -90.0, 90.0, "latitude", line_number, "ais_invalid_coordinate", "invalid_coordinate");
    require_range(
        point.longitude,
        -180.0,
        180.0,
        "longitude",
        line_number,
        "ais_invalid_coordinate",
        "invalid_coordinate");
    require_range(
        point.speed_knots,
        0.0,
        std::numeric_limits<double>::max(),
        "speed_knots",
        line_number,
        "ais_invalid_numeric_value",
        "invalid_numeric_value");
    require_range(
        point.course_deg,
        0.0,
        360.0,
        "course_deg",
        line_number,
        "ais_invalid_numeric_value",
        "invalid_numeric_value");
    if (point.heading_deg && (*point.heading_deg < 0.0 || (*point.heading_deg > 360.0 && *point.heading_deg != 511.0))) {
        throw CsvLoadError{
            line_error(line_number, "heading_deg outside expected range [0, 360] or AIS unknown value 511"),
            "ais_invalid_numeric_value",
            "invalid_numeric_value"};
    }

    try {
        (void)time_difference_hours(point.timestamp, point.timestamp);
    } catch (const std::exception& error) {
        throw CsvLoadError{
            line_error(line_number, std::string{"invalid timestamp: "} + error.what()),
            "ais_invalid_timestamp",
            "invalid_timestamp"};
    }

    return point;
}

void add_warning(
    std::vector<CsvWarning>& warnings,
    std::string code,
    std::string warning_type,
    std::size_t line_number,
    std::optional<std::string> vessel_id,
    std::string message,
    std::string raw_line)
{
    warnings.push_back(CsvWarning{
        .code = std::move(code),
        .warning_type = std::move(warning_type),
        .severity = "warning",
        .row_number = line_number,
        .vessel_id = std::move(vessel_id),
        .message = std::move(message),
        .raw_line = std::move(raw_line),
    });
}

void add_row_error_warning(
    std::vector<CsvWarning>& warnings,
    const CsvLoadError& error,
    std::size_t line_number,
    std::optional<std::string> vessel_id,
    const std::string& raw_line)
{
    add_warning(
        warnings,
        error.code(),
        error.warning_type(),
        line_number,
        std::move(vessel_id),
        error.what(),
        raw_line);
}

[[nodiscard]] std::optional<std::string> optional_vessel_id(
    const std::vector<std::string>& fields,
    const std::unordered_map<std::string, std::size_t>& header_index)
{
    const auto iterator = header_index.find("vessel_id");
    if (iterator == header_index.end() || iterator->second >= fields.size()) {
        return std::nullopt;
    }

    const auto value = trim(fields[iterator->second]);
    if (value.empty()) {
        return std::nullopt;
    }

    return value;
}

[[nodiscard]] std::vector<VesselTrack> to_sorted_tracks(std::map<std::string, VesselTrack>& grouped_tracks)
{
    std::vector<VesselTrack> tracks;
    tracks.reserve(grouped_tracks.size());

    for (auto& entry : grouped_tracks) {
        auto& track = entry.second;
        track.sort_by_timestamp();
        tracks.push_back(std::move(track));
    }

    return tracks;
}

} // namespace

std::size_t AisCsvLoadResult::point_count() const noexcept
{
    return std::accumulate(
        tracks.begin(),
        tracks.end(),
        std::size_t{0},
        [](std::size_t total, const VesselTrack& track) {
            return total + track.size();
        });
}

const VesselTrack* AisCsvLoadResult::find_track(std::string_view vessel_id) const noexcept
{
    for (const auto& track : tracks) {
        const auto track_id = std::string_view{track.vessel_id().data(), track.vessel_id().size()};
        if (track_id == vessel_id) {
            return &track;
        }
    }

    return nullptr;
}

AisCsvLoadResult load_ais_csv(std::istream& input)
{
    std::string line;
    std::size_t line_number = 0;
    std::vector<std::string> headers;

    while (std::getline(input, line)) {
        ++line_number;
        if (!trim(line).empty()) {
            headers = parse_csv_line(line, line_number);
            break;
        }
    }

    if (headers.empty()) {
        throw CsvLoadError{"CSV input is empty"};
    }

    const auto header_index = build_header_index(headers, line_number);
    std::map<std::string, VesselTrack> grouped_tracks;
    std::unordered_map<std::string, std::string> last_timestamp_by_vessel;
    std::unordered_map<std::string, std::unordered_set<std::string>> timestamps_by_vessel;
    AisCsvLoadResult result;

    while (std::getline(input, line)) {
        ++line_number;
        if (trim(line).empty()) {
            continue;
        }

        ++result.total_rows_read;
        std::optional<std::string> vessel_id;

        try {
            const auto fields = parse_csv_line(line, line_number);
            vessel_id = optional_vessel_id(fields, header_index);
            if (fields.size() != headers.size()) {
                std::ostringstream message;
                message << "expected " << headers.size() << " fields but found " << fields.size();
                throw CsvLoadError{
                    line_error(line_number, message.str()),
                    "ais_malformed_row",
                    "malformed_ais_row"};
            }

            auto point = parse_point(fields, header_index, line_number);

            auto& seen_timestamps = timestamps_by_vessel[point.vessel_id];
            if (seen_timestamps.contains(point.timestamp)) {
                add_warning(
                    result.warnings,
                    "ais_duplicate_timestamp",
                    "duplicate_timestamp",
                    line_number,
                    point.vessel_id,
                    line_error(line_number, "duplicate timestamp for vessel_id " + point.vessel_id),
                    line);
            }
            seen_timestamps.insert(point.timestamp);

            auto& last_timestamp = last_timestamp_by_vessel[point.vessel_id];
            if (!last_timestamp.empty() && point.timestamp < last_timestamp) {
                add_warning(
                    result.warnings,
                    "ais_non_monotonic_timestamp",
                    "non_monotonic_timestamp",
                    line_number,
                    point.vessel_id,
                    line_error(line_number, "timestamp is earlier than a previous row for vessel_id " + point.vessel_id),
                    line);
            }
            last_timestamp = point.timestamp;

            if (point.speed_knots > kUnrealisticSpeedWarningKnots) {
                add_warning(
                    result.warnings,
                    "ais_unrealistic_speed",
                    "unrealistic_speed",
                    line_number,
                    point.vessel_id,
                    line_error(line_number, "speed_knots is unusually high for AIS vessel data"),
                    line);
            }

            const auto track_vessel_id = point.vessel_id;
            auto insert_result = grouped_tracks.try_emplace(track_vessel_id, track_vessel_id);
            insert_result.first->second.add_point(std::move(point));
        } catch (const CsvLoadError& error) {
            ++result.skipped_row_count;
            add_row_error_warning(result.warnings, error, line_number, std::move(vessel_id), line);
        }
    }

    result.tracks = to_sorted_tracks(grouped_tracks);
    return result;
}

AisCsvLoadResult load_ais_csv(const std::filesystem::path& file_path)
{
    std::ifstream input{file_path};
    if (!input) {
        throw CsvLoadError{"Unable to open AIS CSV file: " + file_path.string()};
    }

    return load_ais_csv(input);
}

} // namespace oceanwatchai
