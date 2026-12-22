# With PSRAM enabled the core places large parts of the C library in IRAM. Next
# to WiFi and Bluetooth that no longer fits. The time and date functions never
# run with the flash cache disabled here, so they can live in flash.
Import("env")  # noqa: F821
import os
import re

MODULES = ("asctime", "asctime_r", "ctime", "ctime_r", "gettzinfo", "gmtime", "gmtime_r",
           "lcltime", "lcltime_r", "mktime", "strftime", "strptime", "timelocal",
           "tzcalc_limits", "tzset", "tzset_r")

libs = env.PioPlatform().get_package_dir("framework-arduinoespressif32-libs")
with open(os.path.join(libs, env.BoardConfig().get("build.mcu"), "ld", "sections.ld")) as f:
    script = f.read()

names = "|".join(MODULES)
# Lines of their own in the IRAM/DRAM sections and exclusions in the flash sections
script, lines = re.subn(r"(?m)^ *\*libc\.a:libc_a-(?:%s)\.\*\(.*\)\n" % names, "", script)
script, excludes = re.subn(r" \*libc\.a:libc_a-(?:%s)\.\*" % names, "", script)
if not lines or not excludes:
    raise SystemExit("libc_time_to_flash.py: unknown sections.ld format")

out = os.path.join(env.subst("$BUILD_DIR"), "ld")
os.makedirs(out, exist_ok=True)
with open(os.path.join(out, "sections.ld"), "w", newline="\n") as f:
    f.write(script)
env.Prepend(LIBPATH=[out])
