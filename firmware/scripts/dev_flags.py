# PlatformIO pre-build script (sim, core2): development switches from environment variables.
#   START=baby PET=husky pio run -e core2 -t upload   boot straight into the hatch, then the baby
#   START=egg pio run -e sim -t exec                  a new egg, ignoring the saved pet
#   START=teen pio run -e sim -t exec                 boot into the hatch, then a teen at once
#   START=signs / START=ready                         ... then a puppy showing the signs of growing up,
#                                                     or one ready to grow (its "!" and the moment)
#   HUD=1 pio run -e sim -t exec                      the developer's status line and needs bars
#   TEST=kit pio run -e core2 -t upload               keeps the saved pet, but at every boot cures it,
#                                                     ends a sulk, fills its needs and adds 30 coins
# Either START replaces the saved pet with the new one (at its first save).
# A switch is a compile-time define, so a normal build contains none of it. Changing a switch
# changes the build flags, which makes PlatformIO rebuild what depends on them.
import os

Import("env")  # noqa: F821  (provided by PlatformIO/SCons)

start = os.environ.get("START", "")
if start == "baby":
    env.Append(CPPDEFINES=["DEV_START_BABY"])  # noqa: F821
    print("dev_flags: START=baby (boots into the hatch, replacing the saved pet; development build, don't ship)")
elif start == "teen":
    env.Append(CPPDEFINES=["DEV_START_TEEN"])  # noqa: F821
    print("dev_flags: START=teen (boots into the hatch, then a teen at once, replacing the saved pet; development build, don't ship)")
elif start in ("signs", "ready"):
    env.Append(CPPDEFINES=[f"DEV_START_{start.upper()}"])  # noqa: F821
    print(f"dev_flags: START={start} (boots into the hatch, then a puppy {'showing the signs of growing up' if start == 'signs' else 'ready to grow up'}, replacing the saved pet; development build, don't ship)")
elif start == "egg":
    env.Append(CPPDEFINES=["DEV_START_EGG"])  # noqa: F821
    print("dev_flags: START=egg (a new egg, replacing the saved pet; development build, don't ship)")
elif start:
    raise SystemExit(f"dev_flags: unknown START={start!r} (known: baby, signs, ready, teen, egg)")

if os.environ.get("HUD", "") == "1":
    env.Append(CPPDEFINES=["DEV_HUD"])  # noqa: F821
    print("dev_flags: HUD=1 (the developer's status line and needs bars on screen)")

test = os.environ.get("TEST", "")
if test == "kit":
    env.Append(CPPDEFINES=["DEV_TEST_KIT"])  # noqa: F821
    print("dev_flags: TEST=kit (cures the saved pet, ends a sulk, fills its needs and adds 30 coins at boot; development build, don't ship)")
elif test:
    raise SystemExit(f"dev_flags: unknown TEST={test!r} (known: kit)")
