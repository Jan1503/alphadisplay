# Passes date and commit of the source to the firmware, "+" marks local changes.
Import("env")  # noqa: F821
import subprocess


def git(*args):
    return subprocess.run(["git", *args], cwd=env.subst("$PROJECT_DIR"),
                          capture_output=True, text=True, check=True).stdout.strip()


try:
    version = git("log", "-1", "--format=%cs %h", "--abbrev=7")
    if git("status", "--porcelain", "--untracked-files=no"):
        version += "+"
except (OSError, subprocess.CalledProcessError):
    version = "unknown"
env.Append(CPPDEFINES=[("FIRMWARE_VERSION", env.StringifyMacro(version))])
