# Backend Service

OceanWatchAI now includes a FastAPI backend foundation that wraps the existing C++ analysis engine. This phase turns the command-line workflow into API endpoints while preserving the engine as the source of analysis truth.

The backend stores each analysis run under a local run directory, saves uploaded inputs, calls the compiled C++ executable, serves the generated CSV, Markdown, JSON, and GeoJSON outputs, and persists structured run data through SQLAlchemy. PostgreSQL/PostGIS production hardening is deferred to the next roadmap phase.

## Scope

Implemented in this phase:

- `POST /analysis-runs` for AIS CSV upload, optional protected-area upload, optional config upload, and job creation
- `GET /scoring-profiles` for built-in risk-scoring profile discovery
- `GET /analysis-runs` for dashboard run history
- `GET /analysis-runs/{run_id}` for status, summary, warnings, and run metadata
- `GET /analysis-runs/{run_id}/vessels` for a risk-ranked vessel leaderboard
- `GET /analysis-runs/{run_id}/vessels/{vessel_id}` for vessel detail, events, and map features
- `GET /analysis-runs/{run_id}/report?format=...` for generated report download
- `GET /health` for a lightweight service check
- SQLAlchemy persistence for completed run metadata, uploaded-file records, generated-report records, vessel records, event records, warning records, and GeoJSON map features

Not implemented yet:

- PostgreSQL/PostGIS migrations and spatial queries
- durable background queue
- authentication
- production deployment
- schema changes to the C++ engine outputs

## Local Setup

Install Python dependencies:

```powershell
python -m venv .venv
.\.venv\Scripts\activate
python -m pip install -r backend\requirements.txt
```

Build the C++ engine first:

```powershell
cmake --preset ninja-debug
cmake --build --preset ninja-debug
```

Run the backend from the repository root:

```powershell
uvicorn oceanwatch_backend.main:app --app-dir backend --reload
```

By default, the backend searches common local build locations for `OceanWatchAI.exe`. To override:

```powershell
$env:OCEANWATCHAI_ENGINE_EXE = "C:\path\to\OceanWatchAI.exe"
```

To override local run storage:

```powershell
$env:OCEANWATCHAI_BACKEND_DATA_DIR = "C:\path\to\backend_data"
```

To override the database URL:

```powershell
$env:OCEANWATCHAI_DATABASE_URL = "sqlite:///C:/path/to/backend_data/oceanwatch.sqlite"
```

By default, the backend seeds a completed demo run from the checked-in sample AIS data when the app starts. Disable it with:

```powershell
$env:OCEANWATCHAI_DEMO_RUN_ENABLED = "false"
```

The default demo run ID is `demo-sample-run`. Override it or the demo CSV path with:

```powershell
$env:OCEANWATCHAI_DEMO_RUN_ID = "local-demo"
$env:OCEANWATCHAI_DEMO_AIS = "C:\path\to\sample.csv"
```

The backend exposes built-in scoring profiles from `configs/default_config.json` and `configs/profiles/*.json`. Override the profile directory with:

```powershell
$env:OCEANWATCHAI_CONFIG_PROFILES_DIR = "C:\path\to\profiles"
```

To override allowed browser origins for the dashboard:

```powershell
$env:OCEANWATCHAI_CORS_ORIGINS = "http://127.0.0.1:5173,http://localhost:5173"
```

## Example Upload

```powershell
curl.exe -X POST http://127.0.0.1:8000/analysis-runs `
  -F "run_id=local-api-demo" `
  -F "scoring_profile=protected-area-monitoring" `
  -F "ais_file=@data/sample/sample_ais.csv;type=text/csv" `
  -F "protected_areas_file=@data/sample/protected_areas.geojson;type=application/geo+json"
```

If `config_file` is included in the upload, it overrides `scoring_profile` and the run is recorded as `custom-upload`.

Then inspect:

```powershell
curl.exe http://127.0.0.1:8000/analysis-runs
curl.exe http://127.0.0.1:8000/scoring-profiles
curl.exe http://127.0.0.1:8000/analysis-runs/local-api-demo
curl.exe http://127.0.0.1:8000/analysis-runs/local-api-demo/vessels
curl.exe http://127.0.0.1:8000/analysis-runs/local-api-demo/vessels/FV-OCEAN-002
```

Download a report:

```powershell
curl.exe -L "http://127.0.0.1:8000/analysis-runs/local-api-demo/report?format=markdown"
```

## Trust Boundary

The backend does not score vessels itself. It delegates analysis to the C++ executable and reads the generated JSON/GeoJSON. This keeps the API thin, testable, and aligned with the existing deterministic engine.

Completed runs are persisted into database tables so the status, vessel leaderboard, and vessel-detail views can be reconstructed without rerunning the engine. Report downloads still serve generated report files.

Run history is served from the database and sorted newest first. It exposes compact dashboard fields such as status, timestamps, vessel count, warning count, event count, highest risk score/band, and links to run details.

The API still presents OceanWatchAI as a risk-triage workflow. Results are analyst review signals, not legal determinations or proof of illegal fishing.
