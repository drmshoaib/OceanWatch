# Backend Service

OceanWatchAI now includes a FastAPI backend foundation that wraps the existing C++ analysis engine. This phase turns the command-line workflow into API endpoints while preserving the engine as the source of analysis truth.

The backend is intentionally file-backed for this phase. It stores each analysis run under a local run directory, saves uploaded inputs, calls the compiled C++ executable, and serves the generated CSV, Markdown, JSON, and GeoJSON outputs. PostgreSQL/PostGIS persistence is deferred to the next roadmap phase.

## Scope

Implemented in this phase:

- `POST /analysis-runs` for AIS CSV upload, optional protected-area upload, optional config upload, and job creation
- `GET /analysis-runs/{run_id}` for status, summary, warnings, and run metadata
- `GET /analysis-runs/{run_id}/vessels` for a risk-ranked vessel leaderboard
- `GET /analysis-runs/{run_id}/vessels/{vessel_id}` for vessel detail, events, and map features
- `GET /analysis-runs/{run_id}/report?format=...` for generated report download
- `GET /health` for a lightweight service check

Not implemented yet:

- PostgreSQL/PostGIS persistence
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

## Example Upload

```powershell
curl.exe -X POST http://127.0.0.1:8000/analysis-runs `
  -F "run_id=local-api-demo" `
  -F "ais_file=@data/sample/sample_ais.csv;type=text/csv" `
  -F "protected_areas_file=@data/sample/protected_areas.geojson;type=application/geo+json"
```

Then inspect:

```powershell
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

The API still presents OceanWatchAI as a risk-triage workflow. Results are analyst review signals, not legal determinations or proof of illegal fishing.
