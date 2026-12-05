# Firmware

The virtual pet's code: one pure C++ game core that runs in three places.

| Environment | What it is | Command |
|---|---|---|
| `native` | Unit tests for the game core on your computer | `pio test -e native` |
| `sim` | Desktop simulator: the real drawing code in an SDL2 window | `pio run -e sim -t exec` |
| `core2` | The M5Stack Core2 device | `pio run -e core2` (build), `pio run -e core2 -t upload` (flash) |

Run every command from this `firmware/` folder.

## Layout

```
firmware/
├── platformio.ini        the three environments
├── lib/petcore/          the game core — pure C++, no Arduino or M5 code
│   └── src/petcore/
│       ├── Tuning.h      every gameplay number (drain rates, multipliers, step size)
│       ├── Needs.h       hunger, affection, energy, hygiene (0..100, 100 = fully met)
│       ├── Life.*        the whole life on one time line: Egg -> Hatching -> Baby
│       ├── Egg.*         warmth, balance (toppling), incubation, hatch-day attention
│       ├── Simulation.*  the baby's needs: fixed-step simulation, catch-up, hidden health, actions
│       ├── Schedule.*    weekday/weekend routine, school hours, bedtime, holiday switch
│       ├── Clock.h       Clock interface, monotonic ElapsedTracker, AcceleratedClock (debug speed)
│       ├── Save.*        saving the pet: a growable binary format, CRC, two alternating slots
│       ├── TimeUtil.*    calendar maths on local time
│       ├── Platform.h    the hardware abstraction boundary: Display, Input, Motion, Sound, Storage
│       ├── Sprites.*     asset packs: read the index, decode run-length-encoded RGB565 sprites
│       ├── Fx.*          juice toolkit: easing, springs, squash, particles, screen shake, hit-stop
│       ├── EggView.*     how the egg looks and reacts (sprites + juice); presentation only
│       ├── Stroking.*    what a finger on the baby means: head pat, roll over + belly rub, boop
│       ├── StrokeScene.* stroking on screen: poses, hearts past the finger, happy noises
│       └── App.*         routes input to Life; the egg via EggView, then the placeholder baby
├── src/
│   ├── m5/               Display/Input/Sound built on M5Unified (shared by sim and core2)
│   ├── sim/main.cpp      simulator entry point: computer clock, keyboard stand-ins, speed keys
│   ├── sim/FileStorage.h saves in firmware/sim_saves/ (gitignored), one set per pet
│   ├── sim/Recorder.h    preview recorder: a scripted tour of the egg, saved as PNG frames
│   ├── core2/main.cpp    device entry point: RTC clock, IMU gravity / shake / face-down
│   └── core2/NvsStorage.h saves in the ESP32's NVS flash (namespace "pet")
└── test/                 one folder per test suite (Unity)
```

The **hardware abstraction boundary** is the key idea: the game core only talks to the small
interfaces in `Platform.h` and `Clock.h`. That's why it can be unit-tested on a laptop and run
unchanged in the simulator and on the device.

## Tests

```sh
pio test -e native                        # all suites
pio test -e native -f test_catchup        # one suite (folder name under test/)
pio test -e native -f test_needs -v       # verbose: show each assertion's output
```

## Simulator art and previews

The simulator draws the pet from its **asset pack**, built from the Blender renders:

```sh
python3 art/pack/build_pack.py                          # from the repo root: art/packs/<pet>.pack
PET=husky pio run -e sim -t exec                        # pick the pet (default: sausage_dog)
RECORD=/tmp/egg PET=husky pio run -e sim -t exec        # save a scripted tour as PNGs, then quit
python3 ../art/pack/contact_sheet.py sheet.png /tmp/egg/*.png   # tile the frames to review
```

