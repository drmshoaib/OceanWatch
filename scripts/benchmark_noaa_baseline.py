"""Run the deterministic engine twice on a normalised AIS extract."""

from __future__ import annotations

import argparse
import hashlib
import json
import resource
import subprocess
import time
from collections import Counter
from pathlib import Path


def payload_hash(report: dict) -> str:
    payload = {name: report[name] for name in ("summary", "vessels", "events", "warnings")}
    return hashlib.sha256(json.dumps(payload, sort_keys=True, separators=(",", ":")).encode()).hexdigest()


def benchmark(engine: Path, ais: Path, config: Path, output_dir: Path, manifest_path: Path) -> dict:
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    digest = hashlib.sha256()
    with ais.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(block)
    if digest.hexdigest() != manifest["output_sha256"]:
        raise ValueError("Normalised AIS file does not match its manifest")
    version = subprocess.check_output([str(engine), "--version"], text=True).strip()
    output_dir.mkdir(parents=True, exist_ok=False)
    results = []
    for number in (1, 2):
        run_dir = output_dir / f"pass-{number}"
        run_dir.mkdir()
        command = [
            str(engine), "--ais", str(ais), "--config", str(config),
            "--run-id", f"noaa-gulf-{manifest['expected_date']}",
            "--csv-output", str(run_dir / "risk_report.csv"),
            "--markdown-output", str(run_dir / "risk_report.md"),
            "--json-output", str(run_dir / "risk_report.json"),
            "--geojson-output", str(run_dir / "tracks.geojson"),
        ]
        start = time.perf_counter()
        completed = subprocess.run(command, capture_output=True, text=True, timeout=180, check=False)
        elapsed = time.perf_counter() - start
        if completed.returncode:
            raise RuntimeError(f"Engine pass {number} failed: {completed.stderr[-2000:]}")
        report = json.loads((run_dir / "risk_report.json").read_text(encoding="utf-8"))
        results.append({
            "elapsed_seconds": round(elapsed, 3),
            "child_peak_rss_kib_upper_bound": resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss,
            "payload_sha256": payload_hash(report),
            "summary": report["summary"],
            "warning_codes": dict(sorted(Counter(str(item.get("code", "unknown")) for item in report["warnings"]).items())),
            "event_types": dict(sorted(Counter(str(item.get("event_type", "unknown")) for item in report["events"]).items())),
            "risk_bands": dict(sorted(Counter(str(item.get("risk_band", "unknown")) for item in report["vessels"]).items())),
            "report_bytes": {path.name: path.stat().st_size for path in run_dir.iterdir()},
        })
    if results[0]["payload_sha256"] != results[1]["payload_sha256"]:
        raise AssertionError("The two runs produced different vessel, event, warning or summary payloads")
    output = {
        "engine_version": version,
        "input_sha256": manifest["output_sha256"],
        "input_rows": manifest["counts"]["output_rows"],
        "reproducible_payload": True,
        "passes": results,
    }
    return output


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("engine", type=Path)
    parser.add_argument("ais", type=Path)
    parser.add_argument("config", type=Path)
    parser.add_argument("output_dir", type=Path)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("result", type=Path)
    args = parser.parse_args()
    result = benchmark(args.engine, args.ais, args.config, args.output_dir, args.manifest)
    args.result.write_text(json.dumps(result, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps({"reproducible_payload": result["reproducible_payload"], "passes": result["passes"]}, sort_keys=True))
