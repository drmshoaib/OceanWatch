#include "oceanwatchai/AisCsvLoader.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <sstream>
#include <string>
#include <utility>

namespace {

std::istringstream make_stream(std::string csv)
{
    return std::istringstream{std::move(csv)};
}

} // namespace

TEST_CASE("AIS CSV loader groups valid rows into vessel tracks")
{
    auto input = make_stream(
        "vessel_id,timestamp,latitude,longitude,speed_knots,course_deg\n"
        "FV-OCEAN-001,2026-06-16T05:00:00Z,51.5120,1.4220,8.4,145.0\n"
        "FV-OCEAN-001,2026-06-16T05:05:00Z,51.5065,1.4382,8.1,147.5\n");

    const auto result = oceanwatchai::load_ais_csv(input);

    REQUIRE(result.warnings.empty());
    REQUIRE(result.tracks.size() == 1);
    CHECK(result.total_rows_read == 2);
    CHECK(result.skipped_row_count == 0);
    REQUIRE(result.point_count() == 2);

    const auto* track = result.find_track("FV-OCEAN-001");
    REQUIRE(track != nullptr);
    REQUIRE(track->size() == 2);

    const auto& first_point = track->points().front();
    CHECK(first_point.vessel_id == "FV-OCEAN-001");
    CHECK(first_point.timestamp == "2026-06-16T05:00:00Z");
    CHECK(first_point.latitude == Catch::Approx(51.5120));
    CHECK(first_point.longitude == Catch::Approx(1.4220));
    CHECK(first_point.speed_knots == Catch::Approx(8.4));
    CHECK(first_point.course_deg == Catch::Approx(145.0));
}

TEST_CASE("AIS CSV loader supports optional enriched AIS metadata columns")
{
    auto input = make_stream(
        "vessel_id,timestamp,latitude,longitude,speed_knots,course_deg,mmsi,imo,vessel_name,vessel_type,flag_state,heading,destination,navigational_status\n"
        "FV-OCEAN-001,2026-06-16T05:00:00Z,51.5120,1.4220,8.4,145.0,235123456,IMO9876543,Ocean Watch,Cargo,GBR,142,London,Under way using engine\n"
        "FV-OCEAN-001,2026-06-16T05:05:00Z,51.5065,1.4382,8.1,147.5,235123456,IMO9876543,Ocean Watch,Cargo,GBR,143,London,Under way using engine\n");

    const auto result = oceanwatchai::load_ais_csv(input);

    REQUIRE(result.warnings.empty());
    const auto* track = result.find_track("FV-OCEAN-001");
    REQUIRE(track != nullptr);
    REQUIRE(track->size() == 2);

    const auto& point = track->points().front();
    REQUIRE(point.mmsi);
    CHECK(*point.mmsi == "235123456");
    REQUIRE(point.imo);
    CHECK(*point.imo == "IMO9876543");
    REQUIRE(point.vessel_name);
    CHECK(*point.vessel_name == "Ocean Watch");
    REQUIRE(point.vessel_type);
    CHECK(*point.vessel_type == "Cargo");
    REQUIRE(point.flag_state);
    CHECK(*point.flag_state == "GBR");
    REQUIRE(point.heading_deg);
    CHECK(*point.heading_deg == Catch::Approx(142.0));
    REQUIRE(point.destination);
    CHECK(*point.destination == "London");
    REQUIRE(point.navigational_status);
    CHECK(*point.navigational_status == "Under way using engine");
}

TEST_CASE("AIS CSV loader keeps the minimal legacy schema valid")
{
    auto input = make_stream(
        "vessel_id,timestamp,latitude,longitude,speed_knots,course_deg\n"
        "FV-LEGACY-001,2026-06-16T05:00:00Z,51.5120,1.4220,8.4,145.0\n");

    const auto result = oceanwatchai::load_ais_csv(input);

    REQUIRE(result.warnings.empty());
    const auto* track = result.find_track("FV-LEGACY-001");
    REQUIRE(track != nullptr);
    REQUIRE(track->size() == 1);
    CHECK_FALSE(track->points().front().vessel_type);
    CHECK_FALSE(track->points().front().heading_deg);
}

