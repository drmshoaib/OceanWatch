#include "oceanwatchai/EventDetector.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <initializer_list>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

oceanwatchai::AISPoint make_point(
    std::string timestamp,
    double latitude = 51.5,
    double longitude = 1.4,
    double speed_knots = 8.0,
    double course_deg = 90.0)
{
    return oceanwatchai::AISPoint{
        .vessel_id = "FV-EVENT-001",
        .timestamp = std::move(timestamp),
        .latitude = latitude,
        .longitude = longitude,
        .speed_knots = speed_knots,
        .course_deg = course_deg,
    };
}

oceanwatchai::VesselTrack make_track(std::initializer_list<oceanwatchai::AISPoint> points)
{
    oceanwatchai::VesselTrack track{"FV-EVENT-001"};
    for (auto point : points) {
        track.add_point(std::move(point));
    }
    return track;
}

oceanwatchai::ProtectedAreaRing square_ring(
    double min_latitude,
    double min_longitude,
    double max_latitude,
    double max_longitude)
{
    return oceanwatchai::ProtectedAreaRing{
        .coordinates = {
            oceanwatchai::GeoCoordinate{.latitude = min_latitude, .longitude = min_longitude},
            oceanwatchai::GeoCoordinate{.latitude = min_latitude, .longitude = max_longitude},
            oceanwatchai::GeoCoordinate{.latitude = max_latitude, .longitude = max_longitude},
            oceanwatchai::GeoCoordinate{.latitude = max_latitude, .longitude = min_longitude},
            oceanwatchai::GeoCoordinate{.latitude = min_latitude, .longitude = min_longitude},
        },
    };
}

oceanwatchai::ProtectedArea circle_area()
{
    return oceanwatchai::ProtectedArea{
        .name = "Circle Reserve",
        .centre_latitude = 0.0,
        .centre_longitude = 0.0,
        .radius_km = 2.0,
    };
}

oceanwatchai::ProtectedArea polygon_area()
{
    return oceanwatchai::ProtectedArea{
        .name = "Polygon Reserve",
        .geometry_type = oceanwatchai::ProtectedAreaGeometryType::Polygon,
        .polygons = {
            oceanwatchai::ProtectedAreaPolygon{
                .exterior = square_ring(0.0, 0.0, 1.0, 1.0),
            },
        },
    };
}

std::vector<oceanwatchai::AnalysisEvent> events_with_type(
    const std::vector<oceanwatchai::AnalysisEvent>& events,
    oceanwatchai::AnalysisEventType event_type)
{
    std::vector<oceanwatchai::AnalysisEvent> matches;
    for (const auto& event : events) {
        if (event.event_type == event_type) {
            matches.push_back(event);
        }
    }

    return matches;
}

} // namespace

TEST_CASE("Event detector emits no AIS gap event when gaps are below threshold")
{
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z"),
        make_point("2026-06-16T01:00:00Z"),
        make_point("2026-06-16T01:30:00Z"),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};

    CHECK(detector.detect_events(track).empty());
}

TEST_CASE("Event detector emits one AIS gap event for one large gap")
{
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z", 51.5, 1.4),
        make_point("2026-06-16T03:30:00Z", 51.6, 1.5),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};
    const auto events = detector.detect_events(track);

    REQUIRE(events.size() == 1);
    const auto& event = events.front();
    CHECK(event.event_id == "FV-EVENT-001:AIS_GAP:0:1");
    CHECK(event.event_type == oceanwatchai::AnalysisEventType::AISGap);
    CHECK(event.severity == oceanwatchai::AnalysisEventSeverity::Medium);
    CHECK(event.vessel_id == "FV-EVENT-001");
    CHECK(event.start_time == "2026-06-16T00:00:00Z");
    CHECK(event.end_time == "2026-06-16T03:30:00Z");
    CHECK(event.duration_hours == Catch::Approx(3.5));
    CHECK(event.start_point_index == 0);
    CHECK(event.end_point_index == 1);
    CHECK(event.point_count == 2);
    CHECK(event.start_coordinate.latitude == Catch::Approx(51.5));
    CHECK(event.start_coordinate.longitude == Catch::Approx(1.4));
    CHECK(event.end_coordinate.latitude == Catch::Approx(51.6));
    CHECK(event.end_coordinate.longitude == Catch::Approx(1.5));
    REQUIRE(event.gap_hours);
    CHECK(*event.gap_hours == Catch::Approx(3.5));
    CHECK(event.message == "AIS gap of 3.5 hours detected.");
}

