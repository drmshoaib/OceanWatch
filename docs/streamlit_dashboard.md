# Streamlit Analyst Dashboard

The Streamlit dashboard is a standalone local interface for the existing OceanWatchAI C++ analysis engine. It accepts AIS CSV data, optional protected-area data, and a built-in or uploaded scoring configuration. It then presents fleet risk rankings, map tracks, event evidence, vessel details, provenance, and downloadable reports.

The dashboard runs the packaged synthetic sample when it opens. On Linux, it builds the C++ engine in a temporary directory if no executable is present. On macOS and Windows, build the engine before starting the app.

## Setup

On macOS or Windows, build the engine first. For example, on macOS with Ninja:

```bash
cmake --preset ninja-debug
cmake --build --preset ninja-debug
```

Create a Python environment and install the Streamlit dependencies:

```bash
python3 -m venv .venv-streamlit
source .venv-streamlit/bin/activate
python -m pip install -r requirements-streamlit.txt
```

Start the dashboard from the repository root:

```bash
streamlit run streamlit_app.py
```

Streamlit normally opens `http://localhost:8501` automatically.

## Engine Discovery

The app uses the same engine runner as the FastAPI backend. It checks the standard CMake output paths for the current operating system. A custom executable can be supplied with:

```bash
export OCEANWATCHAI_ENGINE_EXE=/absolute/path/to/OceanWatchAI
streamlit run streamlit_app.py
```

On Windows PowerShell:

```powershell
$env:OCEANWATCHAI_ENGINE_EXE = "C:\absolute\path\to\OceanWatchAI.exe"
streamlit run streamlit_app.py
```

## Streamlit Community Cloud

Deploy `streamlit_app.py` from the repository root. Community Cloud installs the root `requirements.txt` and `packages.txt`. The first visit compiles the engine from the pinned C++ dependency, then runs the synthetic sample. Later sessions in the same container reuse that build. The app processes uploads in a temporary directory and holds the report in the current session. Community Cloud can restart the container, so these reports are not persistent.

The CI `Streamlit clean checkout` job installs the declared packages, builds the engine without a pre-existing executable, loads the sample, and runs a new analysis through Streamlit's app test interface. This deployment remains a public demonstration; do not upload confidential AIS data.

## Workflow

1. Select the packaged sample or upload an AIS CSV file.
2. Optionally provide protected areas as CSV, GeoJSON, or JSON.
3. Select a built-in scoring profile or upload a complete config JSON file.
4. Run the analysis.
5. Review fleet rankings, tracks, event evidence, individual vessel details, and run provenance.
6. Download CSV, Markdown, JSON, or GeoJSON reports.

Uploaded files are processed in a temporary run directory. The app keeps the generated report bundle in the current Streamlit session and removes the temporary files after the engine finishes.

## Scope and Limitations

- The dashboard is intended for local analyst review, not multi-user production deployment.
- It does not replace the FastAPI persistence and run-history workflow.
- Risk output is triage evidence and requires analyst review. It is not a legal finding.
- Protected-area evidence is shown alongside the composite risk score; the current engine does not directly add protected-area activity to that score.
