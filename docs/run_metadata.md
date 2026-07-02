# Run Metadata

OceanWatchAI creates structured metadata for each successful CLI analysis run. The metadata is intended for provenance and later report/backend integration.

Current fields include:

- `run_id`: supplied with `--run-id <id>`, or generated automatically when omitted.
- `generated_at`: UTC timestamp in ISO 8601 format.
- `software_version`: the OceanWatchAI version constant.
- `command_line_arguments`: the arguments used to start the CLI.
- Input references: AIS file, protected-area file, and config file when provided.
- `config_hash`: FNV-1a 64-bit hash of the config file bytes when `--config` is used.
- Counts: total AIS rows read, valid rows, skipped rows, vessels, protected areas, warnings, and errors.

The generated run ID is unique enough for operational provenance, but is not a security token.

The config hash is a lightweight provenance fingerprint for detecting config-content changes. It is not cryptographic and must not be used as a security hash.
