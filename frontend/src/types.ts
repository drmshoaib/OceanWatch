export type RunState = "queued" | "running" | "completed" | "failed";

export type RunLinks = {
  status: string;
  vessels: string;
  report: string;
};

export type RunHistoryItem = {
  run_id: string;
  status: RunState;
  created_at: string;
  updated_at: string;
  vessel_count: number | null;
  warning_count: number | null;
  event_count: number | null;
  highest_risk_score: number | null;
  highest_risk_band: string | null;
  error: string | null;
  links: RunLinks;
};

export type RunHistoryResponse = {
  runs: RunHistoryItem[];
  total_count: number;
};

export type ScoringProfile = {
  id: string;
  name: string;
  description: string;
  version: string;
  source: string;
  filename: string;
};

export type ScoringProfilesResponse = {
  profiles: ScoringProfile[];
  default_profile_id: string;
};

export type RunStatusResponse = {
  run_id: string;
  status: RunState;
  created_at: string;
  updated_at: string;
  inputs: Record<string, unknown>;
  outputs: Record<string, unknown>;
  engine: Record<string, unknown>;
  summary: RunSummary | null;
  warnings: AnalysisWarning[];
  run_metadata: Record<string, unknown> | null;
  error: string | null;
};

export type RunSummary = {
  event_count?: number;
  high_or_critical_vessel_count?: number;
  highest_risk_band?: string;
  highest_risk_score?: number;
  protected_area_count?: number;
  vessel_count?: number;
  warning_count?: number;
};

export type AnalysisWarning = {
  code?: string | null;
  severity?: string | null;
  row_number?: number | null;
  vessel_id?: string | null;
  message?: string | null;
};

export type Vessel = {
  vessel_id: string;
  mmsi?: string | null;
  imo?: string | null;
  vessel_name?: string | null;
  vessel_type?: string | null;
  flag_state?: string | null;
  heading_deg?: number | null;
  destination?: string | null;
  navigational_status?: string | null;
  risk_score?: number;
  risk_band?: string;
  event_count?: number;
  event_ids?: string[];
  point_count?: number;
  total_distance_km?: number;
  max_gap_hours?: number;
  ais_gap_count?: number;
  low_speed_fraction?: number;
  turning_fraction?: number;
  risk_components?: Record<string, number>;
  risk_explanation?: string[];
  protected_area_summary?: {
    total_time_inside_hours?: number;
    total_time_near_hours?: number;
    visits?: Array<{
      area_name?: string;
      entered?: boolean;
      geometry_type?: string;
      points_inside?: number;
      points_near?: number;
      time_inside_hours?: number;
      time_near_hours?: number;
    }>;
  };
  [key: string]: unknown;
};

export type VesselListResponse = {
  run_id: string;
  vessel_count: number;
  vessels: Vessel[];
};

export type AnalysisEvent = {
  event_id?: string;
  event_type?: string;
  severity?: string;
  vessel_id?: string;
  start_time?: string;
  end_time?: string;
  message?: string;
  area_name?: string | null;
  area_geometry_type?: string | null;
  [key: string]: unknown;
};

export type GeoJsonFeature = {
  type: "Feature";
  geometry: {
    type: string;
    coordinates: unknown;
  };
  properties?: {
    feature_type?: string;
    vessel_id?: string;
    event_id?: string;
    risk_score?: number;
    risk_band?: string;
    severity?: string;
    event_type?: string;
    message?: string;
    [key: string]: unknown;
  };
};

export type VesselDetailResponse = {
  run_id: string;
  vessel: Vessel;
  events: AnalysisEvent[];
  geojson_features: GeoJsonFeature[];
};

export type HealthResponse = {
  status: string;
  engine_available: boolean;
};
