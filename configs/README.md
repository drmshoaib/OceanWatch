# Configs

Configuration files for the analysis engine live here.

`default_config.json` records the balanced default profile for feature extraction, risk scoring, risk bands, and protected-area proximity. Running the CLI without `--config` uses the same values.

Built-in dashboard/API scoring profiles:

- `default_config.json`: `default`
- `profiles/protected_area_monitoring.json`: `protected-area-monitoring`

The FastAPI backend exposes these through `GET /scoring-profiles`. When a run uses a built-in profile, the backend copies the selected JSON into that run's upload folder before invoking the engine. Uploaded config JSON files are treated as `custom-upload` and override the selected profile for that run.

Every generated JSON report includes the active config values and the engine run metadata includes the config file path and config hash used for provenance.
