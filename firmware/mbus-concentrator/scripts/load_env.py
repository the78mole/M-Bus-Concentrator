# PlatformIO pre-build script: reads WiFi and MQTT settings from firmware/.env
# (or ./.env) and passes them as compile-time defines for development builds.
# The .env file is git-ignored; see .env.example.
Import("env")  # noqa: F821
import os

KEYS = ("WIFI_SSID", "WIFI_PASSWORD", "HOSTNAME",
        "MQTT_HOST", "MQTT_PORT", "MQTT_USER", "MQTT_PASSWORD", "MQTT_BASE_TOPIC",
        "WEB_PASSWORD")
project_dir = env.subst("$PROJECT_DIR")  # noqa: F821
candidates = [os.path.join(project_dir, ".env"), os.path.join(project_dir, "..", ".env")]

for path in candidates:
    if not os.path.isfile(path):
        continue
    found = []
    with open(path, encoding="utf-8") as fh:
        for line in fh:
            line = line.strip()
            if not line or line.startswith("#") or "=" not in line:
                continue
            key, value = line.split("=", 1)
            key = key.strip()
            value = value.strip().strip('"').strip("'")
            if key in KEYS and value:
                env.Append(CPPDEFINES=[("ENV_" + key, env.StringifyMacro(value))])  # noqa: F821
                found.append(key)
    print("load_env: %s -> %s" % (os.path.normpath(path), ", ".join(found) or "nothing"))
    break
else:
    print("load_env: no .env found, WiFi only via Improv / stored credentials")
