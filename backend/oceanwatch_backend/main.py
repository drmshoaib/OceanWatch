from __future__ import annotations

import shutil
import uuid
from contextlib import asynccontextmanager
from pathlib import Path
from typing import Any, Literal

from fastapi import BackgroundTasks, FastAPI, File, Form, HTTPException, Query, Request, UploadFile
from fastapi.middleware.cors import CORSMiddleware
from fastapi.responses import FileResponse

from .db import AnalysisDatabase, AnalysisRepository
from .models import (
    RunCreatedResponse,
    RunHistoryResponse,
    RunLinks,
    RunStatusResponse,
    ScoringProfilesResponse,
    VesselDetailResponse,
    VesselListResponse,
)
from .profiles import (
    DEFAULT_PROFILE_ID,
    ScoringProfile,
    ScoringProfileError,
    custom_upload_profile,
    get_scoring_profile,
    list_scoring_profiles,
)
from .runner import EngineRunRequest, EngineRunner
from .settings import BackendSettings
from .storage import RunAlreadyExistsError, RunNotFoundError, RunStore, utc_now, valid_run_id


TAIL_LIMIT = 8000


def create_app(
    *,
    settings: BackendSettings | None = None,
    store: RunStore | None = None,
    runner: EngineRunner | None = None,
    repository: AnalysisRepository | None = None,
) -> FastAPI:
    active_settings = settings or BackendSettings.from_env()
    active_store = store or RunStore(active_settings.data_dir)
    active_runner = runner or EngineRunner(
        repo_root=active_settings.repo_root,
        engine_executable=active_settings.engine_executable,
    )
    active_repository = repository or AnalysisRepository(
        AnalysisDatabase(active_settings.database_url)
    )
    active_repository.initialize()

    @asynccontextmanager
    async def lifespan(_app: FastAPI):
        _seed_default_demo_run(
            active_settings,
            active_store,
            active_runner,
            active_repository,
        )
        yield

    app = FastAPI(
        title="OceanWatchAI Backend",
        version="0.1.0",
        summary="API wrapper for the OceanWatchAI C++ AIS analysis engine.",
        lifespan=lifespan,
    )
    app.add_middleware(
        CORSMiddleware,
        allow_origins=list(active_settings.cors_origins),
        allow_credentials=False,
        allow_methods=["GET", "POST", "OPTIONS"],
        allow_headers=["*"],
    )
    app.state.repository = active_repository
    app.state.store = active_store

    @app.get("/health")
    def health() -> dict[str, Any]:
        return {
            "status": "ok",
            "engine_available": _engine_is_available(active_runner),
        }

    @app.get("/scoring-profiles", response_model=ScoringProfilesResponse)
    def scoring_profiles() -> ScoringProfilesResponse:
        try:
            profiles = list_scoring_profiles(
                active_settings.default_config_path,
                active_settings.config_profiles_dir,
            )
        except ScoringProfileError as exc:
            raise HTTPException(status_code=500, detail=str(exc)) from exc

        return ScoringProfilesResponse(
            profiles=[profile.as_dict() for profile in profiles],
            default_profile_id=DEFAULT_PROFILE_ID,
        )

    @app.get("/analysis-runs", response_model=RunHistoryResponse)
    def list_analysis_runs(
        limit: int = Query(default=50, ge=1, le=200),
        offset: int = Query(default=0, ge=0),
        status: str | None = Query(default=None),
    ) -> RunHistoryResponse:
        runs, total_count = active_repository.list_runs(
            limit=limit,
            offset=offset,
            status=status,
        )
        return RunHistoryResponse(
            runs=[
                {
                    **run,
                    "links": _links_for_run(run["run_id"]),
                }
                for run in runs
            ],
            total_count=total_count,
        )

    @app.post(
        "/analysis-runs",
        response_model=RunCreatedResponse,
        status_code=202,
    )
    async def create_analysis_run(
        background_tasks: BackgroundTasks,
        request: Request,
        ais_file: UploadFile = File(...),
        protected_areas_file: UploadFile | None = File(default=None),
        config_file: UploadFile | None = File(default=None),
        scoring_profile: str = Form(default=DEFAULT_PROFILE_ID),
        run_id: str | None = Form(default=None),
    ) -> RunCreatedResponse:
        if active_settings.trusted_origin:
            origin = request.headers.get("origin")
            referer = request.headers.get("referer")
            if (origin and origin != active_settings.trusted_origin) or (
                not origin and (not referer or not referer.startswith(active_settings.trusted_origin + "/"))
            ) or (referer and not referer.startswith(active_settings.trusted_origin + "/")):
                raise HTTPException(status_code=403, detail="Upload origin is not allowed")
        analysis_run_id = _normalise_run_id(run_id)
        _safe_suffix(ais_file, {".csv"})
        _validate_uploads((ais_file, protected_areas_file, config_file), active_settings.max_upload_bytes)
        try:
            selected_profile = get_scoring_profile(
                scoring_profile,
                active_settings.default_config_path,
                active_settings.config_profiles_dir,
            )
        except ScoringProfileError as exc:
            raise HTTPException(status_code=400, detail=str(exc)) from exc

        active_profile = custom_upload_profile() if config_file is not None else selected_profile
        ais_path = active_store.uploads_dir(analysis_run_id) / "ais.csv"
        protected_path = _optional_upload_path(
            active_store.uploads_dir(analysis_run_id),
            protected_areas_file,
            "protected_areas",
            {".csv", ".geojson", ".json"},
        )
        config_path = _optional_upload_path(
            active_store.uploads_dir(analysis_run_id),
            config_file,
            "config",
            {".json"},
        )
        effective_config_path = config_path or active_store.uploads_dir(analysis_run_id) / "config.json"

        inputs = {
            "ais_file": _upload_input_metadata(ais_file),
            "protected_areas_file": _upload_input_metadata(protected_areas_file),
            "config_file": _config_input_metadata(config_file, selected_profile),
            "scoring_profile": _profile_input_metadata(active_profile),
        }

        if active_repository.run_exists(analysis_run_id):
            raise HTTPException(
                status_code=409,
                detail=f"Analysis run '{analysis_run_id}' already exists",
            )

        try:
            metadata = active_store.create_run(analysis_run_id, inputs)
        except RunAlreadyExistsError as exc:
            raise HTTPException(status_code=409, detail=str(exc)) from exc

        try:
            await _save_upload(ais_file, ais_path, {".csv"}, active_settings.max_upload_bytes)
            if protected_areas_file is not None and protected_path is not None:
                await _save_upload(
                    protected_areas_file,
                    protected_path,
                    {".csv", ".geojson", ".json"},
                    active_settings.max_upload_bytes,
                )
            if config_file is not None and config_path is not None:
                await _save_upload(config_file, config_path, {".json"}, active_settings.max_upload_bytes)
            elif selected_profile.path.exists():
                shutil.copyfile(selected_profile.path, effective_config_path)

            active_repository.enqueue_run(metadata, {
                "ais_file": ais_path,
                "protected_areas_file": protected_path,
                "config_file": effective_config_path,
            })
        except Exception:
            # Preserve the run identifier and a visible failure if a staged write fails.
            failed = active_store.update_run(analysis_run_id, status="failed", error="Upload staging failed")
            active_repository.upsert_run_metadata(failed)
            raise

        if active_settings.execution_mode == "inline":
            background_tasks.add_task(
                _execute_analysis, active_store, active_runner, active_repository,
                analysis_run_id, ais_path, protected_path, effective_config_path,
            )

        return RunCreatedResponse(
            run_id=analysis_run_id,
            status="queued",
            links=_links_for_run(analysis_run_id),
        )

    @app.get("/analysis-runs/{run_id}", response_model=RunStatusResponse)
    def get_analysis_run(run_id: str) -> RunStatusResponse:
        _ensure_run_id(run_id)
        persisted_status = active_repository.load_run_status(run_id)
        if persisted_status is not None:
            return RunStatusResponse(**persisted_status)
        metadata = _load_metadata_or_404(active_store, run_id)
        report = active_store.load_json_report(run_id)
        return _status_response(metadata, report)

    @app.get("/analysis-runs/{run_id}/vessels", response_model=VesselListResponse)
    def list_vessels(
        run_id: str,
        risk_band: str | None = Query(default=None),
        min_score: float | None = Query(default=None, ge=0.0, le=100.0),
    ) -> VesselListResponse:
        _ensure_run_id(run_id)
        persisted_state = active_repository.load_run_state(run_id)
        if persisted_state is not None:
            if persisted_state != "completed":
                raise HTTPException(
                    status_code=409,
                    detail=f"Analysis run '{run_id}' is not completed",
                )
            vessels = active_repository.load_vessels(run_id) or []
            vessels = _filter_and_sort_vessels(vessels, risk_band, min_score)
            return VesselListResponse(
                run_id=run_id,
                vessel_count=len(vessels),
                vessels=vessels,
            )

        report = _load_completed_report_or_error(active_store, run_id)
        vessels = list(report.get("vessels", []))
        vessels = _filter_and_sort_vessels(vessels, risk_band, min_score)
        return VesselListResponse(
            run_id=run_id,
            vessel_count=len(vessels),
            vessels=vessels,
        )

    @app.get(
        "/analysis-runs/{run_id}/vessels/{vessel_id}",
        response_model=VesselDetailResponse,
    )
    def get_vessel_detail(run_id: str, vessel_id: str) -> VesselDetailResponse:
        _ensure_run_id(run_id)
        persisted_state = active_repository.load_run_state(run_id)
        if persisted_state is not None:
            if persisted_state != "completed":
                raise HTTPException(
                    status_code=409,
                    detail=f"Analysis run '{run_id}' is not completed",
                )
            detail = active_repository.load_vessel_detail(run_id, vessel_id)
            if detail is None:
                raise HTTPException(status_code=404, detail=f"Vessel '{vessel_id}' was not found")
            return VesselDetailResponse(
                run_id=run_id,
                vessel=detail["vessel"],
                events=detail["events"],
                geojson_features=detail["geojson_features"],
            )

        report = _load_completed_report_or_error(active_store, run_id)
        vessel = next(
            (item for item in report.get("vessels", []) if item.get("vessel_id") == vessel_id),
            None,
        )
        if vessel is None:
            raise HTTPException(status_code=404, detail=f"Vessel '{vessel_id}' was not found")

        events = [
            event for event in report.get("events", []) if event.get("vessel_id") == vessel_id
        ]
        geojson = active_store.load_geojson(run_id) or {}
        geojson_features = [
            feature
            for feature in geojson.get("features", [])
            if feature.get("properties", {}).get("vessel_id") == vessel_id
        ]

        return VesselDetailResponse(
            run_id=run_id,
            vessel=vessel,
            events=events,
            geojson_features=geojson_features,
        )

    @app.get("/analysis-runs/{run_id}/report")
    def download_report(
        run_id: str,
        format: Literal["csv", "markdown", "json", "geojson"] = Query(default="markdown"),
    ) -> FileResponse:
        _ensure_run_id(run_id)
        persisted_state = active_repository.load_run_state(run_id)
        if persisted_state is not None and persisted_state != "completed":
            raise HTTPException(status_code=409, detail=f"Report format '{format}' is not available for this run yet")
        _load_metadata_or_404(active_store, run_id)
        path = active_store.output_paths(run_id)[format]
        if not path.exists():
            raise HTTPException(
                status_code=409,
                detail=f"Report format '{format}' is not available for this run yet",
            )

        media_types = {
            "csv": "text/csv",
            "markdown": "text/markdown",
            "json": "application/json",
            "geojson": "application/geo+json",
        }
        return FileResponse(path, media_type=media_types[format], filename=path.name)

    return app


