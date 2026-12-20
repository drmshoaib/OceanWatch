from __future__ import annotations

import csv
from datetime import date
from pathlib import Path

import pytest

from scripts.adapt_noaa_ais import convert


HEADER = (
    "mmsi,base_date_time,longitude,latitude,sog,cog,heading,vessel_name,"
    "imo,call_sign,vessel_type,status,length,width,draft,cargo,transceiver\n"
)


def row(mmsi: str = "123456789", time: str = "2024-01-01 12:00:00", lon: str = "-70.0",
        lat: str = "42.0", sog: str = "4.2", cog: str = "120.0", vessel_type: str = "30") -> str:
    return f"{mmsi},{time},{lon},{lat},{sog},{cog},511,Fishing Boat,IMO1234567,TEST,{vessel_type},0,,,,,A\n"


def test_adapter_counts_quality_and_writes_canonical_csv(tmp_path: Path):
    source = tmp_path / "ais-2024-01-01.csv"
    source.write_text(
        HEADER
        + row()
        + row(lon="-70.1")
        + row(mmsi="987654321", time="2024-01-01 12:01:00")
        + row(mmsi="bad", time="2024-01-01 12:02:00")
        + row(lon="-120.0", time="2024-01-01 12:03:00")
        + row(sog="102.3", time="2024-01-01 12:04:00")
        + row(time="2024-01-02 12:05:00")
        + row(vessel_type="70", time="2024-01-01 12:06:00")
        + row(lat="bad", time="2024-01-01 12:07:00"),
        encoding="utf-8",
    )
    output = tmp_path / "normalised.csv"
    manifest_path = tmp_path / "manifest.json"

    manifest = convert(
        source, output, manifest_path,
        bbox=(-71.5, 41.5, -69.0, 43.5), expected_date=date(2024, 1, 1),
        source_url="https://example.test/ais.csv",
    )

    with output.open(newline="", encoding="utf-8") as converted:
        rows = list(csv.DictReader(converted))
    assert len(rows) == 2
    assert rows[0]["vessel_id"] == "123456789"
    assert rows[0]["timestamp"] == "2024-01-01T12:00:00Z"
    assert rows[0]["heading_deg"] == "511"
    assert rows[0]["vessel_name"] == "Fishing Boat"
    assert manifest["unique_vessels"] == 2
    assert manifest["counts"] == {
        "bbox_rows": 7,
        "conflicting_duplicate": 1,
        "duplicate_timestamp": 1,
        "invalid_coordinates": 1,
        "invalid_mmsi": 1,
        "invalid_speed_or_course": 1,
        "other_vessel_type": 1,
        "outside_bbox": 1,
        "outside_date": 1,
        "output_rows": 2,
        "selected_type_rows": 6,
        "source_rows": 9,
    }
    assert manifest["source_sha256"] and manifest["output_sha256"]
    assert manifest_path.is_file()


def test_adapter_rejects_oversized_selection_without_partial_output(tmp_path: Path):
    source = tmp_path / "source.csv"
    source.write_text(HEADER + row() + row(time="2024-01-01 12:01:00"), encoding="utf-8")
    output = tmp_path / "output.csv"
    manifest = tmp_path / "manifest.json"

    with pytest.raises(ValueError, match="exceeds"):
        convert(source, output, manifest, bbox=(-71.5, 41.5, -69.0, 43.5),
                expected_date=date(2024, 1, 1), max_rows=1)

    assert not output.exists()
    assert not manifest.exists()


def test_adapter_rejects_changed_source_schema(tmp_path: Path):
    source = tmp_path / "source.csv"
    source.write_text("mmsi,base_date_time\n123456789,2024-01-01 12:00:00\n", encoding="utf-8")
    output = tmp_path / "output.csv"

    with pytest.raises(ValueError, match="missing columns"):
        convert(source, output, tmp_path / "manifest.json", bbox=(-71.5, 41.5, -69.0, 43.5),
                expected_date=date(2024, 1, 1))

    assert not output.exists()


def test_adapter_orders_each_vessel_track_and_counts_source_reversals(tmp_path: Path):
    source = tmp_path / "source.csv"
    source.write_text(
        HEADER + row(time="2024-01-01 12:01:00") + row(time="2024-01-01 12:00:00"),
        encoding="utf-8",
    )
    output = tmp_path / "output.csv"
    manifest = convert(source, output, tmp_path / "manifest.json",
                       bbox=(-71.5, 41.5, -69.0, 43.5), expected_date=date(2024, 1, 1))

    with output.open(newline="", encoding="utf-8") as converted:
        rows = list(csv.DictReader(converted))
    assert [record["timestamp"] for record in rows] == [
        "2024-01-01T12:00:00Z", "2024-01-01T12:01:00Z",
    ]
    assert manifest["counts"]["non_monotonic_source_order"] == 1


def test_adapter_selects_multiple_types_and_preserves_each_code(tmp_path: Path):
    source = tmp_path / "source.csv"
    source.write_text(
        HEADER + row() + row(mmsi="987654321", vessel_type="37")
        + row(mmsi="111111111", vessel_type="70"), encoding="utf-8",
    )
    output = tmp_path / "output.csv"
    manifest = convert(source, output, tmp_path / "manifest.json",
                       bbox=(-71.5, 41.5, -69.0, 43.5), expected_date=date(2024, 1, 1),
                       vessel_type="30,37")
    with output.open(newline="", encoding="utf-8") as converted:
        rows = list(csv.DictReader(converted))
    assert {record["vessel_type"] for record in rows} == {"30", "37"}
    assert manifest["counts"]["output_rows"] == 2
    assert manifest["vessel_type"] == "30,37"
