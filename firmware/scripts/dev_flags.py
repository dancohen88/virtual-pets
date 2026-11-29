# PlatformIO pre-build script (sim, core2): development switches from environment variables.
#   START=baby PET=husky pio run -e core2 -t upload   boot straight into the hatch, then the baby
# A switch is a compile-time define, so a normal build contains none of it. Changing a switch
# changes the build flags, which makes PlatformIO rebuild what depends on them.
import os

Import("env")  # noqa: F821  (provided by PlatformIO/SCons)

start = os.environ.get("START", "")
if start == "baby":
    env.Append(CPPDEFINES=["DEV_START_BABY"])  # noqa: F821
    print("dev_flags: START=baby (boots into the hatch; development build, don't ship)")
elif start:
    raise SystemExit(f"dev_flags: unknown START={start!r} (known: baby)")
