const REPORT_JSON_PATH = "../reports/risk_report.json";
const TRACKS_GEOJSON_PATH = "../reports/tracks.geojson";

document.addEventListener("DOMContentLoaded", () => {
  loadViewer();
});

async function loadViewer() {
  try {
    const report = await fetchJson(REPORT_JSON_PATH);
    renderReport(report);

    try {
      const geojson = await fetchJson(TRACKS_GEOJSON_PATH);
      renderMap(geojson);
    } catch (error) {
      showMapMessage("GeoJSON tracks were not found. Generate Phase 3 outputs first to enable the map.");
    }
  } catch (error) {
    showMissingReports();
    clearReportPlaceholders();
  }
}

async function fetchJson(path) {
  const response = await fetch(path, { cache: "no-store" });
  if (!response.ok) {
    throw new Error(`Failed to load ${path}: ${response.status}`);
  }
  return response.json();
}

function renderReport(report) {
  const metadata = report.run_metadata || {};
  const summary = report.summary || {};
  const vessels = Array.isArray(report.vessels) ? report.vessels : [];
  const warnings = Array.isArray(report.warnings) ? report.warnings : [];
  const events = Array.isArray(report.events) ? report.events : [];

  renderMetadata(metadata, summary, events);
  renderSummary(summary, vessels, warnings, events);
  renderVessels(vessels);
  renderEvents(events);
  renderWarnings(warnings);
}

function renderMetadata(metadata, summary = {}, events = []) {
  const fields = [
    ["run_id", metadata.run_id],
    ["generated_at", metadata.generated_at],
    ["software_version", metadata.software_version],
    ["AIS input", metadata.ais_input_file],
    ["config file", metadata.config_file],
    ["vessel count", metadata.vessel_count],
    ["warning count", metadata.warning_count],
    ["event count", summary.event_count ?? events.length],
  ];

  const grid = document.getElementById("metadata-grid");
  grid.innerHTML = "";

  fields.forEach(([label, value]) => {
    const item = document.createElement("div");
    const dt = document.createElement("dt");
    const dd = document.createElement("dd");
    dt.textContent = label;
    dd.textContent = formatValue(value);
    item.append(dt, dd);
    grid.appendChild(item);
  });
}

function renderSummary(summary, vessels, warnings, events) {
  setText("summary-vessel-count", summary.vessel_count ?? vessels.length);
  setText("summary-warning-count", summary.warning_count ?? warnings.length);
  setText("summary-event-count", summary.event_count ?? events.length);
  setText("summary-highest-risk-score", formatNumber(summary.highest_risk_score, 1));
  setText("summary-highest-risk-band", summary.highest_risk_band);
  setText("summary-high-critical-count", summary.high_or_critical_vessel_count);
}

function renderVessels(vessels) {
  const sorted = [...vessels].sort((a, b) => Number(b.risk_score || 0) - Number(a.risk_score || 0));
  const body = document.getElementById("vessel-table-body");
  body.innerHTML = "";

  if (sorted.length === 0) {
    body.appendChild(emptyRow(10, "No vessels found in the report."));
    return;
  }

  sorted.forEach((vessel) => {
    const eventIds = compactEventIds(vessel);
    const row = document.createElement("tr");
    row.append(
      cell(vessel.vessel_id),
      cell(formatNumber(vessel.risk_score, 1)),
      cellWithBand(vessel.risk_band),
      cell(vessel.point_count),
      cell(formatNumber(vessel.total_distance_km, 3)),
      cell(formatNumber(vessel.max_gap_hours, 3)),
      cell(formatNumber(vessel.low_speed_fraction, 3)),
      cell(formatNumber(vessel.turning_fraction, 3)),
      cell(formatEventCount(vessel)),
      cell(eventIds.label, "event-ids", eventIds.title),
    );
    body.appendChild(row);
  });
}

function renderEvents(events) {
  const body = document.getElementById("events-table-body");
  body.innerHTML = "";

  if (events.length === 0) {
    body.appendChild(emptyRow(6, "No event-level evidence was detected in this report."));
    return;
  }

  events.forEach((event) => {
    const row = document.createElement("tr");
    row.append(
      cellWithSeverity(event.severity),
      cell(event.event_type),
      cell(event.vessel_id),
      cell(formatTimeWindow(event), "time-window"),
      cell(formatEventArea(event), "event-area"),
      cell(event.message, "event-message"),
    );
    body.appendChild(row);
  });
}

function renderWarnings(warnings) {
  const body = document.getElementById("warnings-table-body");
  body.innerHTML = "";

  if (warnings.length === 0) {
    body.appendChild(emptyRow(5, "No structured warnings were reported."));
    return;
  }

  warnings.forEach((warning) => {
    const row = document.createElement("tr");
    row.append(
      cell(warning.code),
      cell(warning.severity),
      cell(warning.row_number),
      cell(warning.vessel_id),
      cell(warning.message),
    );
    body.appendChild(row);
  });
}

