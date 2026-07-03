# OceanWatchAI Backend

FastAPI wrapper for the existing C++ OceanWatchAI engine.

This backend is the first API-service phase. It keeps analysis execution file-backed and calls the compiled `OceanWatchAI` executable; PostgreSQL/PostGIS persistence is intentionally deferred to the next phase.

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
```

## Endpoints

- `GET /health`
- `POST /analysis-runs`
- `GET /analysis-runs/{run_id}`
- `GET /analysis-runs/{run_id}/vessels`
- `GET /analysis-runs/{run_id}/vessels/{vessel_id}`
- `GET /analysis-runs/{run_id}/report?format=markdown`

Accepted upload fields for `POST /analysis-runs`:

- `ais_file`: required AIS CSV
- `protected_areas_file`: optional `.csv`, `.geojson`, or `.json`
- `config_file`: optional JSON analysis config
- `run_id`: optional stable run identifier

## Current Limits

- Uses local filesystem run folders, not a database.
- Runs jobs through FastAPI background tasks, not a durable queue.
- Does not provide authentication yet.
- Does not change C++ engine behaviour or output schemas.

## Offline Tests

Once dependencies have been installed and the C++ test tree exists, run the offline smoke suite from the repository root:

```powershell
.\scripts\run_offline_tests.ps1
```

This avoids network access and uses the existing `.venv` plus existing CMake build output.

The backend test suite includes API unit tests with a fake engine runner and a real-engine smoke test that skips when no compiled `OceanWatchAI` executable is available.
