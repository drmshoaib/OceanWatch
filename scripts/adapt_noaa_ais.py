"""Convert a bounded NOAA Marine Cadastre AIS extract to OceanWatchAI CSV."""

from __future__ import annotations

import argparse
import csv
import hashlib
import io
import json
import math
import re
import subprocess
from collections import Counter
from contextlib import contextmanager
from datetime import date, datetime
from pathlib import Path
from typing import Iterator, TextIO


SOURCE_COLUMNS = {
    "mmsi", "base_date_time", "longitude", "latitude", "sog", "cog",
    "heading", "vessel_name", "imo", "vessel_type", "status",
}
OUTPUT_COLUMNS = (
    "vessel_id", "timestamp", "latitude", "longitude", "speed_knots",
    "course_deg", "mmsi", "imo", "vessel_name", "vessel_type",
    "heading_deg", "navigational_status",
)
TIME_PATTERN = re.compile(r"^\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}$")
DEFAULT_MAX_ROWS = 100_000
DEFAULT_MAX_BYTES = 64 * 1024 * 1024


def file_sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


@contextmanager
def open_source(path: Path) -> Iterator[TextIO]:
    if path.suffix.lower() != ".zst":
        with path.open("r", encoding="utf-8-sig", newline="") as source:
            yield source
        return
    process = subprocess.Popen(
        ["zstd", "-dc", str(path)], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
    )
    assert process.stdout is not None
    assert process.stderr is not None
    try:
        with io.TextIOWrapper(process.stdout, encoding="utf-8-sig", newline="") as source:
            yield source
        error = process.stderr.read().decode("utf-8", errors="replace")
        if process.wait() != 0:
            raise RuntimeError(f"zstd could not decode {path.name}: {error[-1000:]}")
    finally:
        if process.poll() is None:
            process.terminate()
            process.wait()
        process.stderr.close()


def parse_bbox(value: str) -> tuple[float, float, float, float]:
    try:
        west, south, east, north = (float(part) for part in value.split(","))
    except ValueError as exc:
        raise argparse.ArgumentTypeError("bbox must be west,south,east,north") from exc
    if not (-180 <= west < east <= 180 and -90 <= south < north <= 90):
        raise argparse.ArgumentTypeError("bbox coordinates are outside valid ranges")
    return west, south, east, north


def clean_text(value: str | None) -> str:
    return (value or "").replace("\r", " ").replace("\n", " ").strip()


