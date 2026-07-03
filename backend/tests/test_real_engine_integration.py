from __future__ import annotations

from pathlib import Path

import pytest
from fastapi.testclient import TestClient

from oceanwatch_backend.main import create_app
from oceanwatch_backend.runner import EngineExecutableNotFoundError, EngineRunner
from oceanwatch_backend.settings import BackendSettings
from oceanwatch_backend.storage import RunStore


REPO_ROOT = Path(__file__).resolve().parents[2]


def test_real_engine_api_smoke(tmp_path):
    runner = EngineRunner(repo_root=REPO_ROOT)
    try:
        runner.resolve_executable()
    except EngineExecutableNotFoundError as exc:
        pytest.skip(str(exc))

    settings = BackendSettings(
        repo_root=REPO_ROOT,
        data_dir=tmp_path / "runs",
        engine_executable=None,
        default_config_path=REPO_ROOT / "configs" / "default_config.json",
        database_url=f"sqlite:///{(tmp_path / 'real_engine.sqlite').as_posix()}",
    )
    client = TestClient(
        create_app(
            settings=settings,
            store=RunStore(settings.data_dir),
            runner=runner,
        )
    )

    with (
        (REPO_ROOT / "data" / "sample" / "sample_ais.csv").open("rb") as ais_file,
        (REPO_ROOT / "data" / "sample" / "protected_areas.geojson").open("rb") as protected_file,
    ):
        response = client.post(
            "/analysis-runs",
            data={"run_id": "real-engine-smoke"},
            files={
                "ais_file": ("sample_ais.csv", ais_file, "text/csv"),
                "protected_areas_file": (
                    "protected_areas.geojson",
                    protected_file,
                    "application/geo+json",
                ),
            },
        )

    assert response.status_code == 202

    status = client.get("/analysis-runs/real-engine-smoke")
    assert status.status_code == 200
    status_json = status.json()
    assert status_json["status"] == "completed"
    assert status_json["summary"]["vessel_count"] >= 1
    assert status_json["run_metadata"]["run_id"] == "real-engine-smoke"

    vessels = client.get("/analysis-runs/real-engine-smoke/vessels")
    assert vessels.status_code == 200
    assert vessels.json()["vessel_count"] >= 1
