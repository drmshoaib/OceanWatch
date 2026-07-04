# System Architecture

OceanWatchAI is built around a C++20 CLI analysis engine composed of small, testable modules. The backend and dashboard call into this engine rather than reimplementing analysis logic, keeping ingestion, validation, feature extraction, scoring, protected-area proximity, metadata, and report writing separated from API and UI concerns.

## Current Pipeline

```mermaid
flowchart LR
    A["AIS CSV"] --> B["Structured validation and warnings"]
    B --> C["Vessel tracks"]
    C --> D["Configurable feature extraction"]
    D --> E["Configurable risk scoring"]
    E --> F["Protected-area proximity"]
    F --> G["Run metadata and provenance"]
    G --> H["CSV output"]
    G --> I["Markdown output"]
    G --> J["JSON output"]
    G --> K["GeoJSON output"]
```

## Modules

`AisCsvLoader`

Loads AIS rows from CSV, validates required columns, records structured recoverable warnings, skips malformed data rows, groups valid points by `vessel_id`, and returns timestamp-ordered `VesselTrack` objects.

`VesselTrack`

Owns ordered `AISPoint` records for one vessel. Analysis modules consume tracks rather than raw CSV rows.

`AnalysisConfig`

Loads and validates the active configuration. Missing JSON values fall back to the built-in defaults, which match `configs/default_config.json`.

`FeatureExtractor`

Converts each `VesselTrack` into deterministic `TrackFeatures`, including distance, duration, speed summaries, turning behaviour, AIS gaps, loitering score, and suspicious manoeuvre score. Thresholds and scoring weights are configurable.

`RiskScoringEngine`

Combines feature values into component scores, an explainable `0-100` risk score, and a risk band. Weights and band thresholds are configurable.

`ProtectedAreaProximityAnalyzer`

Checks tracks against CSV circular protected areas or GeoJSON Polygon/MultiPolygon protected areas. It estimates time inside and near protected areas, carries geometry type into summary outputs, and generates proximity explanations.

`RunMetadata`

Captures run ID, generated timestamp, software version, command-line arguments, input paths, config hash, row counts, warning counts, vessel counts, and protected-area counts.

`ReportWriter`, `JsonReportWriter`, and `GeoJsonWriter`

Write CSV, Markdown, structured JSON, and GeoJSON vessel-track outputs. JSON feeds backend/API and dashboard workflows. GeoJSON is intended for map visualisation.

`StatisticalAnomalyDetector`

Provides z-score and median absolute deviation helpers for fleet-baseline anomaly scoring. The current CLI engine uses the deterministic route-anomaly proxy unless future orchestration supplies a fleet-baseline workflow.

## CLI Boundary

The stable engine integration boundary is the CLI executable. The FastAPI backend calls the CLI with explicit paths for AIS input, config, protected areas, and desired outputs. This keeps the analysis core usable from scripts, jobs, tests, and the dashboard-facing API.

## Data Contracts

AIS input columns:

```text
vessel_id,timestamp,latitude,longitude,speed_knots,course_deg
```

Protected-area CSV input columns:

```text
name,centre_latitude,centre_longitude,radius_km
```

Protected-area GeoJSON input must be a FeatureCollection with Polygon or MultiPolygon features.

## Design Boundaries

- AIS-only trajectory analysis.
- Deterministic, explainable scoring for analyst triage.
- Recoverable AIS row issues become structured warnings.
- Reference-data and config errors are fatal.
- Protected-area polygon analysis uses lightweight geometry, not legal-grade geospatial processing.
- Output GeoJSON emits vessel tracks and protected-area summary properties, not protected-area polygon layers.
- No live AIS streaming, production GIS boundary engine, or production ML anomaly model is included.