def _engine_is_available(runner: EngineRunner) -> bool:
    try:
        runner.resolve_executable()
    except FileNotFoundError:
        return False
    return True


def _normalise_run_id(run_id: str | None) -> str:
    candidate = run_id.strip() if run_id else f"run-{uuid.uuid4().hex}"
    if not valid_run_id(candidate):
        raise HTTPException(
            status_code=400,
            detail="run_id must be a portable identifier of up to 80 letters, numbers, underscores, dots or hyphens",
        )
    return candidate


def _ensure_run_id(run_id: str) -> None:
    if not valid_run_id(run_id):
        raise HTTPException(status_code=404, detail="Analysis run was not found")


def _validate_uploads(uploads: tuple[UploadFile | None, ...], limit: int) -> None:
    total = 0
    for upload in uploads:
        if upload is None:
            continue
        if not upload.filename or len(upload.filename) > 255:
            raise HTTPException(status_code=400, detail="Upload filename is missing or too long")
        if upload.size == 0:
            raise HTTPException(status_code=400, detail=f"File '{upload.filename}' is empty")
        total += upload.size or 0
        if total > limit:
            raise HTTPException(status_code=413, detail="Upload exceeds the configured size limit")


def _safe_suffix(upload: UploadFile | None, allowed_suffixes: set[str]) -> str | None:
    if upload is None:
        return None
    suffix = Path(upload.filename or "").suffix.lower()
    if suffix not in allowed_suffixes:
        allowed = ", ".join(sorted(allowed_suffixes))
        raise HTTPException(
            status_code=400,
            detail=f"File '{upload.filename}' must use one of these extensions: {allowed}",
        )
    return suffix


