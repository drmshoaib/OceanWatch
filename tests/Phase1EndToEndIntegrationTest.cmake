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
        --protected-areas "${SOURCE_DIR}/data/sample/protected_areas.csv"
        --config "${SOURCE_DIR}/configs/default_config.json"
        --run-id phase1-e2e-test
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
        "Phase 1 end-to-end CLI run failed with exit code ${result}\n"
        "stdout:\n${stdout}\n"
        "stderr:\n${stderr}"
    )
endif()

require_non_empty_file("${csv_path}" "CSV output")
require_non_empty_file("${markdown_path}" "Markdown output")
require_non_empty_file("${json_path}" "JSON output")
require_non_empty_file("${geojson_path}" "GeoJSON output")

file(READ "${json_path}" json_report)
foreach(required_key IN ITEMS run_metadata config vessels warnings summary)
    string(JSON json_member TYPE "${json_report}" "${required_key}")
    if(json_member STREQUAL "NOTFOUND")
        message(FATAL_ERROR "JSON report is missing root key '${required_key}'")
    endif()
endforeach()

string(JSON run_id GET "${json_report}" run_metadata run_id)
if(NOT run_id STREQUAL "phase1-e2e-test")
    message(FATAL_ERROR "JSON run_metadata.run_id was '${run_id}', expected phase1-e2e-test")
endif()

foreach(required_metadata_key IN ITEMS model_version reproducibility_command ais_input_hash protected_areas_hash config_hash total_rows_read valid_rows skipped_rows)
    string(JSON metadata_member TYPE "${json_report}" run_metadata "${required_metadata_key}")
    if(metadata_member STREQUAL "NOTFOUND")
        message(FATAL_ERROR "JSON run_metadata is missing '${required_metadata_key}'")
    endif()
endforeach()

foreach(required_summary_key IN ITEMS total_rows_read valid_rows skipped_rows vessel_count warning_count)
    string(JSON summary_member TYPE "${json_report}" summary "${required_summary_key}")
    if(summary_member STREQUAL "NOTFOUND")
        message(FATAL_ERROR "JSON summary is missing '${required_summary_key}'")
    endif()
endforeach()

string(JSON vessel_count LENGTH "${json_report}" vessels)
if(vessel_count LESS 1)
    message(FATAL_ERROR "JSON report did not contain any vessels")
endif()

string(JSON first_risk_score TYPE "${json_report}" vessels 0 risk_score)
if(first_risk_score STREQUAL "NOTFOUND")
    message(FATAL_ERROR "First JSON vessel is missing risk_score")
endif()

string(JSON first_risk_band TYPE "${json_report}" vessels 0 risk_band)
if(first_risk_band STREQUAL "NOTFOUND")
    message(FATAL_ERROR "First JSON vessel is missing risk_band")
endif()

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

string(JSON first_feature_type GET "${geojson_report}" features 0 properties feature_type)
if(NOT first_feature_type STREQUAL "vessel_track")
    message(FATAL_ERROR "First GeoJSON feature_type was '${first_feature_type}', expected vessel_track")
endif()
