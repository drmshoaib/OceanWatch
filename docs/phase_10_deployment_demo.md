# Phase 10 Deployment And Demo Package

Phase 10 packages OceanWatchAI as a repeatable local demo stack.

## Local Docker Stack

The stack is defined in `docker-compose.yml`:

- `database`: PostgreSQL for persisted analysis state.
- `backend`: FastAPI service plus compiled C++ OceanWatchAI engine.
- `frontend`: nginx-served React dashboard.
- `runner`: optional one-shot CLI report generator, enabled with the `tools` profile.

Start the stack:

```powershell
docker compose up --build
```

Open the dashboard at http://127.0.0.1:5173/.

## Demo Data

The Docker backend seeds a default run from:

- `demo_data/sample_ais.csv`
- `demo_data/protected_areas.geojson`

The AIS file includes optional Phase 8 metadata such as MMSI, IMO, vessel name, vessel type, flag, heading, destination, and navigational status.

## Report Runner

Run the packaged C++ engine directly:

```powershell
docker compose --profile tools run --rm runner
```

The runner writes CSV, Markdown, JSON, and GeoJSON reports to a Docker volume.

## Demo Script

Use `demo_script.md` for a step-by-step walkthrough covering:

- stack startup
- dashboard run review
- map and event evidence
- report export
- limitations and positioning

## Cloud Deployment

Cloud deployment is intentionally deferred until the local Docker workflow is stable and has been exercised. A simple target later could be one VM running Docker Compose, or a managed container app pair for frontend/backend plus managed PostgreSQL.
