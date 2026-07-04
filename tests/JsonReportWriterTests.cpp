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
        .mmsi = std::string{"235123456"},
        .imo = std::string{"IMO9876543"},
        .vessel_name = std::string{"Ocean Watch"},
        .vessel_type = std::string{"Cargo"},
        .flag_state = std::string{"GBR"},
        .heading_deg = 142.0,
        .destination = std::string{"London"},
        .navigational_status = std::string{"Under way using engine"},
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

    std::vector<oceanwatchai::AnalysisEvent> events{
        oceanwatchai::AnalysisEvent{
            .event_id = "FV-JSON-001:AIS_GAP:0:1",
            .event_type = oceanwatchai::AnalysisEventType::AISGap,
            .severity = oceanwatchai::AnalysisEventSeverity::Medium,
            .vessel_id = "FV-JSON-001",
            .start_time = "2026-06-16T05:00:00Z",
            .end_time = "2026-06-16T06:00:00Z",
            .duration_hours = 1.0,
            .start_point_index = 0,
            .end_point_index = 1,
            .point_count = 2,
            .start_coordinate = oceanwatchai::GeoCoordinate{.latitude = 51.5120, .longitude = 1.4220},
            .end_coordinate = oceanwatchai::GeoCoordinate{.latitude = 51.5000, .longitude = 1.4500},
            .gap_hours = 1.0,
            .message = "AIS gap of 1.0 hours detected.",
        },
        oceanwatchai::AnalysisEvent{
            .event_id = "FV-JSON-001:PROTECTED_AREA_ENTRY:0:0:JSON Reserve",
            .event_type = oceanwatchai::AnalysisEventType::ProtectedAreaEntry,
            .severity = oceanwatchai::AnalysisEventSeverity::High,
            .vessel_id = "FV-JSON-001",
            .start_time = "2026-06-16T05:00:00Z",
            .end_time = "2026-06-16T05:00:00Z",
            .duration_hours = 0.0,
            .start_point_index = 0,
            .end_point_index = 0,
            .point_count = 1,
            .start_coordinate = oceanwatchai::GeoCoordinate{.latitude = 51.5120, .longitude = 1.4220},
            .end_coordinate = oceanwatchai::GeoCoordinate{.latitude = 51.5120, .longitude = 1.4220},
            .area_name = std::string{"JSON Reserve"},
            .area_geometry_type = oceanwatchai::ProtectedAreaGeometryType::Polygon,
            .message = "Vessel entered protected area JSON Reserve.",
        },
    };

    return oceanwatchai::VesselAnalysisReport{
        .features = std::move(features),
        .risk_score = std::move(risk),
        .protected_area_result = std::move(protected_area),
        .events = std::move(events),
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
        .model_version = "deterministic-risk-v1",
        .command_line_arguments = {"OceanWatchAI.exe", "--json-output", "risk_report.json"},
        .reproducibility_command = "OceanWatchAI.exe --json-output risk_report.json",
        .ais_input_file = "data/sample/sample_ais.csv",
        .ais_input_hash = "1111222233334444",
        .protected_areas_file = std::filesystem::path{"data/sample/protected_areas.csv"},
        .protected_areas_hash = std::string{"5555666677778888"},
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
    REQUIRE(root.contains("events"));
    REQUIRE(root.contains("warnings"));
    REQUIRE(root.contains("summary"));

    CHECK(root["run_metadata"]["run_id"] == "json-writer-test");
    CHECK(root["run_metadata"]["model_version"] == "deterministic-risk-v1");
    CHECK(root["run_metadata"]["reproducibility_command"] == "OceanWatchAI.exe --json-output risk_report.json");
    CHECK(root["run_metadata"]["ais_input_hash"] == "1111222233334444");
    CHECK(root["run_metadata"]["protected_areas_hash"] == "5555666677778888");
    CHECK(root["config"]["feature_extraction"]["low_speed_max_knots"].get<double>() == Catch::Approx(4.5));
    REQUIRE(root["vessels"].is_array());
    REQUIRE(root["vessels"].size() == 1);
    CHECK(root["vessels"][0]["vessel_id"] == "FV-JSON-001");
    CHECK(root["vessels"][0]["mmsi"] == "235123456");
    CHECK(root["vessels"][0]["imo"] == "IMO9876543");
    CHECK(root["vessels"][0]["vessel_name"] == "Ocean Watch");
    CHECK(root["vessels"][0]["vessel_type"] == "Cargo");
    CHECK(root["vessels"][0]["flag_state"] == "GBR");
    CHECK(root["vessels"][0]["heading_deg"].get<double>() == Catch::Approx(142.0));
    CHECK(root["vessels"][0]["destination"] == "London");
    CHECK(root["vessels"][0]["navigational_status"] == "Under way using engine");
    CHECK(root["vessels"][0]["point_count"] == 2);
    CHECK(root["vessels"][0]["risk_score"].get<double>() == Catch::Approx(76.0));
    CHECK(root["vessels"][0]["risk_band"] == "Critical");
    CHECK(root["vessels"][0]["risk_components"]["ais_gap"].get<double>() == Catch::Approx(50.0));
    CHECK(root["vessels"][0]["event_count"] == 2);
    REQUIRE(root["vessels"][0]["event_ids"].is_array());
    REQUIRE(root["vessels"][0]["event_ids"].size() == 2);
    CHECK(root["vessels"][0]["event_ids"][0] == "FV-JSON-001:AIS_GAP:0:1");
    CHECK(
        root["vessels"][0]["protected_area_summary"]["total_time_inside_hours"].get<double>() ==
        Catch::Approx(1.5));
    CHECK(root["vessels"][0]["protected_area_summary"]["visits"][0]["area_name"] == "JSON Reserve");
    CHECK(root["vessels"][0]["protected_area_summary"]["visits"][0]["geometry_type"] == "Polygon");

    REQUIRE(root["events"].is_array());
    REQUIRE(root["events"].size() == 2);
    CHECK(root["events"][0]["event_id"] == "FV-JSON-001:AIS_GAP:0:1");
    CHECK(root["events"][0]["event_type"] == "AIS_GAP");
    CHECK(root["events"][0]["severity"] == "Medium");
    CHECK(root["events"][0]["vessel_id"] == "FV-JSON-001");
    CHECK(root["events"][0]["start_coordinate"]["latitude"].get<double>() == Catch::Approx(51.5120));
    CHECK(root["events"][0]["end_coordinate"]["longitude"].get<double>() == Catch::Approx(1.4500));
    CHECK(root["events"][0]["gap_hours"].get<double>() == Catch::Approx(1.0));
    CHECK(root["events"][0]["area_name"].is_null());
    CHECK(root["events"][0]["area_geometry_type"].is_null());
    CHECK(root["events"][0]["mean_speed_knots"].is_null());
    CHECK(root["events"][1]["event_type"] == "PROTECTED_AREA_ENTRY");
    CHECK(root["events"][1]["area_name"] == "JSON Reserve");
    CHECK(root["events"][1]["area_geometry_type"] == "Polygon");
    CHECK(root["events"][1]["gap_hours"].is_null());

    REQUIRE(root["warnings"].is_array());
    REQUIRE(root["warnings"].size() == 1);
    CHECK(root["warnings"][0]["code"] == "ais_invalid_timestamp");
    CHECK(root["warnings"][0]["message"] == "Line 3: invalid timestamp");
    CHECK(root["warnings"][0]["row_number"] == 3);

    CHECK(root["summary"]["vessel_count"] == 1);
    CHECK(root["summary"]["total_rows_read"] == 3);
    CHECK(root["summary"]["valid_rows"] == 2);
    CHECK(root["summary"]["skipped_rows"] == 1);
    CHECK(root["summary"]["warning_count"] == 1);
    CHECK(root["summary"]["highest_risk_score"].get<double>() == Catch::Approx(76.0));
    CHECK(root["summary"]["highest_risk_band"] == "Critical");
    CHECK(root["summary"]["event_count"] == 2);

    std::filesystem::remove_all(output_dir);
}

