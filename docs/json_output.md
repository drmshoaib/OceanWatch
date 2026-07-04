# JSON Output

OceanWatchAI can write an optional structured JSON report with `--json-output <path>`. The JSON report is used for backend/API and dashboard integration, including the FastAPI service and React dashboard.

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

- `run_metadata`: run ID, timestamp, software/model versions, command-line arguments, reproducibility command, input paths, input hashes, config hash, row counts, vessel count, warning count, and error count.
- `config`: the active analysis configuration used for the run, including feature extraction, risk scoring, risk bands, and protected-area settings.
- `vessels`: one object per analysed vessel with optional AIS identity metadata, extracted features, risk score, risk band, risk component scores, explanations, and protected-area summary when available.
- `events`: deterministic event-level evidence detected from vessel tracks, including AIS gaps, low-speed clusters, high-turning clusters, and protected-area evidence.
- `warnings`: structured recoverable warnings with code, type, severity, row number, vessel ID, message, and raw CSV line when available.
- `summary`: row-processing counts, aggregate entity counts, event count, and highest-risk information.

Optional paths and optional hashes are emitted as `null` when absent.

Protected-area visit summaries include `area_name`, `geometry_type`, inside/near time, point counts, entry status, and explanations. `geometry_type` is one of `Circle`, `Polygon`, or `MultiPolygon`.

Vessel objects include:

- `mmsi`, `imo`, `vessel_name`, `vessel_type`, `flag_state`, `heading_deg`, `destination`, and `navigational_status` when those optional AIS columns are present.
- `event_count`: number of events detected for that vessel.
- `event_ids`: deterministic IDs for those events.

## Events

Each object in the root `events` array contains:

- `event_id`
- `event_type`
- `severity`
- `vessel_id`
- `start_time`
- `end_time`
- `duration_hours`
- `start_point_index`
- `end_point_index`
- `point_count`
- `start_coordinate` with `latitude` and `longitude`
- `end_coordinate` with `latitude` and `longitude`
- `area_name`
- `area_geometry_type`
- `gap_hours`
- `max_turning_angle_deg`
- `mean_speed_knots`
- `distance_to_boundary_km`
- `message`

Optional event context fields are emitted as `null` when absent.

Stable MVP event types include `AIS_GAP`, `LOW_SPEED_CLUSTER`, `HIGH_TURNING_CLUSTER`, `PROTECTED_AREA_ENTRY`, and `LOITERING_NEAR_BOUNDARY`.

## Notes

The JSON report uses the same deterministic analysis results as the CSV and Markdown outputs. Event evidence is additive and does not change risk scoring. GeoJSON and Markdown reports also expose event evidence for map and analyst review.
