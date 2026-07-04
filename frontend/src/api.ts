import type {
  HealthResponse,
  RunHistoryResponse,
  RunState,
  RunStatusResponse,
  ScoringProfilesResponse,
  VesselDetailResponse,
  VesselListResponse,
} from "./types";

const API_BASE = (import.meta.env.VITE_OCEANWATCH_API_BASE || "http://127.0.0.1:8000").replace(/\/$/, "");

type VesselQuery = {
  riskBand?: string;
  minScore?: number;
};

async function requestJson<T>(path: string, init?: RequestInit): Promise<T> {
  const response = await fetch(`${API_BASE}${path}`, {
    cache: "no-store",
    ...init,
  });

  if (!response.ok) {
    const detail = await response
      .json()
      .then((payload) => payload.detail)
      .catch(() => response.statusText);
    throw new Error(typeof detail === "string" ? detail : response.statusText);
  }

  return response.json() as Promise<T>;
}

export function apiBase(): string {
  return API_BASE;
}

export function reportUrl(runId: string, format: "csv" | "markdown" | "json" | "geojson"): string {
  return `${API_BASE}/analysis-runs/${encodeURIComponent(runId)}/report?format=${format}`;
}

export function getHealth(): Promise<HealthResponse> {
  return requestJson<HealthResponse>("/health");
}

export function listRuns(status?: RunState | "all"): Promise<RunHistoryResponse> {
  const query = status && status !== "all" ? `?status=${encodeURIComponent(status)}` : "";
  return requestJson<RunHistoryResponse>(`/analysis-runs${query}`);
}

export function listScoringProfiles(): Promise<ScoringProfilesResponse> {
  return requestJson<ScoringProfilesResponse>("/scoring-profiles");
}

export function getRun(runId: string): Promise<RunStatusResponse> {
  return requestJson<RunStatusResponse>(`/analysis-runs/${encodeURIComponent(runId)}`);
}

export function getVessels(runId: string, query: VesselQuery): Promise<VesselListResponse> {
  const params = new URLSearchParams();
  if (query.riskBand && query.riskBand !== "all") {
    params.set("risk_band", query.riskBand);
  }
  if (query.minScore !== undefined && query.minScore > 0) {
    params.set("min_score", String(query.minScore));
  }
  const suffix = params.size > 0 ? `?${params.toString()}` : "";
  return requestJson<VesselListResponse>(`/analysis-runs/${encodeURIComponent(runId)}/vessels${suffix}`);
}

export function getVesselDetail(runId: string, vesselId: string): Promise<VesselDetailResponse> {
  return requestJson<VesselDetailResponse>(
    `/analysis-runs/${encodeURIComponent(runId)}/vessels/${encodeURIComponent(vesselId)}`,
  );
}

export async function createRun(input: {
  runId?: string;
  aisFile: File;
  protectedAreasFile?: File | null;
  configFile?: File | null;
  scoringProfile?: string;
}) {
  const data = new FormData();
  data.append("ais_file", input.aisFile);
  if (input.protectedAreasFile) {
    data.append("protected_areas_file", input.protectedAreasFile);
  }
  if (input.configFile) {
    data.append("config_file", input.configFile);
  }
  if (input.scoringProfile) {
    data.append("scoring_profile", input.scoringProfile);
  }
  if (input.runId?.trim()) {
    data.append("run_id", input.runId.trim());
  }

  return requestJson<{ run_id: string; status: string }>("/analysis-runs", {
    method: "POST",
    body: data,
  });
}
