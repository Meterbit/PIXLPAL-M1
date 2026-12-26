"""Rebuild web/timezones.json from this computer's time zone files (macOS or Linux).

Usage: python3 make_timezones.py > ../web/timezones.json

Each entry maps a zone name, such as "Africa/Lagos", to the rule the firmware
needs, such as "WAT-1". Run it again when a country changes its clock rules.
"""
import json
import pathlib
import zoneinfo

ROOT = pathlib.Path("/usr/share/zoneinfo")
AREAS = ("Africa", "America", "Antarctica", "Asia", "Atlantic", "Australia", "Europe", "Indian", "Pacific")

zones = {}
for name in sorted(zoneinfo.available_timezones()):
    path = ROOT / name
    if (name == "UTC" or name.split("/")[0] in AREAS) and path.is_file():
        rule = path.read_bytes().rsplit(b"\n", 2)[-2].decode()
        if rule:
            zones[name] = rule
print(json.dumps(zones, separators=(",", ":")))
