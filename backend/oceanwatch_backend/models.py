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
