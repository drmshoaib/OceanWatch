# Risk Model

OceanWatchAI uses a deterministic, explainable rule-based risk model. The score is designed for analyst triage and prioritisation. It is not legal proof of illegal fishing or enforcement-grade classification.

## Inputs

The scorer consumes `TrackFeatures` generated from AIS vessel tracks:

- total distance and duration
- mean and maximum reported speed
- fraction of low-speed points
- fraction of high-turning segments
- mean turning angle
- maximum AIS time gap
- number of AIS gaps
- loitering score
- suspicious manoeuvre score

The route-anomaly component currently uses the deterministic suspicious manoeuvre proxy in the CLI workflow. Library support for z-score and median absolute deviation baselines exists for future fleet-baseline workflows.

## Configurable Model

Risk scoring is configured through `AnalysisConfig` and `configs/default_config.json`.

Configurable values include:

- component weights: loitering, AIS gap, low speed, turning, and route anomaly
- AIS gap thresholds and scaling factors
- elevated-component explanation threshold
- risk-band upper bounds

Weights must be non-negative and sum to `1.0`. Risk-band thresholds must be strictly increasing.

## Component Scores

All component scores are normalized to `0-100`.

`loitering`

```text
100 * loitering_score
```

`AIS_gap`

The AIS gap component uses the maximum of a duration score and a count score:

```text
100 * clamp((max_time_gap_hours - ais_gap_threshold_hours) / max_gap_scale_hours)
100 * clamp(number_of_ais_gaps / gap_count_scale)
```

`low_speed`

```text
100 * fraction_low_speed
```

Low speed is defined by the configurable feature-extraction range. The default range is `[1, 5]` knots.

`turning`

```text
100 * fraction_high_turning
```

High turning is defined by the configurable feature-extraction threshold. The default threshold is greater than `45` degrees.

`route_anomaly`

Default CLI proxy:

```text
100 * suspicious_manoeuvre_score
```

## Weighted Total

The weighted total uses the configured weights:

```text
loitering_weight * loitering
+ ais_gap_weight * AIS_gap
+ low_speed_weight * low_speed
+ turning_weight * turning
+ route_anomaly_weight * route_anomaly
```

The result is clamped to `0-100`.

## Default Risk Bands

```text
Low       score < 25
Medium    25 <= score < 50
High      50 <= score < 75
Critical  score >= 75
```

These thresholds are configurable through `risk_bands`.

## Explanations

The scorer emits human-readable explanations when risk components are elevated. Examples include severe AIS gaps, slow repeated turning behaviour, low-speed activity, frequent heading changes, and elevated route-anomaly proxy scores.

## Interpretation

Risk scores should be treated as triage indicators. A high score means the track deserves review. AIS-only analysis can be affected by missing context, spoofing, benign operational patterns, weather effects, and data gaps.
