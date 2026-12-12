import { FormEvent, useEffect, useMemo, useRef, useState } from "react";
import L from "leaflet";
import {
  AlertTriangle,
  Download,
  FileJson,
  FileText,
  MapPinned,
  Radio,
  RefreshCw,
  Ship,
  Upload,
} from "lucide-react";
import {
  apiBase,
  createRun,
  getHealth,
  getRun,
  getVesselDetail,
  getVessels,
  listRuns,
  listScoringProfiles,
  reportUrl,
} from "./api";
import type {
  GeoJsonFeature,
  HealthResponse,
  RunHistoryItem,
  RunState,
  RunStatusResponse,
  ScoringProfile,
  Vessel,
  VesselDetailResponse,
} from "./types";

type RiskBandFilter = "all" | "Low" | "Medium" | "High" | "Critical";
type StatusFilter = RunState | "all";

const riskBands: RiskBandFilter[] = ["all", "Low", "Medium", "High", "Critical"];
const statusFilters: StatusFilter[] = ["all", "queued", "running", "completed", "failed"];

function App() {
  const [health, setHealth] = useState<HealthResponse | null>(null);
  const [runs, setRuns] = useState<RunHistoryItem[]>([]);
  const [statusFilter, setStatusFilter] = useState<StatusFilter>("all");
  const [selectedRunId, setSelectedRunId] = useState<string>("");
  const [runStatus, setRunStatus] = useState<RunStatusResponse | null>(null);
  const [vessels, setVessels] = useState<Vessel[]>([]);
  const [selectedVesselId, setSelectedVesselId] = useState<string>("");
  const [vesselDetail, setVesselDetail] = useState<VesselDetailResponse | null>(null);
  const [riskBand, setRiskBand] = useState<RiskBandFilter>("all");
  const [minScore, setMinScore] = useState(0);
  const [protectedOnly, setProtectedOnly] = useState(false);
  const [aisGapOnly, setAisGapOnly] = useState(false);
  const [vesselType, setVesselType] = useState("all");
  const [scoringProfiles, setScoringProfiles] = useState<ScoringProfile[]>([]);
  const [selectedScoringProfile, setSelectedScoringProfile] = useState("default");
  const [uploading, setUploading] = useState(false);
  const [refreshing, setRefreshing] = useState(false);
  const [liveMode, setLiveMode] = useState(true);
  const [liveTick, setLiveTick] = useState(0);
  const [lastLiveRefresh, setLastLiveRefresh] = useState<string>("");
  const [message, setMessage] = useState<string>("");
  const [error, setError] = useState<string>("");

  const aisInputRef = useRef<HTMLInputElement>(null);
  const protectedInputRef = useRef<HTMLInputElement>(null);
  const configInputRef = useRef<HTMLInputElement>(null);
  const runIdInputRef = useRef<HTMLInputElement>(null);

  async function refreshRuns(
    nextFilter = statusFilter,
    preferRunId = selectedRunId,
    options: { quiet?: boolean } = {},
  ) {
    if (!options.quiet) {
      setRefreshing(true);
    }
    setError("");
    try {
      const [healthResponse, historyResponse] = await Promise.all([
        getHealth().catch(() => null),
        listRuns(nextFilter),
      ]);
      setHealth(healthResponse);
      setRuns(historyResponse.runs);
      setLastLiveRefresh(new Date().toISOString());
      const nextRunId =
        preferRunId && historyResponse.runs.some((run) => run.run_id === preferRunId)
          ? preferRunId
          : historyResponse.runs[0]?.run_id || "";
      setSelectedRunId(nextRunId);
      if (!nextRunId) {
        setRunStatus(null);
        setVessels([]);
        setSelectedVesselId("");
        setVesselDetail(null);
      }
    } catch (caught) {
      setError(errorMessage(caught));
    } finally {
      if (!options.quiet) {
        setRefreshing(false);
      }
    }
  }

  useEffect(() => {
    void refreshRuns(statusFilter, selectedRunId);
  }, [statusFilter]);

  useEffect(() => {
    let cancelled = false;
    listScoringProfiles()
      .then((response) => {
        if (cancelled) {
          return;
        }
        setScoringProfiles(response.profiles);
        setSelectedScoringProfile(response.default_profile_id || response.profiles[0]?.id || "default");
      })
      .catch((caught) => {
        if (!cancelled) {
          setError(errorMessage(caught));
        }
      });

    return () => {
      cancelled = true;
    };
  }, []);

  useEffect(() => {
    if (!liveMode) {
      return;
    }

    const interval = window.setInterval(() => {
      setLiveTick((tick) => tick + 1);
      void refreshRuns(statusFilter, selectedRunId, { quiet: true });
    }, 5000);

    return () => {
      window.clearInterval(interval);
    };
  }, [liveMode, selectedRunId, statusFilter]);

  useEffect(() => {
    if (!selectedRunId) {
      return;
    }

    let cancelled = false;
    async function loadRun() {
      setError("");
      try {
        const status = await getRun(selectedRunId);
        if (cancelled) {
          return;
        }
        setRunStatus(status);
        if (status.status === "completed") {
          const vesselResponse = await getVessels(selectedRunId, {
            riskBand,
            minScore,
          });
          if (cancelled) {
            return;
          }
          setVessels(vesselResponse.vessels);
          setSelectedVesselId((currentVesselId) =>
            currentVesselId && vesselResponse.vessels.some((vessel) => vessel.vessel_id === currentVesselId)
              ? currentVesselId
              : vesselResponse.vessels[0]?.vessel_id || "",
          );
        } else {
          setVessels([]);
          setSelectedVesselId("");
          setVesselDetail(null);
        }
      } catch (caught) {
        if (!cancelled) {
          setError(errorMessage(caught));
        }
      }
    }

    void loadRun();
    const interval =
      runStatus?.status === "queued" || runStatus?.status === "running"
        ? window.setInterval(loadRun, 3500)
        : undefined;

    return () => {
      cancelled = true;
      if (interval !== undefined) {
        window.clearInterval(interval);
      }
    };
  }, [selectedRunId, riskBand, minScore, runStatus?.status, liveTick]);

  useEffect(() => {
    if (!selectedRunId || !selectedVesselId || runStatus?.status !== "completed") {
      setVesselDetail(null);
      return;
    }

    let cancelled = false;
    getVesselDetail(selectedRunId, selectedVesselId)
      .then((detail) => {
        if (!cancelled) {
          setVesselDetail(detail);
        }
      })
      .catch((caught) => {
        if (!cancelled) {
          setError(errorMessage(caught));
        }
      });

    return () => {
      cancelled = true;
    };
  }, [selectedRunId, selectedVesselId, runStatus?.status, liveTick]);

  const filteredVessels = useMemo(() => {
    return vessels.filter((vessel) => {
      if (vesselType !== "all" && vesselTypeLabel(vessel) !== vesselType) {
        return false;
      }
      if (protectedOnly && !hasProtectedAreaActivity(vessel)) {
        return false;
      }
      if (aisGapOnly && Number(vessel.ais_gap_count || 0) <= 0 && Number(vessel.max_gap_hours || 0) <= 0) {
        return false;
      }
      return true;
    });
  }, [vessels, vesselType, protectedOnly, aisGapOnly]);

  const vesselTypeOptions = useMemo(() => {
    const types = new Set<string>();
    vessels.forEach((vessel) => {
      const label = vesselTypeLabel(vessel);
      if (label !== "-") {
        types.add(label);
      }
    });
    return ["all", ...Array.from(types).sort((left, right) => left.localeCompare(right))];
  }, [vessels]);

  async function handleUpload(event: FormEvent<HTMLFormElement>) {
    event.preventDefault();
    const form = event.currentTarget;
    const aisFile = aisInputRef.current?.files?.[0];
    if (!aisFile) {
      setError("Select an AIS CSV file.");
      return;
    }

    setUploading(true);
    setError("");
    setMessage("");
    try {
      const response = await createRun({
        runId: runIdInputRef.current?.value,
        aisFile,
        protectedAreasFile: protectedInputRef.current?.files?.[0] || null,
        configFile: configInputRef.current?.files?.[0] || null,
        scoringProfile: selectedScoringProfile,
      });
      setMessage(`Run ${response.run_id} queued.`);
      form.reset();
      await refreshRuns("all", response.run_id);
      setStatusFilter("all");
    } catch (caught) {
      setError(errorMessage(caught));
    } finally {
      setUploading(false);
    }
  }

  const selectedRun = runs.find((run) => run.run_id === selectedRunId) || null;

  return (
    <div className="app-shell">
      <header className="topbar">
        <div>
          <p className="eyebrow">OceanWatchAI</p>
          <h1>Analyst Dashboard</h1>
        </div>
        <div className="connection-strip">
          <span className={`status-dot ${health?.engine_available ? "ok" : "warn"}`} />
          <span>API {apiBase()}</span>
          <span>{health?.engine_available ? "Engine available" : "Engine not confirmed"}</span>
          <button
            className={`live-toggle ${liveMode ? "active" : ""}`}
            type="button"
            onClick={() => setLiveMode((enabled) => !enabled)}
            title="Toggle live refresh"
          >
            <Radio aria-hidden="true" size={16} />
            <span>{liveMode ? "Auto-refresh" : "Refresh paused"}</span>
          </button>
          <span>{lastLiveRefresh ? `Updated ${formatClock(lastLiveRefresh)}` : "Waiting for data"}</span>
        </div>
      </header>

      <main className="dashboard-grid">
        <section className="upload-panel" aria-labelledby="upload-title">
          <div className="section-title">
            <Upload aria-hidden="true" size={18} />
            <h2 id="upload-title">New Analysis Run</h2>
          </div>
          <form className="upload-grid" onSubmit={handleUpload}>
            <label>
              <span>AIS CSV</span>
              <input ref={aisInputRef} type="file" accept=".csv,text/csv" />
            </label>
            <label>
              <span>Protected Areas</span>
              <input ref={protectedInputRef} type="file" accept=".csv,.geojson,.json,application/geo+json,application/json" />
            </label>
            <label>
              <span>Scoring Profile</span>
              <select
                value={selectedScoringProfile}
                onChange={(event) => setSelectedScoringProfile(event.target.value)}
              >
                {scoringProfiles.length === 0 ? (
                  <option value="default">Default</option>
                ) : (
                  scoringProfiles.map((profile) => (
                    <option key={profile.id} value={profile.id}>
                      {profile.name}
                    </option>
                  ))
                )}
              </select>
            </label>
            <label>
              <span>Config JSON</span>
              <input ref={configInputRef} type="file" accept=".json,application/json" />
            </label>
            <label>
              <span>Run ID</span>
              <input ref={runIdInputRef} type="text" placeholder="optional-run-id" />
            </label>
            <button className="primary-button" type="submit" disabled={uploading}>
              <Upload aria-hidden="true" size={17} />
              <span>{uploading ? "Uploading" : "Run Analysis"}</span>
            </button>
          </form>
          <p className="demo-note">
            {import.meta.env.VITE_OCEANWATCH_PRIVATE_DEPLOYMENT === "1"
              ? "Upload historical AIS data to start an analysis. Runs are saved for this organisation."
              : "Default sample AIS data loads automatically; uploaded config JSON overrides the selected profile."}
          </p>
          <p className="disclaimer">Risk triage only. Outputs require analyst review and are not legal determinations.</p>
        </section>

        <section className="run-panel" aria-labelledby="runs-title">
          <div className="section-title with-actions">
            <div>
              <Ship aria-hidden="true" size={18} />
              <h2 id="runs-title">Run History</h2>
            </div>
            <button className="icon-button" type="button" onClick={() => void refreshRuns()} title="Refresh runs">
              <RefreshCw aria-hidden="true" size={17} />
            </button>
          </div>
          <div className="segmented-control" aria-label="Run status filter">
            {statusFilters.map((filter) => (
              <button
                key={filter}
                type="button"
                className={filter === statusFilter ? "active" : ""}
                onClick={() => setStatusFilter(filter)}
              >
                {titleCase(filter)}
              </button>
            ))}
          </div>
          <RunHistoryTable runs={runs} selectedRunId={selectedRunId} onSelect={setSelectedRunId} />
        </section>

        <section className="status-panel" aria-labelledby="status-title">
          <div className="section-title">
            <FileJson aria-hidden="true" size={18} />
            <h2 id="status-title">Run Status</h2>
          </div>
          <RunSummary run={selectedRun} status={runStatus} refreshing={refreshing} />
          <MessageBar message={message} error={error || (runStatus?.status === "failed" ? runStatus.error || "Analysis failed" : "")} />
        </section>

        <section className="leaderboard-panel" aria-labelledby="leaderboard-title">
          <div className="section-title with-actions">
            <div>
              <Ship aria-hidden="true" size={18} />
              <h2 id="leaderboard-title">Risk Leaderboard</h2>
            </div>
            {selectedRunId ? (
              <div className="download-links">
                <a href={reportUrl(selectedRunId, "csv")}>CSV</a>
                <a href={reportUrl(selectedRunId, "markdown")}>Markdown</a>
                <a href={reportUrl(selectedRunId, "json")}>JSON</a>
                <a href={reportUrl(selectedRunId, "geojson")}>GeoJSON</a>
              </div>
            ) : null}
          </div>
          <div className="filter-row">
            <label>
              <span>Risk Band</span>
              <select value={riskBand} onChange={(event) => setRiskBand(event.target.value as RiskBandFilter)}>
                {riskBands.map((band) => (
                  <option key={band} value={band}>
                    {titleCase(band)}
                  </option>
                ))}
              </select>
            </label>
            <label>
              <span>Minimum Score</span>
              <input
                type="number"
                min="0"
                max="100"
                step="1"
                value={minScore}
                onChange={(event) => setMinScore(Number(event.target.value))}
              />
            </label>
            <label className="toggle-label">
              <input type="checkbox" checked={protectedOnly} onChange={(event) => setProtectedOnly(event.target.checked)} />
              <span>Protected-area activity</span>
            </label>
            <label className="toggle-label">
              <input type="checkbox" checked={aisGapOnly} onChange={(event) => setAisGapOnly(event.target.checked)} />
              <span>AIS gaps</span>
            </label>
            <label>
              <span>Vessel Type</span>
              <select value={vesselType} onChange={(event) => setVesselType(event.target.value)}>
                {vesselTypeOptions.map((type) => (
                  <option key={type} value={type}>
                    {type === "all" ? "All" : type}
                  </option>
                ))}
              </select>
            </label>
          </div>
          <VesselTable vessels={filteredVessels} selectedVesselId={selectedVesselId} onSelect={setSelectedVesselId} />
        </section>

        <section className="detail-panel" aria-labelledby="detail-title">
          <div className="section-title">
            <FileText aria-hidden="true" size={18} />
            <h2 id="detail-title">Vessel Detail</h2>
          </div>
          <VesselDetail detail={vesselDetail} />
        </section>

        <section className="map-section" aria-labelledby="map-title">
          <div className="section-title">
            <MapPinned aria-hidden="true" size={18} />
            <h2 id="map-title">Track And Event Map</h2>
          </div>
          <MapPanel features={vesselDetail?.geojson_features || []} selectedVesselId={selectedVesselId} />
        </section>
      </main>
    </div>
  );
}

