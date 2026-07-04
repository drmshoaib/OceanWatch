#include "oceanwatchai/ReportWriter.hpp"

#include <catch2/catch_test_macros.hpp>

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

oceanwatchai::VesselAnalysisReport make_report()
{
    oceanwatchai::TrackFeatures features{
        .vessel_id = "FV-REPORT-001",
        .total_distance_km = 12.5,
        .duration_hours = 2.0,
        .mean_speed_knots = 4.0,
        .max_speed_knots = 8.0,
        .fraction_low_speed = 0.5,
        .fraction_high_turning = 0.25,
        .mean_turning_angle = 30.0,
        .max_time_gap_hours = 1.0,
        .loitering_score = 0.25,
        .suspicious_manoeuvre_score = 0.4,
    };

    oceanwatchai::RiskScoreResult risk{
        .vessel_id = "FV-REPORT-001",
        .total_score = 76.0,
        .risk_band = oceanwatchai::RiskBand::Critical,
        .explanations = {"quoted \"risk\", explanation"},
        .component_scores = oceanwatchai::RiskComponentScores{
            .loitering = 25.0,
            .AIS_gap = 0.0,
            .low_speed = 50.0,
            .turning = 25.0,
            .route_anomaly = 40.0,
        },
    };

    oceanwatchai::ProtectedAreaProximityResult protected_area{
        .vessel_id = "FV-REPORT-001",
        .visits = {
            oceanwatchai::ProtectedAreaVisit{
                .area_name = "Comma, Reserve",
                .geometry_type = oceanwatchai::ProtectedAreaGeometryType::Circle,
                .time_inside_hours = 1.5,
                .time_near_hours = 0.5,
                .points_inside = 2,
                .entered = true,
                .explanations = {"entered \"Comma, Reserve\""},
            },
        },
        .explanations = {"entered \"Comma, Reserve\""},
    };

    std::vector<oceanwatchai::AnalysisEvent> events{
        oceanwatchai::AnalysisEvent{
            .event_id = "FV-REPORT-001:AIS_GAP:0:1",
            .event_type = oceanwatchai::AnalysisEventType::AISGap,
            .severity = oceanwatchai::AnalysisEventSeverity::High,
            .vessel_id = "FV-REPORT-001",
            .start_time = "2026-06-16T05:00:00Z",
            .end_time = "2026-06-16T08:00:00Z",
            .duration_hours = 3.0,
            .start_point_index = 0,
            .end_point_index = 1,
            .point_count = 2,
            .start_coordinate = oceanwatchai::GeoCoordinate{.latitude = 51.5, .longitude = 1.4},
            .end_coordinate = oceanwatchai::GeoCoordinate{.latitude = 51.6, .longitude = 1.5},
            .gap_hours = 3.0,
            .message = "AIS gap of 3.0 hours detected.",
        },
        oceanwatchai::AnalysisEvent{
            .event_id = "FV-REPORT-001:PROTECTED_AREA_ENTRY:1:1:Comma, Reserve",
            .event_type = oceanwatchai::AnalysisEventType::ProtectedAreaEntry,
            .severity = oceanwatchai::AnalysisEventSeverity::High,
            .vessel_id = "FV-REPORT-001",
            .start_time = "2026-06-16T08:00:00Z",
            .end_time = "2026-06-16T08:00:00Z",
            .duration_hours = 0.0,
            .start_point_index = 1,
            .end_point_index = 1,
            .point_count = 1,
            .start_coordinate = oceanwatchai::GeoCoordinate{.latitude = 51.6, .longitude = 1.5},
            .end_coordinate = oceanwatchai::GeoCoordinate{.latitude = 51.6, .longitude = 1.5},
            .area_name = std::string{"Comma, Reserve"},
            .area_geometry_type = oceanwatchai::ProtectedAreaGeometryType::Circle,
            .message = "Vessel entered protected area Comma, Reserve.",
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

TEST_CASE("Report writer creates compact CSV and GitHub Markdown reports")
{
    const auto output_dir = std::filesystem::temp_directory_path() / "oceanwatchai_report_writer_tests";
    std::filesystem::remove_all(output_dir);

    const auto csv_path = output_dir / "nested" / "risk_report.csv";
    const auto custom_csv_path = output_dir / "nested" / "custom_risk_report.csv";
    const auto markdown_path = output_dir / "nested" / "risk_report.md";
    const auto custom_markdown_path = output_dir / "nested" / "custom_risk_report.md";
    const std::vector<oceanwatchai::VesselAnalysisReport> reports{make_report()};
    const oceanwatchai::RunMetadata run_metadata{
        .run_id = "report-writer-run",
        .generated_at = "2026-07-04T12:00:00Z",
        .software_version = "0.1.0",
        .model_version = "deterministic-risk-v1",
        .command_line_arguments = {"OceanWatchAI.exe", "--ais", "data/sample/sample_ais.csv"},
        .reproducibility_command = "OceanWatchAI.exe --ais data/sample/sample_ais.csv",
        .ais_input_file = "data/sample/sample_ais.csv",
        .ais_input_hash = "1111222233334444",
        .protected_areas_file = std::filesystem::path{"data/sample/protected_areas.csv"},
        .protected_areas_hash = std::string{"5555666677778888"},
        .config_file = std::filesystem::path{"configs/default_config.json"},
        .config_hash = std::string{"9999aaaabbbbcccc"},
        .total_rows_read = 10,
        .valid_rows = 8,
        .skipped_rows = 2,
        .vessel_count = 1,
        .protected_area_count = 3,
        .warning_count = 2,
    };

    oceanwatchai::write_csv_report(csv_path, reports);
    oceanwatchai::write_markdown_report(
        markdown_path,
        oceanwatchai::ReportMetadata{
            .ais_path = "data/sample/sample_ais.csv",
            .protected_areas_path = std::filesystem::path{"data/sample/protected_areas.csv"},
            .ais_point_count = 8,
            .ais_warning_count = 2,
            .protected_area_count = 3,
            .run_metadata = run_metadata,
        },
        reports);
    auto protected_area_config = oceanwatchai::ProtectedAreaConfig{};
    protected_area_config.inside_score_per_hour = 10.0;
    protected_area_config.near_score_per_hour = 5.0;
    oceanwatchai::write_csv_report(custom_csv_path, reports, protected_area_config);
    oceanwatchai::write_markdown_report(
        custom_markdown_path,
        oceanwatchai::ReportMetadata{
            .ais_path = "data/sample/sample_ais.csv",
            .protected_areas_path = std::filesystem::path{"data/sample/protected_areas.csv"},
            .ais_point_count = 8,
            .protected_area_count = 3,
            .protected_area_config = protected_area_config,
        },
        reports);

    REQUIRE(std::filesystem::exists(csv_path));
    REQUIRE(std::filesystem::exists(custom_csv_path));
    REQUIRE(std::filesystem::exists(markdown_path));
    REQUIRE(std::filesystem::exists(custom_markdown_path));

    const auto csv = read_file(csv_path);
    CHECK(
        csv.find(
            "vessel_id,total_score,risk_band,loitering_score,ais_gap_score,low_speed_score,turning_score,"
            "protected_area_score,anomaly_score") != std::string::npos);
    CHECK(csv.find("FV-REPORT-001,76.000,Critical,25.000,0.000,50.000,25.000,87.500,40.000") !=
          std::string::npos);
    const auto custom_csv = read_file(custom_csv_path);
    CHECK(custom_csv.find("FV-REPORT-001,76.000,Critical,25.000,0.000,50.000,25.000,17.500,40.000") !=
          std::string::npos);

    const auto markdown = read_file(markdown_path);
    CHECK(markdown.find("# OceanWatchAI Risk Report") != std::string::npos);
    CHECK(markdown.find("## Summary") != std::string::npos);
    CHECK(markdown.find("## Summary Table") != std::string::npos);
    CHECK(markdown.find("| Vessel ID | Score | Band | Loitering | AIS Gap | Low Speed | Turning | Protected Area | Anomaly |") !=
          std::string::npos);
    CHECK(markdown.find("## Top Suspicious Vessels") != std::string::npos);
    CHECK(markdown.find("| 1 | FV-REPORT-001 | 76.00 | Critical |") != std::string::npos);
    CHECK(markdown.find("## Protected-Area Summaries") != std::string::npos);
    CHECK(markdown.find("- Area: Comma, Reserve (Circle)") != std::string::npos);
    CHECK(markdown.find("## Event Evidence") != std::string::npos);
    CHECK(markdown.find("### Vessel FV-REPORT-001") != std::string::npos);
    CHECK(markdown.find("| Severity | Event Type | Time Window | Evidence |") != std::string::npos);
    CHECK(
        markdown.find(
            "| High | AIS_GAP | 2026-06-16T05:00:00Z to 2026-06-16T08:00:00Z | AIS gap of 3.0 hours detected. |") !=
        std::string::npos);
    CHECK(
        markdown.find(
            "| High | PROTECTED_AREA_ENTRY | 2026-06-16T08:00:00Z | Vessel entered protected area Comma, Reserve. Protected area: Comma, Reserve (Circle). |") !=
        std::string::npos);
    CHECK(markdown.find("## High-Risk Explanations") != std::string::npos);
    CHECK(markdown.find("### FV-REPORT-001") != std::string::npos);
    CHECK(markdown.find("- quoted \"risk\", explanation") != std::string::npos);
    CHECK(markdown.find("## Limitations") != std::string::npos);
    CHECK(markdown.find("## Analysis Metadata") != std::string::npos);
    CHECK(markdown.find("| Model version | deterministic-risk-v1 |") != std::string::npos);
    CHECK(markdown.find("| AIS input hash | 1111222233334444 |") != std::string::npos);
    CHECK(markdown.find("| Protected areas hash | 5555666677778888 |") != std::string::npos);
    CHECK(markdown.find("| Config hash | 9999aaaabbbbcccc |") != std::string::npos);
    CHECK(markdown.find("| Total AIS rows | 10 |") != std::string::npos);
    CHECK(markdown.find("| Valid AIS rows | 8 |") != std::string::npos);
    CHECK(markdown.find("| Skipped AIS rows | 2 |") != std::string::npos);
    CHECK(markdown.find("Reproducibility command:") != std::string::npos);
    CHECK(markdown.find("## Analyst Notes") != std::string::npos);

    const auto custom_markdown = read_file(custom_markdown_path);
    CHECK(custom_markdown.find("| FV-REPORT-001 | 76.00 | Critical | 25.00 | 0.00 | 50.00 | 25.00 | 17.50 | 40.00 |") !=
          std::string::npos);

    std::filesystem::remove_all(output_dir);
}

TEST_CASE("Markdown report explains when no event-level evidence is detected")
{
    const auto output_dir = std::filesystem::temp_directory_path() / "oceanwatchai_report_writer_no_events_tests";
    std::filesystem::remove_all(output_dir);
    const auto markdown_path = output_dir / "risk_report.md";

    auto report = make_report();
    report.events.clear();
    const std::vector<oceanwatchai::VesselAnalysisReport> reports{std::move(report)};

    oceanwatchai::write_markdown_report(
        markdown_path,
        oceanwatchai::ReportMetadata{
            .ais_path = "data/sample/sample_ais.csv",
            .ais_point_count = 8,
            .protected_area_count = 0,
        },
        reports);

    const auto markdown = read_file(markdown_path);
    CHECK(markdown.find("## Event Evidence") != std::string::npos);
    CHECK(markdown.find("No event-level evidence was detected.") != std::string::npos);

    std::filesystem::remove_all(output_dir);
}
