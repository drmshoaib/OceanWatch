from __future__ import annotations

import csv
import hashlib
import json
from pathlib import Path

import pytest

from scripts import select_cdfw_mpa
from scripts.combine_noaa_ais_days import combine, file_sha256


def write_day(root: Path, day: str, vessel: str, time: str) -> tuple[Path, Path]:
    ais = root / f"{day}.csv"
    with ais.open("w", encoding="utf-8", newline="") as target:
        writer = csv.DictWriter(target, fieldnames=["vessel_id", "timestamp", "latitude", "longitude"])
        writer.writeheader()
        writer.writerow({"vessel_id": vessel, "timestamp": f"{day}T{time}Z",
                         "latitude": "37.5", "longitude": "-122.5"})
    manifest = root / f"{day}.json"
    manifest.write_text(json.dumps({
        "output_sha256": file_sha256(ais), "source_sha256": "source-" + day,
        "expected_date": day, "bbox_west_south_east_north": [-123.5, 36, -120, 39],
        "vessel_type": "30", "counts": {"output_rows": 1},
    }), encoding="utf-8")
    return ais, manifest


def test_combined_extract_joins_one_vessel_across_midnight(tmp_path: Path):
    first = write_day(tmp_path, "2024-01-01", "222222222", "23:50:00")
    second = write_day(tmp_path, "2024-01-02", "222222222", "00:10:00")
    result = combine([first, second], tmp_path / "combined.csv", tmp_path / "combined.json")
    assert result["counts"]["output_rows"] == 2
    assert result["unique_vessels"] == 1
    assert result["dates"] == ["2024-01-01", "2024-01-02"]
    with (tmp_path / "combined.csv").open(newline="", encoding="utf-8") as source:
        assert [row["timestamp"] for row in csv.DictReader(source)] == [
            "2024-01-01T23:50:00Z", "2024-01-02T00:10:00Z",
        ]


def test_combined_extract_rejects_tampered_day(tmp_path: Path):
    first = write_day(tmp_path, "2024-01-01", "222222222", "23:50:00")
    second = write_day(tmp_path, "2024-01-02", "222222222", "00:10:00")
    second[0].write_text(second[0].read_text(encoding="utf-8") + "altered\n", encoding="utf-8")
    with pytest.raises(ValueError, match="does not match"):
        combine([first, second], tmp_path / "combined.csv", tmp_path / "combined.json")


def test_boundary_selection_checks_source_and_preserves_geometry(tmp_path: Path, monkeypatch):
    geometry = {"type": "Polygon", "coordinates": [[[0, 0], [1, 0], [1, 1], [0, 0]]]}
    source_document = {
        "type": "FeatureCollection",
        "crs": {"properties": {"name": "urn:ogc:def:crs:OGC:1.3:CRS84"}},
        "features": [
            {"properties": {"OBJECTID": identifier, "NAME": name, "Type": "SMR"}, "geometry": geometry}
            for identifier, name in select_cdfw_mpa.SELECTED.items()
        ],
    }
    source = tmp_path / "source.geojson"
    source.write_text(json.dumps(source_document), encoding="utf-8")
    monkeypatch.setattr(select_cdfw_mpa, "SOURCE_SHA256", hashlib.sha256(source.read_bytes()).hexdigest())
    output = tmp_path / "selected.geojson"
    result = select_cdfw_mpa.select(source, output)
    assert [feature["properties"]["name"] for feature in result["features"]] == [
        "Pillar Point SMCA", "Montara SMR",
    ]
    assert all(feature["geometry"] == geometry for feature in result["features"])
    assert json.loads(output.read_text(encoding="utf-8")) == result
