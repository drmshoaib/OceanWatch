# OceanWatchAI Community Edition quick start

Run OceanWatchAI locally on Windows or Linux with Docker Compose. The sample workflow uses synthetic AIS tracks and protected areas. You can upload the sample, review three ranked vessels and export an evidence report. OceanWatchAI runs the analysis on your machine without an account or a paid analysis service.

The release archive is exercised end to end on Linux. Windows CI covers the native engine, backend tests and frontend build. The Windows Docker Desktop walkthrough is documented and remains unverified.

## 1. Install the prerequisites

- **Windows:** install and start [Docker Desktop for Windows](https://docs.docker.com/desktop/setup/install/windows-install/) with the WSL 2 backend and Linux containers. Run the commands below in PowerShell. [Docker Desktop has separate licence terms](https://docs.docker.com/subscription-billing/desktop-license/).
- **Linux:** install and start [Docker Engine](https://docs.docker.com/engine/install/) with the [Docker Compose plugin](https://docs.docker.com/compose/install/linux/). Use a terminal with access to Docker.

Run `docker info` and `docker compose version` to confirm that the engine is running and Compose is available. You need internet access to download the dependencies used in the first build, and Git if you choose to clone the repository. Compose builds the application inside containers, so the host needs no C++ compiler, Python or Node.js installation.

## 2. Get the source and start the stack

For a clean test from the repository, run these commands in a directory where you want to keep the checkout.

```sh
git clone https://github.com/drmshoaib/OceanWatch.git
cd OceanWatch
docker compose up --build --wait --wait-timeout 120
```

If you received a versioned source archive, extract it and run the same Compose command in the directory containing `docker-compose.yml`. See the [release notes](community_edition_release_notes.md) for checksum verification. Published versions are listed on [GitHub Releases](https://github.com/drmshoaib/OceanWatch/releases). The first build can take several minutes. The 120-second limit applies to the wait for services after building.

Open the [dashboard](http://127.0.0.1:5173/) on the machine running Docker. The dashboard and API ports bind to `127.0.0.1`. The header should show **Engine available**. Under **Run History**, open `demo-sample-run` once its status is **Completed**. That run is generated from the bundled sample on first startup. The [backend health endpoint](http://127.0.0.1:8000/health) should return `"engine_available": true`.

## 3. Upload the sample and review the results

1. In **New Analysis Run**, choose `demo_data/sample_ais.csv` for **AIS CSV** and `demo_data/protected_areas.geojson` for **Protected Areas**.
2. Select **Protected Area Monitoring**. Enter a unique **Run ID**, such as `community-demo-001`, so you can find the upload again. A blank field generates an ID automatically.
3. Click **Run Analysis**. Open the new run under **Run History** when it shows **Completed**. Use **Refresh runs** if live tracking is paused.
4. Check that the leaderboard shows three vessels. Select **Northern Trawl (FV-OCEAN-002)** to review its risk explanation and events in **Vessel Detail**, then inspect its track and event markers under **Track And Event Map**.
5. Click **Markdown** above the leaderboard to download `risk_report.md`. Check **Analysis Metadata** for the new run ID and **Event Evidence** for the observations behind the flagged events. **CSV** gives the vessel summary, **JSON** contains structured results and row warnings, and **GeoJSON** contains the track and event features.

The score ranks tracks for analyst review under the selected rules. Read the score alongside its explanation, event evidence and the warning count under **Run Status**. The JSON report's `warnings` array gives row numbers and descriptions where available. Invalid AIS rows may be skipped, so check **Analysis Metadata** in the Markdown report for the total, valid and skipped row counts. See [warnings and errors](warnings_and_errors.md) and the [risk model](risk_model.md) for details.

## 4. Use your own data

Use a comma-separated AIS file with one observation per row and these required columns.

```csv
vessel_id,timestamp,latitude,longitude,speed_knots,course_deg
VESSEL-01,2026-06-16T05:00:00Z,51.5120,1.4220,8.4,145.0
```

Use UTC timestamps in the format shown, latitude and longitude in decimal degrees, speed in knots and course in degrees. Optional fields include MMSI, IMO, vessel name and vessel type. Use the [bundled AIS file](../demo_data/sample_ais.csv) as a template. The current workflow analyses uploaded historical data.

The protected-area file is optional. A `.geojson` or `.json` file must be a GeoJSON FeatureCollection with Polygon or MultiPolygon features and coordinates in longitude, latitude order. A `.csv` file can describe circles using `name,centre_latitude,centre_longitude,radius_km`. An uploaded config JSON overrides the selected profile. Protected-area events can appear on the map, and time inside a protected area is estimated from sampled AIS positions. See [protected-area input and interpretation](protected_area_proximity.md).

## 5. Stop the stack and check persistence

Wait for the run to reach **Completed**. In the same checkout, stop the stack and start it again.

```sh
docker compose down
docker compose up --wait --wait-timeout 120
```

Reopen the dashboard and select the uploaded run in **Run History**. Confirm that the vessel details and report are still available. Compose stores the database, uploaded files and reports in named volumes. Keep the same checkout and Compose project name when restarting. Use `docker compose down` again when you finish.

`docker compose down --volumes` deletes the project's stored runs, uploads and reports. Use that option only if you intend to erase them.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| Docker cannot connect to the engine | Start Docker Desktop on Windows or the Docker service on Linux. Run `docker info` again. On Windows use Linux containers. |
| Compose reports that a port is already in use | Ports 5173 and 8000 must be available on the host. Check whether another OceanWatchAI checkout or local development server is running and stop it if appropriate. |
| The stack starts but the dashboard cannot reach the API | Open the dashboard at `http://127.0.0.1:5173/` on the machine running Docker. Run `docker compose ps` and `docker compose logs --tail=100 backend database` to see service status and startup errors. |
| A run fails or the leaderboard is empty | Check the run status and clear any filters. Confirm that the AIS CSV includes all six required columns and that the protected-area file uses a supported geometry. Try the bundled files to check the installation. |
| Tracks appear over a blank map | The background tiles load from OpenStreetMap. Check internet access for the basemap. Track lines and event data come from the local analysis. |
| A completed run is missing after a restart | Use the same checkout and Compose project name. Open **All** in the run-status filter. If the volumes were deleted, download the reports again from a new analysis. |

If you try the Windows walkthrough, you can share the result using the [installation feedback checklist](community_edition_release_notes.md#installation-feedback).
