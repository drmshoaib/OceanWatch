# Phase 8 Richer AIS Schema And Event Evidence

Phase 8 expands OceanWatchAI from vessel-level triage toward richer analyst evidence. The MVP now accepts optional AIS identity and voyage fields while preserving the original minimal CSV schema.

## AIS Schema

Required columns remain unchanged:

```text
vessel_id,timestamp,latitude,longitude,speed_knots,course_deg
```

Optional enriched columns:

```text
mmsi,imo,vessel_name,vessel_type,flag_state,heading_deg,destination,navigational_status
```

Accepted aliases:

- `heading` for `heading_deg`
- `name` for `vessel_name`
- `ship_type` for `vessel_type`
- `flag` for `flag_state`
- `nav_status` for `navigational_status`

Missing optional values are allowed. Invalid optional numeric heading values produce the same structured row-warning path as invalid required numeric values.

## Output

The JSON vessel objects and GeoJSON vessel-track properties include the first non-empty metadata value found on each vessel track:

- `mmsi`
- `imo`
- `vessel_name`
- `vessel_type`
- `flag_state`
- `heading_deg`
- `destination`
- `navigational_status`

The dashboard uses `vessel_type` for local filtering and shows vessel name, type, flag, MMSI, and destination when present.

## Event Model

The stable MVP event types are:

- `AIS_GAP`
- `LOW_SPEED_CLUSTER`
- `HIGH_TURNING_CLUSTER`
- `PROTECTED_AREA_ENTRY`
- `LOITERING_NEAR_BOUNDARY`

The engine also emits more specific protected-area context events where useful, such as `LOW_SPEED_INSIDE_PROTECTED_AREA` and `AIS_GAP_NEAR_PROTECTED_AREA`. Every event includes timestamps, start/end coordinates, severity, and a human-readable explanation.

## Later

Repeated-visit and rendezvous-candidate events remain deferred until the basic event model has been exercised on larger AIS datasets. Vessel-type-aware scoring profiles for trawlers, cargo, tankers, and unknown vessels are also deferred until representative labelled examples are available.
