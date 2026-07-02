include(FetchContent)

FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.6.0
)

FetchContent_MakeAvailable(Catch2)

if(MSVC)
    target_compile_options(Catch2 PRIVATE /Z7)
    target_compile_options(Catch2WithMain PRIVATE /Z7)
endif()

add_executable(oceanwatchai_tests
    AnalysisConfigTests.cpp
    AnalysisEventTests.cpp
    CsvLoaderTests.cpp
    EventDetectorTests.cpp
    FeatureExtractorTests.cpp
    GeoJsonWriterTests.cpp
    GeospatialUtilsTests.cpp
    JsonReportWriterTests.cpp
    PolygonGeometryTests.cpp
    ProtectedAreaGeoJsonLoaderTests.cpp
    ProtectedAreaModelTests.cpp
    ProtectedAreaProximityTests.cpp
    ReportWriterTests.cpp
    RiskScoringEngineTests.cpp
    RunMetadataTests.cpp
    StatisticalAnomalyDetectorTests.cpp
)

target_link_libraries(oceanwatchai_tests
    PRIVATE
        OceanWatchAI::oceanwatchai
        Catch2::Catch2WithMain
        nlohmann_json::nlohmann_json
)

target_compile_features(oceanwatchai_tests PRIVATE cxx_std_20)

target_compile_definitions(oceanwatchai_tests
    PRIVATE OCEANWATCHAI_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
)

if(MSVC)
    target_compile_options(oceanwatchai_tests PRIVATE /W4 /permissive- /FS)
else()
    target_compile_options(oceanwatchai_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)
catch_discover_tests(oceanwatchai_tests)

add_test(
    NAME cli_config_loading
    COMMAND
        "${CMAKE_COMMAND}"
        "-DCLI_EXECUTABLE=$<TARGET_FILE:OceanWatchAI>"
        "-DSOURCE_DIR=${PROJECT_SOURCE_DIR}"
        "-DTEST_WORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/cli_config_loading"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/CliConfigIntegrationTest.cmake
)

add_test(
    NAME cli_warnings_and_errors
    COMMAND
        "${CMAKE_COMMAND}"
        "-DCLI_EXECUTABLE=$<TARGET_FILE:OceanWatchAI>"
        "-DTEST_WORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/cli_warnings_and_errors"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/CliWarningsIntegrationTest.cmake
)

add_test(
    NAME cli_json_output
    COMMAND
        "${CMAKE_COMMAND}"
        "-DCLI_EXECUTABLE=$<TARGET_FILE:OceanWatchAI>"
        "-DSOURCE_DIR=${PROJECT_SOURCE_DIR}"
        "-DTEST_WORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/cli_json_output"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/CliJsonIntegrationTest.cmake
)

add_test(
    NAME cli_geojson_output
    COMMAND
        "${CMAKE_COMMAND}"
        "-DCLI_EXECUTABLE=$<TARGET_FILE:OceanWatchAI>"
        "-DSOURCE_DIR=${PROJECT_SOURCE_DIR}"
        "-DTEST_WORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/cli_geojson_output"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/CliGeoJsonIntegrationTest.cmake
)

add_test(
    NAME cli_protected_areas
    COMMAND
        "${CMAKE_COMMAND}"
        "-DCLI_EXECUTABLE=$<TARGET_FILE:OceanWatchAI>"
        "-DSOURCE_DIR=${PROJECT_SOURCE_DIR}"
        "-DTEST_WORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/cli_protected_areas"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/CliProtectedAreasIntegrationTest.cmake
)

add_test(
    NAME cli_stability
    COMMAND
        "${CMAKE_COMMAND}"
        "-DCLI_EXECUTABLE=$<TARGET_FILE:OceanWatchAI>"
        "-DSOURCE_DIR=${PROJECT_SOURCE_DIR}"
        "-DTEST_WORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/cli_stability"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/CliStabilityIntegrationTest.cmake
)

add_test(
    NAME phase1_end_to_end
    COMMAND
        "${CMAKE_COMMAND}"
        "-DCLI_EXECUTABLE=$<TARGET_FILE:OceanWatchAI>"
        "-DSOURCE_DIR=${PROJECT_SOURCE_DIR}"
        "-DTEST_WORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/phase1_end_to_end"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/Phase1EndToEndIntegrationTest.cmake
)

add_test(
    NAME phase3_end_to_end
    COMMAND
        "${CMAKE_COMMAND}"
        "-DCLI_EXECUTABLE=$<TARGET_FILE:OceanWatchAI>"
        "-DSOURCE_DIR=${PROJECT_SOURCE_DIR}"
        "-DTEST_WORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/phase3_end_to_end"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/Phase3EndToEndIntegrationTest.cmake
)
