# Local Demo Viewer

The local demo viewer is a static web page for visualising existing OceanWatchAI Phase 3 engine outputs. It is intended for quick localhost demos and manual review of generated JSON and GeoJSON reports.

It is not the main MVP dashboard. It does not add new engine behaviour, change output schemas, or replace the backend-backed React dashboard under `frontend/`.

Demo data notice: The bundled sample AIS and protected-area files are synthetic and are provided for testing and demonstration only. Results should not be interpreted as real vessel behaviour or evidence of illegal activity.

## Generate Outputs

From the repository root, generate the reports consumed by the viewer:

```powershell
.\out\build\vs2026-debug\Debug\OceanWatchAI.exe --ais data/sample/sample_ais.csv --protected-areas data/sample/protected_areas.geojson --config configs/default_config.json --run-id local-demo-phase3 --csv-output reports/risk_report.csv --markdown-output reports/risk_report.md --json-output reports/risk_report.json --geojson-output reports/tracks.geojson
```

The viewer expects:

- `reports/risk_report.json`
- `reports/tracks.geojson`

## Serve Locally

From the repository root, run:

```powershell
python -m http.server 8080
```

Then open:

```text
http://localhost:8080/demo_viewer/
```

## What It Shows

- run metadata from `risk_report.json`
- summary cards
- risk-ranked vessel table
- event evidence table
- structured warnings table
- links to CSV, Markdown, JSON, and GeoJSON outputs
- a Leaflet map rendering `vessel_track` LineStrings and Phase 3 `analysis_event` features from `tracks.geojson`

## Limitations

- This is a static local utility, not a production frontend.
- It reads fixed paths under `reports/`.
- It does not edit data, rerun analysis, or call the engine.
- The map uses Leaflet and OpenStreetMap tiles from CDNs, so map rendering needs internet access.
- If tiles appear blank or patchy, refresh the page and confirm network access to the Leaflet and OpenStreetMap tile CDNs.
- Event overlays require Phase 3 GeoJSON output with `analysis_event` features.
