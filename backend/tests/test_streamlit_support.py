from __future__ import annotations

import json
from pathlib import Path

import pytest

from oceanwatch_backend.streamlit_support import (
    AnalysisExecutionError,
    UploadedAsset,
    filter_vessels,
    load_report_bundle,
    map_centre,
    prepare_map_geojson,
    run_uploaded_analysis,
)


def test_load_report_bundle_reads_all_download_formats(tmp_path: Path):
    (tmp_path / "risk_report.csv").write_text("vessel_id,risk_score\nV-1,25\n", encoding="utf-8")
    (tmp_path / "risk_report.md").write_text("# Report\n", encoding="utf-8")
    (tmp_path / "risk_report.json").write_text(
        json.dumps({"run_metadata": {"run_id": "run-1"}, "vessels": []}),
        encoding="utf-8",
    )
    (tmp_path / "tracks.geojson").write_text(
        json.dumps({"type": "FeatureCollection", "features": []}),
        encoding="utf-8",
    )

    bundle = load_report_bundle(tmp_path)

    assert bundle.run_id == "run-1"
    assert bundle.csv_report.startswith(b"vessel_id")
    assert bundle.markdown_report == b"# Report\n"
    assert bundle.geojson["type"] == "FeatureCollection"


def test_load_report_bundle_reports_missing_outputs(tmp_path: Path):
    with pytest.raises(AnalysisExecutionError, match="required output files"):
        load_report_bundle(tmp_path)


def test_filter_vessels_applies_review_filters_and_risk_ordering():
    vessels = [
        {
            "vessel_id": "low",
            "risk_band": "Low",
            "risk_score": 10,
            "ais_gap_count": 0,
        },
        {
            "vessel_id": "high",
            "risk_band": "High",
            "risk_score": 72,
            "ais_gap_count": 2,
            "protected_area_summary": {"total_time_inside_hours": 1.5},
        },
        {
            "vessel_id": "medium",
            "risk_band": "Medium",
            "risk_score": 43,
            "ais_gap_count": 1,
        },
    ]

    assert [vessel["vessel_id"] for vessel in filter_vessels(vessels)] == ["high", "medium", "low"]
    assert [
        vessel["vessel_id"]
        for vessel in filter_vessels(
            vessels,
            risk_bands={"High"},
            minimum_score=50,
            protected_only=True,
            ais_gap_only=True,
        )
    ] == ["high"]


def test_prepare_map_geojson_filters_vessel_and_adds_display_properties():
    source = {
        "type": "FeatureCollection",
        "features": [
            {
                "type": "Feature",
                "geometry": {"type": "LineString", "coordinates": [[1.0, 51.0], [1.1, 51.1]]},
                "properties": {"feature_type": "vessel_track", "vessel_id": "V-1", "risk_band": "High"},
            },
            {
                "type": "Feature",
                "geometry": {"type": "Point", "coordinates": [2.0, 52.0]},
                "properties": {"feature_type": "analysis_event", "vessel_id": "V-2", "severity": "Critical"},
            },
        ],
    }

    prepared = prepare_map_geojson(source, "V-1")

    assert len(prepared["features"]) == 1
    assert prepared["features"][0]["properties"]["_display_colour"] == [242, 120, 75, 235]
    assert "_display_colour" not in source["features"][0]["properties"]
    latitude, longitude, zoom = map_centre(prepared)
    assert latitude == pytest.approx(51.05)
    assert longitude == pytest.approx(1.05)
    assert zoom == 8


def test_uploaded_analysis_rejects_wrong_ais_extension_before_engine_lookup(tmp_path: Path):
    with pytest.raises(AnalysisExecutionError, match="AIS upload"):
        run_uploaded_analysis(
            tmp_path,
            ais=UploadedAsset("ais.json", b"{}"),
            config=UploadedAsset("config.json", b"{}"),
        )


def test_uploaded_analysis_rejects_invalid_run_id_before_engine_lookup(tmp_path: Path):
    with pytest.raises(AnalysisExecutionError, match="Run ID"):
        run_uploaded_analysis(
            tmp_path,
            ais=UploadedAsset("ais.csv", b"vessel_id\nV-1\n"),
            config=UploadedAsset("config.json", b"{}"),
            run_id="invalid run id",
        )
