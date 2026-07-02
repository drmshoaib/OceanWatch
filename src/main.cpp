#include "oceanwatchai/AisCsvLoader.hpp"
#include "oceanwatchai/AnalysisConfig.hpp"
#include "oceanwatchai/EventDetector.hpp"
#include "oceanwatchai/FeatureExtractor.hpp"
#include "oceanwatchai/GeoJsonWriter.hpp"
#include "oceanwatchai/JsonReportWriter.hpp"
#include "oceanwatchai/ProtectedAreaGeoJsonLoader.hpp"
#include "oceanwatchai/ProtectedAreaProximity.hpp"
#include "oceanwatchai/ReportWriter.hpp"
#include "oceanwatchai/RiskScoringEngine.hpp"
#include "oceanwatchai/RunMetadata.hpp"
#include "oceanwatchai/Version.hpp"

#include <cstdlib>
#include <algorithm>
#include <cctype>
#include <exception>
#include <filesystem>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

class CliArgumentError final : public std::invalid_argument {
public:
    using std::invalid_argument::invalid_argument;
};

enum class ExitCode : int {
    Success = 0,
    GeneralRuntimeError = 1,
    InvalidCommandLineArguments = 2,
    InputDataOrConfigError = 3,
    OutputWriteError = 4,
};

struct CliOptions {
    bool show_help{};
    bool show_version{};
    bool fail_on_warnings{};
    std::filesystem::path ais_path;
    std::optional<std::string> run_id;
    std::optional<std::filesystem::path> config_path;
    std::optional<std::filesystem::path> protected_areas_path;
    std::optional<std::filesystem::path> csv_output_path;
    std::optional<std::filesystem::path> geojson_output_path;
    std::optional<std::filesystem::path> json_output_path;
    std::optional<std::filesystem::path> markdown_output_path;
    std::vector<std::string> command_line_arguments;
};

[[nodiscard]] std::string usage_text()
{
    return R"(OceanWatchAI - AIS vessel trajectory risk analysis

Usage:
  OceanWatchAI --ais <ais.csv> [options]

Required:
  --ais <path>                 AIS CSV file with vessel trajectory points.

Optional:
  --protected-areas <path>     Optional protected-area CSV, GeoJSON, or JSON file.
  --config <path>              Optional JSON analysis config file.
  --run-id <id>                Optional run identifier for reproducible metadata.
  --csv-output <path>          Preferred CSV report output path.
  --output <path>              Legacy CSV alias retained for compatibility.
  --markdown-output <path>     Markdown report output path.
  --text-output <path>         Legacy Markdown alias retained for compatibility.
  --json-output <path>         Structured JSON report output path.
  --geojson-output <path>      GeoJSON vessel-track output path.
  --fail-on-warnings           Exit with an error if recoverable warnings are found.
  --version                    Show version information and exit.
  -h, --help                   Show this help text and exit.

Examples:
  OceanWatchAI --ais data/sample/sample_ais.csv --protected-areas data/sample/protected_areas.csv --config configs/default_config.json --csv-output reports/risk_report.csv --markdown-output reports/risk_report.md --json-output reports/risk_report.json --geojson-output reports/tracks.geojson
)";
}

[[nodiscard]] bool is_option(std::string_view value)
{
    return value.starts_with("-");
}

[[nodiscard]] std::filesystem::path require_value(int& index, int argc, char* argv[], std::string_view option_name)
{
    if ((index + 1) >= argc || is_option(argv[index + 1])) {
        throw CliArgumentError{"Missing value for option " + std::string{option_name}};
    }

    ++index;
    return std::filesystem::path{argv[index]};
}

void set_csv_output_path(CliOptions& options, std::filesystem::path output_path)
{
    if (options.csv_output_path) {
        throw CliArgumentError{
            "Only one CSV output path should be supplied; use --csv-output or legacy --output, not both"};
    }

    options.csv_output_path = std::move(output_path);
}

void set_markdown_output_path(CliOptions& options, std::filesystem::path output_path)
{
    if (options.markdown_output_path) {
        throw CliArgumentError{
            "Only one Markdown output path should be supplied; use --markdown-output or legacy --text-output, not both"};
    }

    options.markdown_output_path = std::move(output_path);
}

