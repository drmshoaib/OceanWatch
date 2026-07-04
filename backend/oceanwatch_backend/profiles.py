from __future__ import annotations

import json
import math
import re
from dataclasses import dataclass
from pathlib import Path
from typing import Any


DEFAULT_PROFILE_ID = "default"
SUPPORTED_PROFILE_SCHEMA_VERSION = 1
PROFILE_ID_PATTERN = re.compile(r"^[A-Za-z0-9_.-]{1,80}$")

REQUIRED_CONFIG_KEYS: dict[str, tuple[str, ...]] = {
    "feature_extraction": (
        "low_speed_min_knots",
        "low_speed_max_knots",
        "high_turning_threshold_deg",
        "ais_gap_threshold_hours",
        "suspicious_manoeuvre_turning_weight",
        "suspicious_manoeuvre_gap_weight",
    ),
    "risk_scoring": (
        "loitering_weight",
        "ais_gap_weight",
        "low_speed_weight",
        "turning_weight",
        "route_anomaly_weight",
        "ais_gap_threshold_hours",
        "severe_ais_gap_hours",
        "max_gap_scale_hours",
        "gap_count_scale",
        "elevated_component_threshold",
    ),
    "risk_bands": (
        "low_upper_bound",
        "medium_upper_bound",
        "high_upper_bound",
    ),
    "protected_area": (
        "near_buffer_km",
        "loitering_time_threshold_hours",
        "inside_score_per_hour",
        "near_score_per_hour",
    ),
}


class ScoringProfileError(ValueError):
    pass


@dataclass(frozen=True)
class ScoringProfile:
    id: str
    name: str
    description: str
    version: str
    path: Path
    source: str

    def as_dict(self) -> dict[str, Any]:
        return {
            "id": self.id,
            "name": self.name,
            "description": self.description,
            "version": self.version,
            "source": self.source,
            "filename": self.path.name,
        }


def list_scoring_profiles(default_config_path: Path, profiles_dir: Path) -> list[ScoringProfile]:
    profiles: dict[str, ScoringProfile] = {}
    default_config_path = Path(default_config_path)
    profiles_dir = Path(profiles_dir)

    if default_config_path.exists():
        default_profile = _load_profile(
            default_config_path,
            fallback_id=DEFAULT_PROFILE_ID,
            fallback_name="Default",
            source="built-in",
        )
        profiles[default_profile.id] = default_profile

    if profiles_dir.exists():
        for path in sorted(profiles_dir.glob("*.json")):
            profile = _load_profile(
                path,
                fallback_id=path.stem.replace("_", "-"),
                fallback_name=path.stem.replace("_", " ").title(),
                source="built-in",
            )
            profiles[profile.id] = profile

    return sorted(
        profiles.values(),
        key=lambda profile: (profile.id != DEFAULT_PROFILE_ID, profile.name.lower()),
    )


def get_scoring_profile(profile_id: str | None, default_config_path: Path, profiles_dir: Path) -> ScoringProfile:
    requested_id = (profile_id or DEFAULT_PROFILE_ID).strip() or DEFAULT_PROFILE_ID
    if not PROFILE_ID_PATTERN.fullmatch(requested_id):
        raise ScoringProfileError(
            "scoring_profile may contain only letters, numbers, underscore, dot, and hyphen"
        )

    profiles = {profile.id: profile for profile in list_scoring_profiles(default_config_path, profiles_dir)}
    try:
        return profiles[requested_id]
    except KeyError as exc:
        available = ", ".join(sorted(profiles)) or "none"
        raise ScoringProfileError(
            f"Unknown scoring profile '{requested_id}'. Available profiles: {available}"
        ) from exc


def custom_upload_profile() -> ScoringProfile:
    return ScoringProfile(
        id="custom-upload",
        name="Custom Upload",
        description="User-uploaded JSON configuration for this run.",
        version="custom",
        path=Path("config.json"),
        source="custom-upload",
    )


