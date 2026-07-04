# Testing

OceanWatchAI uses Catch2 unit tests and CTest integration through CMake. The suite covers the core engine modules, CLI behaviour, output writers, protected-area workflows, event evidence, and end-to-end smoke tests over the checked-in sample data.

The FastAPI backend has a separate Python test suite under `backend/tests`. These tests use a fake engine runner so API behaviour can be checked without rebuilding or executing the C++ binary.

The React analyst dashboard has a separate frontend build check under `frontend/`. It type-checks the TypeScript app and creates a Vite production build.

## Test Layers

### Unit Tests

The Catch2 test executable validates the reusable engine code directly:

- `CsvLoaderTests`: valid AIS loading, optional enriched AIS metadata columns, legacy minimal schema compatibility, structured warnings, malformed rows, missing fields, invalid coordinates, timestamp ordering, and multiple vessels.
- `GeospatialUtilsTests`: Haversine distance, coordinate validation, timestamp differences, speed consistency, acceleration, and turning angles.
- `FeatureExtractorTests`: distance, duration, low-speed fraction, turning fraction, AIS gap metrics, formulas, and invalid/unsorted tracks.
- `RiskScoringEngineTests`: deterministic component scoring, configurable weights, risk bands, explanations, and invalid feature validation.
- `AnalysisConfigTests`: JSON config parsing, defaults, validation, weights, thresholds, and risk-band ordering.
- `RunMetadataTests`: generated/provided run IDs, UTC timestamp shape, software version, config hash, and metadata counters.
- `ProtectedAreaProximityTests`: protected-area CSV loading, polygon-aware inside/near detection, timing summaries, geometry-type propagation, and invalid configuration.
- `ProtectedAreaGeoJsonLoaderTests` and `PolygonGeometryTests`: GeoJSON Polygon/MultiPolygon loading, coordinate conversion, ring validation, holes, point-in-polygon checks, and approximate boundary distance.
- `ReportWriterTests`, `JsonReportWriterTests`, and `GeoJsonWriterTests`: CSV/Markdown output, JSON schema, enriched vessel metadata, GeoJSON FeatureCollection output, directory creation, and writer error handling.
- `AnalysisEventTests` and `EventDetectorTests`: deterministic event IDs, AIS gaps, low-speed clusters, high-turning clusters, protected-area evidence events, severity assignment, and optional event context.
- `StatisticalAnomalyDetectorTests`: z-score detection, robust median absolute deviation, leave-one-out fleet scoring, and route-anomaly integration.

### CLI Integration Tests

CTest script tests run the built executable and verify user-facing behaviour:

- config-file loading with default and custom configs
- structured warning handling and `--fail-on-warnings`
- JSON output and metadata propagation
- GeoJSON output and coordinate ordering
- CSV and GeoJSON protected-area inputs through `--protected-areas`
- protected-area geometry-type output in JSON, Markdown, and vessel-track GeoJSON
- event evidence in JSON, GeoJSON, and Markdown outputs
- enriched AIS identity metadata in JSON output
- stable CLI flags, `--version`, `--help`, and legacy aliases

`cli_protected_areas` is the Phase 2 protected-area integration test. It verifies that CSV circle inputs still work, GeoJSON Polygon/MultiPolygon inputs work through the same CLI flag, malformed protected-area reference data fails clearly, and protected-area geometry types appear in generated outputs.

### Phase 1 End-To-End Test

`phase1_end_to_end` is the single Phase 1 MVP smoke test. It runs the CLI with:

- `data/sample/sample_ais.csv`
- `data/sample/protected_areas.csv`
- `configs/default_config.json`
- explicit `--run-id phase1-e2e-test`
- CSV, Markdown, JSON, and GeoJSON outputs in one run

The test checks process success, non-empty human-readable reports, valid JSON/GeoJSON documents, required JSON root sections, run metadata, vessel risk fields, and at least one GeoJSON `vessel_track` feature. It intentionally avoids brittle floating-point snapshots.

