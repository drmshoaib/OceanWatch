from __future__ import annotations

from pathlib import Path

import pytest

from oceanwatch_backend.runner import (
    EngineExecutableNotFoundError,
    EngineRunRequest,
    EngineRunner,
)


def test_runner_builds_cli_command(tmp_path):
    executable = tmp_path / "OceanWatchAI.exe"
    executable.write_text("", encoding="utf-8")

    runner = EngineRunner(repo_root=tmp_path, engine_executable=executable)
    request = EngineRunRequest(
        run_id="run-001",
        ais_path=tmp_path / "ais.csv",
        protected_areas_path=tmp_path / "areas.geojson",
        config_path=tmp_path / "config.json",
        csv_output=tmp_path / "risk_report.csv",
        markdown_output=tmp_path / "risk_report.md",
        json_output=tmp_path / "risk_report.json",
        geojson_output=tmp_path / "tracks.geojson",
    )

    command = runner.build_command(request)

    assert command[0] == str(executable)
    assert command[1:4] == ["--ais", str(request.ais_path), "--run-id"]
    assert "run-001" in command
    assert command[command.index("--protected-areas") + 1] == str(request.protected_areas_path)
    assert command[command.index("--config") + 1] == str(request.config_path)
    assert command[command.index("--json-output") + 1] == str(request.json_output)
    assert command[command.index("--geojson-output") + 1] == str(request.geojson_output)


def test_runner_reports_missing_configured_executable(tmp_path):
    runner = EngineRunner(repo_root=tmp_path, engine_executable=tmp_path / "missing.exe")

    with pytest.raises(EngineExecutableNotFoundError):
        runner.resolve_executable()
