"""Bake the same setting definitions used by the plugin into the standalone DLL."""
import json
from pathlib import Path
import tomllib

mod = Path(__file__).resolve().parents[1]
manifest = tomllib.loads((mod / "mod.toml").read_text(encoding="utf-8"))
if set(manifest["events"]) != {"frame", "tick"}:
    raise ValueError("Update standalone event support before building")
with (mod / "build/standalone/settings.inc").open("w", encoding="ascii") as out:
    for item in manifest["setting"]:
        fields = (item["name"], item["default"], item.get("help", ""))
        print("    {" + ", ".join(map(json.dumps, fields)) + "},", file=out)
