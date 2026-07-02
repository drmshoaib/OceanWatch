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

Track-level time is estimated from consecutive AIS point pairs:

- both endpoints inside: count the full segment duration as inside
- one endpoint inside: count half the segment duration as inside
- neither endpoint inside: count zero inside time

The same endpoint approximation is used for the near zone, excluding points that are already inside the protected area.

This is not a geometric line-intersection calculation. It is a simple, explainable approximation suitable for MVP-scale AIS intelligence features.

## Geometry Limitations

Polygon inside checks use lightweight ray casting. Polygon boundary distance uses an approximate local equirectangular projection. This is appropriate for local proximity screening, but not legal or survey-grade boundary measurement.

Protected-area polygons are input-only for now. Output GeoJSON still contains vessel tracks and protected-area summary properties, not protected-area polygon features.

JSON protected-area visit summaries and Markdown protected-area summaries include the source geometry type for each area: `Circle`, `Polygon`, or `MultiPolygon`. Vessel-track GeoJSON properties include a `protected_area_geometry_types` list for the protected-area results associated with that vessel.

Other known limitations:

- segment-polygon intersection is not implemented yet
- antimeridian-crossing polygons are not handled yet
- no legal or regulatory interpretation is provided
- live AIS streaming is not implemented

## Loitering Explanations

The analyzer emits explanations when:

- any AIS point enters a protected area
- estimated time inside an area is at least the loitering threshold
- estimated time near an area is at least the loitering threshold

The default loitering threshold is `1 hour`.
