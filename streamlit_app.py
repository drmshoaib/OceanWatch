from __future__ import annotations

import sys
from pathlib import Path
from typing import Any

import pandas as pd
import pydeck as pdk
import streamlit as st


REPO_ROOT = Path(__file__).resolve().parent
BACKEND_ROOT = REPO_ROOT / "backend"
if str(BACKEND_ROOT) not in sys.path:
    sys.path.insert(0, str(BACKEND_ROOT))

from oceanwatch_backend.profiles import list_scoring_profiles  # noqa: E402
from oceanwatch_backend.runner import EngineExecutableNotFoundError  # noqa: E402
from oceanwatch_backend.streamlit_support import (  # noqa: E402
    AnalysisBundle,
    AnalysisExecutionError,
    UploadedAsset,
    ensure_streamlit_engine,
    filter_vessels,
    load_packaged_demo,
    map_centre,
    prepare_map_geojson,
    run_uploaded_analysis,
)


st.set_page_config(
    page_title="OceanWatchAI Analyst Dashboard",
    page_icon="🌊",
    layout="wide",
    initial_sidebar_state="expanded",
)


RISK_BANDS = ["Low", "Medium", "High", "Critical"]
def main() -> None:
    _apply_theme()
    engine_path, engine_error = _engine_status()
    profiles = list_scoring_profiles(
        REPO_ROOT / "configs" / "default_config.json",
        REPO_ROOT / "configs" / "profiles",
    )

    if "analysis_bundle" not in st.session_state:
        try:
            st.session_state.analysis_bundle = load_packaged_demo(
                REPO_ROOT, engine_executable=engine_path
            )
            st.session_state.analysis_source = "Packaged demonstration"
        except (AnalysisExecutionError, EngineExecutableNotFoundError, OSError):
            st.session_state.analysis_bundle = None
            st.session_state.analysis_source = "No analysis loaded"

    _header(engine_path, engine_error)
    _analysis_controls(profiles, engine_path)

    bundle: AnalysisBundle | None = st.session_state.analysis_bundle
    if bundle is None:
        st.info("Choose an input in the sidebar and run an analysis to begin.")
        return

    _render_dashboard(bundle)


def _header(engine_path: Path | None, engine_error: str | None) -> None:
    title_column, status_column = st.columns([3, 1])
    with title_column:
        st.markdown("<p class='eyebrow'>MARITIME INTELLIGENCE</p>", unsafe_allow_html=True)
        st.title("OceanWatchAI Analyst Dashboard")
        st.caption(
            "Explainable AIS trajectory screening for analyst triage. "
            "Results are indicators for review, not legal determinations."
        )
    with status_column:
        if engine_path is not None:
            st.success(f"Engine ready\n\n`{engine_path.name}`")
        else:
            st.warning("Analysis engine unavailable")
            if engine_error:
                st.caption(engine_error)


