# Analyst Dashboard

OceanWatchAI includes a local analyst dashboard under `frontend/`. It is a React, TypeScript, and Vite application that talks to the FastAPI backend and gives reviewers a browser workflow for upload, run history, risk triage, vessel detail, report download, and map inspection.

The dashboard is an MVP interface for local review. It preserves the project framing: risk scores and events are triage signals for analyst review, not legal determinations.

## Scope

Implemented:

- Seed a default demo analysis run from the checked-in sample AIS CSV on backend startup.
- Upload an AIS CSV file with optional protected-area and config files.
- Select a built-in scoring profile, with uploaded config JSON treated as a custom override.
- Review persisted analysis runs from `GET /analysis-runs`.
- Filter run history by status.
- Inspect run status, profile, model version, AIS/config hashes, summary counts, warnings, and report links.
- Filter vessel rankings by risk band, minimum score, vessel type, protected-area activity, and AIS gaps.
- Inspect vessel explanations, event evidence, and GeoJSON map features.
- Track updates through live dashboard refresh over the backend API.
- Download generated CSV, Markdown, JSON, and GeoJSON reports.

Not implemented yet:

- Authentication, user accounts, and multi-user access control.
- Production deployment packaging.
- Saved analyst notes, adjudication state, or case-management workflow.
- Protected-area polygon overlay layers on the dashboard map.
- External live AIS feed ingestion.

## Local Setup

Install frontend dependencies:

```powershell
cd frontend
npm install
```

Run the backend from the repository root:

```powershell
uvicorn oceanwatch_backend.main:app --app-dir backend --reload
```

Run the dashboard:

```powershell
cd frontend
npm run dev
```

Open `http://127.0.0.1:5173/`.

The frontend uses `http://127.0.0.1:8000` as the default API base. To override it:

```powershell
$env:VITE_OCEANWATCH_API_BASE = "http://127.0.0.1:8000"
npm run dev
```

The backend allows the local Vite origins by default. Additional CORS origins can be configured with a comma-separated environment variable:

```powershell
$env:OCEANWATCHAI_CORS_ORIGINS = "http://127.0.0.1:5173,http://localhost:5173"
```

## Default Demo Run

On startup, the backend creates `demo-sample-run` from:

- `data/sample/sample_ais.csv`
- `data/sample/protected_areas.geojson`
- `configs/default_config.json`

The run is persisted like any uploaded analysis run, so the dashboard has output immediately on first load. Users can still upload their own AIS CSV to create additional runs.

To disable the default demo seed:

```powershell
$env:OCEANWATCHAI_DEMO_RUN_ENABLED = "false"
```

To point the demo at a different local CSV:

```powershell
$env:OCEANWATCHAI_DEMO_AIS = "C:\path\to\demo.csv"
```

## Live Tracking

The dashboard's live mode polls the backend every few seconds and refreshes run history, selected run status, vessel ranking, vessel detail, and map features. This supports local live tracking of backend state as runs are created or completed.

External real-time AIS streaming is not included yet. That needs a licensed AIS feed or another provider-backed ingestion service.

## Scoring Profiles

The upload form lists built-in profiles from `GET /scoring-profiles`:

- `default`: balanced general-purpose scoring.
- `protected-area-monitoring`: more sensitive protected-area review.

When a run is created without a custom config upload, the backend copies the selected profile config into the run folder and passes it to the engine. Run Status shows the selected profile and the engine's config hash. Uploading a config JSON records the run as `custom-upload` and overrides the selected profile.

## Build

```powershell
cd frontend
npm run build
```

The production build writes to `frontend/dist/`, which is ignored by Git.

## API Contract

The dashboard depends on the current backend MVP endpoints:

- `GET /health`
- `GET /scoring-profiles`
- `POST /analysis-runs`
- `GET /analysis-runs`
- `GET /analysis-runs/{run_id}`
- `GET /analysis-runs/{run_id}/vessels`
- `GET /analysis-runs/{run_id}/vessels/{vessel_id}`
- `GET /analysis-runs/{run_id}/report?format=csv|markdown|json|geojson`

The backend remains the boundary around the C++ engine. The dashboard does not calculate risk scores itself.
