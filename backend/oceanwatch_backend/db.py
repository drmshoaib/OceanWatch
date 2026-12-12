from __future__ import annotations

import hashlib
import json
from contextlib import contextmanager
from pathlib import Path
from typing import Any, Iterator

from sqlalchemy import (
    JSON,
    Float,
    ForeignKey,
    Integer,
    String,
    Text,
    UniqueConstraint,
    desc,
    create_engine,
    func,
    select,
    update,
)
from sqlalchemy.orm import DeclarativeBase, Mapped, Session, mapped_column
from sqlalchemy.util import asbool

from .storage import utc_now


class Base(DeclarativeBase):
    pass


class AnalysisRunRecord(Base):
    __tablename__ = "analysis_runs"

    id: Mapped[int] = mapped_column(Integer, primary_key=True)
    run_id: Mapped[str] = mapped_column(String(80), unique=True, index=True)
    status: Mapped[str] = mapped_column(String(32), index=True)
    created_at: Mapped[str] = mapped_column(String(32))
    updated_at: Mapped[str] = mapped_column(String(32))
    error: Mapped[str | None] = mapped_column(Text, nullable=True)
    inputs_json: Mapped[dict[str, Any]] = mapped_column(JSON, default=dict)
    outputs_json: Mapped[dict[str, Any]] = mapped_column(JSON, default=dict)
    engine_json: Mapped[dict[str, Any]] = mapped_column(JSON, default=dict)
    summary_json: Mapped[dict[str, Any] | None] = mapped_column(JSON, nullable=True)
    run_metadata_json: Mapped[dict[str, Any] | None] = mapped_column(JSON, nullable=True)
    config_json: Mapped[dict[str, Any] | None] = mapped_column(JSON, nullable=True)


class UploadedFileRecord(Base):
    __tablename__ = "uploaded_files"
    __table_args__ = (UniqueConstraint("run_id", "role", name="uq_uploaded_files_run_role"),)

    id: Mapped[int] = mapped_column(Integer, primary_key=True)
    run_id: Mapped[str] = mapped_column(ForeignKey("analysis_runs.run_id"), index=True)
    role: Mapped[str] = mapped_column(String(64))
    filename: Mapped[str | None] = mapped_column(String(255), nullable=True)
    content_type: Mapped[str | None] = mapped_column(String(255), nullable=True)
    path: Mapped[str | None] = mapped_column(Text, nullable=True)
    sha256: Mapped[str | None] = mapped_column(String(64), nullable=True)
    size_bytes: Mapped[int | None] = mapped_column(Integer, nullable=True)


class GeneratedReportRecord(Base):
    __tablename__ = "generated_reports"
    __table_args__ = (UniqueConstraint("run_id", "format", name="uq_generated_reports_run_format"),)

    id: Mapped[int] = mapped_column(Integer, primary_key=True)
    run_id: Mapped[str] = mapped_column(ForeignKey("analysis_runs.run_id"), index=True)
    format: Mapped[str] = mapped_column(String(32))
    path: Mapped[str] = mapped_column(Text)
    sha256: Mapped[str | None] = mapped_column(String(64), nullable=True)
    size_bytes: Mapped[int | None] = mapped_column(Integer, nullable=True)
    payload_json: Mapped[dict[str, Any] | None] = mapped_column(JSON, nullable=True)


class VesselRecord(Base):
    __tablename__ = "vessels"
    __table_args__ = (UniqueConstraint("run_id", "vessel_id", name="uq_vessels_run_vessel"),)

    id: Mapped[int] = mapped_column(Integer, primary_key=True)
    run_id: Mapped[str] = mapped_column(ForeignKey("analysis_runs.run_id"), index=True)
    vessel_id: Mapped[str] = mapped_column(String(255), index=True)
    risk_score: Mapped[float] = mapped_column(Float, default=0.0)
    risk_band: Mapped[str | None] = mapped_column(String(64), nullable=True)
    event_count: Mapped[int] = mapped_column(Integer, default=0)
    payload_json: Mapped[dict[str, Any]] = mapped_column(JSON)