def _analysis_controls(profiles: list[Any], engine_path: Path | None) -> None:
    with st.sidebar:
        st.header("New analysis")
        st.caption("Public demo. Upload only data you may share. Session results are temporary.")
        source = st.radio(
            "AIS source",
            ["Packaged sample", "Upload CSV"],
            help="The packaged sample is synthetic demonstration data.",
        )

        ais_upload = None
        if source == "Upload CSV":
            ais_upload = st.file_uploader("AIS CSV", type=["csv"])

        use_sample_areas = source == "Packaged sample" and st.checkbox(
            "Use sample protected areas", value=True
        )
        protected_upload = st.file_uploader(
            "Protected areas (optional)",
            type=["csv", "geojson", "json"],
            disabled=use_sample_areas,
        )

        profile_options = {profile.name: profile for profile in profiles}
        profile_labels = list(profile_options)
        profile_labels.append("Custom JSON upload")
        selected_profile_label = st.selectbox("Scoring profile", profile_labels)
        custom_config = None
        if selected_profile_label == "Custom JSON upload":
            custom_config = st.file_uploader("Analysis config", type=["json"])
        elif selected_profile_label in profile_options:
            st.caption(profile_options[selected_profile_label].description)

        run_id = st.text_input("Run ID (optional)", placeholder="streamlit-review-001")
        run_clicked = st.button(
            "Run analysis",
            type="primary",
            width="stretch",
            disabled=engine_path is None,
        )

        if run_clicked:
            try:
                ais_asset = _ais_asset(source, ais_upload)
                protected_asset = _protected_asset(use_sample_areas, protected_upload)
                config_asset = _config_asset(
                    selected_profile_label,
                    profile_options,
                    custom_config,
                )
                with st.spinner("Running the OceanWatchAI engine…"):
                    bundle = run_uploaded_analysis(
                        REPO_ROOT,
                        ais=ais_asset,
                        protected_areas=protected_asset,
                        config=config_asset,
                        engine_executable=engine_path,
                        run_id=run_id,
                    )
                st.session_state.analysis_bundle = bundle
                st.session_state.analysis_source = (
                    "Packaged sample analysis" if source == "Packaged sample" else ais_asset.filename
                )
                st.success(f"Run {bundle.run_id} completed.")
            except (AnalysisExecutionError, EngineExecutableNotFoundError, OSError) as exc:
                st.error(str(exc))

        st.divider()
        st.caption("Current result")
        st.write(st.session_state.get("analysis_source", "No analysis loaded"))
        if st.button("Restore packaged demo", width="stretch"):
            try:
                st.session_state.analysis_bundle = load_packaged_demo(
                    REPO_ROOT, engine_executable=engine_path
                )
                st.session_state.analysis_source = "Packaged demonstration"
                st.rerun()
            except (AnalysisExecutionError, EngineExecutableNotFoundError, OSError) as exc:
                st.error(str(exc))


def _render_dashboard(bundle: AnalysisBundle) -> None:
    report = bundle.report
    summary = report.get("summary") if isinstance(report.get("summary"), dict) else {}
    vessels = report.get("vessels") if isinstance(report.get("vessels"), list) else []
    events = report.get("events") if isinstance(report.get("events"), list) else []
    warnings = report.get("warnings") if isinstance(report.get("warnings"), list) else []

    st.markdown(f"<p class='run-label'>RUN · {bundle.run_id}</p>", unsafe_allow_html=True)
    metric_columns = st.columns(5)
    metric_columns[0].metric("Vessels", _integer(summary.get("vessel_count"), len(vessels)))
    metric_columns[1].metric("Highest risk", _score(summary.get("highest_risk_score")))
    metric_columns[2].metric("Risk band", str(summary.get("highest_risk_band") or "—"))
    metric_columns[3].metric("Evidence events", _integer(summary.get("event_count"), len(events)))
    metric_columns[4].metric("Warnings", _integer(summary.get("warning_count"), len(warnings)))

    overview_tab, map_tab, vessel_tab, event_tab, report_tab = st.tabs(
        ["Fleet overview", "Map", "Vessel detail", "Event evidence", "Reports & provenance"]
    )
    with overview_tab:
        _fleet_overview(vessels)
    with map_tab:
        _map_view(bundle.geojson, vessels)
    with vessel_tab:
        _vessel_detail(vessels, events)
    with event_tab:
        _event_evidence(events, warnings)
    with report_tab:
        _reports(bundle, report)


