"""Measure deterministic-score sensitivity to incomplete AIS coverage."""

from __future__ import annotations

import argparse
import csv
import hashlib
import json
import statistics
import subprocess
from collections import Counter, defaultdict
from datetime import datetime, timedelta
from pathlib import Path

SEED = "oceanwatchai-phase2-coverage-v1"
VARIANTS = ("baseline", "retain_75_percent", "retain_50_percent", "two_hour_midpoint_gap")


def payload_hash(report: dict) -> str:
    payload = {name: report[name] for name in ("summary", "vessels", "events", "warnings")}
    return hashlib.sha256(json.dumps(payload, sort_keys=True, separators=(",", ":")).encode()).hexdigest()


def file_sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def select_rows(rows: list[dict[str, str]], variant: str) -> list[dict[str, str]]:
    if variant == "baseline":
        return rows
    by_vessel: dict[str, list[dict[str, str]]] = defaultdict(list)
    for row in rows:
        by_vessel[row["vessel_id"]].append(row)
    selected: set[tuple[str, str]] = set()
    for vessel_id, track in by_vessel.items():
        track.sort(key=lambda row: row["timestamp"])
        selected.add((vessel_id, track[0]["timestamp"]))
        selected.add((vessel_id, track[-1]["timestamp"]))
        if variant.startswith("retain_"):
            threshold = 75 if variant == "retain_75_percent" else 50
            for row in track:
                identifier = f"{SEED}|{vessel_id}|{row['timestamp']}".encode()
                if int.from_bytes(hashlib.sha256(identifier).digest()[:8], "big") % 100 < threshold:
                    selected.add((vessel_id, row["timestamp"]))
        elif variant == "two_hour_midpoint_gap":
            first = datetime.fromisoformat(track[0]["timestamp"].replace("Z", "+00:00"))
            last = datetime.fromisoformat(track[-1]["timestamp"].replace("Z", "+00:00"))
            centre = first + (last - first) / 2
            gap_start = centre - timedelta(hours=1)
            gap_end = centre + timedelta(hours=1)
            for row in track:
                timestamp = datetime.fromisoformat(row["timestamp"].replace("Z", "+00:00"))
                if not gap_start <= timestamp < gap_end:
                    selected.add((vessel_id, row["timestamp"]))
        else:
            raise ValueError(f"Unknown coverage variant: {variant}")
    return [row for row in rows if (row["vessel_id"], row["timestamp"]) in selected]


def analyse(engine: Path, ais: Path, config: Path, manifest_path: Path, output_dir: Path) -> dict:
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    if file_sha256(ais) != manifest["output_sha256"]:
        raise ValueError("Normalised AIS file does not match its manifest")
    with ais.open("r", encoding="utf-8", newline="") as source:
        reader = csv.DictReader(source)
        fieldnames = reader.fieldnames
        rows = list(reader)
    if not fieldnames or len(rows) != manifest["counts"]["output_rows"]:
        raise ValueError("Normalised AIS row count does not match its manifest")
    output_dir.mkdir(parents=True, exist_ok=False)
    results: dict[str, dict] = {}
    baseline_vessels: dict[str, dict] = {}
    baseline_top: set[str] = set()
    for variant in VARIANTS:
        selected = select_rows(rows, variant)
        variant_dir = output_dir / variant
        variant_dir.mkdir()
        variant_ais = variant_dir / "ais.csv"
        with variant_ais.open("w", encoding="utf-8", newline="") as target:
            writer = csv.DictWriter(target, fieldnames=fieldnames, lineterminator="\n")
            writer.writeheader()
            writer.writerows(selected)
        reports = []
        for attempt in (1, 2):
            run_dir = variant_dir / f"pass-{attempt}"
            run_dir.mkdir()
            command = [
                str(engine), "--ais", str(variant_ais), "--config", str(config),
                "--run-id", f"coverage-{variant}",
                "--csv-output", str(run_dir / "risk_report.csv"),
                "--markdown-output", str(run_dir / "risk_report.md"),
                "--json-output", str(run_dir / "risk_report.json"),
                "--geojson-output", str(run_dir / "tracks.geojson"),
            ]
            completed = subprocess.run(command, capture_output=True, text=True, timeout=180)
            if completed.returncode:
                raise RuntimeError(f"{variant} pass {attempt} failed: {completed.stderr[-2000:]}")
            reports.append(json.loads((run_dir / "risk_report.json").read_text(encoding="utf-8")))
        digests = [payload_hash(report) for report in reports]
        if digests[0] != digests[1]:
            raise AssertionError(f"{variant} was not reproducible")
        report = reports[0]
        vessels = {str(item["vessel_id"]): item for item in report["vessels"]}
        if variant == "baseline":
            baseline_vessels = vessels
            baseline_top = set(sorted(vessels, key=lambda key: (-float(vessels[key]["risk_score"]), key))[:10])
        if vessels.keys() != baseline_vessels.keys():
            raise AssertionError(f"{variant} changed the vessel set")
        deltas = [abs(float(vessels[key]["risk_score"]) - float(baseline_vessels[key]["risk_score"]))
                  for key in vessels]
        top = set(sorted(vessels, key=lambda key: (-float(vessels[key]["risk_score"]), key))[:10])
        results[variant] = {
            "input_rows": len(selected),
            "removed_rows": len(rows) - len(selected),
            "input_sha256": file_sha256(variant_ais),
            "payload_sha256": digests[0],
            "reproducible_payload": True,
            "vessels": len(vessels),
            "event_types": dict(sorted(Counter(str(event["event_type"]) for event in report["events"]).items())),
            "warning_codes": dict(sorted(Counter(str(warning.get("code", "unknown")) for warning in report["warnings"]).items())),
            "risk_bands": dict(sorted(Counter(str(item["risk_band"]) for item in vessels.values()).items())),
            "changed_risk_bands": sum(vessels[key]["risk_band"] != baseline_vessels[key]["risk_band"] for key in vessels),
            "median_absolute_score_change": round(statistics.median(deltas), 6),
            "max_absolute_score_change": round(max(deltas), 6),
            "top_10_overlap": len(top & baseline_top),
        }
    return {
        "method": "Deterministic SHA-256 thinning with track endpoints retained; a centred two-hour gap per vessel",
        "seed": SEED,
        "source_input_sha256": manifest["output_sha256"],
        "config_sha256": file_sha256(config),
        "variants": results,
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("engine", "ais", "config", "manifest", "output_dir", "result"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    result = analyse(args.engine.resolve(), args.ais, args.config.resolve(), args.manifest, args.output_dir)
    args.result.write_text(json.dumps(result, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps({name: {key: value for key, value in item.items() if key not in {"input_sha256", "payload_sha256"}}
                      for name, item in result["variants"].items()}, sort_keys=True))
