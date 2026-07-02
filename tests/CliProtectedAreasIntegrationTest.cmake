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

function(run_cli_success case_name)
    execute_process(
        COMMAND "${CLI_EXECUTABLE}" ${ARGN}
        RESULT_VARIABLE result
        OUTPUT_VARIABLE stdout
        ERROR_VARIABLE stderr
    )

    if(NOT result EQUAL 0)
        message(FATAL_ERROR
            "${case_name} failed unexpectedly with exit code ${result}\n"
            "stdout:\n${stdout}\n"
            "stderr:\n${stderr}"
        )
    endif()
endfunction()

function(run_cli_failure case_name expected_code expected_text)
    execute_process(
        COMMAND "${CLI_EXECUTABLE}" ${ARGN}
        RESULT_VARIABLE result
        OUTPUT_VARIABLE stdout
        ERROR_VARIABLE stderr
    )

    if(NOT result EQUAL expected_code)
        message(FATAL_ERROR
            "${case_name} returned exit code ${result}, expected ${expected_code}\n"
            "stdout:\n${stdout}\n"
            "stderr:\n${stderr}"
        )
    endif()

    set(combined_output "${stdout}\n${stderr}")
    string(FIND "${combined_output}" "${expected_text}" expected_position)
    if(expected_position EQUAL -1)
        message(FATAL_ERROR
            "${case_name} did not report expected text: ${expected_text}\n"
            "stdout:\n${stdout}\n"
            "stderr:\n${stderr}"
        )
    endif()
endfunction()

file(REMOVE_RECURSE "${TEST_WORK_DIR}")
file(MAKE_DIRECTORY "${TEST_WORK_DIR}")

set(sample_ais "${SOURCE_DIR}/data/sample/sample_ais.csv")
set(sample_csv_areas "${SOURCE_DIR}/data/sample/protected_areas.csv")
set(sample_geojson_areas "${SOURCE_DIR}/data/sample/protected_areas.geojson")
set(default_config "${SOURCE_DIR}/configs/default_config.json")

run_cli_success(
    "CLI protected-area CSV run"
    --ais "${sample_ais}"
    --protected-areas "${sample_csv_areas}"
    --config "${default_config}"
    --csv-output "${TEST_WORK_DIR}/csv/report.csv"
    --markdown-output "${TEST_WORK_DIR}/csv/report.md"
    --json-output "${TEST_WORK_DIR}/csv/report.json"
)

set(geojson_csv "${TEST_WORK_DIR}/geojson/report.csv")
set(geojson_markdown "${TEST_WORK_DIR}/geojson/report.md")
set(geojson_json "${TEST_WORK_DIR}/geojson/report.json")
set(geojson_tracks "${TEST_WORK_DIR}/geojson/tracks.geojson")

run_cli_success(
    "CLI protected-area GeoJSON run"
    --ais "${sample_ais}"
    --protected-areas "${sample_geojson_areas}"
    --config "${default_config}"
    --run-id "cli-protected-area-geojson"
    --csv-output "${geojson_csv}"
    --markdown-output "${geojson_markdown}"
    --json-output "${geojson_json}"
    --geojson-output "${geojson_tracks}"
)

foreach(output_path IN ITEMS "${geojson_csv}" "${geojson_markdown}" "${geojson_json}" "${geojson_tracks}")
    if(NOT EXISTS "${output_path}")
        message(FATAL_ERROR "CLI protected-area GeoJSON run did not create ${output_path}")
    endif()
endforeach()

file(READ "${geojson_json}" json_report)
string(JSON protected_area_count GET "${json_report}" summary protected_area_count)
if(NOT protected_area_count STREQUAL "2")
    message(FATAL_ERROR "Expected 2 GeoJSON protected areas, found ${protected_area_count}")
endif()

string(JSON vessel_count LENGTH "${json_report}" vessels)
math(EXPR last_vessel_index "${vessel_count} - 1")
set(found_inside_result FALSE)
foreach(vessel_index RANGE 0 ${last_vessel_index})
    string(JSON summary_type TYPE "${json_report}" vessels ${vessel_index} protected_area_summary)
    if(summary_type STREQUAL "OBJECT")
        string(JSON inside_hours GET "${json_report}" vessels ${vessel_index} protected_area_summary total_time_inside_hours)
        if(inside_hours GREATER 0)
            set(found_inside_result TRUE)
        endif()
    endif()
endforeach()

if(NOT found_inside_result)
    message(FATAL_ERROR "GeoJSON protected areas did not produce a non-zero protected_area_summary")
endif()

file(READ "${geojson_markdown}" markdown_report)
string(FIND "${markdown_report}" "| Protected areas loaded | 2 |" protected_area_count_position)
if(protected_area_count_position EQUAL -1)
    message(FATAL_ERROR "Markdown report did not include the GeoJSON protected-area count")
endif()

string(FIND "${markdown_report}" "Protected-area source:" protected_area_source_position)
if(protected_area_source_position EQUAL -1)
    message(FATAL_ERROR "Markdown report did not include the protected-area source")
endif()

file(READ "${geojson_tracks}" geojson_report)
string(JSON entered_count GET "${geojson_report}" features 0 properties protected_area_entered_count)
if(NOT entered_count GREATER 0)
    message(FATAL_ERROR "GeoJSON vessel-track properties did not include protected-area entry results")
endif()

set(unsupported_path "${TEST_WORK_DIR}/protected_areas.txt")
file(WRITE "${unsupported_path}" "not a supported protected-area format\n")
run_cli_failure(
    "CLI unsupported protected-area extension run"
    3
    "Unsupported protected-area file extension"
    --ais "${sample_ais}"
    --protected-areas "${unsupported_path}"
    --csv-output "${TEST_WORK_DIR}/unsupported/report.csv"
)

set(malformed_geojson "${TEST_WORK_DIR}/malformed.geojson")
file(WRITE "${malformed_geojson}" "{ \"type\": \"FeatureCollection\", \"features\": ")
run_cli_failure(
    "CLI malformed protected-area GeoJSON run"
    3
    "Invalid protected-area GeoJSON"
    --ais "${sample_ais}"
    --protected-areas "${malformed_geojson}"
    --csv-output "${TEST_WORK_DIR}/malformed/report.csv"
)

run_cli_failure(
    "CLI missing protected-area GeoJSON run"
    3
    "Unable to open protected-area GeoJSON file"
    --ais "${sample_ais}"
    --protected-areas "${TEST_WORK_DIR}/missing.geojson"
    --csv-output "${TEST_WORK_DIR}/missing/report.csv"
)
