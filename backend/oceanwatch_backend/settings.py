from __future__ import annotations

import os
from dataclasses import dataclass
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[2]


@dataclass(frozen=True)
class BackendSettings:
    repo_root: Path = REPO_ROOT
    data_dir: Path = REPO_ROOT / "backend_data"
    engine_executable: Path | None = None
    default_config_path: Path = REPO_ROOT / "configs" / "default_config.json"
    database_url: str = f"sqlite:///{(REPO_ROOT / 'backend_data' / 'oceanwatch.sqlite').as_posix()}"
    cors_origins: tuple[str, ...] = (
        "http://127.0.0.1:5173",
        "http://localhost:5173",
    )

    @classmethod
    def from_env(cls) -> "BackendSettings":
        repo_root = Path(os.environ.get("OCEANWATCHAI_REPO_ROOT", REPO_ROOT)).resolve()

        data_dir = Path(
            os.environ.get("OCEANWATCHAI_BACKEND_DATA_DIR", repo_root / "backend_data")
        ).resolve()

        engine_executable_value = os.environ.get("OCEANWATCHAI_ENGINE_EXE")
        engine_executable = (
            Path(engine_executable_value).resolve() if engine_executable_value else None
        )

        default_config_value = os.environ.get("OCEANWATCHAI_DEFAULT_CONFIG")
        default_config_path = (
            Path(default_config_value).resolve()
            if default_config_value
            else repo_root / "configs" / "default_config.json"
        )

        database_url = os.environ.get(
            "OCEANWATCHAI_DATABASE_URL",
            f"sqlite:///{(data_dir / 'oceanwatch.sqlite').as_posix()}",
        )

        cors_origins_value = os.environ.get("OCEANWATCHAI_CORS_ORIGINS")
        cors_origins = (
            tuple(origin.strip() for origin in cors_origins_value.split(",") if origin.strip())
            if cors_origins_value
            else cls().cors_origins
        )

        return cls(
            repo_root=repo_root,
            data_dir=data_dir,
            engine_executable=engine_executable,
            default_config_path=default_config_path,
            database_url=database_url,
            cors_origins=cors_origins,
        )
