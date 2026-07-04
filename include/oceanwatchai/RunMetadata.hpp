#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace oceanwatchai {

struct RunMetadata {
    std::string run_id;
    std::string generated_at;
    std::string software_version;
    std::string model_version;
    std::vector<std::string> command_line_arguments;
    std::string reproducibility_command;
    std::filesystem::path ais_input_file;
    std::string ais_input_hash;
    std::optional<std::filesystem::path> protected_areas_file;
    std::optional<std::string> protected_areas_hash;
    std::optional<std::filesystem::path> config_file;
    std::optional<std::string> config_hash;
    std::size_t total_rows_read{};
    std::size_t valid_rows{};
    std::size_t skipped_rows{};
    std::size_t vessel_count{};
    std::size_t protected_area_count{};
    std::size_t warning_count{};
    std::size_t error_count{};
};

struct RunMetadataInput {
    std::optional<std::string> run_id;
    std::vector<std::string> command_line_arguments;
    std::filesystem::path ais_input_file;
    std::optional<std::filesystem::path> protected_areas_file;
    std::optional<std::filesystem::path> config_file;
    std::size_t total_rows_read{};
    std::size_t valid_rows{};
    std::size_t skipped_rows{};
    std::size_t vessel_count{};
    std::size_t protected_area_count{};
    std::size_t warning_count{};
    std::size_t error_count{};
};

[[nodiscard]] std::string generate_run_id();
[[nodiscard]] std::string current_utc_timestamp_iso8601();
[[nodiscard]] std::string file_fnv1a64_hash(const std::filesystem::path& file_path);
[[nodiscard]] std::string config_file_fnv1a64_hash(const std::filesystem::path& file_path);
[[nodiscard]] RunMetadata make_run_metadata(const RunMetadataInput& input);

} // namespace oceanwatchai
