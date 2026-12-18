# PlatformIO pre-build script: FW_VERSION from the environment (release CI sets it
# from the git tag), else from `git describe`, else "0.0.0-dev".
Import("env")  # noqa: F821
import os
import subprocess

version = os.environ.get("FW_VERSION", "").strip()
if not version:
    try:
        version = subprocess.check_output(["git", "describe", "--tags", "--always", "--dirty"],
                                          stderr=subprocess.DEVNULL, text=True).strip()
    except (OSError, subprocess.CalledProcessError):
        version = ""
version = (version or "0.0.0-dev").lstrip("v")
env.Append(CPPDEFINES=[("FW_VERSION", env.StringifyMacro(version))])  # noqa: F821
print("version: %s" % version)
