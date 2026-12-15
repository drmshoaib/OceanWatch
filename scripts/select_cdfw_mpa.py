"""Select two central California MPA boundaries from the pinned CDFW GeoJSON."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path

SOURCE_SHA256 = "5f89e5869d66ca30c89977b419791c1124ad771efbbe5678a1997bedc84b995b"
SELECTED = {
    119: "Pillar Point SMCA",
    120: "Montara SMR",
}


def select(source: Path, output: Path) -> dict:
    raw = source.read_bytes()
    if hashlib.sha256(raw).hexdigest() != SOURCE_SHA256:
        raise ValueError("CDFW source does not match the pinned SHA-256")
    document = json.loads(raw)
    if document.get("type") != "FeatureCollection":
        raise ValueError("CDFW source is not a FeatureCollection")
    if document.get("crs", {}).get("properties", {}).get("name") != "urn:ogc:def:crs:OGC:1.3:CRS84":
        raise ValueError("CDFW source does not declare CRS84 coordinates")

    selected = {}
    for feature in document["features"]:
        properties = feature["properties"]
        identifier = properties["OBJECTID"]
        if identifier not in SELECTED:
            continue
        if identifier in selected or properties["NAME"] != SELECTED[identifier]:
            raise ValueError("CDFW feature identity changed")
        if feature["geometry"]["type"] not in ("Polygon", "MultiPolygon"):
            raise ValueError("CDFW feature is not polygonal")
        selected[identifier] = {
            "type": "Feature",
            "properties": {"name": properties["NAME"], "source_objectid": identifier, "source_type": properties["Type"]},
            "geometry": feature["geometry"],
        }
    if selected.keys() != SELECTED.keys():
        raise ValueError("CDFW source is missing a selected MPA")

    result = {"type": "FeatureCollection", "features": [selected[key] for key in sorted(selected)]}
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(result, ensure_ascii=False, sort_keys=True, separators=(",", ":")) + "\n", encoding="utf-8")
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    select(args.source, args.output)