function RunHistoryTable({
  runs,
  selectedRunId,
  onSelect,
}: {
  runs: RunHistoryItem[];
  selectedRunId: string;
  onSelect: (runId: string) => void;
}) {
  return (
    <div className="table-wrap run-table-wrap">
      <table className="run-table">
        <thead>
          <tr>
            <th>Run</th>
            <th>Status</th>
            <th>Updated</th>
            <th>Vessels</th>
            <th>Warnings</th>
            <th>Top Risk</th>
          </tr>
        </thead>
        <tbody>
          {runs.length === 0 ? (
            <tr>
              <td colSpan={6}>No runs found.</td>
            </tr>
          ) : (
            runs.map((run) => (
              <tr
                key={run.run_id}
                className={run.run_id === selectedRunId ? "selected-row" : ""}
                onClick={() => onSelect(run.run_id)}
              >
                <td className="strong-cell">{run.run_id}</td>
                <td>
                  <StatusBadge status={run.status} />
                </td>
                <td>{formatDate(run.updated_at)}</td>
                <td>{formatValue(run.vessel_count)}</td>
                <td>{formatValue(run.warning_count)}</td>
                <td>{formatRisk(run.highest_risk_score, run.highest_risk_band)}</td>
              </tr>
            ))
          )}
        </tbody>
      </table>
    </div>
  );
}