def _fleet_overview(vessels: list[dict[str, Any]]) -> None:
    filter_column, score_column, toggle_column = st.columns([2, 1, 2])
    with filter_column:
        selected_bands = st.multiselect("Risk bands", RISK_BANDS, default=RISK_BANDS)
    with score_column:
        minimum_score = st.number_input("Minimum score", 0.0, 100.0, 0.0, 1.0)
    with toggle_column:
        protected_only = st.checkbox("Protected-area activity only")
        ais_gap_only = st.checkbox("AIS-gap activity only")

    filtered = filter_vessels(
        vessels,
        risk_bands=set(selected_bands),
        minimum_score=minimum_score,
        protected_only=protected_only,
        ais_gap_only=ais_gap_only,
    )
    rows = [_vessel_row(vessel) for vessel in filtered]
    st.caption(f"Showing {len(rows)} of {len(vessels)} vessels")
    st.dataframe(
        pd.DataFrame(rows),
        width="stretch",
        hide_index=True,
        column_config={
            "Risk score": st.column_config.ProgressColumn(
                "Risk score", min_value=0.0, max_value=100.0, format="%.1f"
            ),
            "Distance (km)": st.column_config.NumberColumn(format="%.2f"),
            "Max gap (h)": st.column_config.NumberColumn(format="%.2f"),
        },
    )


def _map_view(geojson: dict[str, Any], vessels: list[dict[str, Any]]) -> None:
    vessel_ids = [str(vessel.get("vessel_id")) for vessel in vessels if vessel.get("vessel_id")]
    selection = st.selectbox("Map focus", ["All vessels", *vessel_ids], key="map_vessel")
    selected_vessel = None if selection == "All vessels" else selection
    map_data = prepare_map_geojson(geojson, selected_vessel)
    latitude, longitude, zoom = map_centre(map_data)

    if not map_data.get("features"):
        st.info("No map features are available for this selection.")
        return

    layer = pdk.Layer(
        "GeoJsonLayer",
        data=map_data,
        pickable=True,
        stroked=True,
        filled=True,
        get_line_color="properties._display_colour",
        get_fill_color="properties._display_colour",
        get_point_radius="properties._point_radius",
        get_line_width="properties._line_width",
        line_width_min_pixels=2,
        point_radius_min_pixels=5,
    )
    tooltip = {
        "html": (
            "<b>{properties.vessel_id}</b><br/>"
            "{properties.feature_type}<br/>{properties.event_type}<br/>"
            "Risk: {properties.risk_score} {properties.risk_band}"
        ),
        "style": {"backgroundColor": "#0b1f2a", "color": "white"},
    }
    deck = pdk.Deck(
        layers=[layer],
        initial_view_state=pdk.ViewState(
            latitude=latitude,
            longitude=longitude,
            zoom=zoom,
            pitch=0,
        ),
        map_style="light",
        tooltip=tooltip,
    )
    st.pydeck_chart(deck, width="stretch")
    st.caption("Tracks are coloured by risk band; event markers are coloured by severity.")


def _vessel_detail(vessels: list[dict[str, Any]], events: list[dict[str, Any]]) -> None:
    if not vessels:
        st.info("No vessels are available in this report.")
        return
    ordered = sorted(vessels, key=lambda vessel: -_float(vessel.get("risk_score")))
    vessel_by_id = {str(vessel.get("vessel_id")): vessel for vessel in ordered}
    selected_id = st.selectbox("Vessel", list(vessel_by_id), key="detail_vessel")
    vessel = vessel_by_id[selected_id]

    identity_column, activity_column = st.columns(2)
    with identity_column:
        st.subheader(vessel.get("vessel_name") or selected_id)
        st.write(
            {
                "Vessel ID": selected_id,
                "MMSI": vessel.get("mmsi") or "—",
                "IMO": vessel.get("imo") or "—",
                "Type": vessel.get("vessel_type") or "—",
                "Flag": vessel.get("flag_state") or "—",
                "Destination": vessel.get("destination") or "—",
            }
        )
    with activity_column:
        detail_metrics = st.columns(3)
        detail_metrics[0].metric("Risk score", _score(vessel.get("risk_score")))
        detail_metrics[1].metric("Risk band", str(vessel.get("risk_band") or "—"))
        detail_metrics[2].metric("Events", _integer(vessel.get("event_count"), 0))
        st.write(
            {
                "AIS points": _integer(vessel.get("point_count"), 0),
                "Distance (km)": round(_float(vessel.get("total_distance_km")), 2),
                "Duration (hours)": round(_float(vessel.get("total_duration_hours")), 2),
                "Maximum AIS gap (hours)": round(_float(vessel.get("max_gap_hours")), 2),
            }
        )

    components = vessel.get("risk_components")
    if isinstance(components, dict) and components:
        st.subheader("Risk components")
        component_frame = pd.DataFrame(
            {
                "Component": [str(name).replace("_", " ").title() for name in components],
                "Score": [_float(score) for score in components.values()],
            }
        ).set_index("Component")
        st.bar_chart(component_frame, horizontal=True, color="#1f9ea8")

    explanations = vessel.get("risk_explanation")
    if isinstance(explanations, list):
        st.subheader("Why this score")
        for explanation in explanations:
            st.markdown(f"- {explanation}")

    protected_summary = vessel.get("protected_area_summary")
    if isinstance(protected_summary, dict):
        with st.expander("Protected-area evidence", expanded=True):
            visits = protected_summary.get("visits")
            if isinstance(visits, list) and visits:
                st.dataframe(pd.DataFrame(visits), width="stretch", hide_index=True)
            else:
                st.write("No protected-area visits were recorded.")

    vessel_events = [event for event in events if str(event.get("vessel_id")) == selected_id]
    if vessel_events:
        st.subheader("Related events")
        st.dataframe(pd.DataFrame([_event_row(event) for event in vessel_events]), width="stretch", hide_index=True)


