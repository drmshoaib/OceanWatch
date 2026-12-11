# OceanWatchAI Community Edition v0.1.0

The Community Edition runs locally with Docker Compose. It takes historical AIS observations and optional protected-area boundaries, ranks vessels using deterministic rules, and shows the track, events and explanation behind each score.

The source package includes the C++ engine, FastAPI backend, React dashboard and synthetic sample data. The sample illustrates the workflow. Vessel scores and events support analyst review. Protected-area timing is an estimate based on sampled AIS positions.

## Install and verify the download

Extract the source ZIP and follow the [Windows and Linux quick start](community_edition_quickstart.md). The first build downloads container images and build dependencies. The software ships under the [MIT licence](../LICENSE).

The accompanying `.zip.sha256` file contains the expected SHA-256 value. On Linux, run `sha256sum -c <archive>.zip.sha256` using the downloaded checksum filename. On Windows, run `Get-FileHash -Algorithm SHA256 <archive>.zip` in PowerShell and compare the result with the first field of the checksum file. Replace `<archive>` with the downloaded filename stem.

## Verification and installation feedback

GitHub CI tests the extracted release ZIP on Linux. The browser check uploads the synthetic sample, inspects vessels and map evidence, and verifies the downloaded report before and after recreating the containers. Windows CI covers the native C++ tests, backend tests and frontend build. The Windows Docker Desktop walkthrough remains unverified. An independent installation trial is optional for v0.1.0.

## Installation feedback

To report an installation result, use the release ZIP in a fresh Compose project. Record the archive version, operating system, Docker and Compose versions, and any step that required a workaround.

- Confirm the bundled run completes and shows three vessels.
- Upload the sample with a new run ID. Select Northern Trawl, confirm that its explanation and events are visible, and inspect the track and event markers.
- Download the Markdown report and check that the new run ID appears in it.
- Stop and recreate the stack as described in the quick start. Reopen the uploaded run and download its report again.

Send the maintainer the outcome of each step. If a step fails, give the relevant error text and the last command or UI action. The synthetic sample is sufficient for the trial.

## Maintainer release procedure

GitHub CI builds a versioned ZIP from the checked-out commit, verifies the checksum and runs the demo from the extracted files. It checks the saved run again after recreating the containers. The archive and checksum are available as a CI artifact.

Once CI on `main` passes, tag that exact commit `v0.1.0`. Download the archive and checksum from the successful run and verify the checksum before attaching both files to the GitHub release. Include the CI link and the scope of the platform checks in the published notes.

To rebuild locally from the tag for development, use Python 3.11 or later:

```sh
python scripts/package_community_edition.py v0.1.0 --ref v0.1.0 --output-dir /path/to/release-assets
```
