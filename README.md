# Virtual Pets

Two virtual pets, a cheeky sausage dog and a boisterous husky, living on [M5Stack Core2](https://docs.m5stack.com/en/core/Core2_v1.3) handhelds. Each hatches from an egg, needs feeding, stroking, bathing and sleep, and grows up differently depending on how it's cared for. Built as a learning project.

![The sausage dog in its warm striped room and the husky in its snowy one, each with a tennis ball on the floor, as the Core2 draws them](docs/pets.png)

- **Hardware:** M5Stack Core2 v1.3 (ESP32, 320×240 touchscreen, speaker, vibration motor, IMU, real-time clock). One device per pet.
- **Firmware:** C++ with PlatformIO and M5Unified, plus a desktop simulator so the game can be built and tested without a device.
- **Art:** scripted in Blender, cel-shaded, pre-rendered to sprites.
- **Sound:** open-licence recordings and a few synthesized effects, curated and processed with FFmpeg.

## What the pets do

- **The egg:** keep it warm by rubbing it, stand it up when it topples, and be there on hatch day: it hatches only while someone is playing with it.
- **Care:** one panel of meters and actions (Feed, Treat, Pet, Sleep, Bath and More). Stroking gives head pats and belly rubs. A bath is scrub, rinse, then shake the device and it shakes itself dry. You rock it to sleep by tilting the device.
- **Daily life:** the pet follows a weekday and weekend routine and needs less while its owner is away or asleep. It calls, with a bark and a buzz, when it needs something. Left alone too long it gets sick (medicine and a good sleep cure it) or sulks.
- **Coins and the shop:** a daily allowance buys treats, each pet has a secret favourite, and good care earns stickers for a sticker book.
- **Fetch:** flick the ball and the pet chases it, off-screen if it has to. The husky skids to a stop and asks "Again!"; the sausage dog sometimes snatches the ball back.

[docs/design.md](docs/design.md) holds every design decision and the numbers behind them.

## How it works

```mermaid
flowchart LR
    blender["Blender scripts<br>(art/)"] --> packer["build_pack.py"]
    sounds["Curated sounds<br>(sounds/)"] --> packer
    packer -- "one asset pack per pet" --> core["Game core<br>(firmware/lib/petcore)"]
    core --> tests["Host tests"]
    core --> sim["Desktop simulator"]
    core --> device["Core2 device"]
```

The game core is plain C++ that never touches the hardware directly. It talks only to a few small interfaces (display, input, motion, sound, storage and clock), so the same code runs in unit tests on a laptop, in the simulator and on the device. This is called a hardware abstraction boundary.

**Time:** the pet's life advances in fixed one-minute steps. A device switched off for a day catches up on waking and ends exactly where it would have if it had been on all along; a test checks this bit for bit.

**Saving:** the whole life fits in about 420 bytes, written to two flash slots in turn, so a power cut mid-write loses only that write. New fields are only ever added at the end, so older saves keep loading.

**Art:** each pose is a Blender script, rendered to frames and packed into one file per pet that the firmware embeds. Sprites are named, not numbered, so code and art can land in either order: a missing picture falls back to a drawn stand-in.

## Set it up

You need [PlatformIO](https://platformio.org/install/cli) and SDL2 (for the simulator). On macOS:

```sh
brew install platformio sdl2 pkg-config
```

Run these from `firmware/`:

```sh
pio test -e native                           # the game core's tests
pio run -e sim -t exec                       # the simulator (PET=husky for the husky)
pio run -e core2 -t upload                   # build and flash a Core2 (PET=husky for the husky)
```

**The art and sound packs are build outputs**, not stored in the repo. Without them the simulator and the device draw plain stand-ins. To build them you need [Blender](https://www.blender.org) 5.x and FFmpeg. From the repo root: run the Blender scripts whose renders `art/pack/packs.json` lists, then `python3 sounds/fetch_sounds.py` (restores the recorded clips that aren't committed), `python3 sounds/export_device.py` and `python3 art/pack/build_pack.py`.

## Try it in the simulator

The arrow keys are the Core2's three buttons, a mouse click is a touch, and `A`, `D` and `X` tilt and shake the device. `]` speeds time up to a day a second, so a whole day of needs passes in moments. [firmware/README.md](firmware/README.md) has every key and the development switches, such as `START=egg` for a fresh egg.

```sh
RECORD=/tmp/tour PET=husky pio run -e sim -t exec   # record a scripted tour of every screen as PNGs
```

## Repository layout

| Folder | What's there |
|---|---|
| [`firmware/`](firmware/) | The game core (`lib/petcore/`), the M5 platform, the simulator, the device entry point and the tests. [Its README](firmware/README.md) explains time, saving and the egg |
| [`art/`](art/) | Blender scripts for the pets, homes, props and icons; the pack builder; true-size mockup generators for new screens |
| [`sounds/`](sounds/) | Fetching, curating and processing the sounds; `curation.json` is the source of truth |
| [`docs/`](docs/) | [Design decisions](docs/design.md), the [moodboard brief](docs/moodboard-brief.md), the [project's agents](docs/agents.md) and a field guide for each stage |
| [`.githooks/`](.githooks/) | A pre-push check that keeps personal details out of this public repo |

## Status

Built in nine stages, each ending with a pull request and a field guide that explains the ideas behind it and one GitHub skill. The guide links are private to the project's owner.

| Stage | What it adds | Guide |
|---|---|---|
| 1 | Foundations: the simulator, the core simulation with tests, base models of both dogs | [Read](https://claude.ai/artifact/T87DaxLKbAUWinNUxRUBFS) |
| 2 | The egg and the hatch | [Read](https://claude.ai/artifact/HAE3yT1R46oxgZmL9spVKR) |
| 3 | The sprite pipeline, juice, homes, sounds and the baby's art | [Read](https://claude.ai/artifact/RBbi3tQwDCiKejEeMzdGqc) |
| 4 | Hardware bring-up on the Core2: touch, motion, speaker, clock | [Read](https://claude.ai/artifact/JF1t2ncYhmbRhcKsCKy6bG) |
| 5 | The baby on the device: needs, feeding, stroking, sleep, bath, saving | [Read](https://claude.ai/artifact/V6LvdVpVc43WFbHHPdNgYF) |
| 6 | Daily life: routine, alerts, a parent menu, battery and deep sleep, credits | [Read](https://claude.ai/artifact/WEZzhukapyAFqMJTbcFDVv) |
| 7 | The shop, coins, the sticker book, medicine and moods, the treat tin, fetch | [Read](https://claude.ai/artifact/JvfRZkFgeqmyK7z4yrnL5a) |
| 8 | Growing up: a new puppy, the teen, the signs and the moment; the pack in its own flash | [Read](https://claude.ai/artifact/2RvMABvuRutc6Nuw13ue3h) |
| 9 | Finish: a welcome card and hints for the egg, the teen in the preview tour, a long soak test, a launch rehearsal on battery | [Read](https://claude.ai/artifact/6H6JRRRY7C1UUy43KwtCyZ) |

The pets ship in three drops: a launch build (up to Stage 7), a USB reflash a few days later (the teen, toys and home skins), and a first update, also by USB (adults, running away, the two pets meeting). The [build plan](docs/design.md#build-plan-ordered-stages-dates-dont-matter) has the detail.

## How it's built

- **Mockups first:** every new screen or small piece of art is settled in a true-size HTML mockup with yes / no / notes boxes before it's built.
- **Checks before the device:** CI runs the tests and builds both the simulator and the device firmware on every push. Before flashing, the simulator's tour is drawn twice, whole frames and the device's dirty regions, and compared pixel for pixel.
- **Agents:** a few defined Claude Code agents do recurring jobs (pet art, sound picks, the device-path check, a pre-publish privacy check). [docs/agents.md](docs/agents.md) lists them with a log of every run.

## Known limits

- Holding the Core2's power button cuts power in hardware, so up to the last 10 seconds of play can be lost.
- The ball's spot on the floor isn't saved: after a restart it's back at its starting spot.
- Toys and home skins show in the shop as "Soon" until the reflash.

## Licences

Code: [MIT](LICENSE). Original art: [CC BY-NC 4.0](LICENSE-ART.md). Third-party sounds: see [CREDITS](CREDITS.md); the device shows its own credits screen as the licences ask.