### Phase 3 End-To-End Test

`phase3_end_to_end` is the Phase 3 event-evidence smoke test. It runs the CLI with:

- `data/sample/sample_ais.csv`
- `data/sample/protected_areas.geojson`
- `configs/default_config.json`
- explicit `--run-id phase3-e2e-test`
- CSV, Markdown, JSON, and GeoJSON outputs in one run

The test checks process success, non-empty report files, Markdown `Event Evidence`, root JSON `events`, summary `event_count`, per-vessel `event_count` and `event_ids`, at least one JSON event, at least one GeoJSON `analysis_event` feature, and at least one GeoJSON `vessel_track` feature. It avoids exact event counts.

## Windows Test Command

This is the full Windows command sequence used for Phase 1, Phase 2, and Phase 3 validation:

```powershell
$env:Path = 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;' + $env:Path
cmake -S . -B out/build/vs2026-debug -G "Visual Studio 18 2026" -A x64 -DOCEANWATCHAI_BUILD_TESTS=ON
cmake --build out/build/vs2026-debug --config Debug --parallel
ctest --test-dir out/build/vs2026-debug --build-config Debug --output-on-failure
```

## Backend Tests

Install the backend dependencies and run pytest from the repository root:

```powershell
python -m pip install -r backend\requirements.txt
python -m pytest backend\tests
```

The backend tests cover:

- upload and run creation through `POST /analysis-runs`
- duplicate run ID rejection
- run status responses with summary, warnings, and metadata
- risk-ranked vessel leaderboard responses
- vessel detail responses with events and GeoJSON features
- report download
- report-before-completion conflict responses
- invalid upload extension handling
- missing-engine failure status
- engine command construction and missing executable errors
- optional real-engine API smoke coverage when a compiled `OceanWatchAI` executable is available
- persisted completed-run reopening after generated JSON and GeoJSON files are removed
- run-history ordering/filtering for dashboard use
- Alembic initial migration smoke coverage
- local dashboard CORS origin coverage
- default demo-run seeding from checked-in sample data

## Frontend Build Check

Install frontend dependencies and run the production build from the repository root:

```powershell
cd frontend
npm install
npm run build
```

The build script runs no-emit TypeScript checks for the app and Vite config before creating the Vite bundle under `frontend/dist/`.

## Offline Test Runner

After the C++ build tree and Python virtual environment have been created once, tests can be run offline without dependency installation, CMake configure, or C++ rebuilds:

```powershell
.\scripts\run_offline_tests.ps1
```

By default, the script runs:

- `python -m pytest backend\tests -q`
- targeted CTest coverage for `cli_config_loading` and `phase3_end_to_end`

The offline runner does not install Node dependencies or build the frontend. Run `npm run build` in `frontend/` when validating dashboard changes.

The backend suite includes one real-engine smoke test. It runs automatically when a compiled `OceanWatchAI` executable is present in a known local build directory and skips cleanly otherwise.

To run the full CTest suite from the existing build tree:

```powershell
.\scripts\run_offline_tests.ps1 -AllCppTests
```

Useful switches:

- `-SkipBackend`
- `-SkipCpp`
- `-BuildDir out/build/vs2026-debug`
- `-BuildConfig Debug`
- `-Python .venv/Scripts/python.exe`

## Portable Local Test Command

Developers using the Ninja preset can still run:

```powershell
cmake --preset ninja-debug
cmake --build --preset ninja-debug
ctest --test-dir out/build/ninja-debug --output-on-failure
```

## Coverage Philosophy

The tests use small synthetic datasets where expected values are easy to verify. This is intentional: the project prioritizes auditability of formulas, parser behaviour, and rule thresholds.

Future testing should add larger AIS fixtures, fuzzing for CSV input, performance tests, and integration tests over representative real-world data after licensing and privacy constraints are understood.
