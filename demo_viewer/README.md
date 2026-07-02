# OceanWatchAI Demo Viewer

This is a lightweight localhost viewer for Phase 1 OceanWatchAI outputs. It is a static HTML/CSS/JavaScript utility for local demos, not the production frontend.

The viewer reads:

- `../reports/risk_report.json`
- `../reports/tracks.geojson`

## Generate Reports

From the repository root, generate the Phase 1 output files:

```powershell
.\out\build\vs2026-debug\Debug\OceanWatchAI.exe --ais data/sample/sample_ais.csv --protected-areas data/sample/protected_areas.csv --config configs/default_config.json --run-id local-demo-001 --csv-output reports/risk_report.csv --markdown-output reports/risk_report.md --json-output reports/risk_report.json --geojson-output reports/tracks.geojson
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
- The map uses Leaflet from a CDN. If internet access is unavailable, the metadata, summary, vessel table, warnings table, and file links still work.
- If reports are missing, the page shows the command needed to generate them.