def _optional_upload_path(
    upload_dir: Path,
    upload: UploadFile | None,
    stem: str,
    allowed_suffixes: set[str],
) -> Path | None:
    suffix = _safe_suffix(upload, allowed_suffixes)
    return upload_dir / f"{stem}{suffix}" if suffix else None


async def _save_upload(upload: UploadFile, destination: Path, allowed_suffixes: set[str], limit: int) -> None:
    _safe_suffix(upload, allowed_suffixes)
    destination.parent.mkdir(parents=True, exist_ok=True)
    written = 0
    with destination.open("wb") as output:
        while chunk := await upload.read(1024 * 1024):
            written += len(chunk)
            if written > limit:
                raise HTTPException(status_code=413, detail="Upload exceeds the configured size limit")
            output.write(chunk)

    if destination.stat().st_size == 0:
        raise HTTPException(status_code=400, detail=f"File '{upload.filename}' is empty")


def _upload_input_metadata(upload: UploadFile | None) -> dict[str, Any] | None:
    if upload is None:
        return None
    return {
        "filename": upload.filename,
        "content_type": upload.content_type,
    }


def _config_input_metadata(upload: UploadFile | None, profile: ScoringProfile) -> dict[str, Any]:
    if upload is not None:
        return {
            **(_upload_input_metadata(upload) or {}),
            "source": "custom-upload",
        }
    return {
        "filename": profile.path.name,
        "content_type": "application/json",
        "source": profile.source,
        "profile_id": profile.id,
        "profile_name": profile.name,
        "profile_version": profile.version,
    }