def _event_evidence(events: list[dict[str, Any]], warnings: list[dict[str, Any]]) -> None:
    event_types = sorted({str(event.get("event_type")) for event in events if event.get("event_type")})
    selected_types = st.multiselect("Event types", event_types, default=event_types)
    filtered = [event for event in events if str(event.get("event_type")) in selected_types]
    if filtered:
        st.dataframe(pd.DataFrame([_event_row(event) for event in filtered]), width="stretch", hide_index=True)
    else:
        st.info("No event evidence matches the current filter.")

    with st.expander(f"Input warnings ({len(warnings)})"):
        if warnings:
            st.dataframe(pd.DataFrame(warnings), width="stretch", hide_index=True)
        else:
            st.write("No input warnings were reported.")


def _reports(bundle: AnalysisBundle, report: dict[str, Any]) -> None:
    download_columns = st.columns(4)
    downloads = [
        ("CSV report", bundle.csv_report, "risk_report.csv", "text/csv"),
        ("Markdown", bundle.markdown_report, "risk_report.md", "text/markdown"),
        ("JSON report", bundle.json_report, "risk_report.json", "application/json"),
        ("GeoJSON", bundle.geojson_report, "tracks.geojson", "application/geo+json"),
    ]
    for column, (label, data, filename, mime) in zip(download_columns, downloads):
        with column:
            st.download_button(label, data=data, file_name=filename, mime=mime, width="stretch")

    metadata = report.get("run_metadata")
    config = report.get("config")
    metadata_column, config_column = st.columns(2)
    with metadata_column:
        st.subheader("Run provenance")
        st.json(metadata if isinstance(metadata, dict) else {})
    with config_column:
        st.subheader("Analysis configuration")
        st.json(config if isinstance(config, dict) else {})

    with st.expander("Markdown report preview"):
        st.markdown(bundle.markdown_report.decode("utf-8", errors="replace"))
    if bundle.stdout or bundle.stderr:
        with st.expander("Engine log"):
            if bundle.stdout:
                st.code(bundle.stdout, language="text")
            if bundle.stderr:
                st.code(bundle.stderr, language="text")


def _ais_asset(source: str, upload: Any) -> UploadedAsset:
    if source == "Packaged sample":
        path = REPO_ROOT / "data" / "sample" / "sample_ais.csv"
        return UploadedAsset(path.name, path.read_bytes())
    if upload is None:
        raise AnalysisExecutionError("Select an AIS CSV file.")
    return UploadedAsset(upload.name, upload.getvalue())


