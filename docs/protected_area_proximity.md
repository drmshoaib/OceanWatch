# Protected Area Proximity

OceanWatchAI uses a lightweight protected-area proximity module for maritime analysis. It supports the original CSV circle format and GeoJSON Polygon/MultiPolygon protected-area boundaries through the same `--protected-areas <path>` CLI flag.

## Input Formats

CSV circle files use this header:

```text
name,centre_latitude,centre_longitude,radius_km
```

GeoJSON files must be FeatureCollections whose features have `Polygon` or `MultiPolygon` geometry. Coordinates follow standard GeoJSON order, `[longitude, latitude]`, and are converted internally to latitude/longitude coordinates.

Supported extensions:

- `.csv`: circular protected areas
- `.geojson`: polygon protected areas
- `.json`: polygon protected areas

Malformed protected-area reference data is treated as a file-level error. This differs from AIS trajectory rows, where malformed operational records can be skipped with warnings.

GeoJSON protected-area names are selected from `properties.name`, then `properties.id`, then Feature-level `id`, and finally a generated name such as `area_001`.

## Entry And Near-Zone Checks

For circular areas, an AIS point is inside when its Haversine distance from the area centre is less than or equal to `radius_km`.

For polygon areas, an AIS point is inside when it falls inside a Polygon or any part of a MultiPolygon. Holes are respected.

Near-zone handling:

- circle: outside the circle but within `radius_km + near_buffer_km`
- polygon: outside the polygon but within `near_buffer_km` of the polygon boundary

The default near buffer is `5 km`.

## Time Inside And Near Areas

Time inside an area uses a straight coordinate line and constant travel rate between consecutive AIS points. For polygons, the engine intersects that line with exterior and hole boundaries, then sums the intervals inside the area. For circles, it intersects the line with the circle in a local equirectangular projection. A segment can therefore cross an area even when both AIS points are outside. Such a crossing is marked as interpolated in the explanation.

Near-zone time still uses the endpoint approximation: a segment counts in full when both endpoints are near, in half when one is near, and zero otherwise. Each visit records time near its own area. The vessel-level `total_time_near_hours` counts overlapping near zones once and excludes time when an endpoint is inside any protected area. The separate protected-area report score uses this vessel-level total.

## Geometry Limitations

Polygon inside checks use lightweight ray casting. Polygon boundary distance uses an approximate local equirectangular projection. This is appropriate for local proximity screening, but not legal or survey-grade boundary measurement.

Protected-area polygons are input-only for now. Output GeoJSON still contains vessel tracks and protected-area summary properties, not protected-area polygon features.

JSON protected-area visit summaries and Markdown protected-area summaries include the source geometry type for each area: `Circle`, `Polygon`, or `MultiPolygon`. Vessel-track GeoJSON properties include a `protected_area_geometry_types` list for the protected-area results associated with that vessel.

Other known limitations:

- Straight-line travel between observations is an assumption; actual routes may differ, especially across long AIS gaps.
- Circle intersections use a local projection. Polygon intersections use latitude/longitude line segments.
- antimeridian-crossing polygons are not handled yet
- no legal or regulatory interpretation is provided
- live AIS streaming is not implemented

## Loitering Explanations

The analyzer emits explanations when:

- an AIS point is inside an area or an interpolated segment crosses it
- estimated time inside an area is at least the loitering threshold
- estimated time near an area is at least the loitering threshold

The default loitering threshold is `1 hour`.