function renderMap(geojson) {
  // L.geoJSON converts GeoJSON [longitude, latitude] coordinates for Leaflet.
  const trackFeatures = (geojson.features || []).filter((feature) => {
    return feature?.properties?.feature_type === "vessel_track" && feature?.geometry?.type === "LineString";
  });
  const eventFeatures = (geojson.features || []).filter((feature) => {
    return feature?.properties?.feature_type === "analysis_event" && isRenderableEventGeometry(feature);
  });
  const allRenderableFeatures = [...trackFeatures, ...eventFeatures];

  if (allRenderableFeatures.length === 0) {
    showMapMessage("No vessel_track or analysis_event features were found in reports/tracks.geojson.");
    return;
  }

  if (!window.L) {
    showMapMessage("Map requires internet access for the Leaflet CDN. Report tables are still available.");
    return;
  }

  const map = L.map("map", {
    scrollWheelZoom: true,
  });
  invalidateMapSize(map);

  const mapStatus = createMapStatus();
  const tileLayer = L.tileLayer("https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png", {
    attribution: "&copy; OpenStreetMap contributors",
    maxZoom: 18,
  });
  tileLayer.on("loading", () => {
    mapStatus.set("tiles", "Map tiles are loading...");
  });
  tileLayer.on("load", () => {
    mapStatus.clear("tiles");
  });
  tileLayer.on("tileerror", () => {
    mapStatus.set("tiles", "Some map tiles failed to load. Refresh or check network access.");
  });
  tileLayer.addTo(map);

  const renderedLayers = L.featureGroup().addTo(map);

  if (trackFeatures.length > 0) {
    L.geoJSON(
      { type: "FeatureCollection", features: trackFeatures },
      {
        style: (feature) => ({
          color: riskColor(feature.properties?.risk_band),
          lineCap: "round",
          lineJoin: "round",
          opacity: 0.98,
          weight: 5,
        }),
        onEachFeature: (feature, leafletLayer) => {
          const properties = feature.properties || {};
          leafletLayer.bindPopup(
            `<strong>${escapeHtml(properties.vessel_id || "Unknown vessel")}</strong><br>` +
              `Risk score: ${escapeHtml(formatNumber(properties.risk_score, 1))}<br>` +
              `Risk band: ${escapeHtml(properties.risk_band || "-")}`,
          );
        },
      },
    ).addTo(renderedLayers);
  }

  if (eventFeatures.length > 0) {
    L.geoJSON(
      { type: "FeatureCollection", features: eventFeatures },
      {
        pointToLayer: (feature, latlng) => {
          const color = severityColor(feature.properties?.severity);
          return L.circleMarker(latlng, {
            className: `event-marker event-marker-${severityClassName(feature.properties?.severity)}`,
            color,
            fillColor: color,
            fillOpacity: 0.9,
            opacity: 1,
            radius: 9,
            weight: 3,
          });
        },
        style: (feature) => {
          const color = severityColor(feature.properties?.severity);
          return {
            className: `event-line event-line-${severityClassName(feature.properties?.severity)}`,
            color,
            dashArray: "7 6",
            lineCap: "round",
            lineJoin: "round",
            opacity: 0.95,
            weight: 5,
          };
        },
        onEachFeature: (feature, leafletLayer) => {
          leafletLayer.bindPopup(eventPopupHtml(feature.properties || {}));
        },
      },
    ).addTo(renderedLayers);
  } else {
    mapStatus.set("events", "No analysis_event features were found in reports/tracks.geojson. Vessel tracks are still shown.");
  }

  if (trackFeatures.length === 0) {
    mapStatus.set("tracks", "No vessel_track LineString features were found. Fitting the map to analysis_event features.");
  }

  map.fitBounds(renderedLayers.getBounds(), {
    maxZoom: 13,
    padding: [44, 44],
  });
  invalidateMapSize(map);
}

function isRenderableEventGeometry(feature) {
  const geometryType = feature?.geometry?.type;
  return geometryType === "Point" || geometryType === "LineString";
}

function eventPopupHtml(properties) {
  const timeWindow = formatTimeWindow(properties);
  const area = formatEventArea(properties);
  const areaLine = area === "-" ? "" : `<br>Area: ${escapeHtml(area)}`;
  return (
    `<strong>${escapeHtml(properties.event_type || "Analysis event")}</strong><br>` +
    `Severity: ${escapeHtml(properties.severity || "-")}<br>` +
    `Vessel: ${escapeHtml(properties.vessel_id || "-")}<br>` +
    `Time: ${escapeHtml(timeWindow || "-")}` +
    areaLine +
    `<br>${escapeHtml(properties.message || "")}`
  );
}

function createMapStatus() {
  const notes = new Map();
  const render = () => {
    const mapMessage = document.getElementById("map-message");
    const messages = [...notes.values()];
    mapMessage.textContent = messages.join(" ");
    mapMessage.hidden = messages.length === 0;
  };

  return {
    clear(key) {
      notes.delete(key);
      render();
    },
    set(key, message) {
      notes.set(key, message);
      render();
    },
  };
}

