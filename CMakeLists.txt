cmake_minimum_required(VERSION 3.21)

project(
    OceanWatchAI
    VERSION 0.1.0
    DESCRIPTION "Maritime intelligence prototype for AIS trajectory analysis"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(OCEANWATCHAI_BUILD_TESTS "Build OceanWatchAI unit tests" ${PROJECT_IS_TOP_LEVEL})

include(FetchContent)

FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d
)

FetchContent_MakeAvailable(nlohmann_json)

add_library(oceanwatchai_core
    src/AnalysisConfig.cpp
    src/AisCsvLoader.cpp
    src/EventDetector.cpp
    src/FeatureExtractor.cpp
    src/GeoJsonWriter.cpp
    src/GeospatialUtils.cpp
    src/JsonReportWriter.cpp
    src/PolygonGeometry.cpp
    src/ProtectedAreaGeoJsonLoader.cpp
    src/ProtectedAreaProximity.cpp
    src/ReportWriter.cpp
    src/RunMetadata.cpp
    src/RiskScoringEngine.cpp
    src/StatisticalAnomalyDetector.cpp
    src/VesselTrack.cpp
)

add_library(OceanWatchAI::oceanwatchai ALIAS oceanwatchai_core)

target_include_directories(oceanwatchai_core
    PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_compile_features(oceanwatchai_core PUBLIC cxx_std_20)

target_link_libraries(oceanwatchai_core
    PRIVATE nlohmann_json::nlohmann_json
)

set_target_properties(oceanwatchai_core PROPERTIES
    OUTPUT_NAME oceanwatchai
)

if(MSVC)
    target_compile_options(oceanwatchai_core PRIVATE /W4 /permissive- /FS)
else()
    target_compile_options(oceanwatchai_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(OceanWatchAI
    src/main.cpp
)

target_link_libraries(OceanWatchAI
    PRIVATE OceanWatchAI::oceanwatchai
)

if(MSVC)
    target_compile_options(OceanWatchAI PRIVATE /FS)
endif()

set_target_properties(OceanWatchAI PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
)

if(OCEANWATCHAI_BUILD_TESTS)
    include(CTest)
    enable_testing()
    add_subdirectory(tests)
endif()
