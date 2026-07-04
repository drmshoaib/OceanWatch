#include "oceanwatchai/GeoJsonWriter.hpp"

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
    oceanwatchai::VesselTrack track{"FV-GEOJSON-001"};
    track.add_point(oceanwatchai::AISPoint{
        .vessel_id = "FV-GEOJSON-001",
        .timestamp = "2026-06-16T05:00:00Z",
        .latitude = 51.5120,
        .longitude = 1.4220,
        .speed_knots = 8.4,
        .course_deg = 145.0,
        .mmsi = std::string{"235123456"},
        .vessel_name = std::string{"Ocean Watch"},
        .vessel_type = std::string{"Cargo"},
        .flag_state = std::string{"GBR"},
        .heading_deg = 142.0,
    });
    track.add_point(oceanwatchai::AISPoint{
        .vessel_id = "FV-GEOJSON-001",
        .timestamp = "2026-06-16T06:00:00Z",
        .latitude = 51.5000,
        .longitude = 1.4500,
        .speed_knots = 7.8,
        .course_deg = 150.0,
    });
    return track;
}

oceanwatchai::VesselTrack make_single_point_track()
{
    oceanwatchai::VesselTrack track{"FV-GEOJSON-002"};
    track.add_point(oceanwatchai::AISPoint{
        .vessel_id = "FV-GEOJSON-002",
        .timestamp = "2026-06-16T05:00:00Z",
        .latitude = 52.0,
        .longitude = 2.0,
        .speed_knots = 4.0,
        .course_deg = 90.0,
    });
    return track;
}