function invalidateMapSize(map) {
  map.invalidateSize();
  window.setTimeout(() => map.invalidateSize(), 120);
  window.setTimeout(() => map.invalidateSize(), 400);
}

function showMissingReports() {
  const panel = document.getElementById("status-panel");
  const template = document.getElementById("missing-reports-template");
  panel.innerHTML = "";
  panel.appendChild(template.content.cloneNode(true));
  panel.hidden = false;
}

function clearReportPlaceholders() {
  renderMetadata({}, {}, []);
  renderSummary({}, [], [], []);
  renderVessels([]);
  renderEvents([]);
  renderWarnings([]);
  showMapMessage("No reports found. Generate Phase 3 outputs first.");
}

function showMapMessage(message) {
  const map = document.getElementById("map");
  const legend = document.querySelector(".map-legend");
  const mapMessage = document.getElementById("map-message");
  map.classList.add("is-hidden");
  legend?.classList.add("is-hidden");
  mapMessage.textContent = message;
  mapMessage.hidden = false;
}

function setText(id, value) {
  document.getElementById(id).textContent = formatValue(value);
}

function cell(value, className = "", title = "") {
  const td = document.createElement("td");
  if (className) {
    td.className = className;
  }
  if (title) {
    td.title = title;
  }
  td.textContent = formatValue(value);
  return td;
}

function cellWithBand(value) {
  const td = document.createElement("td");
  const span = document.createElement("span");
  const band = String(value || "-");
  span.className = `band band-${band.toLowerCase()}`;
  span.textContent = band;
  td.appendChild(span);
  return td;
}

function cellWithSeverity(value) {
  const td = document.createElement("td");
  const span = document.createElement("span");
  const severity = String(value || "-");
  span.className = `severity severity-${severity.toLowerCase()}`;
  span.textContent = severity;
  td.appendChild(span);
  return td;
}

function emptyRow(colspan, message) {
  const row = document.createElement("tr");
  const td = document.createElement("td");
  td.colSpan = colspan;
  td.textContent = message;
  row.appendChild(td);
  return row;
}

function formatEventCount(vessel) {
  if (vessel.event_count !== null && vessel.event_count !== undefined) {
    return vessel.event_count;
  }
  if (Array.isArray(vessel.event_ids)) {
    return vessel.event_ids.length;
  }
  return "";
}

function compactEventIds(vessel) {
  if (!Array.isArray(vessel.event_ids) || vessel.event_ids.length === 0) {
    return { label: "", title: "" };
  }

  const fullIds = vessel.event_ids.join("\n");
  if (vessel.event_ids.length <= 2) {
    return {
      label: vessel.event_ids.map((eventId) => truncateText(eventId, 24)).join(", "),
      title: fullIds,
    };
  }

  return {
    label: `${vessel.event_ids.length} events`,
    title: fullIds,
  };
}

function truncateText(value, maxLength) {
  const text = String(value || "");
  if (text.length <= maxLength) {
    return text;
  }
  return `${text.slice(0, maxLength - 3)}...`;
}

function formatTimeWindow(event) {
  const startTime = event.start_time;
  const endTime = event.end_time;
  if (!startTime && !endTime) {
    return "";
  }
  if (!startTime || !endTime || startTime === endTime) {
    return startTime || endTime;
  }
  return `${startTime} to ${endTime}`;
}

function formatEventArea(event) {
  if (!event.area_name) {
    return "-";
  }
  if (event.area_geometry_type) {
    return `${event.area_name} (${event.area_geometry_type})`;
  }
  return event.area_name;
}

function formatValue(value) {
  if (value === null || value === undefined || value === "") {
    return "-";
  }
  return String(value);
}

function formatNumber(value, digits = 2) {
  if (value === null || value === undefined || value === "") {
    return "-";
  }
  const number = Number(value);
  if (!Number.isFinite(number)) {
    return String(value);
  }
  return number.toFixed(digits);
}

function riskColor(riskBand) {
  switch (String(riskBand || "").toLowerCase()) {
    case "critical":
      return "#8f1d2c";
    case "high":
      return "#b63d22";
    case "medium":
      return "#9a6a00";
    default:
      return "#247a4d";
  }
}

function severityColor(severity) {
  switch (String(severity || "").toLowerCase()) {
    case "critical":
      return "#8f1d2c";
    case "high":
      return "#b63d22";
    case "medium":
      return "#9a6a00";
    case "low":
      return "#247a4d";
    default:
      return "#5d6b78";
  }
}

function severityClassName(severity) {
  const normalized = String(severity || "").toLowerCase();
  if (["low", "medium", "high", "critical"].includes(normalized)) {
    return normalized;
  }
  return "unknown";
}

function escapeHtml(value) {
  return String(value)
    .replaceAll("&", "&amp;")
    .replaceAll("<", "&lt;")
    .replaceAll(">", "&gt;")
    .replaceAll('"', "&quot;")
    .replaceAll("'", "&#039;");
}
