# OceanWatchAI development roadmap

Updated 12 December 2026. This is the working plan for the Community Edition and subsequent releases, based on the direction agreed on 14 November 2026.

OceanWatchAI is an MIT-licensed maritime analysis tool for conservation, research and public-interest monitoring. An analyst uploads historical AIS data and, optionally, protected-area boundaries. The software ranks vessels for review, shows the tracks and events behind each score, and exports a report with the inputs and scoring configuration. Risk scores guide human review. Data licences apply separately from the software licence.

The product uses the C++20 engine, FastAPI backend and React dashboard. Docker Compose is the initial installation route for the free, locally run Community Edition. Streamlit is an optional local interface. The planned Online Edition uses the same analysis engine and starts with a curated, free public demo.

## Phase 0 · Verify the baseline

**Status: complete for the automated baseline.** PR #1 fixed SQLite startup on a fresh checkout and added a clean Docker browser check. On the merged `main` commit `7b881c6`, Ubuntu and Windows each passed 137 C++ tests, 23 backend tests and the React build. A fresh Ubuntu runner built the Docker stack, checked the seeded demo, uploaded the synthetic sample, ranked three vessels, displayed map evidence and downloaded a report for the new run. [Main CI run](https://github.com/drmshoaib/OceanWatch/actions/runs/48893961595)

The [demo walkthrough](demo_script.md) and the [CI workflow](.github/workflows/ci.yml) record the tested path. The July MVP checklist describes how the engine, persistence, scoring profiles, dashboard and reporting were built. This roadmap uses the November release phases to track the next work.

## Phase 1 · Release the Community Edition · v0.1.0

The [Windows and Linux quick start](docs/community_edition_quickstart.md) covers the sample workflow, formats, warnings and local storage. The [release procedure](docs/community_edition_release_notes.md) covers packaging, verification and checksums.

For `v0.1.0`, the release decision uses the automated install from the extracted archive on Linux and the native Windows CI checks. The independent user trial is optional for this release. A full Windows Docker Desktop walkthrough remains unverified.

**Completion check.** The final archive passes the Linux walkthrough from fresh install through upload, map review and report export. Recreating the containers preserves the run and its report. The Windows build and test jobs pass. The verified archive and checksum are published with the [v0.1.0 release](https://github.com/drmshoaib/OceanWatch/releases/tag/v0.1.0).

## Private deployment track

A separate [single-organisation deployment](docs/private_deployment.md) adds HTTPS password access, bounded uploads, a PostgreSQL-backed worker, restart recovery and matched backups. It can support a controlled private installation while the analytical and operational release checks below proceed. The [launch readiness record](docs/launch_readiness.md) identifies the evidence required before accepting customer data. This track does not change the Phase 2 and Phase 3 tests for the scoring method or the Phase 5 public-demo scope.

## Phase 2 · Validate real AIS ingestion and benchmark the baseline · v0.2

Select a permitted historical AIS source, one region and a bounded time interval. Record the data licence, source version, download method and input hashes. Build a source-specific adapter as needed and check identifiers, coordinates, timestamps, missing fields, duplicates and observation gaps. Add chunked ingestion if the measured data volume warrants it.

The bounded ingestion checks use NOAA's 1 January and 1 July 2024 AIS files, with Gulf of Maine and central California fishing-vessel filters. The [experiment record](docs/noaa_ais_baseline.md) gives the sources, filtering rules, hashes and row counts. A separate NOAA workflow runs when the relevant analysis code changes and can also be started manually. It checks repeatability without publishing raw AIS data.

The coverage tests compare each baseline with deterministic 75% and 50% observation retention and a two-hour gap per vessel. The experiment record shows score changes across four region-day extracts. A consecutive-day California extract now tests two CDFW protected-area boundaries against 10,273 AIS observations. The vessel-level near total counts overlapping area buffers once. Longer periods, wider vessel groups, independent labels and calibration of endpoint timing and duration-based scores remain open.

Freeze the deterministic scoring configuration for the experiment. Record throughput, peak memory, reproducibility and sensitivity to incomplete or irregular observations. Define vessel-type or peer-group baselines where the data supports them. Synthetic circle, polygon, hole and multipolygon crossing tests check segment-based time inside an area. The bounded CDFW boundary check now exercises real AIS visits. Per-area near time can overlap; the vessel-level total removes that duplicate time. Endpoint timing and the capped protected-area score need calibration against observation gaps and analysis duration.

**Completion check.** A second run reproduces the baseline features and scores from the recorded inputs and config, with a data manifest, validation summary and benchmark results.

## Phase 3 · Develop and validate anomaly detection · v0.3

Define the task as detecting unusual trajectory behaviour relative to suitable peer vessels. Use the Phase 2 scores as the reference and compare simple approaches such as robust feature scoring and Isolation Forest before considering more complex models. Use vessel- and time-separated evaluation. Examine differences across vessel types, regions and AIS coverage where sample sizes permit.

When reliable labels exist, report precision–recall, precision at a realistic analyst review capacity, false alerts and calibration where relevant. With weak or absent labels, document the evidence used to evaluate the anomalies and the limits of interpretation. Save the training pipeline, splits, results and model card.

**Completion check.** The comparison is reproducible and shows a defined, measurable benefit for analyst review. Advance a learned model to Phase 4 only when that benefit is established.

## Phase 4 · Integrate model inference into C++ · v0.4

Export the selected model to ONNX or another interoperable format. Add a versioned inference interface to the C++ engine, retain the deterministic scores as a separate result, and record the model version and hash in reports. Test feature ordering, numerical agreement with the offline implementation, invalid model handling and fallback behaviour. Measure latency and memory.

**Completion check.** C++ and offline inference agree within documented tolerances on the same fixtures. Engine and API tests cover model loading, errors and fallback. The local release remains usable without a model service.

## Phase 5 · Launch a controlled Online Edition demo · v0.5

Start with a curated historical sample and precomputed results on the hosted React dashboard. Select a hosting provider after checking the deployment and budget requirements. Add user uploads only after defining validation, job timeouts, rate limits, access controls, quotas, retention and deletion rules. Publish a privacy notice before accepting user data. Set a spending limit or alert threshold and document what happens if usage exceeds the budget.

**Completion check.** A public visitor can complete the free demo. The deployment runbook records how to monitor usage and spend, protect submitted data and suspend the service if necessary.

## Phase 6 · Publish and maintain v1.0

Publish the stable release with tested installation, migration and support instructions. Document the analytical methods, validation and data licences. Add governance, a code of conduct, security reporting guidance and contributor issue templates. Seek feedback from a conservation or research user and prepare a technical case study and research paper outline.

**Completion check.** A new user can install the Community Edition independently, and a new contributor can reproduce the tests and submit a change. The local release remains usable if the hosted demo is unavailable.

## Working sequence

Complete one phase at a time. Record the evidence for its completion check before opening the next phase. Treat release versions as milestones and set dates once the scope of the current phase is known. Live AIS, satellite or radar integration, and multi-tenant hosting remain later work.
