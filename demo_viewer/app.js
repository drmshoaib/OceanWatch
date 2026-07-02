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
      showMapMessage("GeoJSON tracks were not found. Generate Phase 1 outputs first to enable the map.");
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

  renderMetadata(metadata);
  renderSummary(summary, vessels, warnings);
  renderVessels(vessels);
  renderWarnings(warnings);
}

function renderMetadata(metadata) {
  const fields = [
    ["run_id", metadata.run_id],
    ["generated_at", metadata.generated_at],
    ["software_version", metadata.software_version],
    ["AIS input", metadata.ais_input_file],
    ["config file", metadata.config_file],
    ["vessel count", metadata.vessel_count],
    ["warning count", metadata.warning_count],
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

function renderSummary(summary, vessels, warnings) {
  setText("summary-vessel-count", summary.vessel_count ?? vessels.length);
  setText("summary-warning-count", summary.warning_count ?? warnings.length);
  setText("summary-highest-risk-score", formatNumber(summary.highest_risk_score, 1));
  setText("summary-highest-risk-band", summary.highest_risk_band);
  setText("summary-high-critical-count", summary.high_or_critical_vessel_count);
}

function renderVessels(vessels) {
  const sorted = [...vessels].sort((a, b) => Number(b.risk_score || 0) - Number(a.risk_score || 0));
  const body = document.getElementById("vessel-table-body");
  body.innerHTML = "";

  if (sorted.length === 0) {
    body.appendChild(emptyRow(8, "No vessels found in the report."));
    return;
  }

  sorted.forEach((vessel) => {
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
  const trackFeatures = (geojson.features || []).filter((feature) => {
    return feature?.properties?.feature_type === "vessel_track" && feature?.geometry?.type === "LineString";
  });

  if (trackFeatures.length === 0) {
    showMapMessage("No vessel_track LineString features were found in reports/tracks.geojson.");
    return;
  }

  if (!window.L) {
    showMapMessage("Map requires internet access for the Leaflet CDN. Report tables are still available.");
    return;
  }

  const map = L.map("map", {
    scrollWheelZoom: true,
  });

  L.tileLayer("https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png", {
    attribution: "&copy; OpenStreetMap contributors",
    maxZoom: 18,
  }).addTo(map);

  const layer = L.geoJSON(
    { type: "FeatureCollection", features: trackFeatures },
    {
      style: (feature) => ({
        color: riskColor(feature.properties?.risk_band),
        opacity: 0.92,
        weight: 4,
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
  ).addTo(map);

  map.fitBounds(layer.getBounds(), { padding: [24, 24] });
}

function showMissingReports() {
  const panel = document.getElementById("status-panel");
  const template = document.getElementById("missing-reports-template");
  panel.innerHTML = "";
  panel.appendChild(template.content.cloneNode(true));
  panel.hidden = false;
}

function clearReportPlaceholders() {
  renderMetadata({});
  renderSummary({}, [], []);
  renderVessels([]);
  renderWarnings([]);
  showMapMessage("No reports found. Generate Phase 1 outputs first.");
}

function showMapMessage(message) {
  const map = document.getElementById("map");
  const mapMessage = document.getElementById("map-message");
  map.classList.add("is-hidden");
  mapMessage.textContent = message;
  mapMessage.hidden = false;
}

function setText(id, value) {
  document.getElementById(id).textContent = formatValue(value);
}

function cell(value) {
  const td = document.createElement("td");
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

function emptyRow(colspan, message) {
  const row = document.createElement("tr");
  const td = document.createElement("td");
  td.colSpan = colspan;
  td.textContent = message;
  row.appendChild(td);
  return row;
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

function escapeHtml(value) {
  return String(value)
    .replaceAll("&", "&amp;")
    .replaceAll("<", "&lt;")
    .replaceAll(">", "&gt;")
    .replaceAll('"', "&quot;")
    .replaceAll("'", "&#039;");
}
