"""Combine verified daily NOAA extracts into one ordered, bounded AIS file."""

from __future__ import annotations

import argparse
import csv
import hashlib
import json
from datetime import date, timedelta
from pathlib import Path

MAX_ROWS = 100_000
MAX_BYTES = 64 * 1024 * 1024


def file_sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def combine(inputs: list[tuple[Path, Path]], output: Path, manifest_path: Path) -> dict:
    if len(inputs) < 2:
        raise ValueError("At least two daily extracts are required")
    if output.exists() or manifest_path.exists():
        raise FileExistsError("Output and manifest paths must be new")

    rows: list[dict[str, str]] = []
    sources = []
    fieldnames = None
    dates = []
    first_manifest = json.loads(inputs[0][1].read_text(encoding="utf-8"))
    for ais_path, source_manifest_path in inputs:
        source_manifest = json.loads(source_manifest_path.read_text(encoding="utf-8"))
        if file_sha256(ais_path) != source_manifest["output_sha256"]:
            raise ValueError(f"Daily extract does not match its manifest: {ais_path.name}")
        day = date.fromisoformat(source_manifest["expected_date"])
        dates.append(day)
        if (source_manifest["bbox_west_south_east_north"] != first_manifest["bbox_west_south_east_north"]
                or source_manifest["vessel_type"] != first_manifest["vessel_type"]):
            raise ValueError("Daily extracts have different spatial or vessel-type filters")
        with ais_path.open("r", encoding="utf-8", newline="") as source:
            reader = csv.DictReader(source)
            if fieldnames is None:
                fieldnames = reader.fieldnames
            elif reader.fieldnames != fieldnames:
                raise ValueError("Daily extracts have different columns")
            daily_rows = list(reader)
        if len(daily_rows) != source_manifest["counts"]["output_rows"]:
            raise ValueError("Daily extract row count does not match its manifest")
        if any(row["timestamp"][:10] != day.isoformat() for row in daily_rows):
            raise ValueError("Daily extract contains a timestamp outside its declared date")
        rows.extend(daily_rows)
        if len(rows) > MAX_ROWS:
            raise ValueError("Combined AIS exceeds the row limit")
        sources.append({
            "date": day.isoformat(),
            "source_sha256": source_manifest["source_sha256"],
            "output_sha256": source_manifest["output_sha256"],
            "output_rows": len(daily_rows),
        })
    if len(set(dates)) != len(dates) or sorted(dates) != dates or any(
        later - earlier != timedelta(days=1) for earlier, later in zip(dates, dates[1:])
    ):
        raise ValueError("Daily extracts must have distinct, consecutive dates in order")

    rows.sort(key=lambda row: (row["vessel_id"], row["timestamp"]))
    if any((first["vessel_id"], first["timestamp"]) == (second["vessel_id"], second["timestamp"])
           for first, second in zip(rows, rows[1:])):
        raise ValueError("Combined AIS contains duplicate vessel timestamps")
    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open("w", encoding="utf-8", newline="") as target:
        writer = csv.DictWriter(target, fieldnames=fieldnames, lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)
    if output.stat().st_size > MAX_BYTES:
        output.unlink()
        raise ValueError("Combined AIS exceeds the byte limit")
    manifest = {
        "dates": [day.isoformat() for day in dates],
        "bbox_west_south_east_north": first_manifest["bbox_west_south_east_north"],
        "vessel_type": first_manifest["vessel_type"],
        "sources": sources,
        "output_sha256": file_sha256(output),
        "output_bytes": output.stat().st_size,
        "counts": {"output_rows": len(rows)},
        "unique_vessels": len({row["vessel_id"] for row in rows}),
    }
    manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    return manifest


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("daily", nargs="+", type=Path, help="Daily AIS files in date order")
    parser.add_argument("--manifests", nargs="+", required=True, type=Path)
    args = parser.parse_args()
    if len(args.daily) != len(args.manifests):
        parser.error("daily files and manifests must have the same length")
    result = combine(list(zip(args.daily, args.manifests)), args.output, args.manifest)
    print(json.dumps({"dates": result["dates"], "rows": result["counts"]["output_rows"],
                      "vessels": result["unique_vessels"]}))
