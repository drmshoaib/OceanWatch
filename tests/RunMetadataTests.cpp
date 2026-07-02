#include "oceanwatchai/RunMetadata.hpp"

#include "oceanwatchai/Version.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <regex>
#include <string>
#include <vector>

namespace {

void write_text_file(const std::filesystem::path& path, const std::string& content)
{
    std::ofstream output{path, std::ios::binary};
    output << content;
}

} // namespace

TEST_CASE("Run metadata generates provenance identifiers and timestamp")
{
    const auto metadata = oceanwatchai::make_run_metadata(oceanwatchai::RunMetadataInput{
        .command_line_arguments = {"OceanWatchAI.exe", "--ais", "ais.csv"},
        .ais_input_file = "ais.csv",
        .total_rows_read = 4,
        .valid_rows = 3,
        .skipped_rows = 1,
        .vessel_count = 2,
        .warning_count = 1,
    });

    const std::regex iso_like_timestamp{R"(^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}Z$)"};

    CHECK_FALSE(metadata.run_id.empty());
    CHECK(std::regex_match(metadata.generated_at, iso_like_timestamp));
    CHECK_FALSE(metadata.software_version.empty());
    CHECK(metadata.software_version == std::string{oceanwatchai::OCEANWATCHAI_VERSION});
    CHECK(metadata.command_line_arguments == std::vector<std::string>{"OceanWatchAI.exe", "--ais", "ais.csv"});
}

TEST_CASE("Run metadata respects a provided run identifier")
{
    const auto metadata = oceanwatchai::make_run_metadata(oceanwatchai::RunMetadataInput{
        .run_id = "operator-supplied-run-42",
        .ais_input_file = "ais.csv",
    });

    CHECK(metadata.run_id == "operator-supplied-run-42");
}

TEST_CASE("Run metadata hashes config files for provenance")
{
    const auto output_dir = std::filesystem::temp_directory_path() / "oceanwatchai_run_metadata_tests";
    std::filesystem::remove_all(output_dir);
    std::filesystem::create_directories(output_dir);

    const auto first_config = output_dir / "first_config.json";
    const auto second_config = output_dir / "second_config.json";
    write_text_file(first_config, "{ \"risk_scoring\": { \"loitering_weight\": 0.30 } }\n");
    write_text_file(second_config, "{ \"risk_scoring\": { \"loitering_weight\": 0.31 } }\n");

    const auto first_metadata = oceanwatchai::make_run_metadata(oceanwatchai::RunMetadataInput{
        .ais_input_file = "ais.csv",
        .config_file = first_config,
    });
    const auto second_metadata = oceanwatchai::make_run_metadata(oceanwatchai::RunMetadataInput{
        .ais_input_file = "ais.csv",
        .config_file = second_config,
    });

    REQUIRE(first_metadata.config_hash);
    REQUIRE(second_metadata.config_hash);
    CHECK(first_metadata.config_hash->size() == 16);
    CHECK(second_metadata.config_hash->size() == 16);
    CHECK(first_metadata.config_hash != second_metadata.config_hash);

    const auto no_config_metadata = oceanwatchai::make_run_metadata(oceanwatchai::RunMetadataInput{
        .ais_input_file = "ais.csv",
    });
    CHECK_FALSE(no_config_metadata.config_hash);

    std::filesystem::remove_all(output_dir);
}

TEST_CASE("Run metadata stores row and entity counts")
{
    const auto metadata = oceanwatchai::make_run_metadata(oceanwatchai::RunMetadataInput{
        .ais_input_file = "ais.csv",
        .protected_areas_file = "protected.csv",
        .total_rows_read = 12,
        .valid_rows = 9,
        .skipped_rows = 3,
        .vessel_count = 4,
        .protected_area_count = 2,
        .warning_count = 3,
        .error_count = 1,
    });

    CHECK(metadata.total_rows_read == 12);
    CHECK(metadata.valid_rows == 9);
    CHECK(metadata.skipped_rows == 3);
    CHECK(metadata.vessel_count == 4);
    CHECK(metadata.protected_area_count == 2);
    CHECK(metadata.warning_count == 3);
    CHECK(metadata.error_count == 1);
}
