# PlatformIO pre-build script: FW_VERSION from the environment (release CI sets it
# from the git tag), else `git describe --long` + "-dev" for local builds.
Import("env")  # noqa: F821
import os
import subprocess

version = os.environ.get("FW_VERSION", "").strip()
if not version:
    # local build: always with commit hash and "-dev", so it never looks like a CI build
    try:
        version = subprocess.check_output(["git", "describe", "--tags", "--always", "--dirty", "--long"],
                                          stderr=subprocess.DEVNULL, text=True).strip()
    except (OSError, subprocess.CalledProcessError):
        version = "0.0.0"
    version += "-dev"
version = version.lstrip("v")
env.Append(CPPDEFINES=[("FW_VERSION", env.StringifyMacro(version))])  # noqa: F821
print("version: %s" % version)
