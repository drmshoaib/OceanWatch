# Streamlit Analyst Dashboard

The Streamlit dashboard is a standalone local interface for the existing OceanWatchAI C++ analysis engine. It accepts AIS CSV data, optional protected-area data, and a built-in or uploaded scoring configuration. It then presents fleet risk rankings, map tracks, event evidence, vessel details, provenance, and downloadable reports.

The dashboard opens with the packaged synthetic demonstration results, so its review workflow can be inspected before a native engine executable is available. Running a new analysis still requires a locally compiled OceanWatchAI engine.

## Setup

Build the engine first. On macOS or Linux with Ninja:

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