[[nodiscard]] CliOptions parse_args(int argc, char* argv[])
{
    CliOptions options;
    options.command_line_arguments.reserve(static_cast<std::size_t>(argc));
    for (int index = 0; index < argc; ++index) {
        options.command_line_arguments.emplace_back(argv[index]);
    }

    if (argc == 1) {
        options.show_help = true;
        return options;
    }

    for (int index = 1; index < argc; ++index) {
        const auto arg = std::string_view{argv[index]};

        if (arg == "-h" || arg == "--help") {
            options.show_help = true;
        } else if (arg == "--version") {
            options.show_version = true;
        } else if (arg == "--fail-on-warnings") {
            options.fail_on_warnings = true;
        } else if (arg == "--ais") {
            options.ais_path = require_value(index, argc, argv, arg);
        } else if (arg == "--run-id") {
            options.run_id = require_value(index, argc, argv, arg).string();
        } else if (arg == "--config") {
            options.config_path = require_value(index, argc, argv, arg);
        } else if (arg == "--protected-areas") {
            options.protected_areas_path = require_value(index, argc, argv, arg);
        } else if (arg == "--csv-output") {
            set_csv_output_path(options, require_value(index, argc, argv, arg));
        } else if (arg == "--output") {
            set_csv_output_path(options, require_value(index, argc, argv, arg));
        } else if (arg == "--geojson-output") {
            options.geojson_output_path = require_value(index, argc, argv, arg);
        } else if (arg == "--json-output") {
            options.json_output_path = require_value(index, argc, argv, arg);
        } else if (arg == "--markdown-output") {
            set_markdown_output_path(options, require_value(index, argc, argv, arg));
        } else if (arg == "--text-output") {
            set_markdown_output_path(options, require_value(index, argc, argv, arg));
        } else {
            throw CliArgumentError{"Unknown argument: " + std::string{arg}};
        }
    }

    if (!options.show_help && !options.show_version) {
        if (options.ais_path.empty()) {
            throw CliArgumentError{"Missing required option --ais"};
        }
    }

    return options;
}

[[nodiscard]] std::filesystem::path default_markdown_report_path(const std::filesystem::path& csv_output_path)
{
    auto markdown_path = csv_output_path;
    markdown_path.replace_extension(".md");
    return markdown_path;
}

[[nodiscard]] std::string lower_extension(const std::filesystem::path& path)
{
    auto extension = path.extension().string();
    std::ranges::transform(extension, extension.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return extension;
}

[[nodiscard]] std::vector<oceanwatchai::ProtectedArea> load_protected_areas(
    const std::filesystem::path& protected_areas_path)
{
    const auto extension = lower_extension(protected_areas_path);
    if (extension == ".csv") {
        return oceanwatchai::load_protected_areas_csv(protected_areas_path);
    }
    if (extension == ".geojson" || extension == ".json") {
        return oceanwatchai::load_protected_areas_geojson(protected_areas_path);
    }

    throw oceanwatchai::ProtectedAreaGeoJsonError{
        "Unsupported protected-area file extension '" + extension +
        "'. Expected .csv, .geojson, or .json"};
}

[[nodiscard]] std::vector<oceanwatchai::VesselAnalysisReport> analyse_vessels(
    const std::vector<oceanwatchai::VesselTrack>& tracks,
    const std::vector<oceanwatchai::ProtectedArea>& protected_areas,
    bool analyse_protected_areas,
    const oceanwatchai::AnalysisConfig& config)
{
    const oceanwatchai::FeatureExtractor feature_extractor{config.feature_extraction};
    const oceanwatchai::RiskScoringEngine risk_scoring_engine{config.risk_scoring, config.risk_bands};
    const oceanwatchai::ProtectedAreaProximityAnalyzer protected_area_analyzer{
        config.protected_area.near_buffer_km,
        config.protected_area.loitering_time_threshold_hours,
    };
    const oceanwatchai::EventDetector event_detector{config};

    std::vector<oceanwatchai::VesselAnalysisReport> reports;
    reports.reserve(tracks.size());

    for (const auto& track : tracks) {
        auto features = feature_extractor.extract(track);
        auto risk_score = risk_scoring_engine.score(features);

        std::optional<oceanwatchai::ProtectedAreaProximityResult> protected_area_result;
        if (analyse_protected_areas) {
            protected_area_result = protected_area_analyzer.analyze_track(track, protected_areas);
        }
        auto events = analyse_protected_areas
                          ? event_detector.detect_events(track, protected_areas)
                          : event_detector.detect_events(track);

        reports.push_back(oceanwatchai::VesselAnalysisReport{
            .features = std::move(features),
            .risk_score = std::move(risk_score),
            .protected_area_result = std::move(protected_area_result),
            .events = std::move(events),
        });
    }

    return reports;
}

void print_warning(const oceanwatchai::CsvWarning& warning)
{
    std::cerr << "warning";
    if (!warning.code.empty()) {
        std::cerr << " [" << warning.code << ']';
    }
    if (warning.row_number) {
        std::cerr << " row " << *warning.row_number;
    }
    if (warning.vessel_id) {
        std::cerr << " vessel " << *warning.vessel_id;
    }
    std::cerr << ": " << warning.message << '\n';
}

void print_error(const std::exception& error)
{
    std::cerr << "error: " << error.what() << "\n\n";
    std::cerr << "Run 'OceanWatchAI.exe --help' for usage.\n";
}

} // namespace

