# Run Metadata

OceanWatchAI creates structured metadata for each successful CLI analysis run. The metadata is intended for provenance and later report/backend integration.

Current fields include:

- `run_id`: supplied with `--run-id <id>`, or generated automatically when omitted.
- `generated_at`: UTC timestamp in ISO 8601 format.
- `software_version`: the OceanWatchAI version constant.
- `model_version`: the deterministic risk model version constant.
- `command_line_arguments`: the arguments used to start the CLI.
- `reproducibility_command`: a quoted command string built from the original CLI arguments.
- Input references: AIS file, protected-area file, and config file when provided.
- `ais_input_hash`: FNV-1a 64-bit hash of the AIS file bytes.
- `protected_areas_hash`: FNV-1a 64-bit hash of the protected-area file bytes when provided.
- `config_hash`: FNV-1a 64-bit hash of the config file bytes when `--config` is used.
- Counts: total AIS rows read, valid rows, skipped rows, vessels, protected areas, warnings, and errors.

The generated run ID is unique enough for operational provenance, but is not a security token.

The input and config hashes are lightweight provenance fingerprints for detecting content changes. They are not cryptographic and must not be used as security hashes.