TEST_CASE("Event detector emits multiple AIS gap events")
{
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z"),
        make_point("2026-06-16T02:00:00Z"),
        make_point("2026-06-16T03:00:00Z"),
        make_point("2026-06-16T06:30:00Z"),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};
    const auto events = detector.detect_events(track);

    REQUIRE(events.size() == 2);
    CHECK(events[0].event_id == "FV-EVENT-001:AIS_GAP:0:1");
    CHECK(events[0].duration_hours == Catch::Approx(2.0));
    CHECK(events[1].event_id == "FV-EVENT-001:AIS_GAP:2:3");
    CHECK(events[1].duration_hours == Catch::Approx(3.5));
}

TEST_CASE("Event detector assigns AIS gap severity from configured thresholds")
{
    auto config = oceanwatchai::default_analysis_config();
    config.feature_extraction.ais_gap_threshold_hours = 2.0;
    config.risk_scoring.ais_gap_threshold_hours = 2.0;
    config.risk_scoring.severe_ais_gap_hours = 6.0;

    const auto medium_track = make_track({
        make_point("2026-06-16T00:00:00Z"),
        make_point("2026-06-16T03:00:00Z"),
    });
    const auto high_track = make_track({
        make_point("2026-06-16T00:00:00Z"),
        make_point("2026-06-16T06:00:00Z"),
    });
    const auto critical_track = make_track({
        make_point("2026-06-16T00:00:00Z"),
        make_point("2026-06-16T12:00:00Z"),
    });

    const oceanwatchai::EventDetector detector{config};

    REQUIRE(detector.detect_events(medium_track).size() == 1);
    CHECK(detector.detect_events(medium_track).front().severity == oceanwatchai::AnalysisEventSeverity::Medium);
    REQUIRE(detector.detect_events(high_track).size() == 1);
    CHECK(detector.detect_events(high_track).front().severity == oceanwatchai::AnalysisEventSeverity::High);
    REQUIRE(detector.detect_events(critical_track).size() == 1);
    CHECK(detector.detect_events(critical_track).front().severity == oceanwatchai::AnalysisEventSeverity::Critical);
}

TEST_CASE("Event detector respects custom AIS gap threshold")
{
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z"),
        make_point("2026-06-16T03:00:00Z"),
    });

    auto permissive_config = oceanwatchai::default_analysis_config();
    permissive_config.feature_extraction.ais_gap_threshold_hours = 2.5;
    permissive_config.risk_scoring.ais_gap_threshold_hours = 2.5;
    const oceanwatchai::EventDetector permissive_detector{permissive_config};
    CHECK(permissive_detector.detect_events(track).size() == 1);

    auto strict_config = oceanwatchai::default_analysis_config();
    strict_config.feature_extraction.ais_gap_threshold_hours = 3.5;
    strict_config.risk_scoring.ais_gap_threshold_hours = 3.5;
    const oceanwatchai::EventDetector strict_detector{strict_config};
    CHECK(strict_detector.detect_events(track).empty());
}

TEST_CASE("Event detector emits no events for tracks with fewer than two points")
{
    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};
    CHECK(detector.detect_events(oceanwatchai::VesselTrack{"FV-EVENT-001"}).empty());
    CHECK(detector.detect_events(make_track({make_point("2026-06-16T00:00:00Z")})).empty());
}

TEST_CASE("Event detector requires sorted tracks")
{
    const auto unsorted_track = make_track({
        make_point("2026-06-16T02:00:00Z"),
        make_point("2026-06-16T01:00:00Z"),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};

    CHECK_THROWS_AS(detector.detect_events(unsorted_track), std::invalid_argument);
}

TEST_CASE("Free function detects AIS gap events")
{
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z"),
        make_point("2026-06-16T04:00:00Z"),
    });

    const auto events = oceanwatchai::detect_analysis_events(track, oceanwatchai::default_analysis_config());

    REQUIRE(events.size() == 1);
    CHECK(events.front().event_id == "FV-EVENT-001:AIS_GAP:0:1");
}

TEST_CASE("Event detector ignores isolated low-speed points")
{
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z", 51.5, 1.4, 8.0),
        make_point("2026-06-16T00:30:00Z", 51.5, 1.4, 3.0),
        make_point("2026-06-16T01:00:00Z", 51.5, 1.4, 8.0),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};

    CHECK(detector.detect_events(track).empty());
}

