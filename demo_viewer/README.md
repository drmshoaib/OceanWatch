# OceanWatchAI Demo Viewer

This is a lightweight localhost viewer for OceanWatchAI Phase 3 outputs. It is a static HTML/CSS/JavaScript utility for local demos, not the production frontend.

Demo data notice: The bundled sample AIS and protected-area files are synthetic and are provided for testing and demonstration only. Results should not be interpreted as real vessel behaviour or evidence of illegal activity.

The viewer reads:

- `../reports/risk_report.json`
- `../reports/tracks.geojson`

It displays run metadata, summary cards, risk-ranked vessels, event-level evidence, structured warnings, report links, and a Leaflet map of vessel tracks plus analysis event features.

## Generate Reports

From the repository root, generate Phase 3 output files:

```powershell
.\out\build\vs2026-debug\Debug\OceanWatchAI.exe --ais data/sample/sample_ais.csv --protected-areas data/sample/protected_areas.geojson --config configs/default_config.json --run-id local-demo-phase3 --csv-output reports/risk_report.csv --markdown-output reports/risk_report.md --json-output reports/risk_report.json --geojson-output reports/tracks.geojson
```

## Serve Locally

From the repository root, run Python's built-in server:

```powershell
python -m http.server 8080
```

Then open:

```text
http://localhost:8080/demo_viewer/
```

## Notes

- There is no build step, npm install, React app, Vite project, or backend framework.
- The map uses Leaflet and OpenStreetMap tiles from CDNs. If internet access is unavailable, the metadata, summary, vessel table, event table, warnings table, and file links still work.
- If map tiles appear blank or patchy, refresh the browser page and confirm network access to the Leaflet and OpenStreetMap tile CDNs.
- Event evidence is read from the JSON report root `events` array. Older reports without `events` load with an empty event table.
- Map event overlays are read from GeoJSON `analysis_event` features. They require Phase 3 GeoJSON output.
- If reports are missing, the page shows the command needed to generate them.
