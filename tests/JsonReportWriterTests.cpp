#include "oceanwatchai/JsonReportWriter.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace {

std::string read_file(const std::filesystem::path& path)
{
    std::ifstream input{path};
    return std::string{
        std::istreambuf_iterator<char>{input},
        std::istreambuf_iterator<char>{},
    };
}

oceanwatchai::VesselTrack make_track()
{
    oceanwatchai::VesselTrack track{"FV-JSON-001"};
    track.add_point(oceanwatchai::AISPoint{
        .vessel_id = "FV-JSON-001",
        .timestamp = "2026-06-16T05:00:00Z",
        .latitude = 51.5120,
        .longitude = 1.4220,
        .speed_knots = 8.4,
        .course_deg = 145.0,
    });
    track.add_point(oceanwatchai::AISPoint{
        .vessel_id = "FV-JSON-001",
        .timestamp = "2026-06-16T06:00:00Z",
        .latitude = 51.5000,
        .longitude = 1.4500,
        .speed_knots = 7.8,
        .course_deg = 150.0,
    });
    return track;
}

oceanwatchai::VesselAnalysisReport make_report()
{
    oceanwatchai::TrackFeatures features{
        .vessel_id = "FV-JSON-001",
        .total_distance_km = 12.5,
        .duration_hours = 1.0,
        .mean_speed_knots = 8.1,
        .max_speed_knots = 8.4,
        .fraction_low_speed = 0.25,
        .fraction_high_turning = 0.5,
        .mean_turning_angle = 30.0,
        .max_time_gap_hours = 1.0,
        .number_of_ais_gaps = 1,
        .loitering_score = 0.125,
        .suspicious_manoeuvre_score = 0.4,
    };

    oceanwatchai::RiskScoreResult risk{
        .vessel_id = "FV-JSON-001",
        .total_score = 76.0,
        .risk_band = oceanwatchai::RiskBand::Critical,
        .explanations = {"high loitering score"},
        .component_scores = oceanwatchai::RiskComponentScores{
            .loitering = 25.0,
            .AIS_gap = 50.0,
            .low_speed = 20.0,
            .turning = 10.0,
            .route_anomaly = 40.0,
        },
    };

    oceanwatchai::ProtectedAreaProximityResult protected_area{
        .vessel_id = "FV-JSON-001",
        .visits = {
            oceanwatchai::ProtectedAreaVisit{
                .area_name = "JSON Reserve",
                .geometry_type = oceanwatchai::ProtectedAreaGeometryType::Polygon,
                .time_inside_hours = 1.5,
                .time_near_hours = 0.25,
                .points_inside = 2,
                .points_near = 1,
                .entered = true,
                .explanations = {"entered JSON Reserve"},
            },
        },
        .explanations = {"entered JSON Reserve"},
    };

    return oceanwatchai::VesselAnalysisReport{
        .features = std::move(features),
        .risk_score = std::move(risk),
        .protected_area_result = std::move(protected_area),
    };
}

} // namespace

TEST_CASE("JSON report writer creates structured machine-readable output")
{
    const auto output_dir = std::filesystem::temp_directory_path() / "oceanwatchai_json_report_writer_tests";
    std::filesystem::remove_all(output_dir);
    const auto json_path = output_dir / "nested" / "risk_report.json";

    auto config = oceanwatchai::default_analysis_config();
    config.feature_extraction.low_speed_max_knots = 4.5;

    const std::vector<oceanwatchai::VesselTrack> tracks{make_track()};
    const std::vector<oceanwatchai::VesselAnalysisReport> reports{make_report()};
    const std::vector<oceanwatchai::CsvWarning> warnings{
        oceanwatchai::CsvWarning{
            .code = "ais_invalid_timestamp",
            .warning_type = "invalid_timestamp",
            .severity = "warning",
            .row_number = 3,
            .vessel_id = std::string{"FV-JSON-001"},
            .message = "Line 3: invalid timestamp",
            .raw_line = std::string{"FV-JSON-001,not-a-timestamp,51.0,1.0,8.0,90.0"},
        },
    };
    const oceanwatchai::RunMetadata metadata{
        .run_id = "json-writer-test",
        .generated_at = "2026-07-02T12:00:00Z",
        .software_version = "0.1.0",
        .command_line_arguments = {"OceanWatchAI.exe", "--json-output", "risk_report.json"},
        .ais_input_file = "data/sample/sample_ais.csv",
        .config_file = std::filesystem::path{"configs/default_config.json"},
        .config_hash = std::string{"0123456789abcdef"},
        .total_rows_read = 3,
        .valid_rows = 2,
        .skipped_rows = 1,
        .vessel_count = 1,
        .protected_area_count = 1,
        .warning_count = 1,
        .error_count = 0,
    };

    oceanwatchai::write_json_report(json_path, metadata, config, tracks, reports, warnings);

    REQUIRE(std::filesystem::exists(json_path));
    const auto root = nlohmann::json::parse(read_file(json_path));

    REQUIRE(root.contains("run_metadata"));
    REQUIRE(root.contains("config"));
    REQUIRE(root.contains("vessels"));
    REQUIRE(root.contains("warnings"));
    REQUIRE(root.contains("summary"));

    CHECK(root["run_metadata"]["run_id"] == "json-writer-test");
    CHECK(root["config"]["feature_extraction"]["low_speed_max_knots"].get<double>() == Catch::Approx(4.5));
    REQUIRE(root["vessels"].is_array());
    REQUIRE(root["vessels"].size() == 1);
    CHECK(root["vessels"][0]["vessel_id"] == "FV-JSON-001");
    CHECK(root["vessels"][0]["point_count"] == 2);
    CHECK(root["vessels"][0]["risk_score"].get<double>() == Catch::Approx(76.0));
    CHECK(root["vessels"][0]["risk_band"] == "Critical");
    CHECK(root["vessels"][0]["risk_components"]["ais_gap"].get<double>() == Catch::Approx(50.0));
    CHECK(
        root["vessels"][0]["protected_area_summary"]["total_time_inside_hours"].get<double>() ==
        Catch::Approx(1.5));
    CHECK(root["vessels"][0]["protected_area_summary"]["visits"][0]["area_name"] == "JSON Reserve");
    CHECK(root["vessels"][0]["protected_area_summary"]["visits"][0]["geometry_type"] == "Polygon");

    REQUIRE(root["warnings"].is_array());
    REQUIRE(root["warnings"].size() == 1);
    CHECK(root["warnings"][0]["code"] == "ais_invalid_timestamp");
    CHECK(root["warnings"][0]["message"] == "Line 3: invalid timestamp");
    CHECK(root["warnings"][0]["row_number"] == 3);

    CHECK(root["summary"]["vessel_count"] == 1);
    CHECK(root["summary"]["warning_count"] == 1);
    CHECK(root["summary"]["highest_risk_score"].get<double>() == Catch::Approx(76.0));
    CHECK(root["summary"]["highest_risk_band"] == "Critical");

    std::filesystem::remove_all(output_dir);
}
