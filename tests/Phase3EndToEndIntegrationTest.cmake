cmake_minimum_required(VERSION 3.21)

if(NOT DEFINED CLI_EXECUTABLE)
    message(FATAL_ERROR "CLI_EXECUTABLE is required")
endif()

if(NOT DEFINED SOURCE_DIR)
    message(FATAL_ERROR "SOURCE_DIR is required")
endif()

if(NOT DEFINED TEST_WORK_DIR)
    message(FATAL_ERROR "TEST_WORK_DIR is required")
endif()

function(require_non_empty_file file_path description)
    if(NOT EXISTS "${file_path}")
        message(FATAL_ERROR "${description} was not created: ${file_path}")
    endif()

    file(SIZE "${file_path}" file_size)
    if(file_size EQUAL 0)
        message(FATAL_ERROR "${description} is empty: ${file_path}")
    endif()
endfunction()

file(REMOVE_RECURSE "${TEST_WORK_DIR}")
file(MAKE_DIRECTORY "${TEST_WORK_DIR}")

set(csv_path "${TEST_WORK_DIR}/risk_report.csv")
set(markdown_path "${TEST_WORK_DIR}/risk_report.md")
set(json_path "${TEST_WORK_DIR}/risk_report.json")
set(geojson_path "${TEST_WORK_DIR}/tracks.geojson")

execute_process(
    COMMAND
        "${CLI_EXECUTABLE}"
        --ais "${SOURCE_DIR}/data/sample/sample_ais.csv"
        --protected-areas "${SOURCE_DIR}/data/sample/protected_areas.geojson"
        --config "${SOURCE_DIR}/configs/default_config.json"
        --run-id phase3-e2e-test
        --csv-output "${csv_path}"
        --markdown-output "${markdown_path}"
        --json-output "${json_path}"
        --geojson-output "${geojson_path}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE stdout
    ERROR_VARIABLE stderr
)

if(NOT result EQUAL 0)
    message(FATAL_ERROR
        "Phase 3 end-to-end CLI run failed with exit code ${result}\n"
        "stdout:\n${stdout}\n"
        "stderr:\n${stderr}"
    )
endif()

require_non_empty_file("${csv_path}" "CSV output")
require_non_empty_file("${markdown_path}" "Markdown output")
require_non_empty_file("${json_path}" "JSON output")
require_non_empty_file("${geojson_path}" "GeoJSON output")

file(READ "${markdown_path}" markdown_report)
string(FIND "${markdown_report}" "Event Evidence" event_evidence_position)
if(event_evidence_position EQUAL -1)
    message(FATAL_ERROR "Markdown report does not contain the Event Evidence section")
endif()

file(READ "${json_path}" json_report)
string(JSON events_type TYPE "${json_report}" events)
if(NOT events_type STREQUAL "ARRAY")
    message(FATAL_ERROR "JSON report root events member is not an array")
endif()

string(JSON summary_event_count_type TYPE "${json_report}" summary event_count)
if(NOT summary_event_count_type STREQUAL "NUMBER")
    message(FATAL_ERROR "JSON summary is missing numeric event_count")
endif()

string(JSON event_count LENGTH "${json_report}" events)
if(event_count LESS 1)
    message(FATAL_ERROR "JSON report did not contain any analysis events")
endif()

string(JSON vessel_count LENGTH "${json_report}" vessels)
if(vessel_count LESS 1)
    message(FATAL_ERROR "JSON report did not contain any vessels")
endif()

math(EXPR last_vessel_index "${vessel_count} - 1")
foreach(vessel_index RANGE 0 ${last_vessel_index})
    string(JSON vessel_event_count_type TYPE "${json_report}" vessels ${vessel_index} event_count)
    if(NOT vessel_event_count_type STREQUAL "NUMBER")
        message(FATAL_ERROR "JSON vessel ${vessel_index} is missing numeric event_count")
    endif()

    string(JSON vessel_event_ids_type TYPE "${json_report}" vessels ${vessel_index} event_ids)
    if(NOT vessel_event_ids_type STREQUAL "ARRAY")
        message(FATAL_ERROR "JSON vessel ${vessel_index} is missing event_ids array")
    endif()
endforeach()

file(READ "${geojson_path}" geojson_report)
string(JSON geojson_type GET "${geojson_report}" type)
if(NOT geojson_type STREQUAL "FeatureCollection")
    message(FATAL_ERROR "GeoJSON root type was '${geojson_type}', expected FeatureCollection")
endif()

string(JSON geojson_features_type TYPE "${geojson_report}" features)
if(NOT geojson_features_type STREQUAL "ARRAY")
    message(FATAL_ERROR "GeoJSON features member is not an array")
endif()

string(JSON geojson_feature_count LENGTH "${geojson_report}" features)
if(geojson_feature_count LESS 1)
    message(FATAL_ERROR "GeoJSON report did not contain any features")
endif()

set(found_vessel_track FALSE)
set(found_analysis_event FALSE)
math(EXPR last_feature_index "${geojson_feature_count} - 1")
foreach(feature_index RANGE 0 ${last_feature_index})
    string(JSON feature_type GET "${geojson_report}" features ${feature_index} properties feature_type)
    if(feature_type STREQUAL "vessel_track")
        set(found_vessel_track TRUE)
    elseif(feature_type STREQUAL "analysis_event")
        set(found_analysis_event TRUE)
    endif()
endforeach()

if(NOT found_vessel_track)
    message(FATAL_ERROR "GeoJSON report did not contain a vessel_track feature")
endif()

if(NOT found_analysis_event)
    message(FATAL_ERROR "GeoJSON report did not contain an analysis_event feature")
endif()