TEST_CASE("Event detector emits low-speed cluster events")
{
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z", 51.5, 1.4, 8.0),
        make_point("2026-06-16T00:30:00Z", 51.6, 1.5, 2.0),
        make_point("2026-06-16T01:00:00Z", 51.7, 1.6, 4.0),
        make_point("2026-06-16T01:30:00Z", 51.8, 1.7, 8.0),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};
    const auto events = detector.detect_events(track);

    REQUIRE(events.size() == 1);
    const auto& event = events.front();
    CHECK(event.event_id == "FV-EVENT-001:LOW_SPEED_CLUSTER:1:2");
    CHECK(event.event_type == oceanwatchai::AnalysisEventType::LowSpeedCluster);
    CHECK(event.severity == oceanwatchai::AnalysisEventSeverity::Low);
    CHECK(event.start_time == "2026-06-16T00:30:00Z");
    CHECK(event.end_time == "2026-06-16T01:00:00Z");
    CHECK(event.duration_hours == Catch::Approx(0.5));
    CHECK(event.start_point_index == 1);
    CHECK(event.end_point_index == 2);
    CHECK(event.point_count == 2);
    CHECK(event.start_coordinate.latitude == Catch::Approx(51.6));
    CHECK(event.end_coordinate.longitude == Catch::Approx(1.6));
    REQUIRE(event.mean_speed_knots);
    CHECK(*event.mean_speed_knots == Catch::Approx(3.0));
}

TEST_CASE("Event detector emits multiple low-speed clusters")
{
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z", 51.5, 1.4, 2.0),
        make_point("2026-06-16T00:30:00Z", 51.6, 1.5, 3.0),
        make_point("2026-06-16T01:00:00Z", 51.7, 1.6, 8.0),
        make_point("2026-06-16T01:30:00Z", 51.8, 1.7, 4.0),
        make_point("2026-06-16T02:00:00Z", 51.9, 1.8, 5.0),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};
    const auto events = detector.detect_events(track);

    REQUIRE(events.size() == 2);
    CHECK(events[0].event_id == "FV-EVENT-001:LOW_SPEED_CLUSTER:0:1");
    CHECK(events[1].event_id == "FV-EVENT-001:LOW_SPEED_CLUSTER:3:4");
}

TEST_CASE("Event detector uses custom low-speed thresholds")
{
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z", 51.5, 1.4, 6.0),
        make_point("2026-06-16T00:30:00Z", 51.6, 1.5, 6.5),
    });

    const oceanwatchai::EventDetector default_detector{oceanwatchai::default_analysis_config()};
    CHECK(default_detector.detect_events(track).empty());

    auto config = oceanwatchai::default_analysis_config();
    config.feature_extraction.low_speed_min_knots = 6.0;
    config.feature_extraction.low_speed_max_knots = 7.0;

    const oceanwatchai::EventDetector custom_detector{config};
    const auto events = custom_detector.detect_events(track);

    REQUIRE(events.size() == 1);
    CHECK(events.front().event_type == oceanwatchai::AnalysisEventType::LowSpeedCluster);
    CHECK(*events.front().mean_speed_knots == Catch::Approx(6.25));
}

TEST_CASE("Event detector assigns low-speed cluster severity from duration")
{
    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};

    const auto low_track = make_track({
        make_point("2026-06-16T00:00:00Z", 51.5, 1.4, 2.0),
        make_point("2026-06-16T00:30:00Z", 51.6, 1.5, 3.0),
    });
    const auto medium_track = make_track({
        make_point("2026-06-16T00:00:00Z", 51.5, 1.4, 2.0),
        make_point("2026-06-16T01:00:00Z", 51.6, 1.5, 3.0),
    });
    const auto high_track = make_track({
        make_point("2026-06-16T00:00:00Z", 51.5, 1.4, 2.0),
        make_point("2026-06-16T01:30:00Z", 51.6, 1.5, 3.0),
        make_point("2026-06-16T03:00:00Z", 51.7, 1.6, 4.0),
    });

    REQUIRE(detector.detect_events(low_track).size() == 1);
    CHECK(detector.detect_events(low_track).front().severity == oceanwatchai::AnalysisEventSeverity::Low);
    REQUIRE(detector.detect_events(medium_track).size() == 1);
    CHECK(detector.detect_events(medium_track).front().severity == oceanwatchai::AnalysisEventSeverity::Medium);
    REQUIRE(detector.detect_events(high_track).size() == 1);
    CHECK(detector.detect_events(high_track).front().severity == oceanwatchai::AnalysisEventSeverity::High);
}

