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

set(ais_path "${TEST_WORK_DIR}/geojson_test_ais.csv")
file(WRITE "${ais_path}"
"vessel_id,timestamp,latitude,longitude,speed_knots,course_deg\n"
"FV-GEOJSON-CLI-001,2026-06-16T00:00:00Z,50.25,10.25,2.0,0.0\n"
"FV-GEOJSON-CLI-001,2026-06-16T01:00:00Z,50.50,10.75,2.0,90.0\n"
"FV-GEOJSON-CLI-001,2026-06-16T04:00:00Z,50.75,11.25,10.0,180.0\n"
)

set(config_path "${TEST_WORK_DIR}/geojson_config.json")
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
set(geojson_path "${TEST_WORK_DIR}/nested/tracks.geojson")
run_cli_success(
    "CLI GeoJSON output run"
    --ais "${ais_path}"
    --run-id "cli-geojson-run"
    --config "${config_path}"
    --output "${csv_path}"
    --markdown-output "${markdown_path}"
    --json-output "${json_path}"
    --geojson-output "${geojson_path}"
)

foreach(output_path IN ITEMS "${csv_path}" "${markdown_path}" "${json_path}" "${geojson_path}")
    if(NOT EXISTS "${output_path}")
        message(FATAL_ERROR "CLI GeoJSON output run did not create ${output_path}")
    endif()
endforeach()

file(READ "${json_path}" json_report)
string(JSON run_id GET "${json_report}" run_metadata run_id)
if(NOT run_id STREQUAL "cli-geojson-run")
    message(FATAL_ERROR "JSON run_metadata.run_id was '${run_id}', expected cli-geojson-run")
endif()

string(JSON config_low_speed_max GET "${json_report}" config feature_extraction low_speed_max_knots)
if(NOT config_low_speed_max STREQUAL "4.5")
    message(FATAL_ERROR "JSON config did not include custom low_speed_max_knots: ${config_low_speed_max}")
endif()

file(READ "${geojson_path}" geojson_report)
string(JSON root_type GET "${geojson_report}" type)
if(NOT root_type STREQUAL "FeatureCollection")
    message(FATAL_ERROR "GeoJSON root type was '${root_type}', expected FeatureCollection")
endif()

string(JSON feature_type GET "${geojson_report}" features 0 properties feature_type)
if(NOT feature_type STREQUAL "vessel_track")
    message(FATAL_ERROR "GeoJSON first feature type was '${feature_type}', expected vessel_track")
endif()

string(JSON geometry_type GET "${geojson_report}" features 0 geometry type)
if(NOT geometry_type STREQUAL "LineString")
    message(FATAL_ERROR "GeoJSON first geometry type was '${geometry_type}', expected LineString")
endif()

string(JSON first_longitude GET "${geojson_report}" features 0 geometry coordinates 0 0)
string(JSON first_latitude GET "${geojson_report}" features 0 geometry coordinates 0 1)
if(NOT first_longitude STREQUAL "10.25" OR NOT first_latitude STREQUAL "50.25")
    message(FATAL_ERROR
        "GeoJSON coordinate order was [${first_longitude}, ${first_latitude}], expected [10.25, 50.25]"
    )
endif()

string(JSON risk_band GET "${geojson_report}" features 0 properties risk_band)
if(risk_band STREQUAL "")
    message(FATAL_ERROR "GeoJSON vessel risk_band was empty")
endif()

string(JSON feature_count LENGTH "${geojson_report}" features)
if(feature_count LESS 2)
    message(FATAL_ERROR "GeoJSON did not include analysis_event features")
endif()

set(found_analysis_event FALSE)
math(EXPR last_feature_index "${feature_count} - 1")
foreach(feature_index RANGE 0 ${last_feature_index})
    string(JSON current_feature_type GET "${geojson_report}" features ${feature_index} properties feature_type)
    if(current_feature_type STREQUAL "analysis_event")
        set(found_analysis_event TRUE)
        string(JSON event_id GET "${geojson_report}" features ${feature_index} properties event_id)
        string(JSON event_type GET "${geojson_report}" features ${feature_index} properties event_type)
        string(JSON event_geometry_type GET "${geojson_report}" features ${feature_index} geometry type)
        if(event_id STREQUAL "" OR event_type STREQUAL "")
            message(FATAL_ERROR "GeoJSON analysis_event feature was missing event_id or event_type")
        endif()
        if(NOT event_geometry_type STREQUAL "Point" AND NOT event_geometry_type STREQUAL "LineString")
            message(FATAL_ERROR "GeoJSON analysis_event geometry was ${event_geometry_type}")
        endif()
    endif()
endforeach()

if(NOT found_analysis_event)
    message(FATAL_ERROR "GeoJSON did not include any analysis_event feature")
endif()

set(sample_geojson_path "${TEST_WORK_DIR}/nested/sample_tracks.geojson")
run_cli_success(
    "CLI GeoJSON output with sample protected areas"
    --ais "${SOURCE_DIR}/data/sample/sample_ais.csv"
    --protected-areas "${SOURCE_DIR}/data/sample/protected_areas.geojson"
    --run-id "cli-geojson-sample-protected-areas"
    --geojson-output "${sample_geojson_path}"
)

file(READ "${sample_geojson_path}" sample_geojson_report)
string(JSON sample_feature_count LENGTH "${sample_geojson_report}" features)
if(sample_feature_count LESS 2)
    message(FATAL_ERROR "Sample protected-area GeoJSON did not include event features")
endif()

set(found_protected_area_event FALSE)
math(EXPR sample_last_feature_index "${sample_feature_count} - 1")
foreach(feature_index RANGE 0 ${sample_last_feature_index})
    string(JSON current_feature_type GET "${sample_geojson_report}" features ${feature_index} properties feature_type)
    if(current_feature_type STREQUAL "analysis_event")
        string(JSON event_area_name GET "${sample_geojson_report}" features ${feature_index} properties area_name)
        string(JSON event_area_geometry_type GET "${sample_geojson_report}" features ${feature_index} properties area_geometry_type)
        if(NOT event_area_name STREQUAL "null" AND NOT event_area_geometry_type STREQUAL "null")
            set(found_protected_area_event TRUE)
        endif()
    endif()
endforeach()

if(NOT found_protected_area_event)
    message(FATAL_ERROR "Sample protected-area GeoJSON did not include protected-area event properties")
endif()

set(unwritable_geojson_path "${TEST_WORK_DIR}/geojson_directory")
file(MAKE_DIRECTORY "${unwritable_geojson_path}")
run_cli_failure(
    "CLI unwritable GeoJSON output run"
    4
    "Unable to open GeoJSON output for writing"
    --ais "${ais_path}"
    --output "${TEST_WORK_DIR}/unwritable.csv"
    --markdown-output "${TEST_WORK_DIR}/unwritable.md"
    --geojson-output "${unwritable_geojson_path}"
)
