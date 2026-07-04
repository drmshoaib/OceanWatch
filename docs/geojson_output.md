# GeoJSON Output

OceanWatchAI can write optional GeoJSON vessel tracks with `--geojson-output <path>`. The output is intended for map visualisation in future React/MapLibre, Leaflet, or backend/API workflows.

Example:

```powershell
.\out\build\ninja-debug\OceanWatchAI.exe `
  --ais data\sample\sample_ais.csv `
  --protected-areas data\sample\protected_areas.csv `
  --csv-output reports\risk_report.csv `
  --json-output reports\risk_report.json `
  --geojson-output reports\vessel_tracks.geojson
```

CSV, Markdown, and JSON outputs continue to work as before. GeoJSON is only written when `--geojson-output` is provided.

## Schema

The root object is a GeoJSON FeatureCollection:

```json
{
  "type": "FeatureCollection",
  "features": []
}
```

Each vessel with at least two valid AIS points is emitted as a `LineString` feature with:

- `geometry.type`: `LineString`
- `geometry.coordinates`: AIS points in GeoJSON coordinate order, `[longitude, latitude]`
- `properties.feature_type`: `vessel_track`
- `properties.vessel_id`
- optional AIS identity properties such as `mmsi`, `imo`, `vessel_name`, `vessel_type`, `flag_state`, `heading_deg`, `destination`, and `navigational_status`
- `properties.point_count`
- `properties.start_time`
- `properties.end_time`
- risk and feature properties such as `risk_score`, `risk_band`, `total_distance_km`, `average_speed_knots`, `max_gap_hours`, `low_speed_fraction`, `turning_fraction`, `loitering_score`, and `suspicious_manoeuvre_score`

If protected-area analysis is enabled, vessel-track properties include simple protected-area summary values such as total inside/near hours, entered-area count, explanations, and `protected_area_geometry_types`. Geometry types are reported as `Circle`, `Polygon`, or `MultiPolygon`.

Tracks with fewer than two valid points are omitted from GeoJSON because a valid `LineString` requires at least two positions.

## Analysis Event Features

After vessel-track features, the same FeatureCollection includes one `analysis_event` feature for each detected event.

Event feature properties include:

- `feature_type`: `analysis_event`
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
- `area_name`
- `area_geometry_type`
- `gap_hours`
- `max_turning_angle_deg`
- `mean_speed_knots`
- `distance_to_boundary_km`
- `message`

Optional event context fields are emitted as `null` when absent.

Stable MVP event types include `AIS_GAP`, `LOW_SPEED_CLUSTER`, `HIGH_TURNING_CLUSTER`, `PROTECTED_AREA_ENTRY`, and `LOITERING_NEAR_BOUNDARY`.

Event geometry uses GeoJSON coordinate order `[longitude, latitude]`.

- Segment-like events use a `LineString` when start and end coordinates differ.
- Point-like events, such as protected-area entry and loitering-near-boundary events, use a `Point`.
- Any event with identical start and end coordinates uses a `Point` to avoid degenerate LineStrings.

## Deferred

Full protected-area polygon geometry output is still out of scope for this output.
