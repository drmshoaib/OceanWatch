from __future__ import annotations

import os
import subprocess
from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class EngineRunRequest:
    run_id: str
    ais_path: Path
    csv_output: Path
    markdown_output: Path
    json_output: Path
    geojson_output: Path
    protected_areas_path: Path | None = None
    config_path: Path | None = None


@dataclass(frozen=True)
class EngineRunResult:
    command: list[str]
    return_code: int
    stdout: str
    stderr: str


class EngineExecutableNotFoundError(FileNotFoundError):
    pass


class EngineRunner:
    def __init__(
        self,
        repo_root: Path,
        engine_executable: Path | None = None,
        timeout_seconds: int = 120,
    ) -> None:
        self.repo_root = Path(repo_root)
        self.engine_executable = engine_executable
        self.timeout_seconds = timeout_seconds

    def resolve_executable(self) -> Path:
        if self.engine_executable is not None:
            if self.engine_executable.exists():
                return self.engine_executable
            raise EngineExecutableNotFoundError(
                f"Configured OceanWatchAI executable was not found: {self.engine_executable}"
            )

        if os.name == "nt":
            candidates = [
                self.repo_root / "out" / "build" / "vs2026-debug" / "Debug" / "OceanWatchAI.exe",
                self.repo_root / "out" / "build" / "ninja-debug" / "OceanWatchAI.exe",
                self.repo_root / "build" / "OceanWatchAI.exe",
                self.repo_root / "build" / "Debug" / "OceanWatchAI.exe",
            ]
        else:
            candidates = [
                self.repo_root / "out" / "build" / "ninja-debug" / "OceanWatchAI",
                self.repo_root / "out" / "build" / "debug" / "OceanWatchAI",
                self.repo_root / "build" / "OceanWatchAI",
            ]

        for candidate in candidates:
            if candidate.exists():
                return candidate

        raise EngineExecutableNotFoundError(
            "OceanWatchAI executable was not found. Build the C++ engine first or set "
            "OCEANWATCHAI_ENGINE_EXE."
        )

    def build_command(self, request: EngineRunRequest) -> list[str]:
        executable = self.resolve_executable()
        command = [
            str(executable),
            "--ais",
            str(request.ais_path),
            "--run-id",
            request.run_id,
            "--csv-output",
            str(request.csv_output),
            "--markdown-output",
            str(request.markdown_output),
            "--json-output",
            str(request.json_output),
            "--geojson-output",
            str(request.geojson_output),
        ]

        if request.protected_areas_path is not None:
            command.extend(["--protected-areas", str(request.protected_areas_path)])

        if request.config_path is not None:
            command.extend(["--config", str(request.config_path)])

        return command

    def run(self, request: EngineRunRequest) -> EngineRunResult:
        command = self.build_command(request)
        completed = subprocess.run(
            command,
            cwd=self.repo_root,
            capture_output=True,
            text=True,
            timeout=self.timeout_seconds,
            check=False,
        )
        return EngineRunResult(
            command=command,
            return_code=completed.returncode,
            stdout=completed.stdout,
            stderr=completed.stderr,
        )
