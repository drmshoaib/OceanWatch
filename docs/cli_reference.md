# CLI Reference

OceanWatchAI keeps a single command for MVP analysis:

```powershell
OceanWatchAI --ais <ais.csv> [options]
```

## Required

- `--ais <path>`: AIS CSV file with vessel trajectory points.

## Optional Inputs

- `--protected-areas <path>`: protected-area reference file. `.csv` loads circle definitions; `.geojson` and `.json` load GeoJSON Polygon/MultiPolygon boundaries.
- `--config <path>`: JSON analysis config file.
- `--run-id <id>`: explicit run identifier for metadata.
- `--fail-on-warnings`: return a data/config error when recoverable AIS warnings are produced.

## Outputs

- `--csv-output <path>`: preferred CSV report path.
- `--output <path>`: legacy CSV alias retained for compatibility.
- `--markdown-output <path>`: Markdown report path.
- `--text-output <path>`: legacy Markdown alias retained for compatibility.
- `--json-output <path>`: structured JSON report path.
- `--geojson-output <path>`: GeoJSON vessel-track path.

If both `--output` and `--csv-output` are supplied, the CLI exits with code `2`. If both `--text-output` and `--markdown-output` are supplied, the CLI also exits with code `2`.

When a CSV path is supplied and no Markdown path is supplied, OceanWatchAI preserves the existing behaviour of writing Markdown next to the CSV path with a `.md` extension.

## Information

- `--version`: print the OceanWatchAI version and exit successfully.
- `--help`: print usage and exit successfully.

## Example

```powershell
OceanWatchAI --ais data/sample/sample_ais.csv --protected-areas data/sample/protected_areas.csv --config configs/default_config.json --csv-output reports/risk_report.csv --markdown-output reports/risk_report.md --json-output reports/risk_report.json --geojson-output reports/tracks.geojson
```

GeoJSON Polygon/MultiPolygon protected areas use the same flag:

```powershell
OceanWatchAI --ais data/sample/sample_ais.csv --protected-areas data/sample/protected_areas.geojson --config configs/default_config.json --csv-output reports/risk_report.csv --markdown-output reports/risk_report.md --json-output reports/risk_report.json --geojson-output reports/tracks.geojson
```
