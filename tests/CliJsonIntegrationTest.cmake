cmake_minimum_required(VERSION 3.21)

if(NOT DEFINED CLI_EXECUTABLE)
    message(FATAL_ERROR "CLI_EXECUTABLE is required")
endif()

if(NOT DEFINED TEST_WORK_DIR)
    message(FATAL_ERROR "TEST_WORK_DIR is required")
endif()

if(NOT DEFINED SOURCE_DIR)
    message(FATAL_ERROR "SOURCE_DIR is required")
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

set(ais_path "${TEST_WORK_DIR}/json_test_ais.csv")
file(WRITE "${ais_path}"
"vessel_id,timestamp,latitude,longitude,speed_knots,course_deg,mmsi,imo,vessel_name,vessel_type,flag_state,heading,destination,navigational_status\n"
"FV-JSON-CLI-001,2026-06-16T00:00:00Z,0.0,0.0,2.0,0.0,235123456,IMO9876543,Ocean Watch,Cargo,GBR,0,London,Under way using engine\n"
"FV-JSON-CLI-001,2026-06-16T01:00:00Z,0.0,0.0,2.0,90.0,235123456,IMO9876543,Ocean Watch,Cargo,GBR,90,London,Under way using engine\n"
"FV-JSON-CLI-001,2026-06-16T04:00:00Z,0.0,0.0,10.0,180.0,235123456,IMO9876543,Ocean Watch,Cargo,GBR,180,London,Under way using engine\n"
)

set(config_path "${TEST_WORK_DIR}/json_config.json")
file(WRITE "${config_path}"
"{\n"
"  \"feature_extraction\": {\n"
"    \"low_speed_max_knots\": 4.5\n"
"  }\n"
"}\n"
)

set(csv_path "${TEST_WORK_DIR}/nested/report.csv")
set(markdown_path "${TEST_WORK_DIR}/nested/report.md")
set(json_path "${TEST_WORK_DIR}/nested/report.json")
run_cli_success(
    "CLI JSON output run"
    --ais "${ais_path}"
    --run-id "cli-json-run"
    --config "${config_path}"
    --output "${csv_path}"
    --markdown-output "${markdown_path}"
    --json-output "${json_path}"
)

if(NOT EXISTS "${csv_path}")
    message(FATAL_ERROR "CLI JSON output run did not create CSV output")
endif()

if(NOT EXISTS "${markdown_path}")
    message(FATAL_ERROR "CLI JSON output run did not create Markdown output")
endif()

if(NOT EXISTS "${json_path}")
    message(FATAL_ERROR "CLI JSON output run did not create JSON output")
endif()

file(READ "${json_path}" json_report)
string(JSON run_id GET "${json_report}" run_metadata run_id)
if(NOT run_id STREQUAL "cli-json-run")
    message(FATAL_ERROR "JSON run_metadata.run_id was '${run_id}', expected cli-json-run")
endif()

string(JSON config_low_speed_max GET "${json_report}" config feature_extraction low_speed_max_knots)
if(NOT config_low_speed_max STREQUAL "4.5")
    message(FATAL_ERROR "JSON config did not include custom low_speed_max_knots: ${config_low_speed_max}")
endif()

string(JSON vessel_count LENGTH "${json_report}" vessels)
if(NOT vessel_count EQUAL 1)
    message(FATAL_ERROR "JSON vessels length was ${vessel_count}, expected 1")
endif()

string(JSON risk_band GET "${json_report}" vessels 0 risk_band)
if(risk_band STREQUAL "")
    message(FATAL_ERROR "JSON vessel risk_band was empty")
endif()

string(JSON vessel_name GET "${json_report}" vessels 0 vessel_name)
if(NOT vessel_name STREQUAL "Ocean Watch")
    message(FATAL_ERROR "JSON vessel_name was '${vessel_name}', expected Ocean Watch")
endif()

string(JSON vessel_type GET "${json_report}" vessels 0 vessel_type)
if(NOT vessel_type STREQUAL "Cargo")
    message(FATAL_ERROR "JSON vessel_type was '${vessel_type}', expected Cargo")
endif()

string(JSON flag_state GET "${json_report}" vessels 0 flag_state)
if(NOT flag_state STREQUAL "GBR")
    message(FATAL_ERROR "JSON flag_state was '${flag_state}', expected GBR")
endif()

string(JSON root_event_count LENGTH "${json_report}" events)
if(root_event_count LESS 1)
    message(FATAL_ERROR "JSON root events array was empty; expected event evidence")
endif()

string(JSON vessel_event_count GET "${json_report}" vessels 0 event_count)
if(vessel_event_count LESS 1)
    message(FATAL_ERROR "JSON vessel event_count was ${vessel_event_count}; expected at least one event")
endif()

string(JSON vessel_event_ids_count LENGTH "${json_report}" vessels 0 event_ids)
if(vessel_event_ids_count LESS 1)
    message(FATAL_ERROR "JSON vessel event_ids array was empty")
endif()

string(JSON summary_event_count GET "${json_report}" summary event_count)
if(summary_event_count LESS 1)
    message(FATAL_ERROR "JSON summary event_count was ${summary_event_count}; expected at least one event")
endif()

string(JSON summary_vessel_count GET "${json_report}" summary vessel_count)
if(NOT summary_vessel_count EQUAL 1)
    message(FATAL_ERROR "JSON summary vessel_count was ${summary_vessel_count}, expected 1")
endif()

set(sample_json_path "${TEST_WORK_DIR}/nested/sample_geojson_protected_area_report.json")
run_cli_success(
    "CLI JSON output with sample GeoJSON protected areas"
    --ais "${SOURCE_DIR}/data/sample/sample_ais.csv"
    --protected-areas "${SOURCE_DIR}/data/sample/protected_areas.geojson"
    --run-id "cli-json-sample-protected-areas"
    --json-output "${sample_json_path}"
)

file(READ "${sample_json_path}" sample_json_report)
string(JSON sample_event_count LENGTH "${sample_json_report}" events)
if(sample_event_count LESS 1)
    message(FATAL_ERROR "Sample GeoJSON protected-area run did not produce any events")
endif()

set(found_protected_area_event FALSE)
math(EXPR sample_last_event_index "${sample_event_count} - 1")
foreach(event_index RANGE 0 ${sample_last_event_index})
    string(JSON event_type GET "${sample_json_report}" events ${event_index} event_type)
    if(event_type STREQUAL "PROTECTED_AREA_ENTRY" OR
       event_type STREQUAL "LOITERING_NEAR_BOUNDARY" OR
       event_type STREQUAL "LOW_SPEED_INSIDE_PROTECTED_AREA" OR
       event_type STREQUAL "AIS_GAP_NEAR_PROTECTED_AREA")
        set(found_protected_area_event TRUE)
    endif()
endforeach()

if(NOT found_protected_area_event)
    message(FATAL_ERROR "Sample GeoJSON protected-area run did not produce a protected-area event")
endif()

set(unwritable_json_path "${TEST_WORK_DIR}/json_directory")
file(MAKE_DIRECTORY "${unwritable_json_path}")
run_cli_failure(
    "CLI unwritable JSON output run"
    4
    "Unable to open JSON report for writing"
    --ais "${ais_path}"
    --output "${TEST_WORK_DIR}/unwritable.csv"
    --markdown-output "${TEST_WORK_DIR}/unwritable.md"
    --json-output "${unwritable_json_path}"
)
