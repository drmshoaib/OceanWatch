#include "oceanwatchai/RunMetadata.hpp"

#include "oceanwatchai/Version.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace oceanwatchai {
namespace {

constexpr std::uint64_t kFnv1aOffsetBasis = 14695981039346656037ull;
constexpr std::uint64_t kFnv1aPrime = 1099511628211ull;

std::atomic_uint64_t g_run_id_counter{0};

[[nodiscard]] std::tm to_utc_tm(std::time_t timestamp)
{
    std::tm result{};
#if defined(_WIN32)
    gmtime_s(&result, &timestamp);
#else
    gmtime_r(&timestamp, &result);
#endif
    return result;
}

[[nodiscard]] std::string compact_utc_timestamp()
{
    const auto now = std::chrono::system_clock::now();
    const auto now_time = std::chrono::system_clock::to_time_t(now);
    const auto utc = to_utc_tm(now_time);

    std::ostringstream output;
    output << std::put_time(&utc, "%Y%m%dT%H%M%SZ");
    return output.str();
}

[[nodiscard]] std::string to_hex(std::uint64_t value)
{
    std::ostringstream output;
    output << std::hex << std::nouppercase << std::setfill('0') << std::setw(16) << value;
    return output.str();
}

void update_fnv1a(std::uint64_t& hash, std::string_view bytes)
{
    for (const auto byte : bytes) {
        hash ^= static_cast<unsigned char>(byte);
        hash *= kFnv1aPrime;
    }
}

[[nodiscard]] std::string quote_command_argument(std::string_view argument)
{
    if (argument.empty()) {
        return "\"\"";
    }

    const auto needs_quotes = argument.find_first_of(" \t\r\n\"") != std::string_view::npos;
    if (!needs_quotes) {
        return std::string{argument};
    }

    std::string quoted;
    quoted.reserve(argument.size() + 2);
    quoted.push_back('"');
    for (const auto ch : argument) {
        if (ch == '"') {
            quoted.push_back('\\');
        }
        quoted.push_back(ch);
    }
    quoted.push_back('"');
    return quoted;
}

[[nodiscard]] std::string make_reproducibility_command(const std::vector<std::string>& command_line_arguments)
{
    if (command_line_arguments.empty()) {
        return {};
    }

    std::ostringstream command;
    for (std::size_t index = 0; index < command_line_arguments.size(); ++index) {
        if (index > 0) {
            command << ' ';
        }
        command << quote_command_argument(command_line_arguments[index]);
    }
    return command.str();
}

} // namespace

std::string generate_run_id()
{
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    const auto ticks = static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(now).count());
    const auto counter = ++g_run_id_counter;

    std::uint64_t suffix = kFnv1aOffsetBasis;
    update_fnv1a(suffix, std::string_view{reinterpret_cast<const char*>(&ticks), sizeof(ticks)});
    update_fnv1a(suffix, std::string_view{reinterpret_cast<const char*>(&counter), sizeof(counter)});

    return "ow-" + compact_utc_timestamp() + "-" + to_hex(suffix);
}

std::string current_utc_timestamp_iso8601()
{
    const auto now = std::chrono::system_clock::now();
    const auto now_time = std::chrono::system_clock::to_time_t(now);
    const auto utc = to_utc_tm(now_time);

    std::ostringstream output;
    output << std::put_time(&utc, "%Y-%m-%dT%H:%M:%SZ");
    return output.str();
}

std::string file_fnv1a64_hash(const std::filesystem::path& file_path)
{
    std::ifstream input{file_path, std::ios::binary};
    if (!input) {
        throw std::runtime_error{"Unable to open input file for hashing: " + file_path.string()};
    }

    std::uint64_t hash = kFnv1aOffsetBasis;
    std::array<char, 4096> buffer{};
    while (input) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const auto bytes_read = input.gcount();
        if (bytes_read > 0) {
            update_fnv1a(hash, std::string_view{buffer.data(), static_cast<std::size_t>(bytes_read)});
        }
    }

    return to_hex(hash);
}

std::string config_file_fnv1a64_hash(const std::filesystem::path& file_path)
{
    try {
        return file_fnv1a64_hash(file_path);
    } catch (const std::runtime_error&) {
        throw std::runtime_error{"Unable to open analysis config file for hashing: " + file_path.string()};
    }
}

RunMetadata make_run_metadata(const RunMetadataInput& input)
{
    return RunMetadata{
        .run_id = input.run_id.value_or(generate_run_id()),
        .generated_at = current_utc_timestamp_iso8601(),
        .software_version = std::string{OCEANWATCHAI_VERSION},
        .model_version = std::string{OCEANWATCHAI_MODEL_VERSION},
        .command_line_arguments = input.command_line_arguments,
        .reproducibility_command = make_reproducibility_command(input.command_line_arguments),
        .ais_input_file = input.ais_input_file,
        .ais_input_hash = file_fnv1a64_hash(input.ais_input_file),
        .protected_areas_file = input.protected_areas_file,
        .protected_areas_hash =
            input.protected_areas_file ? std::make_optional(file_fnv1a64_hash(*input.protected_areas_file)) : std::nullopt,
        .config_file = input.config_file,
        .config_hash = input.config_file ? std::make_optional(config_file_fnv1a64_hash(*input.config_file)) : std::nullopt,
        .total_rows_read = input.total_rows_read,
        .valid_rows = input.valid_rows,
        .skipped_rows = input.skipped_rows,
        .vessel_count = input.vessel_count,
        .protected_area_count = input.protected_area_count,
        .warning_count = input.warning_count,
        .error_count = input.error_count,
    };
}

} // namespace oceanwatchai
