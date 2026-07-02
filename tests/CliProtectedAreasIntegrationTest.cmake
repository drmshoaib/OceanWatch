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

function(require_visit_geometry_type json_report expected_geometry_type case_name)
    string(JSON vessel_count LENGTH "${json_report}" vessels)
    if(vessel_count EQUAL 0)
        message(FATAL_ERROR "${case_name}: JSON report did not contain any vessels")
    endif()

    math(EXPR last_vessel_index "${vessel_count} - 1")
    set(found_geometry_type FALSE)
    foreach(vessel_index RANGE 0 ${last_vessel_index})
        string(JSON summary_type TYPE "${json_report}" vessels ${vessel_index} protected_area_summary)
        if(summary_type STREQUAL "OBJECT")
            string(JSON visit_count LENGTH "${json_report}" vessels ${vessel_index} protected_area_summary visits)
            if(visit_count GREATER 0)
                math(EXPR last_visit_index "${visit_count} - 1")
                foreach(visit_index RANGE 0 ${last_visit_index})
                    string(
                        JSON
                        geometry_type
                        GET
                        "${json_report}"
                        vessels
                        ${vessel_index}
                        protected_area_summary
                        visits
                        ${visit_index}
                        geometry_type
                    )
                    if(geometry_type STREQUAL expected_geometry_type)
                        set(found_geometry_type TRUE)
                    endif()
                endforeach()
            endif()
        endif()
    endforeach()

    if(NOT found_geometry_type)
        message(FATAL_ERROR "${case_name}: did not find protected-area geometry_type '${expected_geometry_type}'")
    endif()
endfunction()

function(require_geojson_property_geometry_type geojson_report expected_geometry_type case_name)
    string(JSON feature_count LENGTH "${geojson_report}" features)
    if(feature_count EQUAL 0)
        message(FATAL_ERROR "${case_name}: GeoJSON report did not contain any features")
    endif()

    math(EXPR last_feature_index "${feature_count} - 1")
    set(found_geometry_type FALSE)
    foreach(feature_index RANGE 0 ${last_feature_index})
        string(JSON feature_type GET "${geojson_report}" features ${feature_index} properties feature_type)
        if(feature_type STREQUAL "vessel_track")
            string(JSON geometry_types_type TYPE "${geojson_report}" features ${feature_index} properties protected_area_geometry_types)
            if(NOT geometry_types_type STREQUAL "ARRAY")
                continue()
            endif()
            string(JSON type_count LENGTH "${geojson_report}" features ${feature_index} properties protected_area_geometry_types)
            math(EXPR last_type_index "${type_count} - 1")
            foreach(type_index RANGE 0 ${last_type_index})
                string(
                    JSON
                    geometry_type
                    GET
                    "${geojson_report}"
                    features
                    ${feature_index}
                    properties
                    protected_area_geometry_types
                    ${type_index}
                )
                if(geometry_type STREQUAL expected_geometry_type)
                    set(found_geometry_type TRUE)
                endif()
            endforeach()
        endif()
    endforeach()

    if(NOT found_geometry_type)
        message(FATAL_ERROR "${case_name}: did not find GeoJSON property geometry type '${expected_geometry_type}'")
    endif()
endfunction()

file(REMOVE_RECURSE "${TEST_WORK_DIR}")
file(MAKE_DIRECTORY "${TEST_WORK_DIR}")

set(sample_ais "${SOURCE_DIR}/data/sample/sample_ais.csv")
set(sample_csv_areas "${SOURCE_DIR}/data/sample/protected_areas.csv")
set(sample_geojson_areas "${SOURCE_DIR}/data/sample/protected_areas.geojson")
set(default_config "${SOURCE_DIR}/configs/default_config.json")
set(csv_json "${TEST_WORK_DIR}/csv/report.json")

run_cli_success(
    "CLI protected-area CSV run"
    --ais "${sample_ais}"
    --protected-areas "${sample_csv_areas}"
    --config "${default_config}"
    --csv-output "${TEST_WORK_DIR}/csv/report.csv"
    --markdown-output "${TEST_WORK_DIR}/csv/report.md"
    --json-output "${csv_json}"
)

file(READ "${csv_json}" csv_json_report)
require_visit_geometry_type("${csv_json_report}" "Circle" "CLI protected-area CSV run")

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

string(FIND "${markdown_report}" "Area: Thames Estuary Polygon Reserve (Polygon)" polygon_markdown_position)
if(polygon_markdown_position EQUAL -1)
    message(FATAL_ERROR "Markdown report did not include protected-area Polygon geometry type")
endif()

string(FIND "${markdown_report}" "Area: North Sea MultiPolygon Reserve (MultiPolygon)" multipolygon_markdown_position)
if(multipolygon_markdown_position EQUAL -1)
    message(FATAL_ERROR "Markdown report did not include protected-area MultiPolygon geometry type")
endif()

file(READ "${geojson_tracks}" geojson_report)
string(JSON entered_count GET "${geojson_report}" features 0 properties protected_area_entered_count)
if(NOT entered_count GREATER 0)
    message(FATAL_ERROR "GeoJSON vessel-track properties did not include protected-area entry results")
endif()
require_visit_geometry_type("${json_report}" "Polygon" "CLI protected-area GeoJSON run")
require_visit_geometry_type("${json_report}" "MultiPolygon" "CLI protected-area GeoJSON run")
require_geojson_property_geometry_type("${geojson_report}" "Polygon" "CLI protected-area GeoJSON run")
require_geojson_property_geometry_type("${geojson_report}" "MultiPolygon" "CLI protected-area GeoJSON run")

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