function RunSummary({
  run,
  status,
  refreshing,
}: {
  run: RunHistoryItem | null;
  status: RunStatusResponse | null;
  refreshing: boolean;
}) {
  const summary = status?.summary;
  const profile = profileName(status);
  const hash = configHash(status);
  const model = modelVersion(status);
  const aisHash = aisInputHash(status);
  return (
    <div className="summary-layout">
      <div className="metric-tile">
        <span>Status</span>
        <strong>{status ? <StatusBadge status={status.status} /> : run ? <StatusBadge status={run.status} /> : "-"}</strong>
      </div>
      <div className="metric-tile">
        <span>Vessels</span>
        <strong>{formatValue(summary?.vessel_count ?? run?.vessel_count)}</strong>
      </div>
      <div className="metric-tile">
        <span>Events</span>
        <strong>{formatValue(summary?.event_count ?? run?.event_count)}</strong>
      </div>
      <div className="metric-tile">
        <span>Warnings</span>
        <strong>{formatValue(summary?.warning_count ?? run?.warning_count)}</strong>
      </div>
      <div className="metric-tile">
        <span>Highest Risk</span>
        <strong>{formatRisk(summary?.highest_risk_score ?? run?.highest_risk_score, summary?.highest_risk_band ?? run?.highest_risk_band)}</strong>
      </div>
      <div className="metric-tile">
        <span>Updated</span>
        <strong>{refreshing ? "Refreshing" : formatDate(status?.updated_at || run?.updated_at)}</strong>
      </div>
      <div className="metric-tile">
        <span>Profile</span>
        <strong>{profile}</strong>
      </div>
      <div className="metric-tile">
        <span>Config Hash</span>
        <strong>{hash}</strong>
      </div>
      <div className="metric-tile">
        <span>Model</span>
        <strong>{model}</strong>
      </div>
      <div className="metric-tile">
        <span>AIS Hash</span>
        <strong>{aisHash}</strong>
      </div>
    </div>
  );
}

