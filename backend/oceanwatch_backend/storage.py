from __future__ import annotations

import json
import re
import tempfile
from datetime import datetime, timezone
from pathlib import Path
from typing import Any


class RunNotFoundError(LookupError):
    pass


class RunAlreadyExistsError(ValueError):
    pass


RUN_ID_PATTERN = re.compile(r"^[A-Za-z0-9_][A-Za-z0-9_.-]{0,79}$")
WINDOWS_DEVICE_NAMES = {"CON", "PRN", "AUX", "NUL", *(f"COM{i}" for i in range(1, 10)), *(f"LPT{i}" for i in range(1, 10))}


def valid_run_id(run_id: str) -> bool:
    return bool(RUN_ID_PATTERN.fullmatch(run_id)) and not run_id.endswith(".") and run_id.split(".")[0].upper() not in WINDOWS_DEVICE_NAMES


def utc_now() -> str:
    return datetime.now(timezone.utc).isoformat(timespec="seconds").replace("+00:00", "Z")


class RunStore:
    def __init__(self, data_dir: Path) -> None:
        self.data_dir = Path(data_dir)

    def run_dir(self, run_id: str) -> Path:
        if not valid_run_id(run_id):
            raise ValueError("Invalid analysis run identifier")
        return self.data_dir / run_id

    def uploads_dir(self, run_id: str) -> Path:
        return self.run_dir(run_id) / "uploads"

    def outputs_dir(self, run_id: str) -> Path:
        return self.run_dir(run_id) / "outputs"

    def metadata_path(self, run_id: str) -> Path:
        return self.run_dir(run_id) / "metadata.json"

    def output_paths(self, run_id: str) -> dict[str, Path]:
        output_dir = self.outputs_dir(run_id)
        return {
            "csv": output_dir / "risk_report.csv",
            "markdown": output_dir / "risk_report.md",
            "json": output_dir / "risk_report.json",
            "geojson": output_dir / "tracks.geojson",
        }

    def create_run(self, run_id: str, inputs: dict[str, Any]) -> dict[str, Any]:
        run_dir = self.run_dir(run_id)
        try:
            run_dir.mkdir(parents=True, exist_ok=False)
        except FileExistsError as exc:
            raise RunAlreadyExistsError(f"Analysis run '{run_id}' already exists") from exc
        self.uploads_dir(run_id).mkdir()
        self.outputs_dir(run_id).mkdir()

        now = utc_now()
        metadata: dict[str, Any] = {
            "run_id": run_id,
            "status": "queued",
            "created_at": now,
            "updated_at": now,
            "inputs": inputs,
            "outputs": {
                name: str(path) for name, path in self.output_paths(run_id).items()
            },
            "engine": {},
            "error": None,
        }
        self.write_metadata(run_id, metadata)
        return metadata

    def write_metadata(self, run_id: str, metadata: dict[str, Any]) -> None:
        path = self.metadata_path(run_id)
        path.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.NamedTemporaryFile(mode="w", encoding="utf-8", dir=path.parent, prefix=".metadata-", delete=False) as temporary:
            json.dump(metadata, temporary, indent=2, sort_keys=True)
            temporary_path = Path(temporary.name)
        temporary_path.replace(path)

    def load_metadata(self, run_id: str) -> dict[str, Any]:
        path = self.metadata_path(run_id)
        if not path.exists():
            raise RunNotFoundError(f"Analysis run '{run_id}' was not found")
        return json.loads(path.read_text(encoding="utf-8"))

    def update_run(self, run_id: str, **updates: Any) -> dict[str, Any]:
        metadata = self.load_metadata(run_id)
        metadata.update(updates)
        metadata["updated_at"] = utc_now()
        self.write_metadata(run_id, metadata)
        return metadata

    def load_json_report(self, run_id: str) -> dict[str, Any] | None:
        path = self.output_paths(run_id)["json"]
        if not path.exists():
            return None
        return json.loads(path.read_text(encoding="utf-8"))

    def load_geojson(self, run_id: str) -> dict[str, Any] | None:
        path = self.output_paths(run_id)["geojson"]
        if not path.exists():
            return None
        return json.loads(path.read_text(encoding="utf-8"))
