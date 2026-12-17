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
│       ├── Tuning.h      every gameplay number (drain rates, prices, ball physics, fetch timings)
│       ├── PetTraits.h   what differs between the two pets (pace, favourite treat, how it fetches)
│       ├── Platform.h    the hardware abstraction boundary: Display, Input, Motion, Sound, Storage
│       ├── Clock.h       Clock interface, monotonic ElapsedTracker, AcceleratedClock (debug speed)
│       │
│       │   the simulation (no drawing)
│       ├── Life.*        the whole life on one time line: Egg -> Hatching -> Baby
│       ├── Egg.*         warmth, balance (toppling), incubation, hatch-day attention
│       ├── Simulation.*  the baby: fixed-step needs, catch-up, health, sickness, sulking, coins, actions
│       ├── Needs.h       hunger, affection, energy, hygiene (0..100, 100 = fully met)
│       ├── CareStats.*   facts about how it's raised, counted from the hatch (for growth later)
│       ├── Schedule.*    weekday/weekend routine, school hours, bedtime, holiday switch
│       ├── Settings.h    the parent's PIN, alert level, volume and brightness
│       ├── Shop.h        the stock, prices and what's been bought; toys and skins "Soon" for now
│       ├── Awards.h      the 24 stickers per pet and the counters that earn them
│       ├── Meal.*, TreatToss.*, Bathing.*, Settling.*, Stroking.*
│       │                 each care action's rules: a meal, a thrown treat, the bath, bedtime, a finger
│       ├── Ball.*        the free ball: flick, flight (floor spot + height), bounces, rolling
│       ├── Fetch.*       what the pet does about a thrown ball, in each pet's own way
│       ├── AlertPolicy.h, PowerPolicy.h, ScreenPower.*
│       │                 when the pet may call, when the device deep sleeps, screen dimming
│       ├── Save.*        saving the pet: a growable binary format, CRC, two alternating slots
│       ├── TimeUtil.*    calendar maths on local time
│       │
│       │   on screen (presentation only: reads state, never changes the simulation)
│       ├── App.*         routes input and draws the right scene each frame
│       ├── HomeView.*, Weather.*   the room by day or night, and the weather at the window
│       ├── EggView.*, BabyView.*   the egg and the baby: loops, moods, poses, moving and mirroring
│       ├── FeedScene.*, FeedView.*, BathScene.*, SleepScene.*, StrokeScene.*, FetchScene.*
│       │                 each action on screen, with its sounds
│       ├── CarePanel.*, NeedsView.*, Icons.*   the care panel, the pet's hints, small icons
│       ├── MoreScreens.*, TreatTin.*, StickerMoment.*, StickerArt.*
│       │                 shop, sticker book and options; the treat tin; earning a sticker
│       ├── ParentMenu.*, Credits.*, Knock.h    the hidden menus and the knocks that open them
│       ├── Sprites.*     asset packs: read the index, decode run-length-encoded RGB565 sprites
│       ├── Sounds.*      sound effects by name from the pack
│       ├── Fx.*          juice toolkit: easing, springs, squash, particles, screen shake, hit-stop
│       └── Dirty.*       dirty rectangles: redraw and send only what changed
├── src/
│   ├── m5/               Display/Input/Sound built on M5Unified (shared by sim and core2)
│   ├── sim/main.cpp      simulator entry point: computer clock, keyboard stand-ins, speed keys
│   ├── sim/FileStorage.h saves in firmware/sim_saves/ (gitignored), one set per pet
│   ├── sim/Recorder.h    preview recorder: a scripted tour of every screen, saved as PNG frames
│   ├── core2/main.cpp    device entry point: RTC clock, IMU gravity / shake / face-down, power
│   ├── core2/HardwareTuning.h   Core2 constants confirmed on real boards
│   └── core2/NvsStorage.h saves in the ESP32's NVS flash (namespace "pet")
├── scripts/              build steps: embed the pet's pack, development switches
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