function VesselTable({
  vessels,
  selectedVesselId,
  onSelect,
}: {
  vessels: Vessel[];
  selectedVesselId: string;
  onSelect: (vesselId: string) => void;
}) {
  return (
    <div className="table-wrap vessel-table-wrap">
      <table className="vessel-table">
        <thead>
          <tr>
            <th>Vessel</th>
            <th>Type</th>
            <th>Score</th>
            <th>Band</th>
            <th>Events</th>
            <th>Points</th>
            <th>Distance</th>
            <th>Max Gap</th>
            <th>Protected</th>
          </tr>
        </thead>
        <tbody>
          {vessels.length === 0 ? (
            <tr>
              <td colSpan={9}>No vessels match the current filters.</td>
            </tr>
          ) : (
            vessels.map((vessel) => (
              <tr
                key={vessel.vessel_id}
                className={vessel.vessel_id === selectedVesselId ? "selected-row" : ""}
                onClick={() => onSelect(vessel.vessel_id)}
              >
                <td className="strong-cell">{vesselTitle(vessel)}</td>
                <td>{vesselTypeLabel(vessel)}</td>
                <td>{formatNumber(vessel.risk_score, 1)}</td>
                <td>
                  <RiskBadge band={vessel.risk_band} />
                </td>
                <td>{formatValue(vessel.event_count ?? vessel.event_ids?.length)}</td>
                <td>{formatValue(vessel.point_count)}</td>
                <td>{formatKm(vessel.total_distance_km)}</td>
                <td>{formatHours(vessel.max_gap_hours)}</td>
                <td>{hasProtectedAreaActivity(vessel) ? "Yes" : "No"}</td>
              </tr>
            ))
          )}
        </tbody>
      </table>
    </div>
  );
}