Without a pack the egg is drawn as a plain placeholder. The Core2 build compiles the pet's pack
into the firmware (`scripts/embed_pack.py`; `PET=husky` picks the husky's), so rebuild the packs
before flashing whenever art or sounds changed.

**Judge sizes at true size.** The window shows each pixel 2×, so on a laptop the game looks
~3.5× bigger than the 2" screen in your hand. Press `1` for 1× zoom; the recorder's PNGs are
exactly device-sized.

## Development switches

Set at build time by `scripts/dev_flags.py` (sim and core2), compiled out of normal builds:

```sh
START=baby PET=husky pio run -e core2 -t upload   # boot straight into the hatch, then the baby
START=baby pio run -e sim -t exec                 # the same in the simulator
START=egg pio run -e sim -t exec                  # a new egg, ignoring the saved pet
HUD=1 pio run -e sim -t exec                      # the developer's status line and needs bars on screen
```

Either `START` replaces the saved pet with the new one at its first save. A normal build loads
the saved pet (a new egg if there isn't one), so flash without `START` before handing a device
over, or the pet there is replaced.

## Simulator controls

| Key / input | Does |
|---|---|
| ← ↓ → | Core2 buttons A / B / C. A or B opens the care panel (meters and actions in one, on the most urgent need); A/C move, B chooses |
| Mouse click | Touch: tap the clock to open the care panel, then tap a slot to choose it (a tap elsewhere closes it); tap the egg (stands a fallen egg up), tap the baby (a boop; in bed it stirs, or wakes once it is dozing) |
| Mouse drag on the egg | Rub it to warm it up |
| Mouse drag on the baby | Stroke it: on the head a head pat; on the body it rolls over for a belly rub. In the bath (B → Bath) it scrubs: foam builds up; then click the jug to rinse |
| `A` / `D` | Tilt the device left / right by 10° (the egg leans; past 30° it falls over). With the baby in bed (B → Sleep), press them in turn about once a second to rock it to sleep |
| `S` | Level the device again (tilt 0°) |
| `X` | Shake (the egg wobbles dizzily; a sleeping baby wakes, grumpy; a wet baby shakes itself dry) |
| `]` / `[` | Faster / slower time: paused, ×1, ×60, ×600, ×3600, ×86400 (one day per second) |
| `J` | Jump forward one hour |
| `F` | Toggle "lying face-down" (the pet naps) |
| → → → ← (within 3 s) | Hidden gesture: the credits screen (C, C, C, A on the device's buttons; the same single taps work on the device's touch buttons). ← / → turn its pages; a click or ↓ closes it. The hardware self-test's knock is different (A, C, A, C), and is device-only |
| ← ← ← → (within 3 s) | Hidden gesture: the parent menu (A, A, A, C on the device's buttons; single taps only, never holds). The first time it asks the parent to choose a 4-digit PIN (twice; there is no default PIN), after that it asks for it on every open (a wrong PIN closes it). PIN digits: ← / → change the digit, ↓ confirms it and moves on. Then a list (← / → move, ↓ chooses, or click a row; Exit, a click outside the list or 30 s untouched closes it): Date & time (sets the simulator's clock; on the device it also sets the RTC and survives reboots until the next flash), Weekdays and Weekends (wake, school and bed times in 15-minute steps), Holiday, Alerts (how often the pet may call: off, rare, normal, persistent), New egg (asks first; the schedule, PIN and alert level carry over), Change PIN. Time keeps passing while it is open; it never changes the pet's needs |
| `1`–`6`, `R` / `L` | Window zoom and rotation (built into M5GFX's SDL port) |

## Prerequisites

- macOS: `brew install platformio sdl2 pkg-config`
- Linux: PlatformIO plus `libsdl2-dev` and `pkg-config` (`sudo apt install libsdl2-dev pkg-config`)

## How time works

- Need levels are 0..100; rates in `Tuning.h` are per hour of game time.
- The simulation advances in fixed one-minute steps and carries leftovers forward, so catching
  up after days switched off gives exactly the same result as playing straight through
  (`test_catchup` checks this bit-for-bit).
- Times are **local** milliseconds since 1970; the device's RTC is set to local time.
- A clock that goes backwards counts as no time passing (monotonic time).
- Needs drain much more slowly while the owner is at school, at night, or when the device is
  face-down (asymmetric decay).

## How saving works

- The whole `Life` (egg, hatch, baby, schedule, care stats, settings, what was bought) is saved as a ~420-byte record: a header,
  tagged sections, then a CRC-32. `SaveStore` writes it to two slots in turn (`pet_a`,
  `pet_b`), never over the newest good one, so a power cut mid-write loses only that write.
- Only play needs saving: catch-up replays time exactly, so the pet is saved within 10 s of
  being played with, at once when the screen goes dark or it reaches a new stage, and not at
  all while it's left alone. `test_save` checks that a loaded pet carries on bit-for-bit like
  one that was never switched off.
- **Growing the format:** add fields only at the END of a section's `save()` and `load()`, and
  new sections under new tag numbers (never reuse one). Older saves then load with defaults for
  the new fields, and older firmware skips what it doesn't know. Bump `kSaveFormat` only for a
  change that can't work that way (it makes older firmware refuse the save).
- **Care stats** (`CareStats.h`, section 5) count how the pet is raised from the hatch:
  minutes by mode, need-level sums, minutes critical, balanced and plump, food, affection and
  scrubbing given, treats, sleeps and nights slept. Facts only, no scores: growth and the adult
  stage are worked out from them later. A save from before them loads with zeros.

## How the egg works

All numbers are in `Tuning.h`; the rules are tested in `test_egg` and `test_hatch`.

- **Warmth** (0..100) starts at 80 and drains 12/hour with the owner around, with the same
  school / night / face-down slow-downs as the needs. Rubbing the egg adds 2 per stroke.
  A **toppled** egg cools twice as fast.
- **Balance:** the lean is the angle of gravity away from the screen's vertical axis (so it
  works held upright or lying flat). Past 30° the egg falls over and rolls to that edge.
  Tilting 15° the other way rolls it back up; so does a tap, as long as the device isn't still
  tilted past 30°. It is never damaged. A shake only makes it wobble.
- **Incubation:** time counts while warmth is at least 50. After 8 hours of warm time the
  **first crack** appears.
- **Hatch day** opens at the first wake-up time after the crack (a crack in the afternoon waits
  for tomorrow morning; one in the small hours opens that same morning).
- **Attention minutes** count only on hatch day, with the screen on, for time within 10 s of
  the egg being touched, stroked or tilted (by 5°+). More cracks at 5 and 10 minutes; it
  **hatches at 15**, so the hatch always happens while someone is playing with it.
- The egg runs in **1-second steps** (the baby's needs use 1-minute steps), still split-invariant,
  so cracks and the hatch land while the player is there. After a 5-second hatching moment the
  baby's needs simulation starts, full.

## Known gaps

- Holding the Core2's power button cuts power in hardware, with no chance to save: up to the
  last 10 s of play can be lost that way (screen-off saves cover the usual case).
- On real hardware, still to confirm: which IMU axes map to the screen's right/down (the
  `kSignX` / `kSignY` constants in `src/core2/main.cpp`), the face-down sign (`az < -0.7`),
  the shake threshold (|total − 1 g| > 1 g), and RTC behaviour.
- The device has no screen-off yet, so attention assumes the screen is on (Stage 6 adds sleep).
- The screens are placeholders; real art arrives in Stage 3.
