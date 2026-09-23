from __future__ import annotations

import copy
import json
import os
import tempfile
import uuid
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Iterable

from .runner import EngineRunRequest, EngineRunner


MAX_AIS_UPLOAD_BYTES = 100 * 1024 * 1024
MAX_REFERENCE_UPLOAD_BYTES = 25 * 1024 * 1024


class AnalysisExecutionError(RuntimeError):
    """Raised when an uploaded analysis cannot produce a complete report bundle."""


@dataclass(frozen=True)
class UploadedAsset:
    filename: str
    data: bytes


@dataclass(frozen=True)
class AnalysisBundle:
    run_id: str
    report: dict[str, Any]
    geojson: dict[str, Any]
    csv_report: bytes
    markdown_report: bytes
    json_report: bytes
    geojson_report: bytes
    stdout: str = ""
    stderr: str = ""


def configured_engine_path() -> Path | None:
    value = os.environ.get("OCEANWATCHAI_ENGINE_EXE")
    return Path(value).expanduser().resolve() if value else None


def load_report_bundle(output_dir: Path, *, run_id: str | None = None) -> AnalysisBundle:
    output_dir = Path(output_dir)
    paths = {
        "csv": output_dir / "risk_report.csv",
        "markdown": output_dir / "risk_report.md",
        "json": output_dir / "risk_report.json",
        "geojson": output_dir / "tracks.geojson",
    }
    missing = [path.name for path in paths.values() if not path.is_file()]
    if missing:
        raise AnalysisExecutionError(
            f"Analysis did not produce the required output files: {', '.join(missing)}"
        )

    json_bytes = paths["json"].read_bytes()
    geojson_bytes = paths["geojson"].read_bytes()
    try:
        report = json.loads(json_bytes)
        geojson = json.loads(geojson_bytes)
    except json.JSONDecodeError as exc:
        raise AnalysisExecutionError(f"Analysis produced invalid JSON: {exc}") from exc

    if not isinstance(report, dict) or not isinstance(geojson, dict):
        raise AnalysisExecutionError("Analysis outputs must contain JSON objects.")

    metadata = report.get("run_metadata")
    metadata_run_id = metadata.get("run_id") if isinstance(metadata, dict) else None
    return AnalysisBundle(
        run_id=str(run_id or metadata_run_id or "analysis-run"),
        report=report,
        geojson=geojson,
        csv_report=paths["csv"].read_bytes(),
        markdown_report=paths["markdown"].read_bytes(),
        json_report=json_bytes,
        geojson_report=geojson_bytes,
    )


def load_packaged_demo(repo_root: Path) -> AnalysisBundle:
    output_dir = Path(repo_root) / "backend_data" / "demo-sample-run" / "outputs"
    return load_report_bundle(output_dir, run_id="demo-sample-run")


def run_uploaded_analysis(
    repo_root: Path,
    *,
    ais: UploadedAsset,
    config: UploadedAsset,
    protected_areas: UploadedAsset | None = None,
    engine_executable: Path | None = None,
    run_id: str | None = None,
    timeout_seconds: int = 120,
) -> AnalysisBundle:
    repo_root = Path(repo_root).resolve()
    _validate_asset(ais, allowed_suffixes={".csv"}, max_bytes=MAX_AIS_UPLOAD_BYTES, role="AIS")
    _validate_asset(config, allowed_suffixes={".json"}, max_bytes=MAX_REFERENCE_UPLOAD_BYTES, role="config")
    if protected_areas is not None:
        _validate_asset(
            protected_areas,
            allowed_suffixes={".csv", ".geojson", ".json"},
            max_bytes=MAX_REFERENCE_UPLOAD_BYTES,
            role="protected-area",
        )

    resolved_run_id = _normalise_run_id(run_id)
    with tempfile.TemporaryDirectory(prefix="oceanwatchai-streamlit-") as temp_dir_value:
        temp_dir = Path(temp_dir_value)
        uploads_dir = temp_dir / "uploads"
        output_dir = temp_dir / "outputs"
        uploads_dir.mkdir()
        output_dir.mkdir()

        ais_path = uploads_dir / "ais.csv"
        config_path = uploads_dir / "config.json"
        ais_path.write_bytes(ais.data)
        config_path.write_bytes(config.data)

        protected_path: Path | None = None
        if protected_areas is not None:
            protected_path = uploads_dir / f"protected_areas{Path(protected_areas.filename).suffix.lower()}"
            protected_path.write_bytes(protected_areas.data)

        runner = EngineRunner(
            repo_root=repo_root,
            engine_executable=engine_executable,
            timeout_seconds=timeout_seconds,
        )
        request = EngineRunRequest(
            run_id=resolved_run_id,
            ais_path=ais_path,
            protected_areas_path=protected_path,
            config_path=config_path,
            csv_output=output_dir / "risk_report.csv",
            markdown_output=output_dir / "risk_report.md",
            json_output=output_dir / "risk_report.json",
            geojson_output=output_dir / "tracks.geojson",
        )
        result = runner.run(request)
        if result.return_code != 0:
            detail = result.stderr.strip() or result.stdout.strip() or "The engine returned no diagnostic output."
            raise AnalysisExecutionError(
                f"OceanWatchAI engine exited with code {result.return_code}: {detail}"
            )

        bundle = load_report_bundle(output_dir, run_id=resolved_run_id)
        return AnalysisBundle(
            run_id=bundle.run_id,
            report=bundle.report,
            geojson=bundle.geojson,
            csv_report=bundle.csv_report,
            markdown_report=bundle.markdown_report,
            json_report=bundle.json_report,
            geojson_report=bundle.geojson_report,
            stdout=result.stdout,
            stderr=result.stderr,
        )