function VesselDetail({ detail }: { detail: VesselDetailResponse | null }) {
  if (!detail) {
    return <div className="empty-state">Select a completed run and vessel.</div>;
  }

  const vessel = detail.vessel;
  return (
    <div className="detail-grid">
      <div className="key-value-grid">
        <div>
          <span>Vessel</span>
          <strong>{vesselTitle(vessel)}</strong>
        </div>
        <div>
          <span>Type</span>
          <strong>{vesselTypeLabel(vessel)}</strong>
        </div>
        <div>
          <span>Flag / MMSI</span>
          <strong>{[vessel.flag_state, vessel.mmsi].filter(Boolean).join(" / ") || "-"}</strong>
        </div>
        <div>
          <span>Risk</span>
          <strong>{formatRisk(vessel.risk_score, vessel.risk_band)}</strong>
        </div>
        <div>
          <span>Events</span>
          <strong>{detail.events.length}</strong>
        </div>
        <div>
          <span>Track Points</span>
          <strong>{formatValue(vessel.point_count)}</strong>
        </div>
        <div>
          <span>Destination</span>
          <strong>{formatValue(vessel.destination)}</strong>
        </div>
      </div>

      <div className="explanation-block">
        <h3>Risk Explanation</h3>
        {Array.isArray(vessel.risk_explanation) && vessel.risk_explanation.length > 0 ? (
          <ul>
            {vessel.risk_explanation.map((item) => (
              <li key={item}>{item}</li>
            ))}
          </ul>
        ) : (
          <p>No risk explanation was returned.</p>
        )}
      </div>

      <div className="event-list">
        <h3>Events</h3>
        {detail.events.length === 0 ? (
          <p>No event-level evidence for this vessel.</p>
        ) : (
          detail.events.map((event) => (
            <div className="event-row" key={event.event_id || `${event.event_type}-${event.start_time}`}>
              <span className={`severity-dot ${severityClass(event.severity)}`} />
              <div>
                <strong>{event.event_type || "Event"}</strong>
                <p>{event.message || formatEventWindow(event)}</p>
              </div>
            </div>
          ))
        )}
      </div>
    </div>
  );
}