def _load_profile(path: Path, *, fallback_id: str, fallback_name: str, source: str) -> ScoringProfile:
    try:
        payload = json.loads(path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as exc:
        raise ScoringProfileError(f"Invalid scoring profile JSON '{path}': {exc}") from exc

    if not isinstance(payload, dict):
        raise ScoringProfileError(f"Scoring profile '{path}' must be a JSON object")

    metadata = payload.get("profile", {})
    if metadata is None:
        metadata = {}
    if not isinstance(metadata, dict):
        raise ScoringProfileError(f"Scoring profile metadata in '{path}' must be an object")

    schema_version = metadata.get("schema_version", SUPPORTED_PROFILE_SCHEMA_VERSION)
    if schema_version != SUPPORTED_PROFILE_SCHEMA_VERSION:
        raise ScoringProfileError(
            f"Scoring profile '{path}' uses unsupported schema_version {schema_version!r}"
        )

    profile_id = str(metadata.get("id") or fallback_id)
    if not PROFILE_ID_PATTERN.fullmatch(profile_id):
        raise ScoringProfileError(f"Scoring profile '{path}' has invalid id '{profile_id}'")

    _validate_complete_config(payload, path)

    return ScoringProfile(
        id=profile_id,
        name=str(metadata.get("name") or fallback_name),
        description=str(metadata.get("description") or ""),
        version=str(metadata.get("version") or "unknown"),
        path=path,
        source=source,
    )


def _validate_complete_config(payload: dict[str, Any], path: Path) -> None:
    sections: dict[str, dict[str, float]] = {}
    for section_name, required_keys in REQUIRED_CONFIG_KEYS.items():
        section = payload.get(section_name)
        if not isinstance(section, dict):
            raise ScoringProfileError(f"Scoring profile '{path}' is missing section '{section_name}'")
        sections[section_name] = {
            key: _finite_number(section.get(key), f"{section_name}.{key}", path)
            for key in required_keys
        }

    feature = sections["feature_extraction"]
    _require_non_negative(feature["low_speed_min_knots"], "feature_extraction.low_speed_min_knots", path)
    _require_non_negative(feature["low_speed_max_knots"], "feature_extraction.low_speed_max_knots", path)
    if feature["low_speed_max_knots"] < feature["low_speed_min_knots"]:
        raise ScoringProfileError(f"Scoring profile '{path}' low-speed thresholds must satisfy min <= max")
    _require_range(feature["high_turning_threshold_deg"], 0.0, 180.0, "feature_extraction.high_turning_threshold_deg", path)
    _require_non_negative(feature["ais_gap_threshold_hours"], "feature_extraction.ais_gap_threshold_hours", path)
    _require_non_negative(
        feature["suspicious_manoeuvre_turning_weight"],
        "feature_extraction.suspicious_manoeuvre_turning_weight",
        path,
    )
    _require_non_negative(
        feature["suspicious_manoeuvre_gap_weight"],
        "feature_extraction.suspicious_manoeuvre_gap_weight",
        path,
    )
    if feature["suspicious_manoeuvre_turning_weight"] + feature["suspicious_manoeuvre_gap_weight"] <= 0.0:
        raise ScoringProfileError(f"Scoring profile '{path}' suspicious manoeuvre weights need a positive total")

    risk = sections["risk_scoring"]
    weight_keys = (
        "loitering_weight",
        "ais_gap_weight",
        "low_speed_weight",
        "turning_weight",
        "route_anomaly_weight",
    )
    for key in weight_keys:
        _require_non_negative(risk[key], f"risk_scoring.{key}", path)
    if not math.isclose(sum(risk[key] for key in weight_keys), 1.0, rel_tol=0.0, abs_tol=1.0e-9):
        raise ScoringProfileError(f"Scoring profile '{path}' risk-scoring weights must sum to 1.0")
    _require_non_negative(risk["ais_gap_threshold_hours"], "risk_scoring.ais_gap_threshold_hours", path)
    _require_non_negative(risk["severe_ais_gap_hours"], "risk_scoring.severe_ais_gap_hours", path)
    if risk["severe_ais_gap_hours"] < risk["ais_gap_threshold_hours"]:
        raise ScoringProfileError(
            f"Scoring profile '{path}' severe_ais_gap_hours must be >= ais_gap_threshold_hours"
        )
    _require_positive(risk["max_gap_scale_hours"], "risk_scoring.max_gap_scale_hours", path)
    _require_positive(risk["gap_count_scale"], "risk_scoring.gap_count_scale", path)
    _require_range(risk["elevated_component_threshold"], 0.0, 100.0, "risk_scoring.elevated_component_threshold", path)

    bands = sections["risk_bands"]
    _require_range(bands["low_upper_bound"], 0.0, 100.0, "risk_bands.low_upper_bound", path)
    _require_range(bands["medium_upper_bound"], 0.0, 100.0, "risk_bands.medium_upper_bound", path)
    _require_range(bands["high_upper_bound"], 0.0, 100.0, "risk_bands.high_upper_bound", path)
    if not (bands["low_upper_bound"] < bands["medium_upper_bound"] < bands["high_upper_bound"]):
        raise ScoringProfileError(f"Scoring profile '{path}' risk band upper bounds must be strictly increasing")

    protected = sections["protected_area"]
    for key in REQUIRED_CONFIG_KEYS["protected_area"]:
        _require_non_negative(protected[key], f"protected_area.{key}", path)


def _finite_number(value: Any, name: str, path: Path) -> float:
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        raise ScoringProfileError(f"Scoring profile '{path}' requires numeric value '{name}'")
    numeric = float(value)
    if not math.isfinite(numeric):
        raise ScoringProfileError(f"Scoring profile '{path}' value '{name}' must be finite")
    return numeric


def _require_non_negative(value: float, name: str, path: Path) -> None:
    if value < 0.0:
        raise ScoringProfileError(f"Scoring profile '{path}' value '{name}' must be non-negative")


def _require_positive(value: float, name: str, path: Path) -> None:
    if value <= 0.0:
        raise ScoringProfileError(f"Scoring profile '{path}' value '{name}' must be positive")


def _require_range(value: float, lower: float, upper: float, name: str, path: Path) -> None:
    if value < lower or value > upper:
        raise ScoringProfileError(f"Scoring profile '{path}' value '{name}' must be in [{lower}, {upper}]")
