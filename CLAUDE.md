# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

Two virtual pets (a cheeky sausage dog, a boisterous husky) on M5Stack Core2 handhelds: C++ firmware with a desktop simulator, Blender-scripted cel-shaded art, curated open-licence sounds.

## Before you change anything

- **Game behaviour or design question** → read [`docs/design.md`](docs/design.md) first; it is the single source of truth. Record any new decision there in the same change.
- **Which stage are we in** → the build plan in `docs/design.md`. One branch + pull request per stage (`stage-N-name`), small commits on the branch.
- **Art direction** → [`docs/moodboard-brief.md`](docs/moodboard-brief.md); moodboards live in the gitignored `art/moodboards/`.

## Public repo: privacy guardrail

The repo is public. Committed files describe the players neutrally: "player 1 / player 2", "the sausage dog / the husky", "launch" and "first update". Personal context (who the pets are for, ages, the real occasion) lives only in the gitignored `docs/private.md`; read it for context, never copy from it into a committed file, commit message or PR. Commits use the repo-local GitHub noreply email already configured. Two layers guard every push:
- The pre-push hook (`.githooks/pre-push`; install once per clone with `git config core.hooksPath .githooks`) blocks the exact terms in the gitignored `docs/private-terms.txt`, non-noreply emails and home paths. Keep that list in step with `docs/private.md`.
- Run the `pr-guard` agent before every push and before opening a pull request, giving it the drafted title and body; fix every FAIL first.

Project agents, their run log and review dates are in [`docs/agents.md`](docs/agents.md): after each agent run, add a line to its run log.

## Commands

| Area | Command (run from) |
|---|---|
| Host tests | `pio test -e native` (`firmware/`); one suite: `-f test_catchup` |
| Simulator | `pio run -e sim -t exec` (`firmware/`); keys in `firmware/README.md`. It loads the saved pet from `firmware/sim_saves/`; `START=egg` starts over |
| Device | `pio run -e core2`, flash with `-t upload` (`firmware/`) |
| Pet models | `blender --background --factory-startup --python art/models/<pet>.py` (repo root) |
| Asset packs | `python3 art/pack/build_pack.py` (repo root) → `art/packs/<pet>.pack`; sim picks with `PET=husky` |
| Preview frames | `RECORD=<dir> PET=husky pio run -e sim -t exec` (`firmware/`), tile with `art/pack/contact_sheet.py`; add `REGIONS=1` to render through dirty regions as the device does, and compare the two runs with `art/pack/diff_frames.py`. Before any on-device check, run the `device-path-check` agent, which does all of this for both pets against the known differences in `art/pack/region_baseline/` |
| Sounds | `python3 process_sounds.py` (`sounds/`); restore missing raw clips: `python3 fetch_sounds.py` |

## Architecture

**Firmware** (`firmware/`, PlatformIO envs `native` / `sim` / `core2`):
- `lib/petcore/` is the pure C++ game core. It never includes Arduino or M5 headers; it talks to hardware only through the interfaces in `petcore/Platform.h` and `petcore/Clock.h` (headers are included as `<petcore/...>`). This hardware abstraction boundary is what lets the same game run in `native` tests, the SDL simulator and on the device.
- `src/m5/` holds the M5Unified-backed platform, shared by `sim` and `core2`; `src/sim/` and `src/core2/` are thin entry points.
- Every gameplay number lives in `lib/petcore/src/petcore/Tuning.h`.
- Views (`EggView`) are presentation only: they read state and run juice (`Fx.h`) on real frames, never changing the simulation.
- Asset packs: `art/pack/build_pack.py` documents the format; `petcore/Sprites.*` decodes it, and `test_sprites` holds a golden pack from the Python encoder (a contract test: change both sides together). The M5 colour key needs byte-swapping on the plain-copy path (see `M5Platform.h`).
- On the Core2 the pack lives in its own flash partition (`firmware/partitions.csv`; `scripts/pack_partition.py` adds it to every upload, ~90 s in all). Pictures are read from flash when first drawn and kept, decoded, under a PSRAM budget (`ImageCache`); only the sounds are memory-mapped. The ESP32 maps at most 4 MB of flash as data, so never compile the pack back into the firmware.
- Saving (`petcore/Save.*`): each class saves its own fields in a fixed order. Add new fields only at the END of a `save()`/`load()` pair and new sections under new tags, so older saves still load; `test_save` checks a loaded pet continues bit-for-bit.
- `Simulation` advances in fixed one-minute steps with carried remainders, so catch-up is deterministic however elapsed time is split; the catch-up tests compare bit-for-bit, so keep stepping deterministic. Elapsed time is monotonic (a clock going backwards counts as zero).

**Art** (`art/`): scripts are the source; `renders/` folders are gitignored outputs. `art/lib/toon.py` is the shared toolkit (cel ramp, inverted-hull outlines, shape keys). `art/prototype/pup_model.py` is an older duplicate kept for the prototype scripts. EEVEE gotchas already solved in `toon.py`: keep materials opaque (EEVEE dithers semi-transparency into speckle), give outline shells `visible_shadow = False`, reset shape keys to 0 after creating them, use the Standard view transform.

**Sounds** (`sounds/`): `curation.json` is the source of truth; `process_sounds.py` regenerates `processed/` and `review.html` from it. ffmpeg 9 gotchas: trim silence with `silencedetect` timings (the `silenceremove` filter's options changed in 6.1 and empty the file), and read the *last* `volumedetect` values (ffmpeg prints a throwaway `n_samples: 0` instance first). Baby/teen pitch is applied at playback by raising the sample rate, so no pitched copies are stored.

## Licences and credits

Code is MIT, original art CC BY-NC 4.0 (`LICENSE-ART.md`). Every committed third-party clip is credited in `CREDITS.md`; when adding a clip, add its credit in the same commit. BigSoundBank requires the exact line "Additional sounds: Joseph SARDIN - BigSoundBank.com", which must also appear on the device's credits screen.

## Working style

The builder is learning, GitHub especially: name the concept behind non-obvious git/GitHub or engineering steps in a sentence. Each stage ends with a field guide (an interactive page) covering what was built and one GitHub skill.
