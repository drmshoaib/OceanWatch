# Phase 9 Auditability And Reports

Phase 9 strengthens reproducibility and evidence-style reporting. The goal is that a reviewer can see what inputs, software, deterministic model, and configuration produced a result.

## Provenance Fields

Every CLI run metadata object now includes:

- `run_id`
- `generated_at`
- `software_version`
- `model_version`
- `command_line_arguments`
- `reproducibility_command`
- `ais_input_file`
- `ais_input_hash`
- `protected_areas_file`
- `protected_areas_hash`
- `config_file`
- `config_hash`

Hashes use the existing FNV-1a 64-bit provenance fingerprint. They are intended to detect changed local files, not to provide security guarantees.

## Row Processing Summary

The JSON `run_metadata` and `summary` sections include:

- total AIS rows read
- valid AIS rows
- skipped AIS rows
- vessels analysed
- protected areas loaded
- warnings
- errors

The Markdown report repeats these values in the Analysis Metadata block.

## Reports

The MVP report set remains:

- CSV risk report
- Markdown analyst report
- JSON structured report
- GeoJSON track/event report

The Markdown report includes:

- analysis metadata and hashes
- reproducibility command
- summary tables
- event evidence
- high-risk explanations
- analyst notes placeholder
- limitations section

PDF export remains deferred until the MVP report content has stabilized.
