from __future__ import annotations

import shutil
from pathlib import Path

from fastapi.testclient import TestClient

from oceanwatch_backend.main import create_app
from oceanwatch_backend.runner import EngineRunResult
from oceanwatch_backend.settings import BackendSettings
from oceanwatch_backend.storage import RunStore


REPO_ROOT = Path(__file__).resolve().parents[2]


class FakeRunner:
    def __init__(self, repo_root: Path) -> None:
        self.repo_root = repo_root
        self.requests = []

    def resolve_executable(self) -> Path:
        return self.repo_root / "fake-engine"

    def run(self, request):
        self.requests.append(request)
        shutil.copyfile(self.repo_root / "reports" / "risk_report.json", request.json_output)
        shutil.copyfile(self.repo_root / "reports" / "tracks.geojson", request.geojson_output)
        request.csv_output.write_text("vessel_id,risk_score\nFV-OCEAN-002,15.0\n", encoding="utf-8")
        request.markdown_output.write_text("# OceanWatchAI Report\n", encoding="utf-8")
        return EngineRunResult(
            command=["fake-engine"],
            return_code=0,
            stdout="ok",
            stderr="",
        )


def make_client(tmp_path):
    settings = BackendSettings(
        repo_root=REPO_ROOT,
        data_dir=tmp_path / "runs",
        engine_executable=None,
        default_config_path=REPO_ROOT / "configs" / "default_config.json",
    )
    runner = FakeRunner(REPO_ROOT)
    app = create_app(
        settings=settings,
        store=RunStore(settings.data_dir),
        runner=runner,
    )
    return TestClient(app), runner


def test_analysis_run_upload_status_vessels_detail_and_report(tmp_path):
    client, runner = make_client(tmp_path)

    with (
        (REPO_ROOT / "data" / "sample" / "sample_ais.csv").open("rb") as ais_file,
        (REPO_ROOT / "data" / "sample" / "protected_areas.geojson").open("rb") as protected_file,
    ):
        response = client.post(
            "/analysis-runs",
            data={"run_id": "api-test-run"},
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
    assert response.json()["run_id"] == "api-test-run"
    assert runner.requests[0].run_id == "api-test-run"

    status = client.get("/analysis-runs/api-test-run")
    assert status.status_code == 200
    status_json = status.json()
    assert status_json["status"] == "completed"
    assert status_json["summary"]["vessel_count"] == 3
    assert status_json["run_metadata"]["run_id"]

    vessels = client.get("/analysis-runs/api-test-run/vessels")
    assert vessels.status_code == 200
    vessels_json = vessels.json()
    assert vessels_json["vessel_count"] == 3
    assert vessels_json["vessels"][0]["risk_score"] >= vessels_json["vessels"][-1]["risk_score"]

    detail = client.get("/analysis-runs/api-test-run/vessels/FV-OCEAN-002")
    assert detail.status_code == 200
    detail_json = detail.json()
    assert detail_json["vessel"]["vessel_id"] == "FV-OCEAN-002"
    assert detail_json["events"]
    assert detail_json["geojson_features"]

    report = client.get("/analysis-runs/api-test-run/report?format=csv")
    assert report.status_code == 200
    assert "vessel_id" in report.text


def test_analysis_run_rejects_invalid_file_extension(tmp_path):
    client, _ = make_client(tmp_path)

    with (REPO_ROOT / "data" / "sample" / "sample_ais.csv").open("rb") as ais_file:
        response = client.post(
            "/analysis-runs",
            data={"run_id": "bad-extension"},
            files={
                "ais_file": ("sample_ais.txt", ais_file, "text/plain"),
            },
        )

    assert response.status_code == 400
    assert ".csv" in response.json()["detail"]
    assert not (tmp_path / "runs" / "bad-extension").exists()
