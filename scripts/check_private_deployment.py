"""Exercise the private stack through its HTTPS gateway."""

from __future__ import annotations

import argparse
import base64
import json
import os
import ssl
import urllib.error
import urllib.request
from pathlib import Path
from urllib.parse import urlparse

from playwright.sync_api import expect, sync_playwright


ROOT = Path(__file__).resolve().parents[1]
BASE = "https://localhost:18443"
RUN_ID = "private-smoke-upload"


def gateway_get(path: str, *, authenticated: bool) -> tuple[int, bytes]:
    headers = {}
    if authenticated:
        password = os.environ["OCEANWATCH_SMOKE_PASSWORD"]
        token = base64.b64encode(f"pilot:{password}".encode()).decode()
        headers["Authorization"] = f"Basic {token}"
    request = urllib.request.Request(BASE + path, headers=headers)
    try:
        with urllib.request.urlopen(request, context=ssl._create_unverified_context(), timeout=20) as response:
            return response.status, response.read()
    except urllib.error.HTTPError as exc:
        return exc.code, exc.read()


def check(report_path: Path, *, after_restart: bool) -> None:
    for path in ("/", "/api/health", f"/api/analysis-runs/{RUN_ID}/report?format=markdown"):
        status, _ = gateway_get(path, authenticated=False)
        assert status == 401, (path, status)
    status, body = gateway_get("/api/health", authenticated=True)
    assert status == 200 and json.loads(body)["engine_available"] is True

    with sync_playwright() as playwright:
        browser = playwright.chromium.launch()
        context = browser.new_context(
            ignore_https_errors=True,
            http_credentials={"username": "pilot", "password": os.environ["OCEANWATCH_SMOKE_PASSWORD"]},
        )
        page = context.new_page()
        external_requests: list[str] = []
        page.on("request", lambda request: external_requests.append(request.url) if urlparse(request.url).hostname not in {"localhost", None} else None)
        page.goto(BASE + "/")
        expect(page.get_by_role("heading", name="Analyst Dashboard")).to_be_visible()
        upload = page.get_by_role("region", name="New Analysis Run")
        if not after_restart:
            upload.get_by_label("AIS CSV").set_input_files(ROOT / "demo_data" / "sample_ais.csv")
            upload.get_by_label("Protected Areas").set_input_files(ROOT / "demo_data" / "protected_areas.geojson")
            upload.get_by_label("Run ID").fill(RUN_ID)
            upload.get_by_role("button", name="Run Analysis").click()
            expect(upload.get_by_label("Run ID")).to_have_value("")

        history = page.get_by_role("region", name="Run History")
        row = history.get_by_role("row").filter(has_text=RUN_ID)
        expect(row.get_by_text("Completed", exact=True)).to_be_visible(timeout=120_000)
        vessel_status, vessel_body = gateway_get(f"/api/analysis-runs/{RUN_ID}/vessels", authenticated=True)
        assert vessel_status == 200, (vessel_status, vessel_body)
        assert json.loads(vessel_body)["vessel_count"] == 3, vessel_body
        row.get_by_role("cell", name=RUN_ID, exact=True).click()
        leaderboard = page.get_by_role("region", name="Risk Leaderboard")
        expect(leaderboard.get_by_role("row")).to_have_count(4, timeout=30_000)
        leaderboard.get_by_role("cell", name="Northern Trawl (FV-OCEAN-002)", exact=True).click()
        track_map = page.get_by_role("region", name="Track And Event Map")
        expect(track_map.locator(".leaflet-overlay-pane path").first).to_be_visible()
        expect(track_map.locator(".event-marker").first).to_be_visible()
        link = leaderboard.get_by_role("link", name="Markdown")
        expect(link).to_have_attribute("href", f"/api/analysis-runs/{RUN_ID}/report?format=markdown")
        with page.expect_download() as download:
            link.click()
        report = download.value.path().read_bytes()
        assert f"| Run ID | {RUN_ID} |".encode() in report
        if after_restart:
            assert report == report_path.read_bytes()
        else:
            report_path.write_bytes(report)
        assert external_requests == [], external_requests
        browser.close()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report", type=Path)
    parser.add_argument("--after-restart", action="store_true")
    arguments = parser.parse_args()
    check(arguments.report, after_restart=arguments.after_restart)
