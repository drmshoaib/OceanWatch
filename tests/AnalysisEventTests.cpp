#include "oceanwatchai/AnalysisEvent.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <string>

TEST_CASE("Analysis event type converts to stable JSON-friendly strings")
{
    CHECK(
        std::string{oceanwatchai::analysis_event_type_to_string(oceanwatchai::AnalysisEventType::AISGap)} ==
        "AIS_GAP");
    CHECK(
        std::string{oceanwatchai::analysis_event_type_to_string(oceanwatchai::AnalysisEventType::LowSpeedCluster)} ==
        "LOW_SPEED_CLUSTER");
    CHECK(
        std::string{
            oceanwatchai::analysis_event_type_to_string(oceanwatchai::AnalysisEventType::HighTurningCluster)} ==
        "HIGH_TURNING_CLUSTER");
    CHECK(
        std::string{
            oceanwatchai::analysis_event_type_to_string(oceanwatchai::AnalysisEventType::ProtectedAreaEntry)} ==
        "PROTECTED_AREA_ENTRY");
    CHECK(
        std::string{
            oceanwatchai::analysis_event_type_to_string(oceanwatchai::AnalysisEventType::LoiteringNearBoundary)} ==
        "LOITERING_NEAR_BOUNDARY");
    CHECK(
        std::string{
            oceanwatchai::analysis_event_type_to_string(oceanwatchai::AnalysisEventType::ProtectedAreaNearBoundary)} ==
        "LOITERING_NEAR_BOUNDARY");
    CHECK(
        std::string{ oceanwatchai::analysis_event_type_to_string(
            oceanwatchai::AnalysisEventType::LowSpeedInsideProtectedArea)} ==
        "LOW_SPEED_INSIDE_PROTECTED_AREA");
    CHECK(
        std::string{
            oceanwatchai::analysis_event_type_to_string(oceanwatchai::AnalysisEventType::AISGapNearProtectedArea)} ==
        "AIS_GAP_NEAR_PROTECTED_AREA");
}

TEST_CASE("Analysis event severity converts to stable strings")
{
    CHECK(
        std::string{oceanwatchai::analysis_event_severity_to_string(oceanwatchai::AnalysisEventSeverity::Low)} ==
        "Low");
    CHECK(
        std::string{oceanwatchai::analysis_event_severity_to_string(oceanwatchai::AnalysisEventSeverity::Medium)} ==
        "Medium");
    CHECK(
        std::string{oceanwatchai::analysis_event_severity_to_string(oceanwatchai::AnalysisEventSeverity::High)} ==
        "High");
    CHECK(
        std::string{oceanwatchai::analysis_event_severity_to_string(oceanwatchai::AnalysisEventSeverity::Critical)} ==
        "Critical");
}

TEST_CASE("Analysis event ID generation is deterministic")
{
    const auto first = oceanwatchai::make_event_id(
        "FV-001",
        oceanwatchai::AnalysisEventType::AISGap,
        2,
        3);
    const auto second = oceanwatchai::make_event_id(
        "FV-001",
        oceanwatchai::AnalysisEventType::AISGap,
        2,
        3);

    CHECK(first == "FV-001:AIS_GAP:2:3");
    CHECK(second == first);
}

TEST_CASE("Analysis event can hold protected-area context")
{
    const oceanwatchai::AnalysisEvent event{
        .event_id = oceanwatchai::make_event_id(
            "FV-AREA-001",
            oceanwatchai::AnalysisEventType::ProtectedAreaEntry,
            4,
            4),
        .event_type = oceanwatchai::AnalysisEventType::ProtectedAreaEntry,
        .severity = oceanwatchai::AnalysisEventSeverity::High,
        .vessel_id = "FV-AREA-001",
        .start_time = "2026-06-16T05:00:00Z",
        .end_time = "2026-06-16T05:00:00Z",
        .start_point_index = 4,
        .end_point_index = 4,
        .point_count = 1,
        .start_coordinate = oceanwatchai::GeoCoordinate{.latitude = 51.5, .longitude = 1.4},
        .end_coordinate = oceanwatchai::GeoCoordinate{.latitude = 51.5, .longitude = 1.4},
        .area_name = std::string{"Thames Estuary Polygon Reserve"},
        .area_geometry_type = oceanwatchai::ProtectedAreaGeometryType::Polygon,
        .message = "Vessel entered protected area.",
    };

    REQUIRE(event.area_name);
    REQUIRE(event.area_geometry_type);
    CHECK(*event.area_name == "Thames Estuary Polygon Reserve");
    CHECK(*event.area_geometry_type == oceanwatchai::ProtectedAreaGeometryType::Polygon);
    CHECK(event.event_id == "FV-AREA-001:PROTECTED_AREA_ENTRY:4:4");
}

TEST_CASE("Analysis event can hold optional numerical supporting features")
{
    const oceanwatchai::AnalysisEvent event{
        .event_id = oceanwatchai::make_event_id(
            "FV-NUMERIC-001",
            oceanwatchai::AnalysisEventType::AISGapNearProtectedArea,
            2,
            3),
        .event_type = oceanwatchai::AnalysisEventType::AISGapNearProtectedArea,
        .severity = oceanwatchai::AnalysisEventSeverity::Critical,
        .vessel_id = "FV-NUMERIC-001",
        .start_time = "2026-06-16T05:00:00Z",
        .end_time = "2026-06-16T12:30:00Z",
        .duration_hours = 7.5,
        .start_point_index = 2,
        .end_point_index = 3,
        .point_count = 2,
        .start_coordinate = oceanwatchai::GeoCoordinate{.latitude = 51.5, .longitude = 1.4},
        .end_coordinate = oceanwatchai::GeoCoordinate{.latitude = 51.6, .longitude = 1.5},
        .gap_hours = 7.5,
        .max_turning_angle_deg = 95.0,
        .mean_speed_knots = 2.4,
        .distance_to_boundary_km = 0.8,
        .message = "AIS gap occurred near a protected-area boundary.",
    };

    REQUIRE(event.gap_hours);
    REQUIRE(event.max_turning_angle_deg);
    REQUIRE(event.mean_speed_knots);
    REQUIRE(event.distance_to_boundary_km);
    CHECK(*event.gap_hours == Catch::Approx(7.5));
    CHECK(*event.max_turning_angle_deg == Catch::Approx(95.0));
    CHECK(*event.mean_speed_knots == Catch::Approx(2.4));
    CHECK(*event.distance_to_boundary_km == Catch::Approx(0.8));
}
