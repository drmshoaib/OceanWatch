# Phase 1 Engine Hardening

Phase 1 turns OceanWatchAI into an MVP-ready CLI analysis engine. The engine can ingest AIS CSV data, apply deterministic and configurable analysis rules, produce structured warnings and metadata, and write outputs that are useful to humans today and to backend/API/dashboard systems later.

This is not a full web application. Phase 1 deliberately keeps the integration boundary at the command-line executable.

## Completed Capabilities

- AIS CSV ingestion with forgiving row-level validation by default.
- Structured recoverable warnings for malformed rows, missing fields, invalid coordinates, invalid timestamps, invalid numeric values, duplicate timestamps, non-monotonic timestamps, and unusually high reported speeds where detectable.
- `--fail-on-warnings` for strict ingestion workflows.
- Vessel-track grouping and timestamp sorting.
- Configurable feature extraction for low-speed behaviour, turning, AIS gaps, duration, and distance.
- Configurable deterministic risk scoring with component weights, explanations, and risk bands.
- Protected-area proximity using the current circular centre/radius approximation.
- Run metadata with run ID, UTC timestamp, software version, command-line arguments, input paths, config hash, row counts, vessel counts, warning counts, and error counts.
- FNV-1a 64-bit config hash for provenance. This is not a security hash.
- Stable CLI flags suitable for scripts and future backend jobs.
- Phase 1 end-to-end test that exercises sample AIS, protected areas, config, metadata, and all output formats in one run.

## Stabilised CLI Flags

- `--ais <path>`
- `--protected-areas <path>`
- `--config <path>`
- `--run-id <id>`
- `--csv-output <path>`
- `--output <path>` legacy CSV alias
- `--markdown-output <path>`
- `--text-output <path>` legacy Markdown alias
- `--json-output <path>`
- `--geojson-output <path>`
- `--fail-on-warnings`
- `--version`
- `--help`

Preferred full command:

```powershell
OceanWatchAI --ais data/sample/sample_ais.csv --protected-areas data/sample/protected_areas.csv --config configs/default_config.json --run-id demo-run-001 --csv-output reports/risk_report.csv --markdown-output reports/risk_report.md --json-output reports/risk_report.json --geojson-output reports/tracks.geojson
```

## Output Formats

- CSV: compact tabular risk report for analysts and simple spreadsheet workflows.
- Markdown: human-readable report with summary sections and run metadata.
- JSON: structured report containing `run_metadata`, `config`, `vessels`, `warnings`, and `summary` for backend/API/dashboard integration.
- GeoJSON: map-ready `FeatureCollection` with one vessel-track `LineString` feature per vessel with enough valid points.

## Test Status

At the end of Phase 1, the Windows CTest suite includes unit tests, CLI integration tests, and the Phase 1 end-to-end smoke test. The suite is expected to pass before any follow-on backend, dashboard, or Phase 2 work begins.

Use the Windows validation command in [testing.md](testing.md) for the current full-suite command.

## Known Limitations

- AIS CSV is the only supported vessel input format.
- Protected areas use a circular approximation from centre point and radius.
- Risk scores are deterministic triage signals, not legal proof of illegal fishing.
- Warning severity is intentionally simple for now.
- GeoJSON exports vessel tracks, but not event-level point detections.
- The CLI is the integration boundary; there is no server process in Phase 1.

## Deferred Items

- Full polygon protected areas.
- Event-level GeoJSON points.
- Backend API.
- Frontend dashboard.
- Live AIS streaming.
- ML anomaly detection.
