#pragma once

#include "oceanwatchai/VesselTrack.hpp"

#include <cstddef>
#include <filesystem>
#include <iosfwd>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oceanwatchai {

class CsvLoadError final : public std::runtime_error {
public:
    explicit CsvLoadError(
        std::string message,
        std::string code = "csv_load_error",
        std::string warning_type = "input_data_error")
        : std::runtime_error{message}
        , code_{std::move(code)}
        , warning_type_{std::move(warning_type)}
    {
    }

    [[nodiscard]] const std::string& code() const noexcept
    {
        return code_;
    }

    [[nodiscard]] const std::string& warning_type() const noexcept
    {
        return warning_type_;
    }

private:
    std::string code_;
    std::string warning_type_;
};

struct DataWarning {
    std::string code;
    std::string warning_type;
    std::string severity;
    std::optional<std::size_t> row_number;
    std::optional<std::string> vessel_id;
    std::string message;
    std::optional<std::string> raw_line;
};

using CsvWarning = DataWarning;

struct AisCsvLoadResult {
    std::vector<VesselTrack> tracks;
    std::vector<CsvWarning> warnings;
    std::size_t total_rows_read{};
    std::size_t skipped_row_count{};

    [[nodiscard]] std::size_t point_count() const noexcept;
    [[nodiscard]] const VesselTrack* find_track(std::string_view vessel_id) const noexcept;
};

// Loads AIS observations from CSV, grouping valid rows by vessel_id.
//
// Required-header errors are fatal and throw CsvLoadError. Malformed data rows
// are skipped and returned as CsvWarning entries so a partially useful file can
// still be analysed.
AisCsvLoadResult load_ais_csv(std::istream& input);
AisCsvLoadResult load_ais_csv(const std::filesystem::path& file_path);

} // namespace oceanwatchai
