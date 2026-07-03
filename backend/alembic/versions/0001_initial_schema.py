"""Initial backend persistence schema.

Revision ID: 0001_initial_schema
Revises: None
Create Date: 2026-07-04
"""

from __future__ import annotations

from alembic import op
import sqlalchemy as sa


revision = "0001_initial_schema"
down_revision = None
branch_labels = None
depends_on = None


def upgrade() -> None:
    op.create_table(
        "analysis_runs",
        sa.Column("id", sa.Integer(), primary_key=True),
        sa.Column("run_id", sa.String(length=80), nullable=False),
        sa.Column("status", sa.String(length=32), nullable=False),
        sa.Column("created_at", sa.String(length=32), nullable=False),
        sa.Column("updated_at", sa.String(length=32), nullable=False),
        sa.Column("error", sa.Text(), nullable=True),
        sa.Column("inputs_json", sa.JSON(), nullable=False),
        sa.Column("outputs_json", sa.JSON(), nullable=False),
        sa.Column("engine_json", sa.JSON(), nullable=False),
        sa.Column("summary_json", sa.JSON(), nullable=True),
        sa.Column("run_metadata_json", sa.JSON(), nullable=True),
        sa.Column("config_json", sa.JSON(), nullable=True),
        sa.UniqueConstraint("run_id"),
    )
    op.create_index("ix_analysis_runs_run_id", "analysis_runs", ["run_id"])
    op.create_index("ix_analysis_runs_status", "analysis_runs", ["status"])

    op.create_table(
        "uploaded_files",
        sa.Column("id", sa.Integer(), primary_key=True),
        sa.Column("run_id", sa.String(length=80), nullable=False),
        sa.Column("role", sa.String(length=64), nullable=False),
        sa.Column("filename", sa.String(length=255), nullable=True),
        sa.Column("content_type", sa.String(length=255), nullable=True),
        sa.Column("path", sa.Text(), nullable=True),
        sa.Column("sha256", sa.String(length=64), nullable=True),
        sa.Column("size_bytes", sa.Integer(), nullable=True),
        sa.ForeignKeyConstraint(["run_id"], ["analysis_runs.run_id"]),
        sa.UniqueConstraint("run_id", "role", name="uq_uploaded_files_run_role"),
    )
    op.create_index("ix_uploaded_files_run_id", "uploaded_files", ["run_id"])

    op.create_table(
        "generated_reports",
        sa.Column("id", sa.Integer(), primary_key=True),
        sa.Column("run_id", sa.String(length=80), nullable=False),
        sa.Column("format", sa.String(length=32), nullable=False),
        sa.Column("path", sa.Text(), nullable=False),
        sa.Column("sha256", sa.String(length=64), nullable=True),
        sa.Column("size_bytes", sa.Integer(), nullable=True),
        sa.Column("payload_json", sa.JSON(), nullable=True),
        sa.ForeignKeyConstraint(["run_id"], ["analysis_runs.run_id"]),
        sa.UniqueConstraint("run_id", "format", name="uq_generated_reports_run_format"),
    )
    op.create_index("ix_generated_reports_run_id", "generated_reports", ["run_id"])

    op.create_table(
        "vessels",
        sa.Column("id", sa.Integer(), primary_key=True),
        sa.Column("run_id", sa.String(length=80), nullable=False),
        sa.Column("vessel_id", sa.String(length=255), nullable=False),
        sa.Column("risk_score", sa.Float(), nullable=False),
        sa.Column("risk_band", sa.String(length=64), nullable=True),
        sa.Column("event_count", sa.Integer(), nullable=False),
        sa.Column("payload_json", sa.JSON(), nullable=False),
        sa.ForeignKeyConstraint(["run_id"], ["analysis_runs.run_id"]),
        sa.UniqueConstraint("run_id", "vessel_id", name="uq_vessels_run_vessel"),
    )
    op.create_index("ix_vessels_run_id", "vessels", ["run_id"])
    op.create_index("ix_vessels_vessel_id", "vessels", ["vessel_id"])

    op.create_table(
        "analysis_events",
        sa.Column("id", sa.Integer(), primary_key=True),
        sa.Column("run_id", sa.String(length=80), nullable=False),
        sa.Column("event_id", sa.String(length=512), nullable=False),
        sa.Column("vessel_id", sa.String(length=255), nullable=True),
        sa.Column("event_type", sa.String(length=128), nullable=True),
        sa.Column("severity", sa.String(length=64), nullable=True),
        sa.Column("payload_json", sa.JSON(), nullable=False),
        sa.ForeignKeyConstraint(["run_id"], ["analysis_runs.run_id"]),
        sa.UniqueConstraint("run_id", "event_id", name="uq_analysis_events_run_event"),
    )
    op.create_index("ix_analysis_events_run_id", "analysis_events", ["run_id"])
    op.create_index("ix_analysis_events_event_id", "analysis_events", ["event_id"])
    op.create_index("ix_analysis_events_vessel_id", "analysis_events", ["vessel_id"])

    op.create_table(
        "warnings",
        sa.Column("id", sa.Integer(), primary_key=True),
        sa.Column("run_id", sa.String(length=80), nullable=False),
        sa.Column("code", sa.String(length=128), nullable=True),
        sa.Column("warning_type", sa.String(length=128), nullable=True),
        sa.Column("severity", sa.String(length=64), nullable=True),
        sa.Column("row_number", sa.Integer(), nullable=True),
        sa.Column("vessel_id", sa.String(length=255), nullable=True),
        sa.Column("payload_json", sa.JSON(), nullable=False),
        sa.ForeignKeyConstraint(["run_id"], ["analysis_runs.run_id"]),
    )
    op.create_index("ix_warnings_run_id", "warnings", ["run_id"])

    op.create_table(
        "geojson_features",
        sa.Column("id", sa.Integer(), primary_key=True),
        sa.Column("run_id", sa.String(length=80), nullable=False),
        sa.Column("vessel_id", sa.String(length=255), nullable=True),
        sa.Column("event_id", sa.String(length=512), nullable=True),
        sa.Column("feature_type", sa.String(length=128), nullable=True),
        sa.Column("payload_json", sa.JSON(), nullable=False),
        sa.ForeignKeyConstraint(["run_id"], ["analysis_runs.run_id"]),
    )
    op.create_index("ix_geojson_features_run_id", "geojson_features", ["run_id"])
    op.create_index("ix_geojson_features_vessel_id", "geojson_features", ["vessel_id"])


def downgrade() -> None:
    op.drop_index("ix_geojson_features_vessel_id", table_name="geojson_features")
    op.drop_index("ix_geojson_features_run_id", table_name="geojson_features")
    op.drop_table("geojson_features")

    op.drop_index("ix_warnings_run_id", table_name="warnings")
    op.drop_table("warnings")

    op.drop_index("ix_analysis_events_vessel_id", table_name="analysis_events")
    op.drop_index("ix_analysis_events_event_id", table_name="analysis_events")
    op.drop_index("ix_analysis_events_run_id", table_name="analysis_events")
    op.drop_table("analysis_events")

    op.drop_index("ix_vessels_vessel_id", table_name="vessels")
    op.drop_index("ix_vessels_run_id", table_name="vessels")
    op.drop_table("vessels")

    op.drop_index("ix_generated_reports_run_id", table_name="generated_reports")
    op.drop_table("generated_reports")

    op.drop_index("ix_uploaded_files_run_id", table_name="uploaded_files")
    op.drop_table("uploaded_files")

    op.drop_index("ix_analysis_runs_status", table_name="analysis_runs")
    op.drop_index("ix_analysis_runs_run_id", table_name="analysis_runs")
    op.drop_table("analysis_runs")