def _protected_asset(use_sample: bool, upload: Any) -> UploadedAsset | None:
    if use_sample:
        path = REPO_ROOT / "data" / "sample" / "protected_areas.geojson"
        return UploadedAsset(path.name, path.read_bytes())
    if upload is None:
        return None
    return UploadedAsset(upload.name, upload.getvalue())


def _config_asset(selected_label: str, profiles: dict[str, Any], upload: Any) -> UploadedAsset:
    if selected_label == "Custom JSON upload":
        if upload is None:
            raise AnalysisExecutionError("Select a custom analysis config JSON file.")
        return UploadedAsset(upload.name, upload.getvalue())
    profile = profiles[selected_label]
    return UploadedAsset(profile.path.name, profile.path.read_bytes())


def _engine_status() -> tuple[Path | None, str | None]:
    try:
        with st.spinner("Preparing the analysis engine…"):
            return ensure_streamlit_engine(REPO_ROOT), None
    except (AnalysisExecutionError, EngineExecutableNotFoundError) as exc:
        return None, str(exc)


def _vessel_row(vessel: dict[str, Any]) -> dict[str, Any]:
    protected_summary = vessel.get("protected_area_summary")
    return {
        "Vessel": vessel.get("vessel_name") or vessel.get("vessel_id") or "—",
        "Vessel ID": vessel.get("vessel_id") or "—",
        "Type": vessel.get("vessel_type") or "—",
        "Risk band": vessel.get("risk_band") or "—",
        "Risk score": _float(vessel.get("risk_score")),
        "Events": _integer(vessel.get("event_count"), 0),
        "Distance (km)": _float(vessel.get("total_distance_km")),
        "Max gap (h)": _float(vessel.get("max_gap_hours")),
        "Protected hours": _float(protected_summary.get("total_time_inside_hours"))
        if isinstance(protected_summary, dict)
        else 0.0,
    }


def _event_row(event: dict[str, Any]) -> dict[str, Any]:
    return {
        "Vessel": event.get("vessel_id") or "—",
        "Event": str(event.get("event_type") or "—").replace("_", " ").title(),
        "Severity": event.get("severity") or "—",
        "Started": event.get("start_time") or "—",
        "Duration (h)": round(_float(event.get("duration_hours")), 2),
        "Area": event.get("area_name") or "—",
        "Evidence": event.get("message") or "—",
    }


def _integer(value: Any, fallback: int) -> int:
    try:
        return int(value)
    except (TypeError, ValueError):
        return fallback


def _float(value: Any) -> float:
    try:
        return float(value or 0.0)
    except (TypeError, ValueError):
        return 0.0


def _score(value: Any) -> str:
    return f"{_float(value):.1f}"


def _apply_theme() -> None:
    st.markdown(
        """
        <style>
        :root { --ocean: #0d6575; --ink: #102a36; --foam: #eef8f7; }
        .stApp { background: linear-gradient(180deg, #f7fbfb 0%, #ffffff 28%); }
        .block-container { padding-top: 2.2rem; padding-bottom: 3rem; }
        .eyebrow, .run-label {
            color: #147f89; font-size: .76rem; font-weight: 750; letter-spacing: .13em;
            margin: 0 0 .25rem 0;
        }
        h1, h2, h3 { color: var(--ink); letter-spacing: -.02em; }
        [data-testid="stMetric"] {
            background: rgba(255,255,255,.88); border: 1px solid #d8e8e8;
            border-radius: 12px; padding: 14px 16px;
        }
        [data-testid="stSidebar"] { background: #edf7f6; }
        [data-testid="stSidebar"] .stButton > button[kind="primary"] {
            background: #0d6575; border-color: #0d6575;
        }
        .stTabs [data-baseweb="tab-list"] { gap: 1.4rem; }
        .stTabs [aria-selected="true"] { color: #0d6575; }
        </style>
        """,
        unsafe_allow_html=True,
    )


if __name__ == "__main__":
    main()
