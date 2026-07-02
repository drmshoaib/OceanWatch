# Warnings and Errors

OceanWatchAI treats AIS row-level data problems as recoverable warnings by default. Malformed or invalid AIS rows are skipped, valid rows continue through analysis, and warnings are kept in structured form for later JSON/API reporting.

Structured warnings include:

- `code`: stable warning code such as `ais_invalid_timestamp`.
- `warning_type`: broad category such as `invalid_timestamp`.
- `severity`: currently `warning` for recoverable AIS issues.
- `row_number`: source row when available.
- `vessel_id`: vessel identifier when it could be read.
- `message`: human-readable explanation.
- `raw_line`: original CSV row when available.

Recoverable AIS warnings currently cover malformed rows, missing required fields, invalid numeric values, invalid coordinates, invalid timestamps, duplicate timestamps, non-monotonic timestamps before sorting, and unusually high reported speeds. Duplicate, non-monotonic, and high-speed warnings do not skip otherwise valid rows.

## Fail On Warnings

Use `--fail-on-warnings` to make recoverable warnings fatal for stricter ingestion workflows:

```powershell
OceanWatchAI.exe --ais data/sample/sample_ais.csv --csv-output reports/risk_report.csv --fail-on-warnings
```

Without this flag, warning cases continue to process valid rows.

## Exit Codes

- `0`: success
- `1`: general runtime error
- `2`: invalid command-line arguments
- `3`: input data or config error
- `4`: output write error

## Future Improvements

The unusually high speed warning currently uses a fixed conservative threshold. A future configuration step can make that threshold vessel-class aware or user configurable without changing the structured warning shape.
