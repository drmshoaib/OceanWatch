cmake_minimum_required(VERSION 3.21)

if(NOT DEFINED CLI_EXECUTABLE)
    message(FATAL_ERROR "CLI_EXECUTABLE is required")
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

set(warning_ais_path "${TEST_WORK_DIR}/warning_ais.csv")
file(WRITE "${warning_ais_path}"
"vessel_id,timestamp,latitude,longitude,speed_knots,course_deg\n"
"FV-WARN-001,2026-06-16T00:00:00Z,0.0,0.0,2.0,0.0\n"
"FV-WARN-001,not-a-timestamp,0.0,0.0,2.0,90.0\n"
"FV-WARN-001,2026-06-16T01:00:00Z,0.0,0.0,2.0,180.0\n"
)

set(warning_csv "${TEST_WORK_DIR}/warning.csv")
set(warning_md "${TEST_WORK_DIR}/warning.md")
run_cli_success(
    "CLI warning run"
    --ais "${warning_ais_path}"
    --run-id "cli-warning-run"
    --output "${warning_csv}"
    --markdown-output "${warning_md}"
)

file(READ "${warning_csv}" warning_report)
string(FIND "${warning_report}" "FV-WARN-001" warning_vessel_position)
if(warning_vessel_position EQUAL -1)
    message(FATAL_ERROR "CLI warning run did not process valid AIS rows:\n${warning_report}")
endif()

file(READ "${warning_md}" warning_markdown)
string(FIND "${warning_markdown}" "| Warnings | 1 |" warning_count_position)
if(warning_count_position EQUAL -1)
    message(FATAL_ERROR "CLI warning run did not populate metadata warning count:\n${warning_markdown}")
endif()

run_cli_failure(
    "CLI fail-on-warnings run"
    3
    "AIS input produced warnings and --fail-on-warnings is set"
    --ais "${warning_ais_path}"
    --fail-on-warnings
    --output "${TEST_WORK_DIR}/fail_on_warnings.csv"
)

run_cli_failure(
    "CLI missing-input run"
    3
    "Unable to open AIS CSV file"
    --ais "${TEST_WORK_DIR}/missing_ais.csv"
    --output "${TEST_WORK_DIR}/missing_input.csv"
)

set(invalid_config "${TEST_WORK_DIR}/invalid_config.json")
file(WRITE "${invalid_config}" "{ \"risk_scoring\": { \"route_anomaly_weight\": 0.5 } }\n")
run_cli_failure(
    "CLI invalid-config run"
    3
    "risk_scoring weights must sum to 1.0"
    --ais "${warning_ais_path}"
    --config "${invalid_config}"
    --output "${TEST_WORK_DIR}/invalid_config.csv"
)
