# Backend Persistence

OceanWatchAI includes a SQLAlchemy persistence foundation for completed analysis runs. This phase keeps the C++ engine as the source of analysis truth while storing structured API-ready records after each successful run.

## Database Configuration

By default, the backend uses SQLite under the backend data directory:

```text
backend_data/oceanwatch.sqlite
```

Override the database with:

```powershell
$env:OCEANWATCHAI_DATABASE_URL = "sqlite:///C:/path/to/oceanwatch.sqlite"
```

The same setting can point at PostgreSQL later, once the deployment environment is ready:

```powershell
$env:OCEANWATCHAI_DATABASE_URL = "postgresql+psycopg://user:password@localhost:5432/oceanwatch"
```

PostgreSQL/PostGIS migrations and spatial SQL are not part of this first persistence slice.

## Stored Records

The persistence layer stores:

- analysis runs: status, timestamps, errors, inputs, outputs, engine execution metadata, summary, run metadata, and config
- uploaded files: role, filename, content type, local path, SHA-256 hash, and size
- generated reports: format, local path, SHA-256 hash, size, and JSON/GeoJSON payload where useful
- vessels: vessel ID, risk score, risk band, event count, and full vessel payload
- events: event ID, vessel ID, event type, severity, and full event payload
- warnings: code/type/severity fields and full warning payload
- GeoJSON features: feature type, vessel ID, event ID, and full feature payload

## API Behaviour

When a run is present in the database, the backend serves these endpoints from persisted records:

- `GET /analysis-runs`
- `GET /analysis-runs/{run_id}`
- `GET /analysis-runs/{run_id}/vessels`
- `GET /analysis-runs/{run_id}/vessels/{vessel_id}`

Report downloads still use the generated files in the run output directory:

- CSV
- Markdown
- JSON
- GeoJSON

This keeps database storage focused on workflow state and analyst views while preserving the exact generated report files for export.

## Current Limits

- The app can create the schema with SQLAlchemy metadata on startup for local development.
- Alembic includes the initial schema migration; future schema changes should use new migration revisions.
- SQLite is the local default. PostgreSQL/PostGIS hardening is still future work.
- GeoJSON features are stored as JSON payloads. Spatial indexing and PostGIS queries are not implemented yet.
- Completed runs are persisted after the C++ executable writes JSON and GeoJSON outputs.
- The system does not yet provide run-history search, retention policy, or multi-user access control.

## Verification

Backend tests include a case that deletes generated JSON and GeoJSON report files after a completed run, then verifies the API can still reopen status, vessel leaderboard, events, and map features from the database.

The tests also verify run-history ordering/filtering and that the initial Alembic migration creates the backend tables.

## Migration Commands

Apply migrations:

```powershell
python -m alembic -c backend\alembic.ini upgrade head
```

Create a future revision:

```powershell
python -m alembic -c backend\alembic.ini revision --autogenerate -m "Describe change"
```
