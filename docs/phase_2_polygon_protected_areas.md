# Phase 2 Polygon Protected Areas

Phase 2 adds support for real protected-area boundaries while preserving the Phase 1 CSV circle workflow.

## Current Capability

- `--protected-areas <path>` accepts `.csv`, `.geojson`, and `.json`.
- CSV files load the original centre/radius circle model.
- GeoJSON files load FeatureCollections with Polygon and MultiPolygon features.
- GeoJSON coordinates are read in standard `[longitude, latitude]` order.
- Polygon holes are supported.
- Malformed protected-area reference data is fatal.

## Output Behaviour

CSV output is unchanged. Markdown, JSON, and vessel-track GeoJSON protected-area summaries include the protected-area geometry type so analysts can see whether a result came from a circle, Polygon, or MultiPolygon reference area.

Protected-area polygons are not emitted as GeoJSON features yet. A separate map-layer export can be added later.

## Geometry Approach

Polygon containment uses lightweight ray casting. Near-zone distance uses an approximate local equirectangular projection to the polygon boundary. Segment-polygon intersection is not implemented yet; time inside and near protected areas still uses the existing endpoint approximation.

## Limitations

- Polygon distance is approximate, not legal/survey-grade geodesic measurement.
- No protected-area polygon output layer yet.
- No segment-boundary intersection timing yet.