def _profile_input_metadata(profile: ScoringProfile) -> dict[str, Any]:
    return {
        "id": profile.id,
        "name": profile.name,
        "description": profile.description,
        "version": profile.version,
        "source": profile.source,
    }


def _uploaded_file_inputs(inputs: dict[str, Any]) -> dict[str, Any]:
    return {role: metadata for role, metadata in inputs.items() if role.endswith("_file")}


def _execute_analysis(
    store: RunStore,
    runner: EngineRunner,
    repository: AnalysisRepository,
    run_id: str,
    ais_path: Path,
    protected_path: Path | None,
    config_path: Path | None,
) -> None:
    output_paths = store.output_paths(run_id)
    try:
        metadata = store.update_run(run_id, status="running", error=None)
        repository.upsert_run_metadata(metadata)
        result = runner.run(
            EngineRunRequest(
                run_id=run_id,
                ais_path=ais_path,
                protected_areas_path=protected_path,
                config_path=config_path,
                csv_output=output_paths["csv"],
                markdown_output=output_paths["markdown"],
                json_output=output_paths["json"],
                geojson_output=output_paths["geojson"],
            )
        )
        engine = {
            "command": result.command,
            "return_code": result.return_code,
            "stdout": result.stdout[-TAIL_LIMIT:],
            "stderr": result.stderr[-TAIL_LIMIT:],
        }
        if result.return_code != 0:
            raise RuntimeError(f"OceanWatchAI exited with code {result.return_code}: {engine['stderr']}")
        if any(not path.is_file() or path.stat().st_size == 0 for path in output_paths.values()):
            raise RuntimeError("OceanWatchAI did not produce all report formats")
        json_report = store.load_json_report(run_id)
        geojson_report = store.load_geojson(run_id)
        if (
            not isinstance(json_report, dict)
            or not isinstance(json_report.get("summary"), dict)
            or not isinstance(json_report.get("vessels"), list)
            or not isinstance(json_report.get("events"), list)
            or not isinstance(json_report.get("warnings"), list)
            or not isinstance(geojson_report, dict)
            or geojson_report.get("type") != "FeatureCollection"
            or not isinstance(geojson_report.get("features"), list)
        ):
            raise RuntimeError("OceanWatchAI produced an invalid report")
        metadata = {
            **store.load_metadata(run_id), "status": "completed", "updated_at": utc_now(),
            "engine": engine, "error": None,
        }
        repository.persist_completed_outputs(
            metadata, output_paths, json_report, geojson_report,
        )
        store.write_metadata(run_id, metadata)
    except Exception as exc:
        metadata = store.update_run(run_id, status="failed", error=str(exc)[:TAIL_LIMIT])
        repository.upsert_run_metadata(metadata)


