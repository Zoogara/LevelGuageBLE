# Puts the git commit into the firmware as FIRMWARE_VERSION (shown on the web page's Setup tab).
# A "-dirty" suffix means the build had uncommitted changes.
import os, subprocess
Import("env")

def git(*args):
    return subprocess.check_output(["git", *args], cwd=env["PROJECT_DIR"], stderr=subprocess.DEVNULL).decode().strip()

try:
    version = git("rev-parse", "--short", "HEAD")
    if subprocess.call(["git", "diff", "--quiet", "HEAD", "--", "."], cwd=env["PROJECT_DIR"]) != 0:
        version += "-dirty"
except Exception:
    version = "unknown"
# FIRMWARE_VERSION_OVERRIDE=name pio run ... labels a test build.
version = os.environ.get("FIRMWARE_VERSION_OVERRIDE", version)
env.Append(CPPDEFINES=[("FIRMWARE_VERSION", env.StringifyMacro(version))])

# Keep the builder's home folder out of the binary (__FILE__ strings from libraries), so a published
# firmware.bin carries no user name.
env.Append(CCFLAGS=["-ffile-prefix-map=%s=~" % os.path.expanduser("~")])
