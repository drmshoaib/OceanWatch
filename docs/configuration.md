# Configuration

OceanWatchAI can load a JSON analysis configuration with `--config <path>`.

The checked-in default file is:

```text
configs/default_config.json
```

Running without `--config` uses the same values as `configs/default_config.json`, so existing CLI behaviour and report values remain unchanged.

## Built-In Profiles

The backend and dashboard expose named scoring profiles for MVP review workflows:

| Profile ID | File | Intended use |
| --- | --- | --- |
| `default` | `configs/default_config.json` | Balanced general-purpose analysis and demos. |
| `protected-area-monitoring` | `configs/profiles/protected_area_monitoring.json` | More sensitive review of activity inside or near protected areas. |

The profile metadata lives in each JSON file under the optional `profile` object. The C++ CLI ignores that metadata and applies the analysis sections below. The backend validates built-in profile files before listing them, including required sections, supported `schema_version`, weight totals, threshold ordering, and risk-band ordering.

For backend runs, `POST /analysis-runs` accepts a `scoring_profile` form field. If no custom config file is uploaded, the backend copies the selected profile JSON into the run folder and passes that exact copy to the engine. If a config JSON is uploaded, the run is recorded as `custom-upload` and the uploaded config overrides the selected profile.

## CLI Example

```powershell
.\out\build\ninja-debug\OceanWatchAI.exe `
  --ais data\sample\sample_ais.csv `
  --protected-areas data\sample\protected_areas.csv `
  --config configs\default_config.json `
  --csv-output reports\risk_report.csv
```

## Schema Overview

The config is a JSON object with optional sections. Missing values fall back to the built-in defaults.

The CLI applies `feature_extraction`, `risk_scoring`, `risk_bands`, and `protected_area` values from the active configuration. The checked-in default values are:

```json
{
  "feature_extraction": {
    "low_speed_min_knots": 1.0,
    "low_speed_max_knots": 5.0,
    "high_turning_threshold_deg": 45.0,
    "ais_gap_threshold_hours": 2.0,
    "suspicious_manoeuvre_turning_weight": 0.7,
    "suspicious_manoeuvre_gap_weight": 0.3
  },
  "risk_scoring": {
    "loitering_weight": 0.30,
    "ais_gap_weight": 0.25,
    "low_speed_weight": 0.15,
    "turning_weight": 0.20,
    "route_anomaly_weight": 0.10,
    "ais_gap_threshold_hours": 2.0,
    "severe_ais_gap_hours": 6.0,
    "max_gap_scale_hours": 10.0,
    "gap_count_scale": 3.0,
    "elevated_component_threshold": 50.0
  },
  "risk_bands": {
    "low_upper_bound": 25.0,
    "medium_upper_bound": 50.0,
    "high_upper_bound": 75.0
  },
  "protected_area": {
    "near_buffer_km": 5.0,
    "loitering_time_threshold_hours": 1.0,
    "inside_score_per_hour": 50.0,
    "near_score_per_hour": 25.0
  }
}
```

## Validation Rules

- Numeric values must be finite.
- Low-speed thresholds must satisfy `0 <= low_speed_min_knots <= low_speed_max_knots`.
- Turning thresholds must be in `[0, 180]` degrees.
- Feature-extraction suspicious manoeuvre weights must have a positive total.
- Risk-scoring weights must be non-negative and sum to `1.0`.
- Severe AIS gap hours must be greater than or equal to the AIS gap threshold.
- Risk-band upper bounds must be strictly increasing.
- Protected-area buffers, loitering thresholds, and report score rates must be non-negative.
- Scale factors such as `max_gap_scale_hours` and `gap_count_scale` must be positive.

Invalid config files cause the CLI to exit with an error before AIS analysis starts.

## Run Provenance

Every JSON report includes:

- `run_metadata.config_file`: the config path passed to the engine.
- `run_metadata.config_hash`: a deterministic FNV-1a 64-bit hash of the config bytes.
- `config`: the effective analysis values used for scoring and event detection.

Backend run status also records `inputs.scoring_profile` so analysts can see the selected profile name, version, and source beside the engine config hash.
