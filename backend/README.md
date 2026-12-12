# OceanWatchAI Backend

FastAPI wrapper for the existing C++ OceanWatchAI engine.

This backend calls the compiled `OceanWatchAI` executable, stores generated report files locally, and persists structured run data through SQLAlchemy. SQLite is the local default. The [private deployment](../docs/private_deployment.md) uses PostgreSQL and a separate recoverable worker.

## Setup

```powershell
python -m venv .venv
.\.venv\Scripts\activate
python -m pip install -r backend\requirements.txt
```

Build the C++ engine first, for example:

```powershell
cmake --preset ninja-debug
cmake --build --preset ninja-debug
```

## Run

From the repository root:

```powershell
uvicorn oceanwatch_backend.main:app --app-dir backend --reload
```

The backend looks for the engine in common local build locations. You can override paths with environment variables:

```powershell
$env:OCEANWATCHAI_ENGINE_EXE = "C:\path\to\OceanWatchAI.exe"
$env:OCEANWATCHAI_BACKEND_DATA_DIR = "C:\path\to\backend_data"
$env:OCEANWATCHAI_DATABASE_URL = "sqlite:///C:/path/to/backend_data/oceanwatch.sqlite"
```

## Endpoints

- `GET /health`
- `POST /analysis-runs`
- `GET /analysis-runs`
- `GET /analysis-runs/{run_id}`
- `GET /analysis-runs/{run_id}/vessels`
- `GET /analysis-runs/{run_id}/vessels/{vessel_id}`
- `GET /analysis-runs/{run_id}/report?format=markdown`

Accepted upload fields for `POST /analysis-runs`:

- `ais_file`: required AIS CSV
- `protected_areas_file`: optional `.csv`, `.geojson`, or `.json`
- `config_file`: optional JSON analysis config
- `run_id`: optional stable run identifier

## Execution modes

- Uses local filesystem report files for downloads, alongside SQLAlchemy database records for run status, vessels, events, warnings, and map features.
- `OCEANWATCHAI_EXECUTION_MODE=inline` is the default for local use. FastAPI runs an analysis after sending the upload response.
- `OCEANWATCHAI_EXECUTION_MODE=worker` publishes queued runs to PostgreSQL. Run `python -m oceanwatch_backend.worker` from the `backend` directory in a separate process. The worker uses a PostgreSQL advisory lock, runs one analysis at a time, and requeues interrupted runs on restart.
- `OCEANWATCHAI_MAX_UPLOAD_BYTES` sets the combined file limit, 64 MiB by default. The private gateway also limits total request size.
- Password access and HTTPS are provided by the private gateway. The API itself is not an authentication boundary; do not expose its container port directly.
- The C++ output schemas are unchanged. PostGIS spatial queries are not used.

## Offline Tests

Once dependencies have been installed and the C++ test tree exists, run the offline smoke suite from the repository root:

```powershell
.\scripts\run_offline_tests.ps1
```

This avoids network access and uses the existing `.venv` plus existing CMake build output.

The backend test suite includes API unit tests with a fake engine runner and a real-engine smoke test that skips when no compiled `OceanWatchAI` executable is available.

## Migrations

Apply the initial persistence schema with Alembic:

```powershell
python -m alembic -c backend\alembic.ini upgrade head
```

Use `OCEANWATCHAI_DATABASE_URL` to point migrations at a specific database.