int main(int argc, char* argv[])
{
    try {
        const auto options = parse_args(argc, argv);
        if (options.show_help) {
            std::cout << usage_text();
            return EXIT_SUCCESS;
        }
        if (options.show_version) {
            std::cout << "OceanWatchAI " << oceanwatchai::OCEANWATCHAI_VERSION << '\n';
            return EXIT_SUCCESS;
        }

        const auto config = options.config_path
                                ? oceanwatchai::load_analysis_config_json(*options.config_path)
                                : oceanwatchai::default_analysis_config();
        const auto ais_data = oceanwatchai::load_ais_csv(options.ais_path);
        for (const auto& warning : ais_data.warnings) {
            print_warning(warning);
        }

        if (options.fail_on_warnings && !ais_data.warnings.empty()) {
            throw oceanwatchai::CsvLoadError{
                "AIS input produced warnings and --fail-on-warnings is set",
                "ais_warnings_present",
                "fail_on_warnings"};
        }

        std::vector<oceanwatchai::ProtectedArea> protected_areas;
        if (options.protected_areas_path) {
            protected_areas = load_protected_areas(*options.protected_areas_path);
        }

        const auto reports =
            analyse_vessels(ais_data.tracks, protected_areas, options.protected_areas_path.has_value(), config);
        std::optional<std::filesystem::path> markdown_report_path = options.markdown_output_path;
        if (!markdown_report_path && options.csv_output_path) {
            markdown_report_path = default_markdown_report_path(*options.csv_output_path);
        }
        const auto valid_rows = ais_data.point_count();
        const auto run_metadata = oceanwatchai::make_run_metadata(oceanwatchai::RunMetadataInput{
            .run_id = options.run_id,
            .command_line_arguments = options.command_line_arguments,
            .ais_input_file = options.ais_path,
            .protected_areas_file = options.protected_areas_path,
            .config_file = options.config_path,
            .total_rows_read = ais_data.total_rows_read,
            .valid_rows = valid_rows,
            .skipped_rows = ais_data.skipped_row_count,
            .vessel_count = reports.size(),
            .protected_area_count = protected_areas.size(),
            .warning_count = ais_data.warnings.size(),
            .error_count = 0,
        });

        const oceanwatchai::ReportMetadata metadata{
            .ais_path = options.ais_path,
            .protected_areas_path = options.protected_areas_path,
            .ais_point_count = ais_data.point_count(),
            .ais_warning_count = ais_data.warnings.size(),
            .protected_area_count = protected_areas.size(),
            .protected_area_config = config.protected_area,
            .run_metadata = run_metadata,
        };

        if (options.csv_output_path) {
            oceanwatchai::write_csv_report(*options.csv_output_path, reports, config.protected_area);
        }
        if (markdown_report_path) {
            oceanwatchai::write_markdown_report(*markdown_report_path, metadata, reports);
        }
        if (options.json_output_path) {
            oceanwatchai::write_json_report(
                *options.json_output_path,
                run_metadata,
                config,
                ais_data.tracks,
                reports,
                ais_data.warnings);
        }
        if (options.geojson_output_path) {
            oceanwatchai::write_geojson_report(*options.geojson_output_path, ais_data.tracks, reports);
        }

        std::cout << "Analysed " << reports.size() << " vessels from " << ais_data.point_count() << " AIS points.\n";
        if (options.csv_output_path) {
            std::cout << "CSV report: " << options.csv_output_path->string() << '\n';
        }
        if (markdown_report_path) {
            std::cout << "Markdown report: " << markdown_report_path->string() << '\n';
        }
        if (options.json_output_path) {
            std::cout << "JSON report: " << options.json_output_path->string() << '\n';
        }
        if (options.geojson_output_path) {
            std::cout << "GeoJSON report: " << options.geojson_output_path->string() << '\n';
        }
    } catch (const CliArgumentError& error) {
        print_error(error);
        return static_cast<int>(ExitCode::InvalidCommandLineArguments);
    } catch (const oceanwatchai::AnalysisConfigError& error) {
        print_error(error);
        return static_cast<int>(ExitCode::InputDataOrConfigError);
    } catch (const oceanwatchai::CsvLoadError& error) {
        print_error(error);
        return static_cast<int>(ExitCode::InputDataOrConfigError);
    } catch (const oceanwatchai::ProtectedAreaCsvError& error) {
        print_error(error);
        return static_cast<int>(ExitCode::InputDataOrConfigError);
    } catch (const oceanwatchai::ProtectedAreaGeoJsonError& error) {
        print_error(error);
        return static_cast<int>(ExitCode::InputDataOrConfigError);
    } catch (const oceanwatchai::OutputWriteError& error) {
        print_error(error);
        return static_cast<int>(ExitCode::OutputWriteError);
    } catch (const std::exception& error) {
        print_error(error);
        return static_cast<int>(ExitCode::GeneralRuntimeError);
    }

    return static_cast<int>(ExitCode::Success);
}
