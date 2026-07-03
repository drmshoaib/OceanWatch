from __future__ import annotations

import os
import subprocess
import sys
from pathlib import Path

from sqlalchemy import create_engine, inspect


REPO_ROOT = Path(__file__).resolve().parents[2]


def test_alembic_initial_migration_creates_backend_tables(tmp_path):
    database_path = tmp_path / "migration.sqlite"
    env = {
        **os.environ,
        "OCEANWATCHAI_DATABASE_URL": f"sqlite:///{database_path.as_posix()}",
    }

    completed = subprocess.run(
        [
            sys.executable,
            "-m",
            "alembic",
            "-c",
            str(REPO_ROOT / "backend" / "alembic.ini"),
            "upgrade",
            "head",
        ],
        cwd=REPO_ROOT,
        env=env,
        capture_output=True,
        text=True,
        check=False,
    )

    assert completed.returncode == 0, completed.stderr

    engine = create_engine(f"sqlite:///{database_path.as_posix()}")
    table_names = set(inspect(engine).get_table_names())
    assert {
        "analysis_runs",
        "uploaded_files",
        "generated_reports",
        "vessels",
        "analysis_events",
        "warnings",
        "geojson_features",
        "alembic_version",
    }.issubset(table_names)