function MapPanel({ features, selectedVesselId }: { features: GeoJsonFeature[]; selectedVesselId: string }) {
  const mapRef = useRef<HTMLDivElement>(null);
  const mapInstanceRef = useRef<L.Map | null>(null);
  const dataLayerRef = useRef<L.LayerGroup | null>(null);
  const lastFitKeyRef = useRef<string>("");

  const renderableFeatures = useMemo(() => features.filter(isRenderableFeature), [features]);
  const eventFeatures = useMemo(() => renderableFeatures.filter(isEventFeature), [renderableFeatures]);
  const featureSignature = useMemo(() => featureSetSignature(renderableFeatures), [renderableFeatures]);

  useEffect(() => {
    if (!mapRef.current || mapInstanceRef.current) {
      return;
    }

    const map = L.map(mapRef.current, {
      scrollWheelZoom: true,
      attributionControl: true,
    });
    mapInstanceRef.current = map;
    dataLayerRef.current = L.layerGroup().addTo(map);

    if (import.meta.env.VITE_OCEANWATCH_EXTERNAL_TILES !== "0") {
      L.tileLayer("https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png", {
        attribution: "&copy; OpenStreetMap contributors",
        maxZoom: 18,
      }).addTo(map);
    }

    map.setView([51.5, 1.4], 8);
    setTimeout(() => map.invalidateSize(), 120);

    return () => {
      map.remove();
      mapInstanceRef.current = null;
      dataLayerRef.current = null;
      lastFitKeyRef.current = "";
    };
  }, []);

  useEffect(() => {
    const map = mapInstanceRef.current;
    const dataLayer = dataLayerRef.current;
    if (!map || !dataLayer) {
      return;
    }

    dataLayer.clearLayers();

    if (renderableFeatures.length === 0) {
      map.setView([51.5, 1.4], 8);
      lastFitKeyRef.current = "";
      setTimeout(() => map.invalidateSize(), 120);
      return;
    }

    const group = L.featureGroup().addTo(dataLayer);
    const eventIndexById = new Map(
      eventFeatures.map((feature, index) => [eventIdentity(feature, index), index]),
    );

    L.geoJSON(
      { type: "FeatureCollection", features: renderableFeatures } as GeoJSON.FeatureCollection,
      {
        pointToLayer: (feature, latlng) => {
          const severity = String(feature.properties?.severity || "");
          const color = severityColor(severity);
          return L.circleMarker(latlng, {
            color,
            fillColor: color,
            fillOpacity: 0.9,
            opacity: 1,
            radius: 8,
            weight: 2,
          });
        },
        style: (feature) => {
          const props = feature?.properties || {};
          const featureType = props.feature_type;
          const eventIndex = eventIndexById.get(eventIdentity(feature as GeoJsonFeature, 0));
          const color = featureType === "analysis_event" ? severityColor(String(props.severity || "")) : riskColor(String(props.risk_band || ""));
          return {
            color,
            dashArray: featureType === "analysis_event" ? eventDashArray(eventIndex) : undefined,
            lineCap: "round",
            lineJoin: "round",
            opacity: featureType === "analysis_event" ? 0.96 : 0.55,
            weight: featureType === "analysis_event" ? 5 : 4,
          };
        },
        onEachFeature: (feature, layer) => {
          layer.bindPopup(featurePopupHtml(feature as GeoJsonFeature, selectedVesselId));
        },
      },
    ).addTo(group);

    eventFeatures.forEach((feature, index) => {
      const latLng = eventFeatureLatLng(feature);
      if (!latLng) {
        return;
      }
      const severity = severityClass(feature.properties?.severity);
      const marker = L.marker(latLng, {
        icon: L.divIcon({
          className: "event-marker-icon",
          html: `<span class="event-marker event-marker-${severity} event-marker-offset-${index % 6}">${index + 1}</span>`,
          iconAnchor: [13, 13],
          iconSize: [26, 26],
        }),
        zIndexOffset: 1000 + index,
      });
      marker.bindPopup(featurePopupHtml(feature, selectedVesselId, index));
      marker.addTo(group);
    });

    const bounds = group.getBounds();
    const fitKey = `${selectedVesselId}:${featureSignature}`;
    if (bounds.isValid() && lastFitKeyRef.current !== fitKey) {
      map.fitBounds(bounds, { padding: [34, 34], maxZoom: 13 });
      lastFitKeyRef.current = fitKey;
    }

    setTimeout(() => map.invalidateSize(), 120);
  }, [featureSignature, selectedVesselId]);

  return (
    <div className="map-shell">
      <div ref={mapRef} className="map-panel" />
      {eventFeatures.length > 0 ? (
        <div className="map-event-list" aria-label="Mapped events">
          {eventFeatures.map((feature, index) => (
            <div className="map-event-chip" key={eventIdentity(feature, index)}>
              <span className={`map-event-number event-marker-${severityClass(feature.properties?.severity)}`}>{index + 1}</span>
              <span>{eventLabel(feature)}</span>
            </div>
          ))}
        </div>
      ) : null}
      {features.length === 0 ? <div className="map-empty">No map features for the selected vessel.</div> : null}
    </div>
  );
}

