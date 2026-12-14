from __future__ import annotations

from scripts.benchmark_ais_coverage import select_rows


def test_coverage_variants_keep_track_endpoints_and_are_repeatable():
    rows = [
        {"vessel_id": vessel, "timestamp": f"2024-01-01T{hour:02}:00:00Z"}
        for vessel in ("111111111", "222222222")
        for hour in range(24)
    ]
    for variant in ("retain_75_percent", "retain_50_percent", "two_hour_midpoint_gap"):
        selected = select_rows(rows, variant)
        assert selected == select_rows(rows, variant)
        assert len(selected) < len(rows)
        for vessel in ("111111111", "222222222"):
            times = [row["timestamp"] for row in selected if row["vessel_id"] == vessel]
            assert times[0] == "2024-01-01T00:00:00Z"
            assert times[-1] == "2024-01-01T23:00:00Z"
    assert len(select_rows(rows, "two_hour_midpoint_gap")) == len(rows) - 4