class AnalysisEventRecord(Base):
    __tablename__ = "analysis_events"
    __table_args__ = (UniqueConstraint("run_id", "event_id", name="uq_analysis_events_run_event"),)

    id: Mapped[int] = mapped_column(Integer, primary_key=True)
    run_id: Mapped[str] = mapped_column(ForeignKey("analysis_runs.run_id"), index=True)
    event_id: Mapped[str] = mapped_column(String(512), index=True)
    vessel_id: Mapped[str | None] = mapped_column(String(255), index=True, nullable=True)
    event_type: Mapped[str | None] = mapped_column(String(128), nullable=True)
    severity: Mapped[str | None] = mapped_column(String(64), nullable=True)
    payload_json: Mapped[dict[str, Any]] = mapped_column(JSON)


class WarningRecord(Base):
    __tablename__ = "warnings"

    id: Mapped[int] = mapped_column(Integer, primary_key=True)
    run_id: Mapped[str] = mapped_column(ForeignKey("analysis_runs.run_id"), index=True)
    code: Mapped[str | None] = mapped_column(String(128), nullable=True)
    warning_type: Mapped[str | None] = mapped_column(String(128), nullable=True)
    severity: Mapped[str | None] = mapped_column(String(64), nullable=True)
    row_number: Mapped[int | None] = mapped_column(Integer, nullable=True)
    vessel_id: Mapped[str | None] = mapped_column(String(255), nullable=True)
    payload_json: Mapped[dict[str, Any]] = mapped_column(JSON)


class GeoJsonFeatureRecord(Base):
    __tablename__ = "geojson_features"

    id: Mapped[int] = mapped_column(Integer, primary_key=True)
    run_id: Mapped[str] = mapped_column(ForeignKey("analysis_runs.run_id"), index=True)
    vessel_id: Mapped[str | None] = mapped_column(String(255), index=True, nullable=True)
    event_id: Mapped[str | None] = mapped_column(String(512), nullable=True)
    feature_type: Mapped[str | None] = mapped_column(String(128), nullable=True)
    payload_json: Mapped[dict[str, Any]] = mapped_column(JSON)


class AnalysisDatabase:
    def __init__(self, database_url: str) -> None:
        connect_args: dict[str, Any] = {}
        if database_url.startswith("sqlite"):
            connect_args["check_same_thread"] = False
        self.engine = create_engine(database_url, future=True, connect_args=connect_args)

    def create_schema(self) -> None:
        url = self.engine.url
        if (
            url.get_backend_name() == "sqlite"
            and url.database
            and url.database != ":memory:"
            and not asbool(url.query.get("uri", False))
        ):
            Path(url.database).parent.mkdir(parents=True, exist_ok=True)
        Base.metadata.create_all(self.engine)

    @contextmanager
    def session(self) -> Iterator[Session]:
        with Session(self.engine) as session:
            yield session


