import { FormEvent, useEffect, useMemo, useRef, useState } from "react";
import L from "leaflet";
import {
  AlertTriangle,
  Download,
  FileJson,
  FileText,
  MapPinned,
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
  reportUrl,
} from "./api";
import type {
  GeoJsonFeature,
  HealthResponse,
  RunHistoryItem,
  RunState,
  RunStatusResponse,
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
  const [uploading, setUploading] = useState(false);
  const [refreshing, setRefreshing] = useState(false);
  const [message, setMessage] = useState<string>("");
  const [error, setError] = useState<string>("");

  const aisInputRef = useRef<HTMLInputElement>(null);
  const protectedInputRef = useRef<HTMLInputElement>(null);
  const configInputRef = useRef<HTMLInputElement>(null);
  const runIdInputRef = useRef<HTMLInputElement>(null);

  async function refreshRuns(nextFilter = statusFilter, preferRunId = selectedRunId) {
    setRefreshing(true);
    setError("");
    try {
      const [healthResponse, historyResponse] = await Promise.all([
        getHealth().catch(() => null),
        listRuns(nextFilter),
      ]);
      setHealth(healthResponse);
      setRuns(historyResponse.runs);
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
      setRefreshing(false);
    }
  }

  useEffect(() => {
    void refreshRuns(statusFilter, selectedRunId);
  }, [statusFilter]);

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
  }, [selectedRunId, riskBand, minScore, runStatus?.status]);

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
  }, [selectedRunId, selectedVesselId, runStatus?.status]);

  const filteredVessels = useMemo(() => {
    return vessels.filter((vessel) => {
      if (protectedOnly && !hasProtectedAreaActivity(vessel)) {
        return false;
      }
      if (aisGapOnly && Number(vessel.ais_gap_count || 0) <= 0 && Number(vessel.max_gap_hours || 0) <= 0) {
        return false;
      }
      return true;
    });
  }, [vessels, protectedOnly, aisGapOnly]);

  async function handleUpload(event: FormEvent<HTMLFormElement>) {
    event.preventDefault();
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
      });
      setMessage(`Run ${response.run_id} queued.`);
      event.currentTarget.reset();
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
          <MessageBar message={message} error={error} />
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
              <td colSpan={8}>No vessels match the current filters.</td>
            </tr>
          ) : (
            vessels.map((vessel) => (
              <tr
                key={vessel.vessel_id}
                className={vessel.vessel_id === selectedVesselId ? "selected-row" : ""}
                onClick={() => onSelect(vessel.vessel_id)}
              >
                <td className="strong-cell">{vessel.vessel_id}</td>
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
          <strong>{vessel.vessel_id}</strong>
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

  useEffect(() => {
    if (!mapRef.current) {
      return;
    }
    mapRef.current.innerHTML = "";

    const map = L.map(mapRef.current, {
      scrollWheelZoom: true,
      attributionControl: true,
    });

    L.tileLayer("https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png", {
      attribution: "&copy; OpenStreetMap contributors",
      maxZoom: 18,
    }).addTo(map);

    const renderable = features.filter((feature) => {
      return feature.geometry?.type === "LineString" || feature.geometry?.type === "Point";
    });

    if (renderable.length === 0) {
      map.setView([51.5, 1.4], 8);
      return () => {
        map.remove();
      };
    }

    const group = L.featureGroup().addTo(map);
    L.geoJSON(
      { type: "FeatureCollection", features: renderable } as GeoJSON.FeatureCollection,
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
          const color = featureType === "analysis_event" ? severityColor(String(props.severity || "")) : riskColor(String(props.risk_band || ""));
          return {
            color,
            dashArray: featureType === "analysis_event" ? "7 6" : undefined,
            lineCap: "round",
            lineJoin: "round",
            opacity: 0.95,
            weight: featureType === "analysis_event" ? 5 : 6,
          };
        },
        onEachFeature: (feature, layer) => {
          const props = feature.properties || {};
          layer.bindPopup(
            `<strong>${escapeHtml(String(props.vessel_id || selectedVesselId || "Vessel"))}</strong><br>` +
              `${escapeHtml(String(props.feature_type || "feature"))}<br>` +
              `${escapeHtml(String(props.event_type || props.risk_band || ""))}`,
          );
        },
      },
    ).addTo(group);

    const bounds = group.getBounds();
    if (bounds.isValid()) {
      map.fitBounds(bounds, { padding: [34, 34], maxZoom: 13 });
    }

    setTimeout(() => map.invalidateSize(), 120);
    return () => {
      map.remove();
    };
  }, [features, selectedVesselId]);

  return (
    <div className="map-shell">
      <div ref={mapRef} className="map-panel" />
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