function MessageBar({ message, error }: { message: string; error: string }) {
  if (!message && !error) {
    return null;
  }
  return (
    <div className={error ? "message-bar error" : "message-bar"}>
      {error ? <AlertTriangle aria-hidden="true" size={16} /> : <Download aria-hidden="true" size={16} />}
      <span>{error || message}</span>
    </div>
  );
}

function isRenderableFeature(feature: GeoJsonFeature): boolean {
  return ["LineString", "Point", "MultiLineString", "MultiPoint", "Polygon", "MultiPolygon"].includes(
    feature.geometry?.type || "",
  );
}

function isEventFeature(feature: GeoJsonFeature): boolean {
  return feature.properties?.feature_type === "analysis_event";
}

function featureSetSignature(features: GeoJsonFeature[]): string {
  return JSON.stringify(
    features.map((feature) => ({
      geometry: feature.geometry,
      event_id: feature.properties?.event_id || null,
      event_type: feature.properties?.event_type || null,
      feature_type: feature.properties?.feature_type || null,
      severity: feature.properties?.severity || null,
      vessel_id: feature.properties?.vessel_id || null,
    })),
  );
}

function eventIdentity(feature: GeoJsonFeature, fallbackIndex: number): string {
  return String(feature.properties?.event_id || `${feature.properties?.event_type || "event"}-${fallbackIndex}`);
}

function eventLabel(feature: GeoJsonFeature): string {
  return titleCase(String(feature.properties?.event_type || "event").replaceAll("_", " ").toLowerCase());
}

function eventDashArray(index?: number): string {
  const patterns = ["7 6", "2 8", "11 5", "4 4", "1 7", "13 4"];
  return patterns[(index || 0) % patterns.length];
}

function eventFeatureLatLng(feature: GeoJsonFeature): L.LatLngExpression | null {
  const geometryType = feature.geometry?.type;
  const coordinates = feature.geometry?.coordinates;

  if (geometryType === "Point") {
    return coordinateToLatLng(coordinates);
  }

  if (geometryType === "LineString") {
    return lineMidpointToLatLng(coordinates);
  }

  if (geometryType === "MultiPoint" && Array.isArray(coordinates)) {
    return coordinateToLatLng(coordinates[0]);
  }

  if (geometryType === "MultiLineString" && Array.isArray(coordinates)) {
    return lineMidpointToLatLng(coordinates[0]);
  }

  if ((geometryType === "Polygon" || geometryType === "MultiPolygon") && Array.isArray(coordinates)) {
    const ring = geometryType === "Polygon" ? coordinates[0] : coordinates[0]?.[0];
    return lineMidpointToLatLng(ring);
  }

  return null;
}

function lineMidpointToLatLng(coordinates: unknown): L.LatLngExpression | null {
  if (!Array.isArray(coordinates) || coordinates.length === 0) {
    return null;
  }

  const first = coordinateToLatLng(coordinates[0]);
  const last = coordinateToLatLng(coordinates[coordinates.length - 1]);
  if (!first || !last) {
    return first || last;
  }

  return [(first[0] + last[0]) / 2, (first[1] + last[1]) / 2];
}

function coordinateToLatLng(coordinate: unknown): [number, number] | null {
  if (!Array.isArray(coordinate) || coordinate.length < 2) {
    return null;
  }

  const longitude = Number(coordinate[0]);
  const latitude = Number(coordinate[1]);
  if (!Number.isFinite(latitude) || !Number.isFinite(longitude)) {
    return null;
  }

  return [latitude, longitude];
}

function featurePopupHtml(feature: GeoJsonFeature, selectedVesselId: string, eventIndex?: number): string {
  const props = feature.properties || {};
  const title = eventIndex === undefined ? props.feature_type || "feature" : `Event ${eventIndex + 1}`;
  const subtitle = props.event_type || props.risk_band || "";
  const message = props.message ? `<br>${escapeHtml(String(props.message))}` : "";
  return (
    `<strong>${escapeHtml(String(props.vessel_id || selectedVesselId || "Vessel"))}</strong><br>` +
    `${escapeHtml(String(title))}<br>` +
    `${escapeHtml(String(subtitle))}` +
    message
  );
}

function StatusBadge({ status }: { status: RunState }) {
  return <span className={`status-badge status-${status}`}>{titleCase(status)}</span>;
}

function RiskBadge({ band }: { band?: string }) {
  const label = band || "-";
  return <span className={`risk-badge risk-${String(label).toLowerCase()}`}>{label}</span>;
}

