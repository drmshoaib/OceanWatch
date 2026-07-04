# OceanWatchAI MVP Demo Script

This script walks through the local Docker demo for OceanWatchAI.

## 1. Start The Stack

```powershell
docker compose up --build
```

Open:

- Dashboard: http://127.0.0.1:5173/
- Backend health: http://127.0.0.1:8000/health

The backend seeds `demo-sample-run` from `demo_data/sample_ais.csv` and `demo_data/protected_areas.geojson` on startup, so the dashboard should show results immediately.

## 2. Tell The Story

OceanWatchAI is an explainable maritime-risk triage MVP. It does not prove illegal fishing. It helps an analyst prioritize AIS tracks for review by combining deterministic movement features, protected-area proximity, event evidence, and reproducible reports.

Suggested talk track:

1. "This local MVP starts with AIS CSV and protected-area GeoJSON."
2. "The backend calls a C++20 analysis engine and persists the run."
3. "The dashboard ranks vessels by explainable risk signals."
4. "The map highlights track and event evidence."
5. "The reports include provenance, config hash, input hashes, and limitations."

## 3. Dashboard Walkthrough

1. Confirm the header says the API and engine are available.
2. In Run History, select `demo-sample-run`.
3. In Run Status, point out:
   - profile
   - model version
   - AIS hash
   - config hash
   - vessel/event/warning counts
4. In Risk Leaderboard, filter by:
   - vessel type
   - protected-area activity
   - AIS gaps
5. Open a vessel in Vessel Detail.
6. Review:
   - risk explanation
   - event evidence
   - track and event map
7. Download:
   - Markdown report
   - JSON report
   - GeoJSON report

## 4. Upload A Fresh Run

Use the dashboard upload panel:

- AIS CSV: `demo_data/sample_ais.csv`
- Protected Areas: `demo_data/protected_areas.geojson`
- Scoring Profile: `Protected Area Monitoring`
- Run ID: `demo-upload-run`

Submit the run, then refresh or wait for live tracking.

## 5. Optional CLI Runner

Generate reports through the packaged C++ engine:

```powershell
docker compose --profile tools run --rm runner
```

The runner writes CSV, Markdown, JSON, and GeoJSON reports to the `oceanwatch-runner-reports` Docker volume.

## 6. Stop The Demo

```powershell
docker compose down
```

To remove persisted demo data:

```powershell
docker compose down -v
```

## Limitations To Say Out Loud

- AIS can be missing, spoofed, delayed, or disabled.
- Protected-area geometry and timing are lightweight MVP approximations.
- Risk scores are triage signals, not legal determinations.
- Live AIS feed ingestion is not included in this local demo.