Without a pack the egg is drawn as a plain placeholder. The Core2 upload writes the pet's pack
into its own flash partition beside the firmware (`scripts/pack_partition.py`; `PET=husky` picks
the husky's), so rebuild the packs before flashing whenever art or sounds changed. The device
reads each picture from flash when first drawn and maps only the sounds in (`src/core2/PackPartition.h`).

**Judge sizes at true size.** The window shows each pixel 2×, so on a laptop the game looks
~3.5× bigger than the 2" screen in your hand. Press `1` for 1× zoom; the recorder's PNGs are
exactly device-sized.

## Development switches

Set at build time by `scripts/dev_flags.py` (sim and core2), compiled out of normal builds:

```sh
START=baby PET=husky pio run -e core2 -t upload   # boot straight into the hatch, then the baby
START=baby pio run -e sim -t exec                 # the same in the simulator
START=egg pio run -e sim -t exec                  # a new egg, ignoring the saved pet
START=teen pio run -e sim -t exec                 # the hatch, then a teen at once
START=signs pio run -e sim -t exec                # the hatch, then a puppy showing the signs of growing up
START=ready pio run -e sim -t exec                # the hatch, then a puppy ready to grow up ("!" and the moment)
HUD=1 pio run -e sim -t exec                      # the developer's status line and needs bars on screen
TEST=kit pio run -e core2 -t upload               # keep the saved pet, but at every boot cure it, end a sulk, fill its needs, add 30 coins
SPEED=60 pio run -e core2 -t upload               # the device's game time runs 60x, for a soak test
```

Either `START` replaces the saved pet with the new one at its first save. A normal build loads
the saved pet (a new egg if there isn't one), so flash without `START` before handing a device
over, or the pet there is replaced. `TEST=kit` is for trying the shop and fetch on a device: flash a normal
build after it. `SPEED` saves times ahead of the real clock, so a normal build after it would hold the pet
still until the real clock caught up: back up the NVS area before a soak and restore it after.

The recorder has two more: `REGIONS=1` draws the tour through dirty regions, as the device does
(compare the two runs with `art/pack/diff_frames.py`), and `FETCH_TRACE=1` prints the fetch beats'
state.

## Simulator controls

| Key / input | Does |
|---|---|
| ← ↓ → | Core2 buttons A / B / C. A or B opens the care panel (meters and actions in one, on the most urgent need); A/C move, B chooses |
| Mouse click | Touch: tap the clock to open the care panel, then tap a slot to choose it (a tap elsewhere closes it); tap the egg (stands a fallen egg up), tap the baby (a boop; in bed it stirs, or wakes once it is dozing) |
| Mouse drag on the egg | Rub it to warm it up |
| Mouse drag on the ball | Flick it: it flies the way you flicked, bounces and rolls; a hard flick sends it out of the room, and the pet fetches it. A plain click tosses it a little way. A pet that's sick, sulking, asleep or worn out only watches. Five fetches in a row and it flops down, puffed |
| Mouse drag on the baby | Stroke it: on the head a head pat; on the body it rolls over for a belly rub. In the bath (B → Bath) it scrubs: foam builds up; then click the jug to rinse |
| Care panel → More | Shop (← / → move, ↓ buys after a check: ↓ yes, ← no), Book (one big sticker beside the page's six; ← / → turn pages, click a thumbnail), Options (sound, screen brightness, the home skin worn, credits). Each has a Back: the last stop of ← / →, or a click on the header |
| Care panel → Treat | With bought treats, opens the treat tin: the daily biscuit and each bought treat; pick one to throw it |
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
- **Where it lives on the device:** the NVS partition, 0x9000, 0x5000 bytes long. `partitions.csv`
  (one large app, no over-the-air slots) keeps it exactly where the board's default table put it,
  so a reflash keeps the pet; `scripts/check_partitions.py` fails the build if it ever moves.
  Before a risky flash, back the save up and, if needed, put it back (`<port>` from
  `ls /dev/cu.usbserial-*`; backups go in the gitignored `nvs_backups/`):
  ```
  ~/.platformio/packages/tool-esptool/esptool --port <port> read-flash 0x9000 0x5000 nvs_backups/<pet>-<date>.bin
  ~/.platformio/packages/tool-esptool/esptool --port <port> write-flash 0x9000 nvs_backups/<pet>-<date>.bin
  ```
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
- The face-down sign is still to confirm on a device (`src/core2/HardwareTuning.h`).
- The ball's spot isn't saved: after a restart it's back at its starting spot.
- Toys and home skins are in the shop as "Soon" (`kToysOnSale` in `Tuning.h`) until their play
  and art arrive; so is tilting to roll the ball.
