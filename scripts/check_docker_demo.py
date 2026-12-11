"""Verify the synthetic demo and the persisted run through the React dashboard."""

import argparse
from pathlib import Path

from playwright.sync_api import Page, expect, sync_playwright


DEMO_DATA = Path(__file__).resolve().parents[1] / "demo_data"
RUN_ID = "docker-smoke-upload"
VESSEL_LABEL = "Northern Trawl (FV-OCEAN-002)"


def upload_sample(page: Page) -> None:
    upload = page.get_by_role("region", name="New Analysis Run")
    upload.get_by_label("AIS CSV").set_input_files(DEMO_DATA / "sample_ais.csv")
    upload.get_by_label("Protected Areas").set_input_files(DEMO_DATA / "protected_areas.geojson")
    upload.get_by_label("Scoring Profile").select_option("protected-area-monitoring")
    upload.get_by_label("Run ID").fill(RUN_ID)
    upload.get_by_role("button", name="Run Analysis").click()
    expect(upload.get_by_label("Run ID")).to_have_value("")


def review_sample(page: Page) -> bytes:
    history = page.get_by_role("region", name="Run History")
    uploaded_run = history.get_by_role("row").filter(has_text=RUN_ID)
    expect(uploaded_run.get_by_text("Completed", exact=True)).to_be_visible(timeout=90_000)
    uploaded_run.get_by_role("cell", name=RUN_ID, exact=True).click()

    leaderboard = page.get_by_role("region", name="Risk Leaderboard")
    report_link = leaderboard.get_by_role("link", name="Markdown")
    expect(report_link).to_have_attribute(
        "href", f"http://127.0.0.1:8000/analysis-runs/{RUN_ID}/report?format=markdown"
    )
    expect(leaderboard.get_by_role("row")).to_have_count(4)
    leaderboard.get_by_role("cell", name=VESSEL_LABEL, exact=True).click()

    detail = page.get_by_role("region", name="Vessel Detail")
    expect(detail.get_by_text(VESSEL_LABEL, exact=True)).to_be_visible()
    expect(detail.locator(".explanation-block li").first).to_be_visible()
    expect(detail.locator(".event-row").first).to_be_visible()
    track_map = page.get_by_role("region", name="Track And Event Map")
    expect(track_map.locator(".leaflet-overlay-pane path").first).to_be_visible()
    expect(track_map.locator(".event-marker").first).to_be_visible()
    print("The uploaded sample ranked three vessels and displayed event evidence on the map.")

    with page.expect_download() as downloaded:
        report_link.click()
    report = downloaded.value.path().read_bytes()
    assert b"# OceanWatchAI Risk Report" in report
    assert f"| Run ID | {RUN_ID} |".encode() in report
    assert b"## Event Evidence" in report
    return report


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report", type=Path, help="Reference download saved outside the stack")
    parser.add_argument("--after-restart", action="store_true", help="Check the existing run and compare its report")
    args = parser.parse_args()

    with sync_playwright() as playwright:
        browser = playwright.chromium.launch()
        page = browser.new_page()
        page.goto("http://127.0.0.1:5173/")
        expect(page.get_by_role("heading", name="Analyst Dashboard")).to_be_visible()
        expect(page.get_by_text("Engine available", exact=True)).to_be_visible()

        history = page.get_by_role("region", name="Run History")
        seeded_run = history.get_by_role("row").filter(has_text="demo-sample-run")
        expect(seeded_run.get_by_text("Completed", exact=True)).to_be_visible()

        if args.after_restart:
            assert review_sample(page) == args.report.read_bytes()
            print("After recreating the containers, the run reopened and the downloaded report matched.")
        else:
            upload_sample(page)
            args.report.write_bytes(review_sample(page))
            print("The downloaded Markdown report contains the uploaded run ID and event evidence.")
        browser.close()


if __name__ == "__main__":
    main()