def _seed_default_demo_run(
    settings: BackendSettings,
    store: RunStore,
    runner: EngineRunner,
    repository: AnalysisRepository,
) -> None:
    if not settings.demo_run_enabled or repository.run_exists(settings.demo_run_id):
        return

    if not settings.demo_ais_path.exists():
        return

    protected_source = settings.demo_protected_areas_path
    if protected_source is not None and not protected_source.exists():
        protected_source = None

    try:
        selected_profile = get_scoring_profile(
            DEFAULT_PROFILE_ID,
            settings.default_config_path,
            settings.config_profiles_dir,
        )
    except ScoringProfileError:
        return

    inputs = {
        "ais_file": {
            "filename": settings.demo_ais_path.name,
            "content_type": "text/csv",
            "source": "demo",
        },
        "protected_areas_file": (
            {
                "filename": protected_source.name,
                "content_type": "application/geo+json",
                "source": "demo",
            }
            if protected_source is not None
            else None
        ),
        "config_file": {
            "filename": selected_profile.path.name,
            "content_type": "application/json",
            "source": "demo",
            "profile_id": selected_profile.id,
            "profile_name": selected_profile.name,
            "profile_version": selected_profile.version,
        },
        "scoring_profile": _profile_input_metadata(selected_profile),
    }

    try:
        metadata = store.create_run(settings.demo_run_id, inputs)
    except RunAlreadyExistsError:
        try:
            metadata = store.load_metadata(settings.demo_run_id)
        except RunNotFoundError:
            return
        repository.upsert_run_metadata(metadata)
        return

    upload_dir = store.uploads_dir(settings.demo_run_id)
    ais_path = upload_dir / "ais.csv"
    shutil.copyfile(settings.demo_ais_path, ais_path)

    protected_path: Path | None = None
    if protected_source is not None:
        protected_path = upload_dir / f"protected_areas{protected_source.suffix}"
        shutil.copyfile(protected_source, protected_path)

    config_path = upload_dir / "config.json"
    if selected_profile.path.exists():
        shutil.copyfile(selected_profile.path, config_path)
    else:
        config_path = selected_profile.path

    active_paths = {
        "ais_file": ais_path,
        "protected_areas_file": protected_path,
        "config_file": config_path if config_path.exists() else None,
    }
    repository.upsert_run_metadata(metadata)
    repository.record_uploaded_files(settings.demo_run_id, _uploaded_file_inputs(inputs), active_paths)
    _execute_analysis(
        store,
        runner,
        repository,
        settings.demo_run_id,
        ais_path,
        protected_path,
        config_path,
    )


def _links_for_run(run_id: str) -> RunLinks:
    base = f"/analysis-runs/{run_id}"
    return RunLinks(
        status=base,
        vessels=f"{base}/vessels",
        report=f"{base}/report",
    )


def _load_metadata_or_404(store: RunStore, run_id: str) -> dict[str, Any]:
    try:
        return store.load_metadata(run_id)
    except RunNotFoundError as exc:
        raise HTTPException(status_code=404, detail=str(exc)) from exc


def _load_completed_report_or_error(store: RunStore, run_id: str) -> dict[str, Any]:
    metadata = _load_metadata_or_404(store, run_id)
    if metadata.get("status") != "completed":
        raise HTTPException(
            status_code=409,
            detail=f"Analysis run '{run_id}' is not completed",
        )
    report = store.load_json_report(run_id)
    if report is None:
        raise HTTPException(
            status_code=409,
            detail=f"Analysis run '{run_id}' has no JSON report",
        )
    return report


def _filter_and_sort_vessels(
    vessels: list[dict[str, Any]],
    risk_band: str | None,
    min_score: float | None,
) -> list[dict[str, Any]]:
    filtered = vessels
    if risk_band is not None:
        filtered = [
            vessel
            for vessel in filtered
            if str(vessel.get("risk_band", "")).lower() == risk_band.lower()
        ]

    if min_score is not None:
        filtered = [
            vessel
            for vessel in filtered
            if float(vessel.get("risk_score", 0.0)) >= min_score
        ]

    filtered.sort(key=lambda vessel: float(vessel.get("risk_score", 0.0)), reverse=True)
    return filtered


def _status_response(metadata: dict[str, Any], report: dict[str, Any] | None) -> RunStatusResponse:
    return RunStatusResponse(
        run_id=metadata["run_id"],
        status=metadata["status"],
        created_at=metadata["created_at"],
        updated_at=metadata["updated_at"],
        inputs=metadata.get("inputs", {}),
        outputs=metadata.get("outputs", {}),
        engine=metadata.get("engine", {}),
        summary=report.get("summary") if report else None,
        warnings=report.get("warnings", []) if report else [],
        run_metadata=report.get("run_metadata") if report else None,
        error=metadata.get("error"),
    )


app = create_app()
