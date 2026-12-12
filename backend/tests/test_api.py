from __future__ import annotations

import shutil
from dataclasses import replace
from pathlib import Path

from fastapi.testclient import TestClient

from oceanwatch_backend.main import create_app
from oceanwatch_backend.runner import EngineRunResult
from oceanwatch_backend.settings import BackendSettings
from oceanwatch_backend.storage import RunStore
from oceanwatch_backend.worker import run_next


REPO_ROOT = Path(__file__).resolve().parents[2]
FIXTURE_DIR = Path(__file__).resolve().parent / "fixtures"


class FakeRunner:
    def __init__(self, repo_root: Path) -> None:
        self.repo_root = repo_root
        self.requests = []

    def resolve_executable(self) -> Path:
        return self.repo_root / "fake-engine"

    def run(self, request):
        self.requests.append(request)
        shutil.copyfile(FIXTURE_DIR / "risk_report.json", request.json_output)
        shutil.copyfile(FIXTURE_DIR / "tracks.geojson", request.geojson_output)
        request.csv_output.write_text("vessel_id,risk_score\nFV-OCEAN-002,15.0\n", encoding="utf-8")
        request.markdown_output.write_text("# OceanWatchAI Report\n", encoding="utf-8")
        return EngineRunResult(
            command=["fake-engine"],
            return_code=0,
            stdout="ok",
            stderr="",
        )


class MissingEngineRunner:
    def resolve_executable(self) -> Path:
        raise FileNotFoundError("missing test engine")

    def run(self, request):
        raise FileNotFoundError("missing test engine")


def make_client(tmp_path, runner=None):
    settings = BackendSettings(
        repo_root=REPO_ROOT,
        data_dir=tmp_path / "runs",
        engine_executable=None,
        default_config_path=REPO_ROOT / "configs" / "default_config.json",
        database_url=f"sqlite:///{(tmp_path / 'test.sqlite').as_posix()}",
        demo_run_enabled=False,
    )
    active_runner = runner or FakeRunner(REPO_ROOT)
    store = RunStore(settings.data_dir)
    app = create_app(
        settings=settings,
        store=store,
        runner=active_runner,
    )
    return TestClient(app), active_runner, store


def post_sample_run(client: TestClient, run_id: str = "api-test-run"):
    with (
        (REPO_ROOT / "data" / "sample" / "sample_ais.csv").open("rb") as ais_file,
        (REPO_ROOT / "data" / "sample" / "protected_areas.geojson").open("rb") as protected_file,
    ):
        return client.post(
            "/analysis-runs",
            data={"run_id": run_id},
            files={
                "ais_file": ("sample_ais.csv", ais_file, "text/csv"),
                "protected_areas_file": (
                    "protected_areas.geojson",
                    protected_file,
                    "application/geo+json",
                ),
            },
        )


def test_local_dashboard_origin_is_allowed_by_cors(tmp_path):
    client, _, _ = make_client(tmp_path)

    response = client.options(
        "/health",
        headers={
            "Origin": "http://127.0.0.1:5173",
            "Access-Control-Request-Method": "GET",
        },
    )

    assert response.status_code == 200
    assert response.headers["access-control-allow-origin"] == "http://127.0.0.1:5173"


def test_app_creates_missing_directory_for_default_sqlite_database(tmp_path, monkeypatch):
    data_dir = tmp_path / "first-start" / "backend_data"
    monkeypatch.setenv("OCEANWATCHAI_BACKEND_DATA_DIR", str(data_dir))
    monkeypatch.delenv("OCEANWATCHAI_DATABASE_URL", raising=False)
    monkeypatch.setenv("OCEANWATCHAI_DEMO_RUN_ENABLED", "0")

    with TestClient(create_app()) as client:
        response = client.get("/analysis-runs")

    assert response.status_code == 200
    assert response.json()["total_count"] == 0
    assert (data_dir / "oceanwatch.sqlite").is_file()


def test_demo_run_is_seeded_from_checked_in_sample_data(tmp_path):
    settings = BackendSettings(
        repo_root=REPO_ROOT,
        data_dir=tmp_path / "runs",
        engine_executable=None,
        default_config_path=REPO_ROOT / "configs" / "default_config.json",
        database_url=f"sqlite:///{(tmp_path / 'test.sqlite').as_posix()}",
        demo_run_enabled=True,
        demo_run_id="demo-sample-run",
        demo_ais_path=REPO_ROOT / "data" / "sample" / "sample_ais.csv",
        demo_protected_areas_path=REPO_ROOT / "data" / "sample" / "protected_areas.geojson",
    )
    runner = FakeRunner(REPO_ROOT)
    store = RunStore(settings.data_dir)
    app = create_app(settings=settings, store=store, runner=runner)

    with TestClient(app) as client:
        response = client.get("/analysis-runs")

    assert response.status_code == 200
    response_json = response.json()
    assert response_json["total_count"] == 1
    assert response_json["runs"][0]["run_id"] == "demo-sample-run"
    assert response_json["runs"][0]["status"] == "completed"
    assert runner.requests[0].run_id == "demo-sample-run"
    assert runner.requests[0].ais_path.name == "ais.csv"
    assert runner.requests[0].config_path.name == "config.json"
    assert store.output_paths("demo-sample-run")["json"].exists()