TEST_CASE("Event detector emits no high-turning cluster below threshold")
{
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z", 51.5, 1.4, 8.0, 0.0),
        make_point("2026-06-16T00:30:00Z", 51.6, 1.5, 8.0, 30.0),
        make_point("2026-06-16T01:00:00Z", 51.7, 1.6, 8.0, 60.0),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};

    CHECK(detector.detect_events(track).empty());
}

TEST_CASE("Event detector emits high-turning cluster events")
{
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z", 51.5, 1.4, 8.0, 0.0),
        make_point("2026-06-16T00:15:00Z", 51.6, 1.5, 8.0, 60.0),
        make_point("2026-06-16T00:30:00Z", 51.7, 1.6, 8.0, 130.0),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};
    const auto events = detector.detect_events(track);

    REQUIRE(events.size() == 1);
    const auto& event = events.front();
    CHECK(event.event_id == "FV-EVENT-001:HIGH_TURNING_CLUSTER:0:2");
    CHECK(event.event_type == oceanwatchai::AnalysisEventType::HighTurningCluster);
    CHECK(event.severity == oceanwatchai::AnalysisEventSeverity::Medium);
    CHECK(event.duration_hours == Catch::Approx(0.5));
    CHECK(event.start_point_index == 0);
    CHECK(event.end_point_index == 2);
    CHECK(event.point_count == 3);
    REQUIRE(event.max_turning_angle_deg);
    CHECK(*event.max_turning_angle_deg == Catch::Approx(70.0));
}

TEST_CASE("Event detector applies angular wraparound to high-turning clusters")
{
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z", 51.5, 1.4, 8.0, 350.0),
        make_point("2026-06-16T00:30:00Z", 51.6, 1.5, 8.0, 10.0),
        make_point("2026-06-16T01:00:00Z", 51.7, 1.6, 8.0, 30.0),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};

    CHECK(detector.detect_events(track).empty());
}

TEST_CASE("Event detector assigns high-turning severity from duration and turn size")
{
    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};

    const auto medium_track = make_track({
        make_point("2026-06-16T00:00:00Z", 51.5, 1.4, 8.0, 0.0),
        make_point("2026-06-16T00:15:00Z", 51.6, 1.5, 8.0, 60.0),
        make_point("2026-06-16T00:30:00Z", 51.7, 1.6, 8.0, 120.0),
    });
    const auto sustained_track = make_track({
        make_point("2026-06-16T00:00:00Z", 51.5, 1.4, 8.0, 0.0),
        make_point("2026-06-16T00:30:00Z", 51.6, 1.5, 8.0, 60.0),
        make_point("2026-06-16T01:00:00Z", 51.7, 1.6, 8.0, 120.0),
    });
    const auto large_turn_track = make_track({
        make_point("2026-06-16T00:00:00Z", 51.5, 1.4, 8.0, 0.0),
        make_point("2026-06-16T00:15:00Z", 51.6, 1.5, 8.0, 100.0),
        make_point("2026-06-16T00:30:00Z", 51.7, 1.6, 8.0, 200.0),
    });

    REQUIRE(detector.detect_events(medium_track).size() == 1);
    CHECK(detector.detect_events(medium_track).front().severity == oceanwatchai::AnalysisEventSeverity::Medium);
    REQUIRE(detector.detect_events(sustained_track).size() == 1);
    CHECK(detector.detect_events(sustained_track).front().severity == oceanwatchai::AnalysisEventSeverity::High);
    REQUIRE(detector.detect_events(large_turn_track).size() == 1);
    CHECK(detector.detect_events(large_turn_track).front().severity == oceanwatchai::AnalysisEventSeverity::High);
}

TEST_CASE("Event detector can emit AIS gap and low-speed events for the same track")
{
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z", 51.5, 1.4, 2.0),
        make_point("2026-06-16T03:00:00Z", 51.6, 1.5, 3.0),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};
    const auto events = detector.detect_events(track);

    REQUIRE(events.size() == 2);
    CHECK(events[0].event_type == oceanwatchai::AnalysisEventType::AISGap);
    CHECK(events[1].event_type == oceanwatchai::AnalysisEventType::LowSpeedCluster);
}