class AnalysisRepository:
    def __init__(self, database: AnalysisDatabase) -> None:
        self.database = database

    def initialize(self) -> None:
        self.database.create_schema()

    def run_exists(self, run_id: str) -> bool:
        with self.database.session() as session:
            return session.scalar(
                select(AnalysisRunRecord.id).where(AnalysisRunRecord.run_id == run_id)
            ) is not None

    def upsert_run_metadata(self, metadata: dict[str, Any]) -> None:
        with self.database.session() as session:
            run = self._get_or_create_run(session, metadata["run_id"])
            self._apply_metadata(run, metadata)
            session.commit()

    def record_uploaded_files(self, run_id: str, inputs: dict[str, Any], paths: dict[str, Path | None]) -> None:
        with self.database.session() as session:
            self._get_or_create_run(session, run_id)
            for role, input_metadata in inputs.items():
                if input_metadata is None:
                    continue
                path = paths.get(role)
                file_stats = _file_stats(path) if path is not None else {}
                record = session.scalar(
                    select(UploadedFileRecord).where(
                        UploadedFileRecord.run_id == run_id,
                        UploadedFileRecord.role == role,
                    )
                )
                if record is None:
                    record = UploadedFileRecord(run_id=run_id, role=role)
                    session.add(record)
                record.filename = input_metadata.get("filename")
                record.content_type = input_metadata.get("content_type")
                record.path = str(path) if path else None
                record.sha256 = file_stats.get("sha256")
                record.size_bytes = file_stats.get("size_bytes")
            session.commit()

    def enqueue_run(self, metadata: dict[str, Any], paths: dict[str, Path | None]) -> None:
        """Publish a run only after all uploaded files are on the shared volume."""
        with self.database.session() as session:
            run = AnalysisRunRecord(run_id=metadata["run_id"], status="queued",
                                    created_at=metadata["created_at"], updated_at=metadata["updated_at"])
            self._apply_metadata(run, metadata)
            session.add(run)
            session.flush()
            for role, input_metadata in metadata["inputs"].items():
                if not role.endswith("_file") or input_metadata is None:
                    continue
                path = paths.get(role)
                stats = _file_stats(path)
                session.add(UploadedFileRecord(
                    run_id=metadata["run_id"], role=role,
                    filename=input_metadata.get("filename"),
                    content_type=input_metadata.get("content_type"),
                    path=str(path) if path else None,
                    sha256=stats.get("sha256"), size_bytes=stats.get("size_bytes"),
                ))
            session.commit()

    def recover_interrupted_runs(self) -> int:
        with self.database.session() as session:
            result = session.execute(
                update(AnalysisRunRecord)
                .where(AnalysisRunRecord.status == "running")
                .values(status="queued", updated_at=utc_now())
            )
            session.commit()
            return result.rowcount

    def fail_run(self, run_id: str, error: str) -> None:
        with self.database.session() as session:
            session.execute(
                update(AnalysisRunRecord)
                .where(AnalysisRunRecord.run_id == run_id)
                .values(status="failed", error=error[:8000], updated_at=utc_now())
            )
            session.commit()

    def claim_next_run(self) -> str | None:
        with self.database.session() as session:
            run_id = session.scalar(
                select(AnalysisRunRecord.run_id)
                .where(AnalysisRunRecord.status == "queued")
                .order_by(AnalysisRunRecord.created_at, AnalysisRunRecord.id)
                .limit(1)
            )
            if run_id is None:
                return None
            claimed = session.execute(
                update(AnalysisRunRecord)
                .where(AnalysisRunRecord.run_id == run_id, AnalysisRunRecord.status == "queued")
                .values(status="running", updated_at=utc_now())
            )
            session.commit()
            return run_id if claimed.rowcount == 1 else None

    def persist_completed_outputs(
        self,
        metadata: dict[str, Any],
        output_paths: dict[str, Path],
        json_report: dict[str, Any] | None,
        geojson_report: dict[str, Any] | None,
    ) -> None:
        with self.database.session() as session:
            run = self._get_or_create_run(session, metadata["run_id"])
            self._apply_metadata(run, metadata)
            if json_report is not None:
                run.summary_json = json_report.get("summary")
                run.run_metadata_json = json_report.get("run_metadata")
                run.config_json = json_report.get("config")
            self._replace_generated_reports(session, metadata["run_id"], output_paths, json_report, geojson_report)
            self._replace_json_children(session, metadata["run_id"], json_report, geojson_report)
            session.commit()

    def load_run_status(self, run_id: str) -> dict[str, Any] | None:
        with self.database.session() as session:
            run = session.scalar(select(AnalysisRunRecord).where(AnalysisRunRecord.run_id == run_id))
            if run is None:
                return None
            warnings = [
                record.payload_json
                for record in session.scalars(
                    select(WarningRecord).where(WarningRecord.run_id == run_id).order_by(WarningRecord.id)
                )
            ]
            return {
                "run_id": run.run_id,
                "status": run.status,
                "created_at": run.created_at,
                "updated_at": run.updated_at,
                "inputs": run.inputs_json or {},
                "outputs": run.outputs_json or {},
                "engine": run.engine_json or {},
                "summary": run.summary_json,
                "warnings": warnings,
                "run_metadata": run.run_metadata_json,
                "error": run.error,
            }

    def list_runs(self, limit: int = 50, offset: int = 0, status: str | None = None) -> tuple[list[dict[str, Any]], int]:
        with self.database.session() as session:
            query = select(AnalysisRunRecord)
            count_query = select(AnalysisRunRecord.id)
            if status is not None:
                query = query.where(AnalysisRunRecord.status == status)
                count_query = count_query.where(AnalysisRunRecord.status == status)

            total_count = session.scalar(select(func.count()).select_from(count_query.subquery())) or 0
            runs = [
                self._history_item(record)
                for record in session.scalars(
                    query.order_by(desc(AnalysisRunRecord.updated_at), desc(AnalysisRunRecord.created_at))
                    .offset(offset)
                    .limit(limit)
                )
            ]
            return runs, total_count

    def load_run_state(self, run_id: str) -> str | None:
        with self.database.session() as session:
            return session.scalar(
                select(AnalysisRunRecord.status).where(AnalysisRunRecord.run_id == run_id)
            )

    def load_vessels(self, run_id: str) -> list[dict[str, Any]] | None:
        with self.database.session() as session:
            if self._run_missing(session, run_id):
                return None
            return [
                record.payload_json
                for record in session.scalars(
                    select(VesselRecord)
                    .where(VesselRecord.run_id == run_id)
                    .order_by(VesselRecord.risk_score.desc(), VesselRecord.vessel_id)
                )
            ]

    def load_vessel_detail(self, run_id: str, vessel_id: str) -> dict[str, Any] | None:
        with self.database.session() as session:
            vessel = session.scalar(
                select(VesselRecord).where(
                    VesselRecord.run_id == run_id,
                    VesselRecord.vessel_id == vessel_id,
                )
            )
            if vessel is None:
                return None
            events = [
                record.payload_json
                for record in session.scalars(
                    select(AnalysisEventRecord)
                    .where(AnalysisEventRecord.run_id == run_id, AnalysisEventRecord.vessel_id == vessel_id)
                    .order_by(AnalysisEventRecord.id)
                )
            ]
            features = [
                record.payload_json
                for record in session.scalars(
                    select(GeoJsonFeatureRecord)
                    .where(GeoJsonFeatureRecord.run_id == run_id, GeoJsonFeatureRecord.vessel_id == vessel_id)
                    .order_by(GeoJsonFeatureRecord.id)
                )
            ]
            return {
                "vessel": vessel.payload_json,
                "events": events,
                "geojson_features": features,
            }

    def _history_item(self, record: AnalysisRunRecord) -> dict[str, Any]:
        summary = record.summary_json or {}
        return {
            "run_id": record.run_id,
            "status": record.status,
            "created_at": record.created_at,
            "updated_at": record.updated_at,
            "vessel_count": summary.get("vessel_count"),
            "warning_count": summary.get("warning_count"),
            "event_count": summary.get("event_count"),
            "highest_risk_score": summary.get("highest_risk_score"),
            "highest_risk_band": summary.get("highest_risk_band"),
            "error": record.error,
        }

    def _get_or_create_run(self, session: Session, run_id: str) -> AnalysisRunRecord:
        run = session.scalar(select(AnalysisRunRecord).where(AnalysisRunRecord.run_id == run_id))
        if run is None:
            run = AnalysisRunRecord(
                run_id=run_id,
                status="queued",
                created_at="",
                updated_at="",
                inputs_json={},
                outputs_json={},
                engine_json={},
            )
            session.add(run)
        return run

    def _apply_metadata(self, run: AnalysisRunRecord, metadata: dict[str, Any]) -> None:
        run.status = metadata.get("status", run.status)
        run.created_at = metadata.get("created_at", run.created_at)
        run.updated_at = metadata.get("updated_at", run.updated_at)
        run.error = metadata.get("error")
        run.inputs_json = metadata.get("inputs", {})
        run.outputs_json = metadata.get("outputs", {})
        run.engine_json = metadata.get("engine", {})

    def _replace_generated_reports(
        self,
        session: Session,
        run_id: str,
        output_paths: dict[str, Path],
        json_report: dict[str, Any] | None,
        geojson_report: dict[str, Any] | None,
    ) -> None:
        session.query(GeneratedReportRecord).filter(GeneratedReportRecord.run_id == run_id).delete()
        payloads = {
            "json": json_report,
            "geojson": geojson_report,
        }
        for report_format, path in output_paths.items():
            if not path.exists():
                continue
            stats = _file_stats(path)
            session.add(
                GeneratedReportRecord(
                    run_id=run_id,
                    format=report_format,
                    path=str(path),
                    sha256=stats.get("sha256"),
                    size_bytes=stats.get("size_bytes"),
                    payload_json=payloads.get(report_format),
                )
            )

    def _replace_json_children(
        self,
        session: Session,
        run_id: str,
        json_report: dict[str, Any] | None,
        geojson_report: dict[str, Any] | None,
    ) -> None:
        for model in (VesselRecord, AnalysisEventRecord, WarningRecord, GeoJsonFeatureRecord):
            session.query(model).filter(model.run_id == run_id).delete()

        if json_report is not None:
            for vessel in json_report.get("vessels", []):
                session.add(
                    VesselRecord(
                        run_id=run_id,
                        vessel_id=str(vessel.get("vessel_id", "")),
                        risk_score=float(vessel.get("risk_score", 0.0)),
                        risk_band=vessel.get("risk_band"),
                        event_count=int(vessel.get("event_count", 0)),
                        payload_json=vessel,
                    )
                )
            for event in json_report.get("events", []):
                session.add(
                    AnalysisEventRecord(
                        run_id=run_id,
                        event_id=str(event.get("event_id", "")),
                        vessel_id=event.get("vessel_id"),
                        event_type=event.get("event_type"),
                        severity=event.get("severity"),
                        payload_json=event,
                    )
                )
            for warning in json_report.get("warnings", []):
                session.add(
                    WarningRecord(
                        run_id=run_id,
                        code=warning.get("code"),
                        warning_type=warning.get("type"),
                        severity=warning.get("severity"),
                        row_number=warning.get("row_number"),
                        vessel_id=warning.get("vessel_id"),
                        payload_json=warning,
                    )
                )

        if geojson_report is not None:
            for feature in geojson_report.get("features", []):
                properties = feature.get("properties", {})
                session.add(
                    GeoJsonFeatureRecord(
                        run_id=run_id,
                        vessel_id=properties.get("vessel_id"),
                        event_id=properties.get("event_id"),
                        feature_type=properties.get("feature_type"),
                        payload_json=feature,
                    )
                )

    def _run_missing(self, session: Session, run_id: str) -> bool:
        return session.scalar(
            select(AnalysisRunRecord.id).where(AnalysisRunRecord.run_id == run_id)
        ) is None


def _file_stats(path: Path | None) -> dict[str, Any]:
    if path is None or not path.exists():
        return {}
    digest_builder = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            digest_builder.update(block)
    digest = digest_builder.hexdigest()
    return {
        "sha256": digest,
        "size_bytes": path.stat().st_size,
    }
