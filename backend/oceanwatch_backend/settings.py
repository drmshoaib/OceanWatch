from __future__ import annotations

import os
from dataclasses import dataclass
from pathlib import Path

from sqlalchemy.engine import URL


REPO_ROOT = Path(__file__).resolve().parents[2]


@dataclass(frozen=True)
class BackendSettings:
    repo_root: Path = REPO_ROOT
    data_dir: Path = REPO_ROOT / "backend_data"
    engine_executable: Path | None = None
    default_config_path: Path = REPO_ROOT / "configs" / "default_config.json"
    config_profiles_dir: Path = REPO_ROOT / "configs" / "profiles"
    database_url: str = f"sqlite:///{(REPO_ROOT / 'backend_data' / 'oceanwatch.sqlite').as_posix()}"
    execution_mode: str = "inline"
    max_upload_bytes: int = 64 * 1024 * 1024
    trusted_origin: str | None = None
    demo_run_enabled: bool = True
    demo_run_id: str = "demo-sample-run"
    demo_ais_path: Path = REPO_ROOT / "data" / "sample" / "sample_ais.csv"
    demo_protected_areas_path: Path | None = REPO_ROOT / "data" / "sample" / "protected_areas.geojson"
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

        config_profiles_value = os.environ.get("OCEANWATCHAI_CONFIG_PROFILES_DIR")
        config_profiles_dir = (
            Path(config_profiles_value).resolve()
            if config_profiles_value
            else repo_root / "configs" / "profiles"
        )

        database_url = os.environ.get(
            "OCEANWATCHAI_DATABASE_URL",
            f"sqlite:///{(data_dir / 'oceanwatch.sqlite').as_posix()}",
        )
        database_url_file = os.environ.get("OCEANWATCHAI_DATABASE_URL_FILE")
        if database_url_file:
            database_url = Path(database_url_file).read_text(encoding="utf-8").strip()
        database_password_file = os.environ.get("OCEANWATCHAI_DATABASE_PASSWORD_FILE")
        if database_password_file and not database_url_file:
            database_url = URL.create(
                "postgresql+psycopg", username="oceanwatch",
                password=Path(database_password_file).read_text(encoding="utf-8").strip(),
                host="database", database="oceanwatch",
            ).render_as_string(hide_password=False)

        execution_mode = os.environ.get("OCEANWATCHAI_EXECUTION_MODE", "inline")
        if execution_mode not in {"inline", "worker"}:
            raise ValueError("OCEANWATCHAI_EXECUTION_MODE must be inline or worker")
        max_upload_bytes = int(os.environ.get("OCEANWATCHAI_MAX_UPLOAD_BYTES", str(64 * 1024 * 1024)))
        if max_upload_bytes <= 0:
            raise ValueError("OCEANWATCHAI_MAX_UPLOAD_BYTES must be positive")

        cors_origins_value = os.environ.get("OCEANWATCHAI_CORS_ORIGINS")
        cors_origins = (
            tuple(origin.strip() for origin in cors_origins_value.split(",") if origin.strip())
            if cors_origins_value
            else cls().cors_origins
        )

        demo_run_enabled = _env_bool("OCEANWATCHAI_DEMO_RUN_ENABLED", default=True)
        demo_run_id = os.environ.get("OCEANWATCHAI_DEMO_RUN_ID", cls().demo_run_id)
        demo_ais_path = Path(
            os.environ.get(
                "OCEANWATCHAI_DEMO_AIS",
                repo_root / "data" / "sample" / "sample_ais.csv",
            )
        ).resolve()
        demo_protected_areas_value = os.environ.get("OCEANWATCHAI_DEMO_PROTECTED_AREAS")
        demo_protected_areas_path = (
            Path(demo_protected_areas_value).resolve()
            if demo_protected_areas_value
            else repo_root / "data" / "sample" / "protected_areas.geojson"
        )

        return cls(
            repo_root=repo_root,
            data_dir=data_dir,
            engine_executable=engine_executable,
            default_config_path=default_config_path,
            config_profiles_dir=config_profiles_dir,
            database_url=database_url,
            execution_mode=execution_mode,
            max_upload_bytes=max_upload_bytes,
            trusted_origin=os.environ.get("OCEANWATCHAI_TRUSTED_ORIGIN"),
            demo_run_enabled=demo_run_enabled,
            demo_run_id=demo_run_id,
            demo_ais_path=demo_ais_path,
            demo_protected_areas_path=demo_protected_areas_path,
            cors_origins=cors_origins,
        )


def _env_bool(name: str, *, default: bool) -> bool:
    value = os.environ.get(name)
    if value is None:
        return default
    return value.strip().lower() not in {"0", "false", "no", "off"}
