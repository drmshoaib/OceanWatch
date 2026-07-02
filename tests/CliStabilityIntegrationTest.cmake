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

function(run_cli_capture_success case_name stdout_var)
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

    set(${stdout_var} "${stdout}" PARENT_SCOPE)
endfunction()

file(REMOVE_RECURSE "${TEST_WORK_DIR}")
file(MAKE_DIRECTORY "${TEST_WORK_DIR}")

set(ais_path "${TEST_WORK_DIR}/cli_stability_ais.csv")
file(WRITE "${ais_path}"
"vessel_id,timestamp,latitude,longitude,speed_knots,course_deg\n"
"FV-CLI-001,2026-06-16T00:00:00Z,50.25,10.25,2.0,0.0\n"
"FV-CLI-001,2026-06-16T01:00:00Z,50.50,10.75,2.0,90.0\n"
"FV-CLI-001,2026-06-16T04:00:00Z,50.75,11.25,10.0,180.0\n"
)

set(preferred_csv "${TEST_WORK_DIR}/preferred.csv")
run_cli_success(
    "CLI preferred CSV output run"
    --ais "${ais_path}"
    --csv-output "${preferred_csv}"
)
if(NOT EXISTS "${preferred_csv}")
    message(FATAL_ERROR "--csv-output did not create CSV output")
endif()

set(legacy_csv "${TEST_WORK_DIR}/legacy.csv")
run_cli_success(
    "CLI legacy CSV output run"
    --ais "${ais_path}"
    --output "${legacy_csv}"
)
if(NOT EXISTS "${legacy_csv}")
    message(FATAL_ERROR "--output did not create CSV output")
endif()

set(markdown_path "${TEST_WORK_DIR}/explicit.md")
run_cli_success(
    "CLI Markdown output run"
    --ais "${ais_path}"
    --markdown-output "${markdown_path}"
)
if(NOT EXISTS "${markdown_path}")
    message(FATAL_ERROR "--markdown-output did not create Markdown output")
endif()

set(text_path "${TEST_WORK_DIR}/legacy_text.md")
run_cli_success(
    "CLI legacy text output run"
    --ais "${ais_path}"
    --text-output "${text_path}"
)
if(NOT EXISTS "${text_path}")
    message(FATAL_ERROR "--text-output did not create Markdown output")
endif()

run_cli_capture_success("CLI version run" version_stdout --version)
string(FIND "${version_stdout}" "OceanWatchAI 0.1.0" version_position)
if(version_position EQUAL -1)
    message(FATAL_ERROR "--version output did not contain expected version:\n${version_stdout}")
endif()

run_cli_capture_success("CLI help run" help_stdout --help)
foreach(expected_flag IN ITEMS
        "--ais <path>"
        "--protected-areas <path>"
        "--config <path>"
        "--run-id <id>"
        "--csv-output <path>"
        "--output <path>"
        "--markdown-output <path>"
        "--text-output <path>"
        "--json-output <path>"
        "--geojson-output <path>"
        "--fail-on-warnings"
        "--version"
        "--help")
    string(FIND "${help_stdout}" "${expected_flag}" flag_position)
    if(flag_position EQUAL -1)
        message(FATAL_ERROR "--help output did not contain ${expected_flag}:\n${help_stdout}")
    endif()
endforeach()

run_cli_failure(
    "CLI conflicting CSV output run"
    2
    "Only one CSV output path should be supplied"
    --ais "${ais_path}"
    --output "${TEST_WORK_DIR}/legacy_conflict.csv"
    --csv-output "${TEST_WORK_DIR}/preferred_conflict.csv"
)

run_cli_failure(
    "CLI conflicting Markdown output run"
    2
    "Only one Markdown output path should be supplied"
    --ais "${ais_path}"
    --markdown-output "${TEST_WORK_DIR}/markdown_conflict.md"
    --text-output "${TEST_WORK_DIR}/text_conflict.md"
)

set(all_csv "${TEST_WORK_DIR}/all/report.csv")
set(all_markdown "${TEST_WORK_DIR}/all/report.md")
set(all_json "${TEST_WORK_DIR}/all/report.json")
set(all_geojson "${TEST_WORK_DIR}/all/tracks.geojson")
run_cli_success(
    "CLI all outputs run"
    --ais "${ais_path}"
    --protected-areas "${SOURCE_DIR}/data/sample/protected_areas.csv"
    --config "${SOURCE_DIR}/configs/default_config.json"
    --run-id "cli-stability-all"
    --csv-output "${all_csv}"
    --markdown-output "${all_markdown}"
    --json-output "${all_json}"
    --geojson-output "${all_geojson}"
)

foreach(output_path IN ITEMS "${all_csv}" "${all_markdown}" "${all_json}" "${all_geojson}")
    if(NOT EXISTS "${output_path}")
        message(FATAL_ERROR "CLI all outputs run did not create ${output_path}")
    endif()
endforeach()
