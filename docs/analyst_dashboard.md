# Analyst Dashboard

OceanWatchAI includes a local analyst dashboard under `frontend/`. It is a React, TypeScript, and Vite application that talks to the FastAPI backend and gives reviewers a browser workflow for upload, run history, risk triage, vessel detail, report download, and map inspection.

The dashboard is an MVP interface for local review. It preserves the project framing: risk scores and events are triage signals for analyst review, not legal determinations.

## Scope

Implemented:

- Upload an AIS CSV file with optional protected-area and config files.
- Review persisted analysis runs from `GET /analysis-runs`.
- Filter run history by status.
- Inspect run status, summary counts, warnings, and report links.
- Filter vessel rankings by risk band, minimum score, protected-area activity, and AIS gaps.
- Inspect vessel explanations, event evidence, and GeoJSON map features.
- Download generated CSV, Markdown, JSON, and GeoJSON reports.

Not implemented yet:

- Authentication, user accounts, and multi-user access control.
- Production deployment packaging.
- Saved analyst notes, adjudication state, or case-management workflow.
- Protected-area polygon overlay layers on the dashboard map.
- Live AIS streaming or automatic refresh across all runs.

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

## Build

```powershell
cd frontend
npm run build
```

The production build writes to `frontend/dist/`, which is ignored by Git.

## API Contract

The dashboard depends on the current backend MVP endpoints:

- `GET /health`
- `POST /analysis-runs`
- `GET /analysis-runs`
- `GET /analysis-runs/{run_id}`
- `GET /analysis-runs/{run_id}/vessels`
- `GET /analysis-runs/{run_id}/vessels/{vessel_id}`
- `GET /analysis-runs/{run_id}/report?format=csv|markdown|json|geojson`

The backend remains the boundary around the C++ engine. The dashboard does not calculate risk scores itself.
