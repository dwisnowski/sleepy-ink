Import("env")  # type: ignore  # PlatformIO SCons

from pathlib import Path


def _parse_env(path: Path) -> dict:
    values = {}
    if not path.exists():
        return values
    for raw in path.read_text().splitlines():
        line = raw.strip()
        if not line or line.startswith("#") or "=" not in line:
            continue
        key, value = line.split("=", 1)
        values[key.strip()] = value.strip().strip('"').strip("'")
    return values


def _c_string(value: str) -> str:
    return '"' + value.replace("\\", "\\\\").replace('"', '\\"') + '"'


root = Path(env["PROJECT_DIR"])  # type: ignore[name-defined]
dotenv = _parse_env(root / ".env")
if not dotenv:
    raise SystemExit(
        "Missing .env — copy .env.example to .env and set WIFI_SSID / WIFI_PASSWORD"
    )

required = ["WIFI_SSID", "WIFI_PASSWORD", "LOCATION_NAME", "LATITUDE", "LONGITUDE"]
missing = [k for k in required if k not in dotenv or dotenv[k] == ""]
if missing:
    raise SystemExit(f".env missing values: {', '.join(missing)}")

use_imperial = dotenv.get("USE_IMPERIAL", "true").lower() in ("1", "true", "yes", "on")
out = root / "include" / "credentials.h"
out.write_text(
    "\n".join(
        [
            "#pragma once",
            "// Auto-generated from .env — do not edit by hand",
            f"static const char *WIFI_SSID = {_c_string(dotenv['WIFI_SSID'])};",
            f"static const char *WIFI_PASSWORD = {_c_string(dotenv['WIFI_PASSWORD'])};",
            f"static const float LATITUDE = {float(dotenv['LATITUDE'])}f;",
            f"static const float LONGITUDE = {float(dotenv['LONGITUDE'])}f;",
            f"static const char *LOCATION_NAME = {_c_string(dotenv['LOCATION_NAME'])};",
            f"static const bool USE_IMPERIAL = {'true' if use_imperial else 'false'};",
            "",
        ]
    )
)
print(f"Generated {out} from .env")
