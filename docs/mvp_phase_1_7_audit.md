# MVP Phase 1-7 Coverage Audit

Audit date: 2026-07-04

This note checks the MVP phased checklist before starting Phase 8 work. It separates completed MVP capabilities from deliberate deferrals that should not be treated as finished.

## Summary

Phases 1, 2, 4, 6, and 7 are covered for the current local MVP route. Phase 3 is mostly covered but still uses approximate protected-area segment timing. Phase 5 is covered for local persistence with SQLAlchemy/SQLite and Alembic scaffolding, while PostgreSQL/PostGIS production hardening is deferred.

## Phase Status

| Phase | Status | Evidence |
| --- | --- | --- |
| 1 Product Definition | Covered | README workflow, limitations, sample data, dashboard disclaimer, export workflow. |
| 2 Engine Hardening | Covered | Stable CLI flags, JSON/GeoJSON/CSV/Markdown outputs, warnings, config, metadata, CTest coverage. |
| 3 Geospatial Credibility | Partially covered | GeoJSON Polygon/MultiPolygon ingestion, point-in-polygon, near-boundary checks, geometry tests, event output. Segment interpolation remains approximate. |
| 4 Backend Service | Covered | FastAPI upload/status/vessels/detail/report endpoints, runner, tests. Basic auth remains a should-have deferral. |
| 5 Data Model And Persistence | Locally covered | SQLAlchemy models, SQLite default, Alembic migration scaffolding, persisted run reopening. PostgreSQL/PostGIS deployment remains deferred. |
| 6 Analyst Dashboard | Covered | React dashboard, upload/status/leaderboard/detail/map/export/live refresh. Vessel-type filter added in Phase 8 once enriched AIS metadata exists. |
| 7 Configurable Risk Scoring | Covered | JSON config, validation, named profiles, profile selection, config hash/profile provenance, backend/dashboard tests. |

## Known Deferrals

- Legal-grade protected-area segment/polygon intersection and interpolated time-inside estimates.
- PostgreSQL/PostGIS production database operations.
- Authentication and multi-user access control.
- Larger AIS benchmark fixtures and performance profiling.
- Vessel-type-specific scoring profiles beyond the initial protected-area monitoring profile.

These items do not block the next MVP route because the local demo workflow can upload AIS data, run deterministic analysis, persist and reopen runs, inspect event evidence on a map, and export reports. They should be revisited before a hosted or enforcement-adjacent deployment.
