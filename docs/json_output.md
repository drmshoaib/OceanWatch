# JSON Output

OceanWatchAI can write an optional structured JSON report with `--json-output <path>`. The JSON report is intended for future backend/API and dashboard integration, including FastAPI services and React/MapLibre clients.

Example:

```powershell
.\out\build\ninja-debug\OceanWatchAI.exe `
  --ais data\sample\sample_ais.csv `
  --protected-areas data\sample\protected_areas.csv `
  --config configs\default_config.json `
  --csv-output reports\risk_report.csv `
  --markdown-output reports\risk_report.md `
  --json-output reports\risk_report.json
```

CSV and Markdown reports are still written as before. JSON output is only produced when `--json-output` is provided.

## Root Schema

The root object contains:

- `run_metadata`: run ID, timestamp, version, command-line arguments, input paths, config hash, row counts, vessel count, warning count, and error count.
- `config`: the active analysis configuration used for the run, including feature extraction, risk scoring, risk bands, and protected-area settings.
- `vessels`: one object per analysed vessel with extracted features, risk score, risk band, risk component scores, explanations, and protected-area summary when available.
- `warnings`: structured recoverable warnings with code, type, severity, row number, vessel ID, message, and raw CSV line when available.
- `summary`: aggregate counts and highest-risk information.

Optional paths and optional hashes are emitted as `null` when absent.

Protected-area visit summaries include `area_name`, `geometry_type`, inside/near time, point counts, entry status, and explanations. `geometry_type` is one of `Circle`, `Polygon`, or `MultiPolygon`.

## Notes

The JSON report uses the same deterministic analysis results as the CSV and Markdown outputs. It does not include GeoJSON geometry or event-level detections yet.
