# PlatformIO pre-build script (core2): refuse to build if the partition table moves the save.
#
# The pet's save lives in NVS (src/core2/NvsStorage.h). The devices were first flashed with the
# board's default table, which puts NVS at 0x9000, 0x5000 bytes long. A table that moves or resizes
# it would leave the old save stranded in flash: the next boot would find no pet. So this is checked
# on every build rather than trusted to memory.
import csv
import os
import sys

Import("env")  # noqa: F821 (provided by PlatformIO)

NVS = (0x9000, 0x5000)
table = env.GetProjectOption("board_build.partitions", "")  # noqa: F821
path = os.path.join(env["PROJECT_DIR"], table)  # noqa: F821
rows = [r for r in csv.reader(open(path)) if r and not r[0].lstrip().startswith("#")]
nvs = [r for r in rows if r[2].strip() == "nvs"]
if len(nvs) != 1 or (int(nvs[0][3], 16), int(nvs[0][4], 16)) != NVS:
    sys.exit(f"check_partitions: {table} must have one nvs partition at 0x9000, size 0x5000 "
             f"(where the save lives); found {nvs}")
print(f"check_partitions: {table} keeps nvs at 0x9000 (0x5000)")