oceanwatchai::VesselAnalysisReport make_report()
{
    oceanwatchai::TrackFeatures features{
        .vessel_id = "FV-GEOJSON-001",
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
        .vessel_id = "FV-GEOJSON-001",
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
        .vessel_id = "FV-GEOJSON-001",
        .visits = {
            oceanwatchai::ProtectedAreaVisit{
                .area_name = "GeoJSON Reserve",
                .geometry_type = oceanwatchai::ProtectedAreaGeometryType::MultiPolygon,
                .time_inside_hours = 1.5,
                .time_near_hours = 0.25,
                .points_inside = 2,
                .points_near = 1,
                .entered = true,
                .explanations = {"entered GeoJSON Reserve"},
            },
        },
        .explanations = {"entered GeoJSON Reserve"},
    };

    std::vector<oceanwatchai::AnalysisEvent> events{
        oceanwatchai::AnalysisEvent{
            .event_id = "FV-GEOJSON-001:AIS_GAP:0:1",
            .event_type = oceanwatchai::AnalysisEventType::AISGap,
            .severity = oceanwatchai::AnalysisEventSeverity::Medium,
            .vessel_id = "FV-GEOJSON-001",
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
            .event_id = "FV-GEOJSON-001:PROTECTED_AREA_ENTRY:0:0:GeoJSON Reserve",
            .event_type = oceanwatchai::AnalysisEventType::ProtectedAreaEntry,
            .severity = oceanwatchai::AnalysisEventSeverity::High,
            .vessel_id = "FV-GEOJSON-001",
            .start_time = "2026-06-16T05:00:00Z",
            .end_time = "2026-06-16T05:00:00Z",
            .duration_hours = 0.0,
            .start_point_index = 0,
            .end_point_index = 0,
            .point_count = 1,
            .start_coordinate = oceanwatchai::GeoCoordinate{.latitude = 51.5120, .longitude = 1.4220},
            .end_coordinate = oceanwatchai::GeoCoordinate{.latitude = 51.5120, .longitude = 1.4220},
            .area_name = std::string{"GeoJSON Reserve"},
            .area_geometry_type = oceanwatchai::ProtectedAreaGeometryType::MultiPolygon,
            .message = "Vessel entered protected area GeoJSON Reserve.",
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

TEST_CASE("GeoJSON writer creates vessel track FeatureCollection")
{
    const auto output_dir = std::filesystem::temp_directory_path() / "oceanwatchai_geojson_writer_tests";
    std::filesystem::remove_all(output_dir);
    const auto geojson_path = output_dir / "nested" / "tracks.geojson";

    const std::vector<oceanwatchai::VesselTrack> tracks{make_track(), make_single_point_track()};
    const std::vector<oceanwatchai::VesselAnalysisReport> reports{make_report()};

    oceanwatchai::write_geojson_report(geojson_path, tracks, reports);

    REQUIRE(std::filesystem::exists(geojson_path));
    const auto root = nlohmann::json::parse(read_file(geojson_path));

    CHECK(root["type"] == "FeatureCollection");
    REQUIRE(root["features"].is_array());
    REQUIRE(root["features"].size() == 3);

    const auto& feature = root["features"][0];
    CHECK(feature["type"] == "Feature");
    CHECK(feature["properties"]["feature_type"] == "vessel_track");
    CHECK(feature["properties"]["vessel_id"] == "FV-GEOJSON-001");
    CHECK(feature["properties"]["mmsi"] == "235123456");
    CHECK(feature["properties"]["vessel_name"] == "Ocean Watch");
    CHECK(feature["properties"]["vessel_type"] == "Cargo");
    CHECK(feature["properties"]["flag_state"] == "GBR");
    CHECK(feature["properties"]["heading_deg"].get<double>() == Catch::Approx(142.0));
    CHECK(feature["properties"]["risk_score"].get<double>() == Catch::Approx(76.0));
    CHECK(feature["properties"]["risk_band"] == "Critical");
    CHECK(feature["properties"]["protected_area_total_time_inside_hours"].get<double>() == Catch::Approx(1.5));
    REQUIRE(feature["properties"]["protected_area_geometry_types"].is_array());
    REQUIRE(feature["properties"]["protected_area_geometry_types"].size() == 1);
    CHECK(feature["properties"]["protected_area_geometry_types"][0] == "MultiPolygon");

    CHECK(feature["geometry"]["type"] == "LineString");
    REQUIRE(feature["geometry"]["coordinates"].is_array());
    REQUIRE(feature["geometry"]["coordinates"].size() == 2);
    CHECK(feature["geometry"]["coordinates"][0][0].get<double>() == Catch::Approx(1.4220));
    CHECK(feature["geometry"]["coordinates"][0][1].get<double>() == Catch::Approx(51.5120));

    const auto& gap_event = root["features"][1];
    CHECK(gap_event["type"] == "Feature");
    CHECK(gap_event["properties"]["feature_type"] == "analysis_event");
    CHECK(gap_event["properties"]["event_id"] == "FV-GEOJSON-001:AIS_GAP:0:1");
    CHECK(gap_event["properties"]["event_type"] == "AIS_GAP");
    CHECK(gap_event["properties"]["severity"] == "Medium");
    CHECK(gap_event["properties"]["vessel_id"] == "FV-GEOJSON-001");
    CHECK(gap_event["properties"]["message"] == "AIS gap of 1.0 hours detected.");
    CHECK(gap_event["properties"]["gap_hours"].get<double>() == Catch::Approx(1.0));
    CHECK(gap_event["properties"]["area_name"].is_null());
    CHECK(gap_event["properties"]["area_geometry_type"].is_null());
    CHECK(gap_event["properties"]["mean_speed_knots"].is_null());
    CHECK(gap_event["geometry"]["type"] == "LineString");
    REQUIRE(gap_event["geometry"]["coordinates"].size() == 2);
    CHECK(gap_event["geometry"]["coordinates"][0][0].get<double>() == Catch::Approx(1.4220));
    CHECK(gap_event["geometry"]["coordinates"][0][1].get<double>() == Catch::Approx(51.5120));
    CHECK(gap_event["geometry"]["coordinates"][1][0].get<double>() == Catch::Approx(1.4500));
    CHECK(gap_event["geometry"]["coordinates"][1][1].get<double>() == Catch::Approx(51.5000));

    const auto& entry_event = root["features"][2];
    CHECK(entry_event["properties"]["feature_type"] == "analysis_event");
    CHECK(entry_event["properties"]["event_type"] == "PROTECTED_AREA_ENTRY");
    CHECK(entry_event["properties"]["area_name"] == "GeoJSON Reserve");
    CHECK(entry_event["properties"]["area_geometry_type"] == "MultiPolygon");
    CHECK(entry_event["properties"]["gap_hours"].is_null());
    CHECK(entry_event["geometry"]["type"] == "Point");
    CHECK(entry_event["geometry"]["coordinates"][0].get<double>() == Catch::Approx(1.4220));
    CHECK(entry_event["geometry"]["coordinates"][1].get<double>() == Catch::Approx(51.5120));

    std::filesystem::remove_all(output_dir);
}
