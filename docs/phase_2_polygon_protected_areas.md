# Phase 2 Polygon Protected Areas

Phase 2 adds polygon-capable protected-area analysis to the OceanWatchAI CLI engine while preserving the Phase 1 CSV circle workflow.

## Phase 2 Status

Polygon protected-area analysis is now supported by the CLI through the existing `--protected-areas <path>` flag. The engine can load CSV circular areas or GeoJSON Polygon/MultiPolygon boundaries, analyse vessel proximity, and carry the protected-area geometry type into JSON, Markdown, and vessel-track GeoJSON summaries.

This is still lightweight geospatial processing for analyst triage. Legal-grade boundary analysis, regulatory interpretation, and production GIS workflows are deferred.

## Supported Input Formats

The protected-area file type is selected by extension:

- `.csv`: circular protected areas using centre latitude, centre longitude, and radius in kilometres.
- `.geojson`: GeoJSON FeatureCollection with Polygon or MultiPolygon features.
- `.json`: GeoJSON FeatureCollection with Polygon or MultiPolygon features.

CSV support remains for backward compatibility with Phase 1 sample workflows. GeoJSON polygon input is recommended for realistic protected-area analysis.

## GeoJSON Requirements

GeoJSON protected-area files must use a FeatureCollection root:

```json
{
  "type": "FeatureCollection",
  "features": []
}
```

Each feature must have:

- `type`: `Feature`
- `geometry.type`: `Polygon` or `MultiPolygon`
- `geometry.coordinates`: valid GeoJSON coordinates

Polygon rings use standard GeoJSON coordinate order:

```json
[longitude, latitude]
```

OceanWatchAI converts these to its internal coordinate order:

```text
latitude, longitude
```

Polygon exterior rings and holes are supported. MultiPolygon features are stored as one protected area containing multiple polygons.

## Name Fallback Rules

Protected-area names are selected in this order:

1. `properties.name`
2. `properties.id`
3. Feature-level `id`
4. generated names such as `area_001`

Generated names are deterministic for the loaded file order.

## Analysis Semantics

For circular areas:

- inside means the AIS point is within `radius_km` of the centre point
- near means outside the circle but within `radius_km + near_buffer_km`

For Polygon and MultiPolygon areas:

- inside means the AIS point is inside the polygonal area and not inside a hole
- near means outside the polygon but within `near_buffer_km` of the polygon boundary

The default near buffer is configured by `protected_area.near_buffer_km` in `configs/default_config.json`.

## Time estimation

Time inside a polygon uses intersections between each straight AIS segment and polygon exterior and hole boundaries. The engine sums the intervals inside the area and assumes constant travel rate between observations. Circle intersections use a local equirectangular projection. A segment can cross an area when both observed endpoints lie outside it.

Near-zone time retains the endpoint approximation: full segment duration when both endpoints are near, half when one is near, and zero when neither is near. Per-area visits remain separate; the vessel-level near total counts overlapping near zones once and excludes endpoints inside any area.

## Output Fields

CSV output is unchanged.

JSON protected-area visit summaries include `geometry_type` with one of:

- `Circle`
- `Polygon`
- `MultiPolygon`

Markdown protected-area summaries include the geometry type in readable text, for example:

```text
Area: Thames Estuary Polygon Reserve (Polygon)
```

Vessel-track GeoJSON properties include `protected_area_geometry_types`, a list of geometry types used by that vessel's protected-area summary.

Output GeoJSON still emits vessel-track LineString features and protected-area summary properties only. It does not emit protected-area polygon layers yet.

## Known Limitations

- Boundary distance uses a lightweight local equirectangular approximation.
- Time inside assumes straight travel and constant rate between AIS observations.
- Near-zone time uses endpoint approximation.
- Antimeridian handling is not implemented yet.
- Protected-area polygon layers are not emitted in output GeoJSON yet.
- The engine does not provide legal or regulatory interpretation.
- Live AIS streaming is not implemented.

## Next Steps

- Add optional protected-area polygon layer export for mapping workflows.
- Add antimeridian-aware geometry handling if global datasets require it.
- Evaluate a production GIS dependency only if legal-grade geospatial accuracy becomes a requirement.
- Add protected-area polygon layers to backend/API and dashboard map workflows.
