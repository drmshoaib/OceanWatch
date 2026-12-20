"""Compare a verified AIS extract with and without pinned protected-area boundaries."""

from __future__ import annotations

import argparse
import csv
import hashlib
import json
import statistics
import subprocess
from collections import Counter, defaultdict
from pathlib import Path


def file_sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def payload_sha256(report: dict) -> str:
    payload = {key: report[key] for key in ("summary", "vessels", "events", "warnings")}
    return hashlib.sha256(json.dumps(payload, sort_keys=True, separators=(",", ":")).encode()).hexdigest()


def score_components(vessel: dict, configuration: dict) -> tuple[float, float]:
    summary = vessel["protected_area_summary"]
    return (summary["total_time_inside_hours"] * configuration["inside_score_per_hour"],
            summary["total_time_near_hours"] * configuration["near_score_per_hour"])


def analyse(engine: Path, ais: Path, first_day_ais: Path, config: Path, areas: Path,
            manifest_path: Path, first_day_manifest_path: Path, output_dir: Path,
            expected_areas_sha256: str) -> dict:
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    if file_sha256(ais) != manifest["output_sha256"]:
        raise ValueError("Combined AIS does not match its manifest")
    first_day_manifest = json.loads(first_day_manifest_path.read_text(encoding="utf-8"))
    if (file_sha256(first_day_ais) != first_day_manifest["output_sha256"] or
            first_day_manifest["expected_date"] != manifest["dates"][0] or
            first_day_manifest["output_sha256"] != manifest["sources"][0]["output_sha256"]):
        raise ValueError("First-day AIS does not match the combined input")
    areas_sha256 = file_sha256(areas)
    if areas_sha256 != expected_areas_sha256:
        raise ValueError("Protected-area file does not match the pinned SHA-256")
    configuration = json.loads(config.read_text(encoding="utf-8"))["protected_area"]
    output_dir.mkdir(parents=True, exist_ok=False)

    reports = {}
    payloads = {}
    for scenario in ("first_day_without_areas", "first_day_with_areas", "without_areas", "with_areas"):
        scenario_dir = output_dir / scenario
        scenario_dir.mkdir()
        digests = []
        for attempt in (1, 2):
            output = scenario_dir / f"pass-{attempt}.json"
            scenario_ais = first_day_ais if scenario.startswith("first_day_") else ais
            command = [str(engine), "--ais", str(scenario_ais), "--config", str(config),
                       "--run-id", f"protected-area-{scenario}", "--json-output", str(output)]
            if scenario.endswith("with_areas"):
                command.extend(("--protected-areas", str(areas)))
            completed = subprocess.run(command, capture_output=True, text=True, timeout=180)
            if completed.returncode:
                raise RuntimeError(f"{scenario} pass {attempt} failed: {completed.stderr[-2000:]}")
            report = json.loads(output.read_text(encoding="utf-8"))
            digests.append(payload_sha256(report))
            if attempt == 1:
                reports[scenario] = report
        if digests[0] != digests[1]:
            raise AssertionError(f"{scenario} produced different payloads on two passes")
        payloads[scenario] = digests[0]

    baseline = reports["without_areas"]
    with_areas = reports["with_areas"]
    first_day = reports["first_day_without_areas"]
    first_day_with_areas = reports["first_day_with_areas"]
    expected_area_count = len(json.loads(areas.read_text(encoding="utf-8"))["features"])
    if baseline["summary"]["protected_area_count"] != 0 or (
        with_areas["summary"]["protected_area_count"] != expected_area_count
    ):
        raise AssertionError("The engine did not load the expected protected areas")
    baseline_vessels = {str(item["vessel_id"]): item for item in baseline["vessels"]}
    area_vessels = {str(item["vessel_id"]): item for item in with_areas["vessels"]}
    first_day_vessels = {str(item["vessel_id"]): item for item in first_day["vessels"]}
    first_day_area_vessels = {str(item["vessel_id"]): item for item in first_day_with_areas["vessels"]}
    if baseline_vessels.keys() != area_vessels.keys():
        raise AssertionError("The protected-area comparison changed the vessel set")
    if baseline["summary"]["valid_rows"] != manifest["counts"]["output_rows"]:
        raise AssertionError("The engine did not read all combined AIS rows")
    if first_day["summary"]["valid_rows"] != first_day_manifest["counts"]["output_rows"]:
        raise AssertionError("The engine did not read all first-day AIS rows")
    if not first_day_vessels.keys() <= baseline_vessels.keys():
        raise AssertionError("Combined AIS lost a first-day vessel")
    if first_day_area_vessels.keys() != first_day_vessels.keys():
        raise AssertionError("First-day protected areas changed the vessel set")

    vessels_by_day: dict[str, set[str]] = defaultdict(set)
    types_by_vessel: dict[str, set[str]] = defaultdict(set)
    with ais.open("r", encoding="utf-8", newline="") as source:
        for row in csv.DictReader(source):
            vessels_by_day[row["timestamp"][:10]].add(row["vessel_id"])
            types_by_vessel[row["vessel_id"]].add(row["vessel_type"])
    if set(vessels_by_day) != set(manifest["dates"]):
        raise AssertionError("Combined AIS dates do not match its manifest")
    common_day_vessels = set.intersection(*(vessels_by_day[day] for day in manifest["dates"]))
    duration_deltas = [abs(float(baseline_vessels[key]["risk_score"]) -
                           float(first_day_vessels[key]["risk_score"])) for key in first_day_vessels]

    visits = [visit for vessel in area_vessels.values()
              for visit in vessel["protected_area_summary"]["visits"]]
    if not any(visit["entered"] for visit in visits):
        raise AssertionError("No selected protected area was visited in the extract")
    scores = []
    uncapped_scores = []
    inside_contributions = []
    near_contributions = []
    for vessel in area_vessels.values():
        inside, near = score_components(vessel, configuration)
        inside_contributions.append(inside)
        near_contributions.append(near)
        uncapped_scores.append(inside + near)
        scores.append(min(100.0, inside + near))
    first_day_scores = {
        key: min(100.0, sum(score_components(vessel, configuration)))
        for key, vessel in first_day_area_vessels.items()
    }
    full_window_scores = {
        key: min(100.0, sum(score_components(vessel, configuration)))
        for key, vessel in area_vessels.items()
    }
    scores_by_type: dict[str, dict[str, int]] = defaultdict(
        lambda: {"vessels": 0, "nonzero_scores": 0, "capped_scores": 0})
    for key, vessel in area_vessels.items():
        vessel_types = types_by_vessel[key]
        group = next(iter(vessel_types)) if len(vessel_types) == 1 else "mixed"
        inside, near = score_components(vessel, configuration)
        scores_by_type[group]["vessels"] += 1
        scores_by_type[group]["nonzero_scores"] += inside + near > 0
        scores_by_type[group]["capped_scores"] += inside + near >= 100.0
    score_deltas = [abs(float(area_vessels[key]["risk_score"]) - float(baseline_vessels[key]["risk_score"]))
                    for key in baseline_vessels]
    return {
        "ais_sha256": manifest["output_sha256"],
        "config_sha256": file_sha256(config),
        "protected_areas_sha256": areas_sha256,
        "dates": manifest["dates"],
        "first_day_input_rows": first_day_manifest["counts"]["output_rows"],
        "first_day_vessels": len(first_day_vessels),
        "vessels_observed_on_all_days": len(common_day_vessels),
        "input_rows": manifest["counts"]["output_rows"],
        "vessels": len(area_vessels),
        "protected_areas": expected_area_count,
        "reproducible_payloads": True,
        "payload_sha256": payloads,
        "first_day_to_full_window_band_changes": sum(
            baseline_vessels[key]["risk_band"] != first_day_vessels[key]["risk_band"]
            for key in first_day_vessels
        ),
        "first_day_to_full_window_median_absolute_score_change": round(statistics.median(duration_deltas), 6),
        "first_day_to_full_window_max_absolute_score_change": round(max(duration_deltas), 6),
        "risk_band_changes": sum(area_vessels[key]["risk_band"] != baseline_vessels[key]["risk_band"]
                                 for key in baseline_vessels),
        "max_absolute_risk_score_change": round(max(score_deltas), 6),
        "protected_area_score_nonzero_vessels": sum(score > 0 for score in scores),
        "median_protected_area_score": round(statistics.median(scores), 6),
        "max_protected_area_score": round(max(scores), 6),
        "protected_area_score_capped_vessels": sum(score >= 100.0 for score in uncapped_scores),
        "protected_area_scores_by_vessel_type": dict(sorted(scores_by_type.items())),
        "first_day_protected_area_score_capped_vessels": sum(
            score >= 100.0 for score in first_day_scores.values()),
        "first_day_to_full_window_protected_area_score_changes": sum(
            abs(full_window_scores[key] - score) > 1e-9 for key, score in first_day_scores.items()),
        "first_day_to_full_window_max_absolute_protected_area_score_change": round(max(
            abs(full_window_scores[key] - score) for key, score in first_day_scores.items()), 6),
        "max_uncapped_protected_area_score": round(max(uncapped_scores), 6),
        "total_inside_score_contribution": round(sum(inside_contributions), 6),
        "total_near_score_contribution": round(sum(near_contributions), 6),
        "vessels_with_entry": sum(any(visit["entered"] for visit in vessel["protected_area_summary"]["visits"])
                                  for vessel in area_vessels.values()),
        "entered_visits": sum(visit["entered"] for visit in visits),
        "interpolated_only_visits": sum(visit["entered"] and visit["points_inside"] == 0 for visit in visits),
        "points_inside": sum(visit["points_inside"] for visit in visits),
        "time_inside_hours": round(sum(visit["time_inside_hours"] for visit in visits), 6),
        "area_visit_time_near_hours": round(sum(visit["time_near_hours"] for visit in visits), 6),
        "unique_time_near_hours": round(sum(
            vessel["protected_area_summary"]["total_time_near_hours"] for vessel in area_vessels.values()), 6),
        "event_types_without_areas": dict(sorted(Counter(event["event_type"] for event in baseline["events"]).items())),
        "event_types_with_areas": dict(sorted(Counter(event["event_type"] for event in with_areas["events"]).items())),
        "warning_codes_with_areas": dict(sorted(Counter(warning["code"] for warning in with_areas["warnings"]).items())),
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("engine", "ais", "first_day_ais", "config", "areas", "manifest",
                 "first_day_manifest", "output_dir", "result"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--areas-sha256", required=True)
    args = parser.parse_args()
    result = analyse(args.engine, args.ais, args.first_day_ais, args.config, args.areas,
                     args.manifest, args.first_day_manifest, args.output_dir, args.areas_sha256)
    args.result.write_text(json.dumps(result, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps({key: value for key, value in result.items() if not key.endswith("sha256")}, sort_keys=True))