def test_scoring_profiles_endpoint_lists_built_in_profiles(tmp_path):
    client, _, _ = make_client(tmp_path)

    response = client.get("/scoring-profiles")

    assert response.status_code == 200
    response_json = response.json()
    profile_ids = {profile["id"] for profile in response_json["profiles"]}
    assert response_json["default_profile_id"] == "default"
    assert "default" in profile_ids
    assert "protected-area-monitoring" in profile_ids


def test_analysis_run_uses_selected_scoring_profile(tmp_path):
    client, runner, store = make_client(tmp_path)

    with (
        (REPO_ROOT / "data" / "sample" / "sample_ais.csv").open("rb") as ais_file,
        (REPO_ROOT / "data" / "sample" / "protected_areas.geojson").open("rb") as protected_file,
    ):
        response = client.post(
            "/analysis-runs",
            data={
                "run_id": "profile-run",
                "scoring_profile": "protected-area-monitoring",
            },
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
    request = runner.requests[0]
    assert request.config_path == store.uploads_dir("profile-run") / "config.json"
    assert "protected-area-monitoring" in request.config_path.read_text(encoding="utf-8")

    status = client.get("/analysis-runs/profile-run")
    assert status.status_code == 200
    status_json = status.json()
    assert status_json["inputs"]["scoring_profile"]["id"] == "protected-area-monitoring"
    assert status_json["inputs"]["config_file"]["profile_id"] == "protected-area-monitoring"


def test_uploaded_config_overrides_selected_scoring_profile(tmp_path):
    client, runner, _ = make_client(tmp_path)
    custom_config = b'{"profile":{"id":"uploaded-test"},"risk_bands":{"low_upper_bound":10.0}}\n'

    with (REPO_ROOT / "data" / "sample" / "sample_ais.csv").open("rb") as ais_file:
        response = client.post(
            "/analysis-runs",
            data={
                "run_id": "custom-config-run",
                "scoring_profile": "protected-area-monitoring",
            },
            files={
                "ais_file": ("sample_ais.csv", ais_file, "text/csv"),
                "config_file": ("custom.json", custom_config, "application/json"),
            },
        )

    assert response.status_code == 202
    request = runner.requests[0]
    assert request.config_path.name == "config.json"
    assert "uploaded-test" in request.config_path.read_text(encoding="utf-8")

    status = client.get("/analysis-runs/custom-config-run")
    assert status.status_code == 200
    status_json = status.json()
    assert status_json["inputs"]["scoring_profile"]["id"] == "custom-upload"
    assert status_json["inputs"]["config_file"]["source"] == "custom-upload"


def test_analysis_run_upload_status_vessels_detail_and_report(tmp_path):
    client, runner, _ = make_client(tmp_path)

    response = post_sample_run(client)

    assert response.status_code == 202
    assert response.json()["run_id"] == "api-test-run"
    assert runner.requests[0].run_id == "api-test-run"

    status = client.get("/analysis-runs/api-test-run")
    assert status.status_code == 200
    status_json = status.json()
    assert status_json["status"] == "completed"
    assert status_json["summary"]["vessel_count"] == 2
    assert status_json["run_metadata"]["run_id"]

    vessels = client.get("/analysis-runs/api-test-run/vessels")
    assert vessels.status_code == 200
    vessels_json = vessels.json()
    assert vessels_json["vessel_count"] == 2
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


def test_completed_run_can_be_reopened_from_database_without_report_json_files(tmp_path):
    client, _, store = make_client(tmp_path)

    response = post_sample_run(client, "persisted-run")
    assert response.status_code == 202

    output_paths = store.output_paths("persisted-run")
    output_paths["json"].unlink()
    output_paths["geojson"].unlink()

    status = client.get("/analysis-runs/persisted-run")
    assert status.status_code == 200
    status_json = status.json()
    assert status_json["status"] == "completed"
    assert status_json["summary"]["vessel_count"] == 2
    assert status_json["run_metadata"]["run_id"] == "api-test-run"

    vessels = client.get("/analysis-runs/persisted-run/vessels")
    assert vessels.status_code == 200
    vessels_json = vessels.json()
    assert vessels_json["vessel_count"] == 2
    assert vessels_json["vessels"][0]["vessel_id"] == "FV-OCEAN-002"

    detail = client.get("/analysis-runs/persisted-run/vessels/FV-OCEAN-002")
    assert detail.status_code == 200
    detail_json = detail.json()
    assert detail_json["events"][0]["event_type"] == "LOW_SPEED_CLUSTER"
    assert detail_json["geojson_features"]


def test_run_history_lists_persisted_runs_newest_first_and_filters_status(tmp_path):
    client, _, store = make_client(tmp_path)

    completed = post_sample_run(client, "history-completed")
    assert completed.status_code == 202
    completed_metadata = store.load_metadata("history-completed")
    completed_metadata["created_at"] = "2026-07-04T07:00:00Z"
    completed_metadata["updated_at"] = "2026-07-04T07:00:00Z"
    client.app.state.repository.upsert_run_metadata(completed_metadata)

    queued_metadata = store.create_run(
        "history-queued",
        inputs={
            "ais_file": {"filename": "queued.csv", "content_type": "text/csv"},
            "protected_areas_file": None,
            "config_file": None,
        },
    )
    queued_metadata["created_at"] = "2026-07-04T08:00:00Z"
    queued_metadata["updated_at"] = "2026-07-04T08:00:00Z"
    client.app.state.repository.upsert_run_metadata(queued_metadata)

    failed_metadata = store.create_run(
        "history-failed",
        inputs={
            "ais_file": {"filename": "failed.csv", "content_type": "text/csv"},
            "protected_areas_file": None,
            "config_file": None,
        },
    )
    failed_metadata.update(
        {
            "status": "failed",
            "created_at": "2026-07-04T09:00:00Z",
            "updated_at": "2026-07-04T09:30:00Z",
            "error": "fixture failure",
        }
    )
    client.app.state.repository.upsert_run_metadata(failed_metadata)

    response = client.get("/analysis-runs")
    assert response.status_code == 200
    response_json = response.json()
    assert response_json["total_count"] == 3
    assert [run["run_id"] for run in response_json["runs"]] == [
        "history-failed",
        "history-queued",
        "history-completed",
    ]
    assert response_json["runs"][0]["status"] == "failed"
    assert response_json["runs"][0]["error"] == "fixture failure"
    assert response_json["runs"][0]["links"]["status"] == "/analysis-runs/history-failed"

    completed_response = client.get("/analysis-runs?status=completed")
    assert completed_response.status_code == 200
    completed_json = completed_response.json()
    assert completed_json["total_count"] == 1
    assert completed_json["runs"][0]["run_id"] == "history-completed"
    assert completed_json["runs"][0]["vessel_count"] == 2


def test_analysis_run_rejects_invalid_file_extension(tmp_path):
    client, _, _ = make_client(tmp_path)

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


def test_analysis_run_rejects_duplicate_run_id(tmp_path):
    client, _, _ = make_client(tmp_path)

    first = post_sample_run(client, "duplicate-run")
    second = post_sample_run(client, "duplicate-run")

    assert first.status_code == 202
    assert second.status_code == 409
    assert "already exists" in second.json()["detail"]


def test_report_before_completion_returns_conflict(tmp_path):
    client, _, store = make_client(tmp_path)
    store.create_run(
        "queued-run",
        inputs={
            "ais_file": {"filename": "sample_ais.csv", "content_type": "text/csv"},
            "protected_areas_file": None,
            "config_file": None,
        },
    )

    response = client.get("/analysis-runs/queued-run/report?format=markdown")

    assert response.status_code == 409
    assert "not available" in response.json()["detail"]


def test_missing_engine_returns_failed_status(tmp_path):
    client, _, _ = make_client(tmp_path, runner=MissingEngineRunner())

    response = post_sample_run(client, "missing-engine")
    assert response.status_code == 202

    status = client.get("/analysis-runs/missing-engine")
    assert status.status_code == 200
    status_json = status.json()
    assert status_json["status"] == "failed"
    assert "missing test engine" in status_json["error"]


def test_worker_recovers_and_finishes_interrupted_run(tmp_path):
    settings = BackendSettings(
        repo_root=REPO_ROOT,
        data_dir=tmp_path / "runs",
        database_url=f"sqlite:///{(tmp_path / 'test.sqlite').as_posix()}",
        demo_run_enabled=False,
        execution_mode="worker",
    )
    runner = FakeRunner(REPO_ROOT)
    store = RunStore(settings.data_dir)
    client = TestClient(create_app(settings=settings, store=store, runner=runner))
    repository = client.app.state.repository

    response = post_sample_run(client, "recoverable-run")
    assert response.status_code == 202
    assert repository.load_run_state("recoverable-run") == "queued"
    assert runner.requests == []

    assert repository.claim_next_run() == "recoverable-run"
    assert repository.load_run_state("recoverable-run") == "running"
    assert repository.recover_interrupted_runs() == 1
    assert run_next(repository, store, runner)
    assert repository.load_run_state("recoverable-run") == "completed"
    assert client.get("/analysis-runs/recoverable-run/report?format=csv").status_code == 200
    assert not run_next(repository, store, runner)


def test_worker_rejects_missing_optional_input(tmp_path):
    settings = BackendSettings(
        repo_root=REPO_ROOT,
        data_dir=tmp_path / "runs",
        database_url=f"sqlite:///{(tmp_path / 'test.sqlite').as_posix()}",
        demo_run_enabled=False,
        execution_mode="worker",
    )
    runner = FakeRunner(REPO_ROOT)
    store = RunStore(settings.data_dir)
    client = TestClient(create_app(settings=settings, store=store, runner=runner))
    assert post_sample_run(client, "missing-area").status_code == 202
    (store.uploads_dir("missing-area") / "protected_areas.geojson").unlink()

    assert run_next(client.app.state.repository, store, runner)
    status = client.get("/analysis-runs/missing-area").json()
    assert status["status"] == "failed"
    assert "protected-area" in status["error"]
    assert runner.requests == []


def test_worker_stops_retrying_after_repeated_process_interruptions(tmp_path):
    settings = BackendSettings(
        repo_root=REPO_ROOT,
        data_dir=tmp_path / "runs",
        database_url=f"sqlite:///{(tmp_path / 'test.sqlite').as_posix()}",
        demo_run_enabled=False,
        execution_mode="worker",
    )
    runner = FakeRunner(REPO_ROOT)
    store = RunStore(settings.data_dir)
    client = TestClient(create_app(settings=settings, store=store, runner=runner))
    assert post_sample_run(client, "repeated-interruption").status_code == 202
    store.update_run("repeated-interruption", attempt_count=3)

    assert run_next(client.app.state.repository, store, runner)
    status = client.get("/analysis-runs/repeated-interruption").json()
    assert status["status"] == "failed"
    assert "three interrupted attempts" in status["error"]
    assert runner.requests == []


def test_upload_limit_and_origin_are_checked_before_run_reservation(tmp_path):
    client, _, store = make_client(tmp_path)
    settings = replace(
        BackendSettings(
            repo_root=REPO_ROOT,
            data_dir=store.data_dir,
            database_url=f"sqlite:///{(tmp_path / 'limited.sqlite').as_posix()}",
            demo_run_enabled=False,
        ),
        max_upload_bytes=100,
        trusted_origin="https://watch.example.org",
    )
    limited = TestClient(create_app(settings=settings, store=store, runner=FakeRunner(REPO_ROOT)))
    with (REPO_ROOT / "data" / "sample" / "sample_ais.csv").open("rb") as source:
        rejected_origin = limited.post(
            "/analysis-runs", data={"run_id": "bad-origin"},
            files={"ais_file": ("sample.csv", source, "text/csv")},
            headers={"Origin": "https://elsewhere.example"},
        )
    assert rejected_origin.status_code == 403
    assert not store.run_dir("bad-origin").exists()

    with (REPO_ROOT / "data" / "sample" / "sample_ais.csv").open("rb") as source:
        missing_origin = limited.post(
            "/analysis-runs", data={"run_id": "missing-origin"},
            files={"ais_file": ("sample.csv", source, "text/csv")},
        )
    assert missing_origin.status_code == 403
    assert not store.run_dir("missing-origin").exists()

    with (REPO_ROOT / "data" / "sample" / "sample_ais.csv").open("rb") as source:
        too_large = limited.post(
            "/analysis-runs", data={"run_id": "too-large"},
            files={"ais_file": ("sample.csv", source, "text/csv")},
            headers={"Origin": "https://watch.example.org"},
        )
    assert too_large.status_code == 413
    assert not store.run_dir("too-large").exists()


def test_run_identifiers_cannot_escape_storage_or_use_device_names(tmp_path):
    client, _, store = make_client(tmp_path)
    for run_id in ("..", "CON", "report."):
        with (REPO_ROOT / "data" / "sample" / "sample_ais.csv").open("rb") as source:
            response = client.post(
                "/analysis-runs", data={"run_id": run_id},
                files={"ais_file": ("sample.csv", source, "text/csv")},
            )
        assert response.status_code == 400
    assert client.get("/analysis-runs/CON").status_code == 404
    assert not store.data_dir.exists()