TEST_CASE("JSON report writer emits empty event structures when no events are present")
{
    const auto output_dir = std::filesystem::temp_directory_path() / "oceanwatchai_json_report_writer_no_events_tests";
    std::filesystem::remove_all(output_dir);
    const auto json_path = output_dir / "risk_report.json";

    const std::vector<oceanwatchai::VesselTrack> tracks{make_track()};
    auto report = make_report();
    report.events.clear();
    const std::vector<oceanwatchai::VesselAnalysisReport> reports{std::move(report)};
    const std::vector<oceanwatchai::CsvWarning> warnings;
    const oceanwatchai::RunMetadata metadata{
        .run_id = "json-writer-no-events-test",
        .generated_at = "2026-07-02T12:00:00Z",
        .software_version = "0.1.0",
        .command_line_arguments = {"OceanWatchAI.exe", "--json-output", "risk_report.json"},
        .ais_input_file = "data/sample/sample_ais.csv",
        .vessel_count = 1,
    };

    oceanwatchai::write_json_report(
        json_path,
        metadata,
        oceanwatchai::default_analysis_config(),
        tracks,
        reports,
        warnings);

    const auto root = nlohmann::json::parse(read_file(json_path));
    REQUIRE(root["events"].is_array());
    CHECK(root["events"].empty());
    CHECK(root["vessels"][0]["event_count"] == 0);
    REQUIRE(root["vessels"][0]["event_ids"].is_array());
    CHECK(root["vessels"][0]["event_ids"].empty());
    CHECK(root["summary"]["event_count"] == 0);

    std::filesystem::remove_all(output_dir);
}