TEST_CASE("Event detector emits protected-area entry events for circle areas")
{
    const std::vector<oceanwatchai::ProtectedArea> areas{circle_area()};
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z", 0.0, 0.10),
        make_point("2026-06-16T00:30:00Z", 0.0, 0.0),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};
    const auto events = detector.detect_events(track, areas);
    const auto entries = events_with_type(events, oceanwatchai::AnalysisEventType::ProtectedAreaEntry);

    REQUIRE(entries.size() == 1);
    const auto& event = entries.front();
    CHECK(event.event_id == "FV-EVENT-001:PROTECTED_AREA_ENTRY:1:1:Circle Reserve");
    CHECK(event.severity == oceanwatchai::AnalysisEventSeverity::High);
    CHECK(event.start_point_index == 1);
    CHECK(event.end_point_index == 1);
    CHECK(event.point_count == 1);
    REQUIRE(event.area_name);
    CHECK(*event.area_name == "Circle Reserve");
    REQUIRE(event.area_geometry_type);
    CHECK(*event.area_geometry_type == oceanwatchai::ProtectedAreaGeometryType::Circle);
}

TEST_CASE("Event detector emits protected-area entry events for polygon areas")
{
    const std::vector<oceanwatchai::ProtectedArea> areas{polygon_area()};
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z", 0.5, 1.5),
        make_point("2026-06-16T00:30:00Z", 0.5, 0.5),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};
    const auto events = detector.detect_events(track, areas);
    const auto entries = events_with_type(events, oceanwatchai::AnalysisEventType::ProtectedAreaEntry);

    REQUIRE(entries.size() == 1);
    CHECK(entries.front().start_point_index == 1);
    REQUIRE(entries.front().area_geometry_type);
    CHECK(*entries.front().area_geometry_type == oceanwatchai::ProtectedAreaGeometryType::Polygon);
}

TEST_CASE("Event detector emits entry event when first point starts inside protected area")
{
    const std::vector<oceanwatchai::ProtectedArea> areas{circle_area()};
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z", 0.0, 0.0),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};
    const auto events = detector.detect_events(track, areas);
    const auto entries = events_with_type(events, oceanwatchai::AnalysisEventType::ProtectedAreaEntry);

    REQUIRE(entries.size() == 1);
    CHECK(entries.front().start_point_index == 0);
    CHECK(entries.front().end_point_index == 0);
    CHECK(entries.front().duration_hours == Catch::Approx(0.0));
}

TEST_CASE("Event detector emits near-boundary clusters for circle areas")
{
    const std::vector<oceanwatchai::ProtectedArea> areas{circle_area()};
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z", 0.0, 0.04),
        make_point("2026-06-16T00:30:00Z", 0.0, 0.04),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};
    const auto events = detector.detect_events(track, areas);
    const auto near_events = events_with_type(events, oceanwatchai::AnalysisEventType::ProtectedAreaNearBoundary);

    REQUIRE(near_events.size() == 1);
    const auto& event = near_events.front();
    CHECK(event.severity == oceanwatchai::AnalysisEventSeverity::Medium);
    CHECK(event.start_point_index == 0);
    CHECK(event.end_point_index == 1);
    REQUIRE(event.distance_to_boundary_km);
    CHECK(*event.distance_to_boundary_km > 0.0);
    REQUIRE(event.area_geometry_type);
    CHECK(*event.area_geometry_type == oceanwatchai::ProtectedAreaGeometryType::Circle);
}

TEST_CASE("Event detector emits near-boundary clusters for polygon areas")
{
    const std::vector<oceanwatchai::ProtectedArea> areas{polygon_area()};
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z", 0.2, 1.02),
        make_point("2026-06-16T00:30:00Z", 0.8, 1.02),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};
    const auto events = detector.detect_events(track, areas);
    const auto near_events = events_with_type(events, oceanwatchai::AnalysisEventType::ProtectedAreaNearBoundary);

    REQUIRE(near_events.size() == 1);
    REQUIRE(near_events.front().area_geometry_type);
    CHECK(*near_events.front().area_geometry_type == oceanwatchai::ProtectedAreaGeometryType::Polygon);
    REQUIRE(near_events.front().distance_to_boundary_km);
    CHECK(*near_events.front().distance_to_boundary_km == Catch::Approx(2.22).margin(0.5));
}

TEST_CASE("Event detector does not emit protected-area events for far-away points")
{
    const std::vector<oceanwatchai::ProtectedArea> areas{polygon_area()};
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z", 0.5, 2.0),
        make_point("2026-06-16T00:30:00Z", 0.5, 2.1),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};
    const auto events = detector.detect_events(track, areas);

    CHECK(events_with_type(events, oceanwatchai::AnalysisEventType::ProtectedAreaEntry).empty());
    CHECK(events_with_type(events, oceanwatchai::AnalysisEventType::ProtectedAreaNearBoundary).empty());
    CHECK(events_with_type(events, oceanwatchai::AnalysisEventType::LowSpeedInsideProtectedArea).empty());
    CHECK(events_with_type(events, oceanwatchai::AnalysisEventType::AISGapNearProtectedArea).empty());
}

