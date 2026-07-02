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
- `properties.point_count`
- `properties.start_time`
- `properties.end_time`
- risk and feature properties such as `risk_score`, `risk_band`, `total_distance_km`, `average_speed_knots`, `max_gap_hours`, `low_speed_fraction`, `turning_fraction`, `loitering_score`, and `suspicious_manoeuvre_score`

If protected-area analysis is enabled, vessel-track properties include simple protected-area summary values such as total inside/near hours, entered-area count, explanations, and `protected_area_geometry_types`. Geometry types are reported as `Circle`, `Polygon`, or `MultiPolygon`.

Tracks with fewer than two valid points are omitted from GeoJSON because a valid `LineString` requires at least two positions.

## Deferred

Event-level point features such as AIS-gap markers, low-speed points, high-turning points, and protected-area inside/near observations are deferred to a later event-detection step. Full protected-area polygon geometry output is also out of scope for this output.