function hasProtectedAreaActivity(vessel: Vessel): boolean {
  const summary = vessel.protected_area_summary;
  if (!summary) {
    return false;
  }
  return Number(summary.total_time_inside_hours || 0) > 0 || Number(summary.total_time_near_hours || 0) > 0;
}

function vesselTitle(vessel: Vessel): string {
  return vessel.vessel_name ? `${vessel.vessel_name} (${vessel.vessel_id})` : vessel.vessel_id;
}

function vesselTypeLabel(vessel: Vessel): string {
  return vessel.vessel_type?.trim() || "-";
}

function profileName(status: RunStatusResponse | null): string {
  const inputs = asRecord(status?.inputs);
  const profile = asRecord(inputs?.scoring_profile);
  const config = asRecord(inputs?.config_file);
  const name = profile?.name || config?.profile_name || profile?.id || config?.profile_id;
  if (typeof name === "string" && name) {
    return name;
  }
  const filename = config?.filename;
  if (typeof filename === "string" && filename === "default_config.json") {
    return "Default";
  }
  return "-";
}

function configHash(status: RunStatusResponse | null): string {
  const metadata = asRecord(status?.run_metadata);
  const hash = metadata?.config_hash;
  return typeof hash === "string" && hash ? hash : "-";
}

function modelVersion(status: RunStatusResponse | null): string {
  const metadata = asRecord(status?.run_metadata);
  const version = metadata?.model_version;
  return typeof version === "string" && version ? version : "-";
}

function aisInputHash(status: RunStatusResponse | null): string {
  const metadata = asRecord(status?.run_metadata);
  const hash = metadata?.ais_input_hash;
  return typeof hash === "string" && hash ? hash : "-";
}

function asRecord(value: unknown): Record<string, unknown> | null {
  if (!value || typeof value !== "object" || Array.isArray(value)) {
    return null;
  }
  return value as Record<string, unknown>;
}

function formatEventWindow(event: { start_time?: string; end_time?: string }) {
  if (!event.start_time && !event.end_time) {
    return "";
  }
  if (event.start_time === event.end_time || !event.end_time) {
    return event.start_time || "";
  }
  return `${event.start_time} to ${event.end_time}`;
}

function formatRisk(score?: number | null, band?: string | null) {
  if (score === null || score === undefined) {
    return band || "-";
  }
  return `${formatNumber(score, 1)}${band ? ` ${band}` : ""}`;
}

function formatNumber(value?: number | null, digits = 2) {
  if (value === null || value === undefined || Number.isNaN(Number(value))) {
    return "-";
  }
  return Number(value).toFixed(digits);
}

function formatValue(value: unknown) {
  if (value === null || value === undefined || value === "") {
    return "-";
  }
  return String(value);
}

function formatDate(value?: string | null) {
  if (!value) {
    return "-";
  }
  const date = new Date(value);
  if (Number.isNaN(date.getTime())) {
    return value;
  }
  return date.toLocaleString();
}

function formatClock(value: string) {
  const date = new Date(value);
  if (Number.isNaN(date.getTime())) {
    return value;
  }
  return date.toLocaleTimeString([], { hour: "2-digit", minute: "2-digit", second: "2-digit" });
}

function formatKm(value?: number) {
  return value === undefined ? "-" : `${formatNumber(value, 2)} km`;
}

function formatHours(value?: number) {
  return value === undefined ? "-" : `${formatNumber(value, 2)} h`;
}

function titleCase(value: string) {
  return value === "all" ? "All" : value.slice(0, 1).toUpperCase() + value.slice(1);
}

function riskColor(riskBand: string) {
  switch (riskBand.toLowerCase()) {
    case "critical":
      return "#8e2430";
    case "high":
      return "#b84a26";
    case "medium":
      return "#a17100";
    default:
      return "#247750";
  }
}

function severityColor(severity: string) {
  switch (severity.toLowerCase()) {
    case "critical":
      return "#8e2430";
    case "high":
      return "#b84a26";
    case "medium":
      return "#a17100";
    case "low":
      return "#247750";
    default:
      return "#526171";
  }
}

function severityClass(severity?: string) {
  const normalized = String(severity || "").toLowerCase();
  return ["low", "medium", "high", "critical"].includes(normalized) ? normalized : "unknown";
}

function escapeHtml(value: string) {
  return value
    .replaceAll("&", "&amp;")
    .replaceAll("<", "&lt;")
    .replaceAll(">", "&gt;")
    .replaceAll('"', "&quot;")
    .replaceAll("'", "&#039;");
}

function errorMessage(caught: unknown) {
  return caught instanceof Error ? caught.message : "Unexpected error";
}

export default App;
