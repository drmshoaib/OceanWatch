# Changelog

All notable changes to OceanWatchAI will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project uses semantic versioning where practical.

## [Unreleased]

### Added

- FastAPI backend foundation for API-driven analysis runs, file upload, status checks, vessel leaderboard/detail responses, and report download.
- Backend service documentation and tests covering API hardening, checked-in sample output fixtures, and optional real-engine smoke execution.
- SQLAlchemy persistence foundation for analysis runs, uploaded files, generated reports, vessels, events, warnings, and GeoJSON map features.
- Run-history API for dashboard workflows and Alembic initial migration scaffolding.
- React analyst dashboard for upload, run history, status review, vessel filtering, vessel detail, report downloads, and Leaflet map inspection.
- Backend CORS configuration for the local dashboard and frontend build coverage in CI.
- Default demo-run seeding from checked-in sample AIS data and dashboard live-refresh tracking mode.
- GitHub Actions CI workflow for Windows and Ubuntu CMake builds.
- Contributor guide for local setup, testing expectations, and documentation standards.
- MIT license.
- Changelog for future release notes.

### Existing Project Capabilities

- Robust AIS CSV loading with malformed-row handling.
- Vessel track grouping and timestamp ordering.
- Geospatial utilities for trajectory analysis.
- Feature engineering for speed, turning, distance, duration, and AIS gaps.
- Rule-based risk scoring with explanations.
- Lightweight statistical anomaly detection.
- Circular protected-area proximity analysis.
- CSV and Markdown report generation.
- Catch2 unit tests integrated with CTest.
