# OceanWatchAI

[![CI](../../actions/workflows/ci.yml/badge.svg)](../../actions/workflows/ci.yml)
![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C)
![CMake](https://img.shields.io/badge/build-CMake-064F8C)
![Catch2](https://img.shields.io/badge/tests-Catch2-2E7D32)
![License: MIT](https://img.shields.io/badge/license-MIT-blue)

OceanWatchAI is a maritime intelligence MVP that analyses AIS vessel trajectory data and produces explainable suspicious-behaviour risk reports relevant to illegal fishing detection. The core analysis engine is written in C++20, with a FastAPI backend and a React analyst dashboard layered on top for local review workflows.

The project focuses on transparent data engineering and deterministic scoring rather than black-box prediction. It ingests AIS CSV files, groups records into vessel tracks, computes configurable movement features, evaluates configurable rule-based risk indicators, optionally checks proximity to protected areas defined as CSV circles or GeoJSON Polygon/MultiPolygon boundaries, and writes CSV, Markdown, JSON, and GeoJSON outputs suitable for review, backend integration, or dashboard visualisation.

Start with the [Community Edition quick start](docs/community_edition_quickstart.md) to install the local Docker Compose stack on Windows or Linux and analyse the bundled sample.

For a single-organisation HTTPS installation, use the separate [private deployment runbook](docs/private_deployment.md). Its release conditions and remaining evidence are recorded in [launch readiness](docs/launch_readiness.md).

## Why This Matters

Illegal, unreported, and unregulated fishing damages marine ecosystems, undermines legitimate fishing economies, and makes enforcement harder for coastal authorities. AIS trajectory analysis cannot prove illegal activity on its own, but it can help triage vessels for further review by highlighting suspicious movement patterns such as long AIS gaps, slow repeated turning, unusual route behaviour, or activity near protected areas.

This project is intentionally scoped to AIS trajectory data. It does not process satellite imagery, radar, vessel registries, or enforcement intelligence.

## Project Highlights

- Modern C++20 codebase with CMake and Visual Studio support
- AIS CSV ingestion with structured row-level warnings and `--fail-on-warnings`
- Vessel-track grouping and timestamp ordering
- Optional enriched AIS identity fields including MMSI, IMO, vessel name/type, flag, heading, destination, and navigational status
- Haversine distance, heading-change, elapsed-time, speed consistency, and acceleration utilities
- Configurable feature extraction for low-speed behaviour, turning, AIS gaps, duration, and distance
- Configurable deterministic risk scoring with component explanations and risk bands
- Built-in scoring profiles for default and protected-area monitoring workflows
- Lightweight z-score and median absolute deviation anomaly detection
- Protected-area proximity for CSV circle definitions and GeoJSON Polygon/MultiPolygon boundaries
- Event-level evidence in Markdown, JSON, and GeoJSON reports for analyst triage
- Run metadata, run IDs, config hashes, and provenance fields
- Input-file hashes, model version, and reproducibility command in run metadata
- CSV, GitHub-friendly Markdown, structured JSON, and GeoJSON track/event output
- Stable CLI flags for backend/API orchestration
- FastAPI backend foundation for upload, run status, vessel rankings, vessel detail, and report download
- React analyst dashboard for upload, run history, filtering, vessel detail, report download, and map review
- Docker Compose demo stack with frontend, backend, PostgreSQL, compiled C++ engine, and packaged demo data
- Catch2 unit tests covering parser, geospatial, feature, risk, anomaly, protected-area, and report logic

## MVP Engine Status

Phase 1 hardening is complete. OceanWatchAI is now a hardened CLI analysis engine that can be called from scripts, jobs, a backend service, or the local analyst dashboard. It is suitable as the analysis core behind an MVP review workflow, but it is not yet a production web application or live AIS service.

Current engine capabilities include AIS CSV ingestion, configurable feature extraction, configurable deterministic risk scoring, protected-area proximity, structured warnings, run metadata and provenance, and CSV, Markdown, JSON, and GeoJSON outputs.

## Phase 2 Status

Phase 2 polygon protected-area support is complete for the CLI engine. The existing `--protected-areas <path>` flag accepts CSV circular areas and GeoJSON Polygon/MultiPolygon areas. CSV remains supported for backward compatibility with Phase 1 workflows, while GeoJSON polygon input is recommended for realistic protected-area analysis.

Polygon analysis uses lightweight internal geometry suitable for triage and dashboard integration. Time inside an area now uses straight-line segment intersections with polygon boundaries or a locally projected circle. Near-zone time still uses endpoint estimates. Legal-grade geospatial processing, regulatory interpretation and protected-area polygon map layers remain deferred. Output GeoJSON currently emits vessel tracks and protected-area summary properties, not protected-area polygon layers.

## Phase 3 Status

Phase 3 event evidence is complete for the CLI engine. Markdown, JSON, and GeoJSON reports now include deterministic event-level evidence such as AIS gaps, low-speed clusters, high-turning clusters, and protected-area activity. CSV remains aggregate-only, and events are triage evidence for analyst review rather than legal conclusions.

## Backend Service Status

A FastAPI backend is available under `backend/`. It accepts bounded AIS CSV uploads, optional protected-area and config uploads, calls the C++ executable, stores run folders locally, persists structured run data through SQLAlchemy, and exposes run status, vessel leaderboard, vessel detail, and report-download endpoints. The local edition executes runs in FastAPI background tasks. The private Compose deployment uses PostgreSQL, a separate worker and gateway password access. PostGIS spatial queries remain future work.

## Persistence Status

The backend now includes a SQLAlchemy persistence foundation. SQLite is the default local database, with `OCEANWATCHAI_DATABASE_URL` available for PostgreSQL-compatible deployments later. Completed analysis runs persist run metadata, uploaded-file records, generated-report records, vessel payloads, event payloads, warnings, and GeoJSON map features so run history, status, leaderboard, and vessel-detail endpoints can reopen completed runs from the database.

Alembic migration scaffolding is available for the initial backend schema. The private deployment uses PostgreSQL for run state. PostGIS spatial database operations remain future work.

## Analyst Dashboard Status

A React and TypeScript analyst dashboard is available under `frontend/`. It connects to the FastAPI backend, checks backend health, shows a default sample-data analysis run on first startup, uploads AIS/protected-area/config files, selects built-in scoring profiles, lists persisted analysis runs, filters vessel rankings, opens vessel detail, displays GeoJSON tracks/events on a Leaflet map, and links to generated CSV, Markdown, JSON, and GeoJSON reports.

The dashboard has live-refresh tracking over the backend API. The private deployment serves it through an authenticated HTTPS gateway and disables external map tiles. External live AIS feed ingestion still requires a data provider. Per-user workflows, saved analyst notes and protected-area polygon overlays remain future work.

## Streamlit Dashboard

A standalone Streamlit analyst dashboard is also available at `streamlit_app.py`. It calls the same C++ engine directly, opens with the packaged demonstration results, supports AIS and protected-area uploads, provides fleet and vessel-level review views, renders GeoJSON tracks and events, and exposes all four report formats for download.

```bash
python -m pip install -r requirements-streamlit.txt
streamlit run streamlit_app.py
```

See [docs/streamlit_dashboard.md](docs/streamlit_dashboard.md) for engine setup, configuration, and limitations.

## Phase 8 Status

Phase 8 richer AIS schema support is complete. The engine accepts optional AIS metadata columns while preserving the minimal CSV schema, JSON/GeoJSON reports carry vessel identity fields, event output uses the stable Phase 8 event vocabulary, and the dashboard can filter vessels by type when that metadata is present.

## Phase 9 Status

Phase 9 auditability and reports are complete. Run metadata now records the deterministic model version, AIS/protected-area/config hashes, full row-processing counts, and a reproducibility command. Markdown reports expose the same provenance block, include analyst-notes space, and keep the limitations section visible for review.

## Phase 10 Status

Phase 10 deployment and demo packaging is complete for a local MVP demo. The repository includes backend and frontend Dockerfiles, a Docker Compose stack with PostgreSQL, packaged synthetic demo data, and a step-by-step demo script. Cloud deployment remains deferred until the local Docker workflow has been exercised.

## Visual Overview

### End-to-End Workflow

```mermaid
flowchart LR
    A["AIS trajectory CSV"] --> B["Validate schema"]
    B --> C["Structured warnings"]
    C --> D["Group by vessel_id"]
    D --> E["Sort by timestamp"]
    E --> F["Configurable features"]
    F --> G["Configurable risk scoring"]
    G --> H["Write CSV report"]
    G --> I["Write Markdown report"]
    G --> J["Write JSON report"]
    G --> K["Write GeoJSON tracks"]
```

### Data Model

```mermaid
classDiagram
    class AISPoint {
        string vessel_id
        string timestamp
        double latitude
        double longitude
        double speed_knots
        double course_deg
    }

    class VesselTrack {
        string vessel_id
        vector~AISPoint~ points
        add_point()
        sort_by_timestamp()
    }

    class TrackFeatures {
        double total_distance_km
        double duration_hours
        double fraction_low_speed
        double fraction_high_turning
        double loitering_score
        double suspicious_manoeuvre_score
    }

    class RiskScoreResult {
        string vessel_id
        double total_score
        RiskBand risk_band
        vector~string~ explanations
    }

    VesselTrack "1" o-- "*" AISPoint
    VesselTrack --> TrackFeatures
    TrackFeatures --> RiskScoreResult
```

### Feature Engineering Map

```mermaid
flowchart TD
    T["Ordered VesselTrack"] --> D["Distance and duration"]
    T --> S["Reported speed profile"]
    T --> H["Heading changes"]
    T --> G["AIS time gaps"]

    D --> F["total_distance_km<br/>duration_hours"]
    S --> F2["mean_speed_knots<br/>max_speed_knots<br/>fraction_low_speed"]
    H --> F3["fraction_high_turning<br/>mean_turning_angle"]
    G --> F4["max_time_gap_hours<br/>number_of_ais_gaps"]

    F2 --> L["loitering_score"]
    F3 --> L
    F3 --> M["suspicious_manoeuvre_score"]
    F4 --> M
```

### Risk Scoring Weights

```mermaid
pie showData
    title Risk score component weights
    "Loitering" : 30
    "AIS gaps" : 25
    "Turning" : 20
    "Low speed" : 15
    "Route anomaly" : 10
```

### Risk Band Thresholds

```mermaid
flowchart LR
    S["total_score 0-100"] --> L["Low<br/>0 <= score < 25"]
    S --> M["Medium<br/>25 <= score < 50"]
    S --> H["High<br/>50 <= score < 75"]
    S --> C["Critical<br/>75 <= score <= 100"]
```

### Protected-Area Proximity

```mermaid
flowchart TB
    A["Protected-area input"] --> B{"File type"}
    B -->|CSV| C["Circle<br/>centre + radius_km"]
    B -->|GeoJSON| D["Polygon or MultiPolygon"]
    P["AIS point"] --> E["Inside and near-zone checks"]
    C --> E
    D --> E
    E --> IN["Inside protected area"]
    E --> NEAR["Near protected area"]
    E --> OUT["Outside proximity zone"]
```

### CI And Test Coverage

```mermaid
flowchart LR
    PR["Push or pull request"] --> CI["GitHub Actions"]
    CI --> W["Windows CMake build"]
    CI --> U["Ubuntu CMake build"]
    W --> T["CTest"]
    U --> T
    T --> C1["CSV parser tests"]
    T --> C2["Geospatial tests"]
    T --> C3["Feature tests"]
    T --> C4["Risk and anomaly tests"]
    T --> C5["Report tests"]
```

## System Architecture

```mermaid
flowchart TD
    A["AIS CSV"] --> B["AIS CSV Loader"]
    B --> C["VesselTrack Grouping"]
    C --> D["FeatureExtractor"]
    D --> E["RiskScoringEngine"]
    D -. optional fleet baseline .-> F["StatisticalAnomalyDetector"]
    F -. optional route-anomaly score .-> E
    G["Protected Areas CSV or GeoJSON"] --> H["ProtectedAreaProximityAnalyzer"]
    C --> H
    E --> I["ReportWriter"]
    H --> I
    I --> J["risk_report.csv"]
    I --> K["risk_report.md"]
    I --> L["risk_report.json"]
    I --> M["vessel_tracks.geojson"]
```

More detail: [docs/system_architecture.md](docs/system_architecture.md)

## Example Input

AIS input:

```csv
vessel_id,timestamp,latitude,longitude,speed_knots,course_deg
FV-OCEAN-001,2026-06-16T05:00:00Z,51.5120,1.4220,8.4,145.0
FV-OCEAN-001,2026-06-16T05:05:00Z,51.5065,1.4382,8.1,147.5
```

Protected-area input:

```csv
name,centre_latitude,centre_longitude,radius_km
Thames Estuary Conservation Zone,51.5200,1.4300,6.0
```

GeoJSON protected-area input is also supported through `data/sample/protected_areas.geojson` and is recommended when realistic Polygon or MultiPolygon boundaries are available.

## Example Output

Compact CSV report:

```csv
vessel_id,total_score,risk_band,loitering_score,ais_gap_score,low_speed_score,turning_score,protected_area_score,anomaly_score
FV-OCEAN-002,15.000,Low,0.000,0.000,100.000,0.000,8.333,0.000
```

Markdown report sections:

- Summary
- Summary table
- Top suspicious vessels
- High-risk explanations
- Event evidence
- Limitations

## Screenshots

These screenshot-style previews are generated from the sample CLI workflow and report outputs. The React dashboard now provides the local browser workflow; dashboard screenshots can replace or extend these previews later.

### CLI Run

![OceanWatchAI CLI sample run](docs/images/cli-run.svg)

### CSV Report

![OceanWatchAI CSV risk report preview](docs/images/csv-report-preview.svg)

### Markdown Report

![OceanWatchAI Markdown risk report preview](docs/images/markdown-report-preview.svg)

### Test Output

![OceanWatchAI CMake and CTest output](docs/images/test-output.svg)

## Methods Used

- **AIS ingestion:** required-column validation, malformed-row warnings, grouping by vessel id
- **Geospatial analysis:** Haversine distance, angular difference, elapsed-time calculations
- **Feature engineering:** distance, duration, speed summaries, low-speed fraction, turning fraction, AIS gaps
- **Risk scoring:** deterministic weighted rule model with component scores and explanations
- **Statistical anomaly detection:** optional z-score and robust median absolute deviation against fleet baselines
- **Protected-area proximity:** CSV circle and GeoJSON Polygon/MultiPolygon inputs with inside/near timing estimates
- **Testing:** focused Catch2 unit tests across data loading, math, features, scoring, reporting, and edge cases

## Why C++

C++ is a good fit for this prototype because maritime trajectory analysis can become compute-heavy as AIS volumes grow. C++20 provides strong type safety, deterministic performance, standard-library filesystem support, modern value semantics, and straightforward integration with production build systems such as CMake and Visual Studio. The project uses C++ in a deliberately readable style so the algorithms remain auditable.

## Documentation

- [System architecture](docs/system_architecture.md)
- [Phase 1 engine hardening](docs/phase_1_engine_hardening.md)
- [Phase 2 polygon protected areas](docs/phase_2_polygon_protected_areas.md)
- [Phase 3 event evidence](docs/phase_3_event_evidence.md)
- [Phase 8 richer AIS and events](docs/phase_8_richer_ais_events.md)
- [Phase 9 auditability and reports](docs/phase_9_auditability_reports.md)
- [Phase 10 deployment demo](docs/phase_10_deployment_demo.md)
- [MVP demo script](demo_script.md)
- [MVP Phase 1-7 audit](docs/mvp_phase_1_7_audit.md)
- [Backend service](docs/backend_service.md)
- [Backend persistence](docs/backend_persistence.md)
- [Analyst dashboard](docs/analyst_dashboard.md)
- [Configuration](docs/configuration.md)
- [CLI reference](docs/cli_reference.md)
- [Warnings and errors](docs/warnings_and_errors.md)
- [JSON output](docs/json_output.md)
- [GeoJSON output](docs/geojson_output.md)
- [Local demo viewer](docs/local_demo_viewer.md)
- [Geospatial methods](docs/geospatial_methods.md)
- [Risk model](docs/risk_model.md)
- [Testing strategy](docs/testing.md)
- [Future work](docs/future_work.md)
- [Contributing](CONTRIBUTING.md)
- [Changelog](CHANGELOG.md)

## Docker MVP Demo

The [Community Edition quick start](docs/community_edition_quickstart.md) covers installation on Windows and Linux, the sample analysis, report downloads and run history. The [release notes](docs/community_edition_release_notes.md) describe the package and its scope. See the [roadmap](ROADMAP.md) for release milestones.

Start the Docker stack from the repository or extracted source archive:

```powershell
docker compose up --build
```

Open:

- Dashboard: http://127.0.0.1:5173/
- Backend health: http://127.0.0.1:8000/health

On startup, the backend seeds a default run from:

- `demo_data/sample_ais.csv`
- `demo_data/protected_areas.geojson`

The dashboard should show a completed `demo-sample-run` immediately. You can then upload the same files, or your own AIS CSV and protected-area file, to create a fresh analysis run. Use the report links in the dashboard to export CSV, Markdown, JSON, and GeoJSON outputs.

To run the packaged C++ engine as a one-shot report generator:

```powershell
docker compose --profile tools run --rm runner
```

Stop the stack:

```powershell
docker compose down
```

## Build

### Visual Studio

1. Open the `OceanWatchAI` folder in Visual Studio.
2. Select the `vs2022-debug` CMake preset.
3. Build the `OceanWatchAI` target or the full project.
4. Run tests from Test Explorer or by building/running `oceanwatchai_tests`.

### Command Line

```powershell
cmake --preset ninja-debug
cmake --build --preset ninja-debug
ctest --test-dir out/build/ninja-debug --output-on-failure
```

## Run

From the project root:

```powershell
.\out\build\ninja-debug\OceanWatchAI.exe `
  --ais data\sample\sample_ais.csv `
  --protected-areas data\sample\protected_areas.csv `
  --csv-output reports\risk_report.csv
```

The command writes:

- `reports/risk_report.csv`
- `reports/risk_report.md`

Preferred full command with GeoJSON protected areas:

```powershell
OceanWatchAI --ais data/sample/sample_ais.csv --protected-areas data/sample/protected_areas.geojson --config configs/default_config.json --run-id demo-run-001 --csv-output reports/risk_report.csv --markdown-output reports/risk_report.md --json-output reports/risk_report.json --geojson-output reports/tracks.geojson
```

To run with the checked-in default JSON configuration:

```powershell
.\out\build\ninja-debug\OceanWatchAI.exe `
  --ais data\sample\sample_ais.csv `
  --protected-areas data\sample\protected_areas.csv `
  --config configs\default_config.json `
  --csv-output reports\risk_report.csv
```

`--protected-areas` accepts `.csv` circle definitions and `.geojson` / `.json` Polygon or MultiPolygon FeatureCollections. CSV protected-area files remain supported for backward compatibility. GeoJSON polygon files are recommended for realistic protected-area analysis. Output GeoJSON currently contains vessel tracks and protected-area summary properties; it does not emit protected-area polygon layers yet.

To choose the Markdown path explicitly:

```powershell
.\out\build\ninja-debug\OceanWatchAI.exe `
  --ais data\sample\sample_ais.csv `
  --protected-areas data\sample\protected_areas.csv `
  --csv-output reports\risk_report.csv `
  --markdown-output reports\risk_report.md
```

To also write structured JSON for backend/API/dashboard integration:

```powershell
.\out\build\ninja-debug\OceanWatchAI.exe `
  --ais data\sample\sample_ais.csv `
  --protected-areas data\sample\protected_areas.csv `
  --csv-output reports\risk_report.csv `
  --json-output reports\risk_report.json
```

To also write GeoJSON vessel tracks for map visualisation:

```powershell
.\out\build\ninja-debug\OceanWatchAI.exe `
  --ais data\sample\sample_ais.csv `
  --protected-areas data\sample\protected_areas.csv `
  --csv-output reports\risk_report.csv `
  --geojson-output reports\vessel_tracks.geojson
```

`--output` remains a legacy alias for `--csv-output`, and `--text-output` remains a legacy alias for `--markdown-output`.

## Local Demo Viewer

A static localhost demo viewer is available in `demo_viewer/`. It reads `reports/risk_report.json` and `reports/tracks.geojson`, shows run metadata, summary cards, risk-ranked vessels, structured warnings, report links, and a Leaflet map of vessel tracks. This is a local demo utility, not the production frontend.

The bundled sample AIS and protected-area files are synthetic and are provided for testing and demonstration only; results should not be interpreted as real vessel behaviour or evidence of illegal activity.

Generate the Phase 1 outputs:

```powershell
.\out\build\vs2026-debug\Debug\OceanWatchAI.exe --ais data/sample/sample_ais.csv --protected-areas data/sample/protected_areas.csv --config configs/default_config.json --run-id local-demo-001 --csv-output reports/risk_report.csv --markdown-output reports/risk_report.md --json-output reports/risk_report.json --geojson-output reports/tracks.geojson
```

Serve from the repository root:

```powershell
python -m http.server 8080
```

Open `http://localhost:8080/demo_viewer/`.

More detail: [docs/local_demo_viewer.md](docs/local_demo_viewer.md)

## Analyst Dashboard

Run the FastAPI backend from the repository root:

```powershell
uvicorn oceanwatch_backend.main:app --app-dir backend --reload
```

Then run the dashboard:

```powershell
cd frontend
npm install
npm run dev
```

Open `http://127.0.0.1:5173/`.

More detail: [docs/analyst_dashboard.md](docs/analyst_dashboard.md)

For help:

```powershell
.\out\build\ninja-debug\OceanWatchAI.exe --help
```

## Repository Structure

```text
src/             Implementation files and CLI entry point
include/         Public headers
tests/           Catch2 unit tests
data/sample/     Small AIS and protected-area CSV/GeoJSON fixtures
docs/            Architecture and methods documentation
configs/         Runtime analysis configuration defaults
demo_data/       Synthetic AIS and protected-area inputs for the Docker demo
backend/         FastAPI backend wrapper around the C++ engine
frontend/        React analyst dashboard for the backend API
Dockerfile.*     Backend/engine and frontend container builds
docker-compose.yml Local MVP demo stack
```

## Limitations

- AIS data can be missing, spoofed, delayed, or intentionally disabled.
- Protected-area polygon distance checks use lightweight approximate geometry, not legal/survey-grade geodesics.
- Time inside protected areas assumes straight travel at a constant rate between AIS observations; near-zone time uses an endpoint approximation.
- Antimeridian-crossing polygons are not handled yet.
- Output GeoJSON does not emit protected-area polygon layers yet.
- Event evidence is deterministic and rule-based, not ML anomaly detection.
- CSV output remains aggregate-only and does not include event-level rows.
- OceanWatchAI does not provide legal or regulatory interpretation of protected-area activity.
- External live AIS streaming is not implemented; the dashboard live-refreshes backend run state only.
- The backend currently uses local filesystem report files plus SQLAlchemy persistence; PostgreSQL/PostGIS hardening is not implemented yet.
- The backend currently uses FastAPI background tasks, not a durable production queue.
- The backend persistence layer stores GeoJSON map features but does not perform PostGIS spatial queries yet.
- The dashboard is a local MVP interface without authentication, analyst notes, or production cloud deployment.
- The route anomaly component is a lightweight statistical/proxy signal, not a trained behavioural model.
- The CLI currently uses the default route-anomaly proxy; z-score/MAD anomaly scoring is available as a library module.
- The system does not use satellite imagery, radar, weather, ownership records, licensing records, or catch documentation.
- Risk scores are triage indicators for analyst review, not proof of illegal fishing.

## Future Work

- Protected-area geometry output layers and maritime boundaries
- Larger AIS datasets and streaming ingestion
- Vessel-type-aware baselines
- More realistic route anomaly models
- Integration with known ports, fishing grounds, EEZs, and seasonal closures
- Backend authentication and durable job processing
- Deeper dashboard workflows, analyst notes, and case-management style review
- Benchmarking and profiling on larger track volumes

See [docs/future_work.md](docs/future_work.md).