def filter_vessels(
    vessels: Iterable[dict[str, Any]],
    *,
    risk_bands: set[str] | None = None,
    minimum_score: float = 0.0,
    protected_only: bool = False,
    ais_gap_only: bool = False,
) -> list[dict[str, Any]]:
    filtered: list[dict[str, Any]] = []
    for vessel in vessels:
        if risk_bands and str(vessel.get("risk_band")) not in risk_bands:
            continue
        if _number(vessel.get("risk_score")) < minimum_score:
            continue
        protected_summary = vessel.get("protected_area_summary")
        if protected_only and not _has_protected_activity(protected_summary):
            continue
        if ais_gap_only and _number(vessel.get("ais_gap_count")) <= 0 and _number(vessel.get("max_gap_hours")) <= 0:
            continue
        filtered.append(vessel)
    return sorted(
        filtered,
        key=lambda vessel: (-_number(vessel.get("risk_score")), str(vessel.get("vessel_id", ""))),
    )


def prepare_map_geojson(geojson: dict[str, Any], vessel_id: str | None = None) -> dict[str, Any]:
    prepared = copy.deepcopy(geojson)
    features = prepared.get("features")
    if not isinstance(features, list):
        prepared["features"] = []
        return prepared

    selected: list[dict[str, Any]] = []
    for feature in features:
        if not isinstance(feature, dict):
            continue
        properties = feature.get("properties")
        if not isinstance(properties, dict):
            properties = {}
            feature["properties"] = properties
        if vessel_id and properties.get("vessel_id") != vessel_id:
            continue

        is_event = properties.get("feature_type") == "analysis_event"
        colour = _severity_colour(properties.get("severity")) if is_event else _risk_colour(properties.get("risk_band"))
        properties["_display_colour"] = colour
        properties["_line_width"] = 5 if vessel_id else 3
        properties["_point_radius"] = 90 if is_event else 45
        selected.append(feature)

    prepared["features"] = selected
    return prepared


def map_centre(geojson: dict[str, Any]) -> tuple[float, float, int]:
    coordinates: list[tuple[float, float]] = []
    for feature in geojson.get("features", []):
        if not isinstance(feature, dict):
            continue
        geometry = feature.get("geometry")
        if isinstance(geometry, dict):
            coordinates.extend(_coordinate_pairs(geometry.get("coordinates")))

    if not coordinates:
        return 0.0, 0.0, 1

    longitudes = [coordinate[0] for coordinate in coordinates]
    latitudes = [coordinate[1] for coordinate in coordinates]
    longitude = sum(longitudes) / len(longitudes)
    latitude = sum(latitudes) / len(latitudes)
    span = max(max(longitudes) - min(longitudes), max(latitudes) - min(latitudes))
    if span < 0.02:
        zoom = 12
    elif span < 0.1:
        zoom = 10
    elif span < 0.5:
        zoom = 8
    elif span < 2.0:
        zoom = 6
    else:
        zoom = 3
    return latitude, longitude, zoom


def _validate_asset(asset: UploadedAsset, *, allowed_suffixes: set[str], max_bytes: int, role: str) -> None:
    suffix = Path(asset.filename).suffix.lower()
    if suffix not in allowed_suffixes:
        allowed = ", ".join(sorted(allowed_suffixes))
        raise AnalysisExecutionError(f"{role} upload must use one of these extensions: {allowed}")
    if not asset.data:
        raise AnalysisExecutionError(f"{role} upload is empty.")
    if len(asset.data) > max_bytes:
        raise AnalysisExecutionError(f"{role} upload exceeds the {max_bytes // (1024 * 1024)} MB limit.")


def _normalise_run_id(run_id: str | None) -> str:
    candidate = (run_id or "").strip()
    if not candidate:
        return f"streamlit-{uuid.uuid4().hex[:12]}"
    if len(candidate) > 80 or any(not (character.isalnum() or character in "_.-") for character in candidate):
        raise AnalysisExecutionError(
            "Run ID must be 1-80 characters using letters, numbers, underscore, dot, or hyphen."
        )
    return candidate


def _has_protected_activity(summary: Any) -> bool:
    if not isinstance(summary, dict):
        return False
    if _number(summary.get("total_time_inside_hours")) > 0 or _number(summary.get("total_time_near_hours")) > 0:
        return True
    visits = summary.get("visits")
    return isinstance(visits, list) and any(
        isinstance(visit, dict)
        and (
            bool(visit.get("entered"))
            or _number(visit.get("points_inside")) > 0
            or _number(visit.get("points_near")) > 0
        )
        for visit in visits
    )


def _coordinate_pairs(value: Any) -> list[tuple[float, float]]:
    if (
        isinstance(value, list)
        and len(value) >= 2
        and isinstance(value[0], (int, float))
        and isinstance(value[1], (int, float))
    ):
        return [(float(value[0]), float(value[1]))]
    if isinstance(value, list):
        pairs: list[tuple[float, float]] = []
        for child in value:
            pairs.extend(_coordinate_pairs(child))
        return pairs
    return []


def _number(value: Any) -> float:
    try:
        return float(value or 0.0)
    except (TypeError, ValueError):
        return 0.0


def _risk_colour(risk_band: Any) -> list[int]:
    return {
        "Low": [56, 189, 148, 220],
        "Medium": [244, 183, 64, 230],
        "High": [242, 120, 75, 235],
        "Critical": [217, 70, 92, 240],
    }.get(str(risk_band), [112, 145, 169, 210])


def _severity_colour(severity: Any) -> list[int]:
    return {
        "Low": [82, 177, 229, 230],
        "Medium": [244, 183, 64, 235],
        "High": [242, 120, 75, 240],
        "Critical": [217, 70, 92, 245],
    }.get(str(severity), [160, 174, 192, 220])
