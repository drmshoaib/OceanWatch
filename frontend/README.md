# OceanWatchAI Analyst Dashboard

React and TypeScript dashboard for the OceanWatchAI backend.

## Setup

```powershell
cd frontend
npm install
```

Run the backend first:

```powershell
uvicorn oceanwatch_backend.main:app --app-dir backend --reload
```

Then run the dashboard:

```powershell
cd frontend
npm run dev
```

The frontend expects the backend at `http://127.0.0.1:8000` by default. Override with:

```powershell
$env:VITE_OCEANWATCH_API_BASE = "http://127.0.0.1:8000"
```

## Build

```powershell
npm run build
```

## Current Scope

- Seeded sample output appears automatically when the backend starts.
- Upload AIS CSV and optional protected-area/config files.
- Review persisted analysis runs.
- Inspect status, warnings, run summary, vessel leaderboard, vessel detail, and map features.
- Live refresh run history, vessel detail, and map features from the backend API.
- Download generated CSV, Markdown, JSON, and GeoJSON reports.
- Preserve the risk-triage framing: results are analyst review signals, not legal findings.
