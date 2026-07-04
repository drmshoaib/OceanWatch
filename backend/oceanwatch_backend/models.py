from __future__ import annotations

from typing import Any, Literal

from pydantic import BaseModel, Field


RunState = Literal["queued", "running", "completed", "failed"]


class RunLinks(BaseModel):
    status: str
    vessels: str
    report: str


class RunCreatedResponse(BaseModel):
    run_id: str
    status: RunState
    links: RunLinks


class RunHistoryItem(BaseModel):
    run_id: str
    status: RunState
    created_at: str
    updated_at: str
    vessel_count: int | None = None
    warning_count: int | None = None
    event_count: int | None = None
    highest_risk_score: float | None = None
    highest_risk_band: str | None = None
    error: str | None = None
    links: RunLinks


class RunHistoryResponse(BaseModel):
    runs: list[RunHistoryItem]
    total_count: int


class ScoringProfileItem(BaseModel):
    id: str
    name: str
    description: str
    version: str
    source: str
    filename: str


class ScoringProfilesResponse(BaseModel):
    profiles: list[ScoringProfileItem]
    default_profile_id: str


class RunStatusResponse(BaseModel):
    run_id: str
    status: RunState
    created_at: str
    updated_at: str
    inputs: dict[str, Any] = Field(default_factory=dict)
    outputs: dict[str, Any] = Field(default_factory=dict)
    engine: dict[str, Any] = Field(default_factory=dict)
    summary: dict[str, Any] | None = None
    warnings: list[dict[str, Any]] = Field(default_factory=list)
    run_metadata: dict[str, Any] | None = None
    error: str | None = None


class VesselListResponse(BaseModel):
    run_id: str
    vessel_count: int
    vessels: list[dict[str, Any]]


class VesselDetailResponse(BaseModel):
    run_id: str
    vessel: dict[str, Any]
    events: list[dict[str, Any]] = Field(default_factory=list)
    geojson_features: list[dict[str, Any]] = Field(default_factory=list)
