# Phase 3 Event Evidence

Phase 3 adds deterministic event-level evidence alongside vessel-level risk summaries.

## Current Status

The engine detects these event types:

- `AIS_GAP`
- `LOW_SPEED_CLUSTER`
- `HIGH_TURNING_CLUSTER`
- `PROTECTED_AREA_ENTRY`
- `PROTECTED_AREA_NEAR_BOUNDARY`
- `LOW_SPEED_INSIDE_PROTECTED_AREA`
- `AIS_GAP_NEAR_PROTECTED_AREA`

Events are produced by `EventDetector` from sorted vessel tracks, the active analysis configuration, and optional protected areas. They are included in JSON output under the root `events` array and summarized per vessel with `event_count` and `event_ids`. GeoJSON output emits event features for map visualisation. Markdown reports include an analyst-readable `Event Evidence` section grouped by vessel.

Event detection is evidence generation only. It does not change risk scoring, feature extraction, or CSV output.

## Notes

Event IDs are deterministic and derived from vessel ID, event type, point range, and protected-area name where applicable. Optional event fields are emitted as `null` in JSON and GeoJSON properties when not relevant.

Protected-area events use the current point and cluster approximation. Segment-polygon intersection is deferred.
