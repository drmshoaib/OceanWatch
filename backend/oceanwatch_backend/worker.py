"""Single process analysis worker for the private deployment."""

from __future__ import annotations

import logging
import signal
import time

from sqlalchemy import text

from .db import AnalysisDatabase, AnalysisRepository
from .main import _execute_analysis
from .runner import EngineRunner
from .settings import BackendSettings
from .storage import RunStore


LOGGER = logging.getLogger(__name__)
LOCK_ID = 6724529264061481


def run_next(repository: AnalysisRepository, store: RunStore, runner: EngineRunner) -> bool:
    run_id = repository.claim_next_run()
    if run_id is None:
        return False
    upload_dir = store.uploads_dir(run_id)
    ais_path = upload_dir / "ais.csv"
    protected_path = next((path for path in (
        upload_dir / "protected_areas.csv",
        upload_dir / "protected_areas.geojson",
        upload_dir / "protected_areas.json",
    ) if path.is_file()), None)
    config_path = upload_dir / "config.json"
    try:
        if not ais_path.is_file() or not config_path.is_file():
            raise FileNotFoundError("Staged input files are missing")
        _execute_analysis(store, runner, repository, run_id, ais_path, protected_path, config_path)
    except Exception as exc:
        LOGGER.exception("Run %s failed outside the engine", run_id)
        repository.fail_run(run_id, str(exc))
    return True


def run_forever() -> None:
    logging.basicConfig(level=logging.INFO)
    settings = BackendSettings.from_env()
    if settings.execution_mode != "worker":
        raise RuntimeError("Worker requires OCEANWATCHAI_EXECUTION_MODE=worker")
    database = AnalysisDatabase(settings.database_url)
    if database.engine.dialect.name != "postgresql":
        raise RuntimeError("Recoverable worker deployment requires PostgreSQL")
    repository = AnalysisRepository(database)
    repository.initialize()
    store = RunStore(settings.data_dir)
    runner = EngineRunner(settings.repo_root, settings.engine_executable)

    stop_requested = False

    def request_stop(_signal: int, _frame: object) -> None:
        nonlocal stop_requested
        stop_requested = True

    signal.signal(signal.SIGTERM, request_stop)
    signal.signal(signal.SIGINT, request_stop)

    # A session advisory lock makes recovery safe across container restarts.
    with database.engine.connect() as connection:
        if not connection.scalar(text("SELECT pg_try_advisory_lock(:lock_id)"), {"lock_id": LOCK_ID}):
            raise RuntimeError("Another OceanWatch worker owns this deployment")
        recovered = repository.recover_interrupted_runs()
        LOGGER.info("Recovered %s interrupted runs", recovered)
        while not stop_requested:
            if not run_next(repository, store, runner):
                time.sleep(2)


if __name__ == "__main__":
    run_forever()
