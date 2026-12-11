"""Create a Community Edition source archive and SHA-256 checksum from a Git revision."""

import argparse
import hashlib
import re
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile


ROOT = Path(__file__).resolve().parents[1]
REQUIRED_FILES = (
    "LICENSE",
    "README.md",
    "ROADMAP.md",
    "docker-compose.yml",
    "Dockerfile.backend",
    "Dockerfile.frontend",
    "backend/requirements.txt",
    "frontend/package-lock.json",
    "docs/community_edition_quickstart.md",
    "docs/community_edition_release_notes.md",
    "demo_data/sample_ais.csv",
    "demo_data/protected_areas.geojson",
)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("version", help="Archive version, for example v0.1.0-rc.1 or v0.1.0")
    parser.add_argument("--ref", required=True, help="Git commit or tag to package")
    parser.add_argument("--output-dir", required=True, type=Path)
    args = parser.parse_args()

    if not re.fullmatch(r"v\d+\.\d+\.\d+(?:-rc\.\d+)?", args.version, flags=re.ASCII):
        parser.error("version must be vMAJOR.MINOR.PATCH or vMAJOR.MINOR.PATCH-rc.N")

    commit = subprocess.check_output(
        ["git", "rev-parse", "--verify", "--end-of-options", f"{args.ref}^{{commit}}"],
        cwd=ROOT,
        text=True,
    ).strip()
    name = f"OceanWatchAI-Community-Edition-{args.version}"
    output_dir = args.output_dir.resolve()
    output_dir.mkdir(parents=True, exist_ok=True)
    archive = output_dir / f"{name}.zip"
    checksum = archive.with_suffix(".zip.sha256")

    with TemporaryDirectory(dir=output_dir) as temporary_dir:
        candidate = Path(temporary_dir) / archive.name
        subprocess.run(
            ["git", "archive", "--format=zip", f"--prefix={name}/", f"--output={candidate}", commit],
            cwd=ROOT,
            check=True,
        )
        with ZipFile(candidate) as package:
            missing = [file for file in REQUIRED_FILES if f"{name}/{file}" not in package.namelist()]
        if missing:
            parser.error(f"{commit[:12]} is missing release files: {', '.join(missing)}")

        with candidate.open("rb") as package:
            digest = hashlib.file_digest(package, "sha256").hexdigest()
        candidate.replace(archive)
        checksum.write_text(f"{digest}  {archive.name}\n", encoding="ascii", newline="\n")

    print(f"Packaged {commit} as {archive}")
    print(f"Checksum: {checksum}")


if __name__ == "__main__":
    main()