def convert(
    source_path: Path,
    output_path: Path,
    manifest_path: Path,
    *,
    bbox: tuple[float, float, float, float],
    expected_date: date,
    vessel_type: str = "30",
    max_rows: int = DEFAULT_MAX_ROWS,
    max_bytes: int = DEFAULT_MAX_BYTES,
    source_url: str | None = None,
) -> dict[str, object]:
    if max_rows <= 0 or max_bytes <= 0:
        raise ValueError("max_rows and max_bytes must be positive")
    vessel_types = {code.strip() for code in vessel_type.split(",")}
    if not vessel_types or any(not code.isascii() or not code.isdigit() or len(code) != 2
                               for code in vessel_types):
        raise ValueError("vessel_type must contain comma-separated two-digit AIS codes")
    if output_path.exists() or manifest_path.exists():
        raise FileExistsError("Output and manifest paths must be new")
    counts: Counter[str] = Counter()
    seen: dict[tuple[str, str], tuple[float, float]] = {}
    last_time_by_mmsi: dict[str, str] = {}
    selected_rows: list[dict[str, object]] = []
    west, south, east, north = bbox
    output_path.parent.mkdir(parents=True, exist_ok=True)
    manifest_path.parent.mkdir(parents=True, exist_ok=True)

    try:
        with open_source(source_path) as source:
            reader = csv.DictReader(source)
            missing = SOURCE_COLUMNS - set(reader.fieldnames or ())
            if missing:
                raise ValueError(f"NOAA AIS source is missing columns: {', '.join(sorted(missing))}")
            for row in reader:
                counts["source_rows"] += 1
                try:
                    longitude = float(row["longitude"])
                    latitude = float(row["latitude"])
                    if not (math.isfinite(longitude) and math.isfinite(latitude)):
                        raise ValueError
                    if not (-180 <= longitude <= 180 and -90 <= latitude <= 90):
                        raise ValueError
                except (ValueError, TypeError):
                    counts["invalid_coordinates"] += 1
                    continue
                if not (west <= longitude <= east and south <= latitude <= north):
                    counts["outside_bbox"] += 1
                    continue
                counts["bbox_rows"] += 1
                observed_type = clean_text(row["vessel_type"])
                if observed_type not in vessel_types:
                    counts["other_vessel_type"] += 1
                    continue
                counts["selected_type_rows"] += 1

                mmsi = clean_text(row["mmsi"])
                if len(mmsi) != 9 or not mmsi.isascii() or not mmsi.isdigit():
                    counts["invalid_mmsi"] += 1
                    continue
                raw_time = clean_text(row["base_date_time"])
                if not TIME_PATTERN.fullmatch(raw_time):
                    counts["invalid_timestamp"] += 1
                    continue
                try:
                    timestamp = datetime.strptime(raw_time, "%Y-%m-%d %H:%M:%S")
                except ValueError:
                    counts["invalid_timestamp"] += 1
                    continue
                if timestamp.date() != expected_date:
                    counts["outside_date"] += 1
                    continue
                try:
                    speed = float(row["sog"])
                    course = float(row["cog"])
                    if not (math.isfinite(speed) and math.isfinite(course)):
                        raise ValueError
                    if not (0 <= speed < 102.3 and 0 <= course < 360):
                        raise ValueError
                except (ValueError, TypeError):
                    counts["invalid_speed_or_course"] += 1
                    continue

                utc_time = timestamp.strftime("%Y-%m-%dT%H:%M:%SZ")
                identity = (mmsi, utc_time)
                if identity in seen:
                    counts["duplicate_timestamp"] += 1
                    if seen[identity] != (longitude, latitude):
                        counts["conflicting_duplicate"] += 1
                    continue
                if len(seen) >= max_rows:
                    counts["over_limit"] += 1
                    continue
                seen[identity] = (longitude, latitude)
                if mmsi in last_time_by_mmsi and utc_time < last_time_by_mmsi[mmsi]:
                    counts["non_monotonic_source_order"] += 1
                last_time_by_mmsi[mmsi] = utc_time
                heading = clean_text(row["heading"])
                if heading:
                    try:
                        heading_value = float(heading)
                        if not math.isfinite(heading_value) or not (0 <= heading_value <= 360 or heading_value == 511):
                            raise ValueError
                    except ValueError:
                        heading = ""
                        counts["invalid_heading"] += 1
                selected_rows.append({
                    "vessel_id": mmsi,
                    "timestamp": utc_time,
                    "latitude": latitude,
                    "longitude": longitude,
                    "speed_knots": speed,
                    "course_deg": course,
                    "mmsi": mmsi,
                    "imo": clean_text(row["imo"]),
                    "vessel_name": clean_text(row["vessel_name"]),
                    "vessel_type": observed_type,
                    "heading_deg": heading,
                    "navigational_status": clean_text(row["status"]),
                })
                counts["output_rows"] += 1
        if counts["over_limit"]:
            raise ValueError("Selected data exceeds the configured row or byte limit; narrow the bbox or date")
        if counts["output_rows"] == 0:
            raise ValueError("No valid AIS rows matched the requested date, bbox and vessel type")
        selected_rows.sort(key=lambda item: (str(item["vessel_id"]), str(item["timestamp"])))
        with output_path.open("w", encoding="utf-8", newline="") as target:
            writer = csv.DictWriter(target, fieldnames=OUTPUT_COLUMNS, lineterminator="\n")
            writer.writeheader()
            writer.writerows(selected_rows)
        if output_path.stat().st_size > max_bytes:
            raise ValueError("Selected data exceeds the configured row or byte limit; narrow the bbox or date")
        manifest: dict[str, object] = {
            "source_name": source_path.name,
            "source_url": source_url,
            "source_sha256": file_sha256(source_path),
            "source_bytes": source_path.stat().st_size,
            "output_name": output_path.name,
            "output_sha256": file_sha256(output_path),
            "output_bytes": output_path.stat().st_size,
            "expected_date": expected_date.isoformat(),
            "bbox_west_south_east_north": bbox,
            "vessel_type": vessel_type,
            "max_rows": max_rows,
            "max_bytes": max_bytes,
            "counts": dict(sorted(counts.items())),
            "unique_vessels": len({identity[0] for identity in seen}),
        }
        manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8")
        return manifest
    except Exception:
        output_path.unlink(missing_ok=True)
        raise


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="NOAA CSV or csv.zst input")
    parser.add_argument("output", type=Path, help="New OceanWatchAI CSV output")
    parser.add_argument("manifest", type=Path, help="New quality and provenance JSON")
    parser.add_argument("--bbox", required=True, type=parse_bbox, help="west,south,east,north")
    parser.add_argument("--date", required=True, type=date.fromisoformat)
    parser.add_argument("--vessel-type", default="30", help="comma-separated AIS vessel type codes (30 is fishing)")
    parser.add_argument("--max-rows", type=int, default=DEFAULT_MAX_ROWS)
    parser.add_argument("--max-bytes", type=int, default=DEFAULT_MAX_BYTES)
    parser.add_argument("--source-url")
    arguments = parser.parse_args()
    manifest = convert(
        arguments.source, arguments.output, arguments.manifest,
        bbox=arguments.bbox, expected_date=arguments.date,
        vessel_type=arguments.vessel_type, max_rows=arguments.max_rows,
        max_bytes=arguments.max_bytes, source_url=arguments.source_url,
    )
    print(json.dumps({"output": str(arguments.output), "counts": manifest["counts"]}, sort_keys=True))


if __name__ == "__main__":
    main()