TEST_CASE("AIS CSV loader skips malformed rows and returns warnings")
{
    auto input = make_stream(
        "vessel_id,timestamp,latitude,longitude,speed_knots,course_deg\n"
        "FV-OCEAN-001,2026-06-16T05:00:00Z,51.5120,1.4220,8.4,145.0\n"
        "FV-OCEAN-001,2026-06-16T05:05:00Z,not-a-latitude,1.4382,8.1,147.5\n"
        "FV-OCEAN-001,2026-06-16T05:10:00Z,51.5009,1.4541,-2.0,149.2\n"
        "FV-OCEAN-001,2026-06-16T05:15:00Z,51.4900,1.4700,7.3,151.0\n");

    const auto result = oceanwatchai::load_ais_csv(input);

    REQUIRE(result.warnings.size() == 2);
    CHECK(result.warnings[0].code == "ais_invalid_numeric_value");
    CHECK(result.warnings[0].warning_type == "invalid_numeric_value");
    CHECK(result.warnings[0].severity == "warning");
    REQUIRE(result.warnings[0].row_number);
    CHECK(*result.warnings[0].row_number == 3);
    REQUIRE(result.warnings[0].vessel_id);
    CHECK(*result.warnings[0].vessel_id == "FV-OCEAN-001");
    REQUIRE(result.warnings[0].raw_line);
    CHECK(result.warnings[0].raw_line->find("not-a-latitude") != std::string::npos);

    CHECK(result.warnings[1].code == "ais_invalid_numeric_value");
    REQUIRE(result.warnings[1].row_number);
    CHECK(*result.warnings[1].row_number == 4);
    CHECK(result.total_rows_read == 4);
    CHECK(result.skipped_row_count == 2);
    CHECK(result.point_count() == 2);

    const auto* track = result.find_track("FV-OCEAN-001");
    REQUIRE(track != nullptr);
    REQUIRE(track->size() == 2);
    CHECK(track->points()[0].timestamp == "2026-06-16T05:00:00Z");
    CHECK(track->points()[1].timestamp == "2026-06-16T05:15:00Z");
}

TEST_CASE("AIS CSV loader groups multiple vessels")
{
    auto input = make_stream(
        "vessel_id,timestamp,latitude,longitude,speed_knots,course_deg\n"
        "FV-OCEAN-002,2026-06-16T05:00:00Z,51.6200,1.3840,2.1,92.5\n"
        "FV-OCEAN-001,2026-06-16T05:00:00Z,51.5120,1.4220,8.4,145.0\n"
        "FV-OCEAN-002,2026-06-16T05:05:00Z,51.6211,1.3895,1.8,96.0\n");

    const auto result = oceanwatchai::load_ais_csv(input);

    REQUIRE(result.warnings.empty());
    REQUIRE(result.tracks.size() == 2);
    CHECK(result.total_rows_read == 3);
    CHECK(result.point_count() == 3);

    const auto* first_track = result.find_track("FV-OCEAN-001");
    const auto* second_track = result.find_track("FV-OCEAN-002");
    REQUIRE(first_track != nullptr);
    REQUIRE(second_track != nullptr);
    CHECK(first_track->size() == 1);
    CHECK(second_track->size() == 2);
}

TEST_CASE("AIS CSV loader sorts each vessel track by timestamp")
{
    auto input = make_stream(
        "vessel_id,timestamp,latitude,longitude,speed_knots,course_deg\n"
        "FV-OCEAN-001,2026-06-16T05:10:00Z,51.5009,1.4541,7.9,149.2\n"
        "FV-OCEAN-001,2026-06-16T05:00:00Z,51.5120,1.4220,8.4,145.0\n"
        "FV-OCEAN-001,2026-06-16T05:05:00Z,51.5065,1.4382,8.1,147.5\n");

    const auto result = oceanwatchai::load_ais_csv(input);

    REQUIRE(result.warnings.size() == 1);
    CHECK(result.warnings[0].code == "ais_non_monotonic_timestamp");
    CHECK(result.warnings[0].warning_type == "non_monotonic_timestamp");
    const auto* track = result.find_track("FV-OCEAN-001");
    REQUIRE(track != nullptr);
    REQUIRE(track->size() == 3);

    CHECK(track->points()[0].timestamp == "2026-06-16T05:00:00Z");
    CHECK(track->points()[1].timestamp == "2026-06-16T05:05:00Z");
    CHECK(track->points()[2].timestamp == "2026-06-16T05:10:00Z");
}