TEST_CASE("Event detector emits low-speed inside protected-area events")
{
    const std::vector<oceanwatchai::ProtectedArea> areas{polygon_area()};
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z", 0.2, 0.2, 2.0),
        make_point("2026-06-16T00:30:00Z", 0.4, 0.4, 3.0),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};
    const auto events = detector.detect_events(track, areas);
    const auto low_speed_inside =
        events_with_type(events, oceanwatchai::AnalysisEventType::LowSpeedInsideProtectedArea);

    REQUIRE(low_speed_inside.size() == 1);
    const auto& event = low_speed_inside.front();
    CHECK(event.severity == oceanwatchai::AnalysisEventSeverity::High);
    REQUIRE(event.mean_speed_knots);
    CHECK(*event.mean_speed_knots == Catch::Approx(2.5));
    REQUIRE(event.area_name);
    CHECK(*event.area_name == "Polygon Reserve");
}

TEST_CASE("Event detector does not emit low-speed inside event for low-speed points outside polygon")
{
    const std::vector<oceanwatchai::ProtectedArea> areas{polygon_area()};
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z", 0.5, 2.0, 2.0),
        make_point("2026-06-16T00:30:00Z", 0.5, 2.1, 3.0),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};
    const auto events = detector.detect_events(track, areas);

    CHECK(events_with_type(events, oceanwatchai::AnalysisEventType::LowSpeedInsideProtectedArea).empty());
}

TEST_CASE("Event detector emits AIS gap near protected-area events")
{
    const std::vector<oceanwatchai::ProtectedArea> areas{circle_area()};
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z", 0.0, 0.04),
        make_point("2026-06-16T03:00:00Z", 0.0, 0.04),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};
    const auto events = detector.detect_events(track, areas);
    const auto gap_near = events_with_type(events, oceanwatchai::AnalysisEventType::AISGapNearProtectedArea);

    REQUIRE(gap_near.size() == 1);
    const auto& event = gap_near.front();
    CHECK(event.severity == oceanwatchai::AnalysisEventSeverity::High);
    CHECK(event.start_point_index == 0);
    CHECK(event.end_point_index == 1);
    REQUIRE(event.gap_hours);
    CHECK(*event.gap_hours == Catch::Approx(3.0));
    REQUIRE(event.area_geometry_type);
    CHECK(*event.area_geometry_type == oceanwatchai::ProtectedAreaGeometryType::Circle);
}

TEST_CASE("Event detector assigns critical severity to severe AIS gaps near protected areas")
{
    const std::vector<oceanwatchai::ProtectedArea> areas{circle_area()};
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z", 0.0, 0.04),
        make_point("2026-06-16T06:00:00Z", 0.0, 0.04),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};
    const auto events = detector.detect_events(track, areas);
    const auto gap_near = events_with_type(events, oceanwatchai::AnalysisEventType::AISGapNearProtectedArea);

    REQUIRE(gap_near.size() == 1);
    CHECK(gap_near.front().severity == oceanwatchai::AnalysisEventSeverity::Critical);
}

TEST_CASE("Event detector does not emit AIS gap near event for gaps far from protected areas")
{
    const std::vector<oceanwatchai::ProtectedArea> areas{circle_area()};
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z", 0.0, 0.20),
        make_point("2026-06-16T03:00:00Z", 0.0, 0.20),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};
    const auto events = detector.detect_events(track, areas);

    REQUIRE(events_with_type(events, oceanwatchai::AnalysisEventType::AISGap).size() == 1);
    CHECK(events_with_type(events, oceanwatchai::AnalysisEventType::AISGapNearProtectedArea).empty());
}

TEST_CASE("Event detector protected-area overload still works without protected areas")
{
    const auto track = make_track({
        make_point("2026-06-16T00:00:00Z"),
        make_point("2026-06-16T03:00:00Z"),
    });

    const oceanwatchai::EventDetector detector{oceanwatchai::default_analysis_config()};
    const auto events = detector.detect_events(track, {});

    REQUIRE(events.size() == 1);
    CHECK(events.front().event_type == oceanwatchai::AnalysisEventType::AISGap);
}
