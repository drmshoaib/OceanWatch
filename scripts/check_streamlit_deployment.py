"""Exercise the Streamlit checkout with its declared Linux dependencies."""

from __future__ import annotations

import os
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "backend"))

from oceanwatch_backend.streamlit_support import (  # noqa: E402
    ensure_streamlit_engine,
    load_packaged_demo,
)


def main() -> None:
    os.environ.pop("OCEANWATCHAI_ENGINE_EXE", None)
    engine = ensure_streamlit_engine(ROOT)
    assert engine.is_file()
    assert "oceanwatchai-streamlit-" in str(engine.parent), engine

    demo = load_packaged_demo(ROOT, engine_executable=engine)
    assert demo.run_id == "demo-sample-run"
    assert demo.report["summary"]["vessel_count"] == 3
    assert demo.geojson["type"] == "FeatureCollection"

    from streamlit.testing.v1 import AppTest

    app = AppTest.from_file(ROOT / "streamlit_app.py", default_timeout=30).run()
    assert not app.exception, app.exception
    assert app.session_state["analysis_bundle"].run_id == "demo-sample-run"
    run_button = next(button for button in app.button if button.label == "Run analysis")
    assert not run_button.disabled
    app = run_button.click().run()
    assert not app.exception, app.exception
    assert app.session_state["analysis_source"] == "Packaged sample analysis"
    assert app.session_state["analysis_bundle"].report["summary"]["vessel_count"] == 3
    print(f"Streamlit demo and new analysis passed with {engine}")


if __name__ == "__main__":
    main()