TEST_CASE("AIS CSV loader creates structured warnings for malformed rows")
{
    auto input = make_stream(
        "vessel_id,timestamp,latitude,longitude,speed_knots,course_deg\n"
        "FV-OCEAN-001,2026-06-16T05:00:00Z,51.5120,1.4220,8.4,145.0\n"
        "FV-OCEAN-001,2026-06-16T05:05:00Z,51.5065,1.4382,8.1\n");

    const auto result = oceanwatchai::load_ais_csv(input);

    REQUIRE(result.warnings.size() == 1);
    CHECK(result.warnings[0].code == "ais_malformed_row");
    CHECK(result.warnings[0].warning_type == "malformed_ais_row");
    REQUIRE(result.warnings[0].row_number);
    CHECK(*result.warnings[0].row_number == 3);
    CHECK(result.skipped_row_count == 1);
    CHECK(result.point_count() == 1);
}

TEST_CASE("AIS CSV loader creates structured warnings for missing required fields")
{
    auto input = make_stream(
        "vessel_id,timestamp,latitude,longitude,speed_knots,course_deg\n"
        ",2026-06-16T05:00:00Z,51.5120,1.4220,8.4,145.0\n"
        "FV-OCEAN-001,2026-06-16T05:05:00Z,51.5065,1.4382,8.1,147.5\n");

    const auto result = oceanwatchai::load_ais_csv(input);

    REQUIRE(result.warnings.size() == 1);
    CHECK(result.warnings[0].code == "ais_missing_required_field");
    CHECK(result.warnings[0].warning_type == "missing_required_field");
    CHECK_FALSE(result.warnings[0].vessel_id);
    CHECK(result.skipped_row_count == 1);
    CHECK(result.point_count() == 1);
}

TEST_CASE("AIS CSV loader creates structured warnings for invalid coordinates")
{
    auto input = make_stream(
        "vessel_id,timestamp,latitude,longitude,speed_knots,course_deg\n"
        "FV-OCEAN-001,2026-06-16T05:00:00Z,91.0,1.4220,8.4,145.0\n"
        "FV-OCEAN-001,2026-06-16T05:05:00Z,51.5065,1.4382,8.1,147.5\n");

    const auto result = oceanwatchai::load_ais_csv(input);

    REQUIRE(result.warnings.size() == 1);
    CHECK(result.warnings[0].code == "ais_invalid_coordinate");
    CHECK(result.warnings[0].warning_type == "invalid_coordinate");
    CHECK(result.skipped_row_count == 1);
    CHECK(result.point_count() == 1);
}

TEST_CASE("AIS CSV loader creates structured warnings for invalid timestamps")
{
    auto input = make_stream(
        "vessel_id,timestamp,latitude,longitude,speed_knots,course_deg\n"
        "FV-OCEAN-001,not-a-timestamp,51.5120,1.4220,8.4,145.0\n"
        "FV-OCEAN-001,2026-06-16T05:05:00Z,51.5065,1.4382,8.1,147.5\n");

    const auto result = oceanwatchai::load_ais_csv(input);

    REQUIRE(result.warnings.size() == 1);
    CHECK(result.warnings[0].code == "ais_invalid_timestamp");
    CHECK(result.warnings[0].warning_type == "invalid_timestamp");
    REQUIRE(result.warnings[0].vessel_id);
    CHECK(*result.warnings[0].vessel_id == "FV-OCEAN-001");
    CHECK(result.skipped_row_count == 1);
    CHECK(result.point_count() == 1);
}

TEST_CASE("AIS CSV loader warns on duplicate timestamps and unrealistic speeds without skipping rows")
{
    auto input = make_stream(
        "vessel_id,timestamp,latitude,longitude,speed_knots,course_deg\n"
        "FV-OCEAN-001,2026-06-16T05:00:00Z,51.5120,1.4220,8.4,145.0\n"
        "FV-OCEAN-001,2026-06-16T05:00:00Z,51.5065,1.4382,90.0,147.5\n");

    const auto result = oceanwatchai::load_ais_csv(input);

    REQUIRE(result.warnings.size() == 2);
    CHECK(result.warnings[0].code == "ais_duplicate_timestamp");
    CHECK(result.warnings[1].code == "ais_unrealistic_speed");
    CHECK(result.skipped_row_count == 0);
    CHECK(result.point_count() == 2);
}

TEST_CASE("AIS CSV loader rejects files missing required columns")
{
    auto input = make_stream(
        "vessel_id,timestamp,latitude,longitude,speed_knots\n"
        "FV-OCEAN-001,2026-06-16T05:00:00Z,51.5120,1.4220,8.4\n");

    CHECK_THROWS_AS(oceanwatchai::load_ais_csv(input), oceanwatchai::CsvLoadError);
}
