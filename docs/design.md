# Virtual Pets: design

Record of the design decisions for two virtual pets on M5Stack Core2 hardware. The design interview is complete (2026-11-23). Remaining details are settled inside the build stage that needs them, and recorded here when they are.

_Last updated: 2026-11-29_

## The project

- **What:** a care-sim virtual pet running on the **M5Stack Core2 v1.3** (ESP32, 320×240 capacitive touchscreen, speaker, vibration motor, BMI270 IMU, battery-backed RTC).
- **Why:** a learning project with two real players. Both expect the pets to have **personality**.
- **Target:** a polished launch build by late December; adults and more content in a first update in January.
- **Hardware:** due ~2026-12-05. Until then, everything is built in a desktop simulator.

## Settled decisions

### Platform & tooling
- **C++ / Arduino framework / PlatformIO / M5Unified** (M5GFX for graphics).
- **Desktop simulator first:** M5GFX renders to an SDL2 window via a PlatformIO `native` env (proven by M5Stack's `lv_m5_emulator`). On Apple Silicon: Homebrew `sdl2` + `pkg-config`, arm64 build flag, `/opt/homebrew` include/lib paths.
- **Hardware abstraction boundary:** game logic never calls M5 APIs directly; it goes through small `Input` / `Display` / `Sound` / `Motion` interfaces with simulator and device implementations.
- **Touch limits (found on hardware):** the Core2's virtual buttons A/B/C register **one touch at a time** (holding two together only ever reports one), and the capacitive panel **calibrates at power-on** (fingers already on it become its baseline). So nothing may depend on simultaneous touches or on holding at boot; hidden gestures are single-tap sequences (the hardware self-test is the knock A, C, A, C within 3 s).
- To verify on first flash: M5Unified's IMU auto-detect with v1.3's BMI270 (README only names Core2 / Core2 v1.1). Don't stack v1.3 on M5 "Base" bottoms (vibration motor interferes).

### Devices & pets
- **Two devices, one pet each**, same firmware. **Per-pet asset packs:** each device stores only its own pet's sprites and voice, plus a small **visitor pack** of the other pet for when they meet.
- **Player 1: the sausage dog, cheeky.**
- **Player 2: the husky, boisterous.** Stylised to match the sausage dog.
- **Both hatch from an egg.**

### Core loop
- **Care sim**, played through **short check-ins**. No mini-games at launch (backlog).
- **Needs:** hunger, affection, energy, hygiene, plus hidden derived **health**. Too little *and* too much both have outcomes, many funny:

  | Need | Too little | Too much |
  |---|---|---|
  | Hunger | thin, grumpy | plump → round |
  | Affection | sulks, turns its back | clingy, follows your finger |
  | Energy | yawns, dozes off mid-visit | hyper, zooms about |
  | Hygiene | smelly cloud → sick | — |
  | *Health* (hidden) | sick after long neglect; runs away if prolonged | — |

- **Branching growth:** how the pet is raised decides what it becomes (egg → baby → teen → adult), with humour built in.
- **Stakes:** sick, sulking, running away, all possible depending on care. **No permanent death.**
- **Recovery takes effort over a day or two, never one tap:** sulk → turns back after a few affectionate visits; sick → medicine + rest across a sleep cycle; run away → leaves a note, put out favourite food, returns sheepish.
- **Personality:** fixed core traits per pet + care-driven moods, expressed through idle behaviours and short **thought bubbles** (weighted random selection). Separate tone per pet.
- **Hardware → actions:** feed = **tap the bowl** → kibble pours → the pet eats *in character* (sausage dog inhales it; husky spills it); **treats are flicked** up the screen and caught or comically missed. Meals fill hunger; treats give happiness and are what make it plump. Affection = stroke on screen (head pat vs belly rub react differently); sleep = rock the device gently; bath = rub to scrub, then **shake the device and the dog shakes itself dry**; play = tilt to roll a ball it chases; medicine = tap. Vibration for thumps, tail-wag rumbles, sneezes.
- **Needs visibility:** behaviour is the main signal; small icon meters in a top strip appear on tap and hide after a few seconds. Health stays hidden.
- **Controls:** the Core2's three touch buttons under the screen. Middle (B) opens an icon strip of actions (feed, treat, bath, sleep, medicine, shop); left/right (A/C) are back/next. Everything else is direct touch on the pet.
- **Gestures: one gesture, context decides, no hidden modes.** Shake while wet = dry off; shake the egg = dizzy wobble (harmless); shake when asleep = wakes grumpy; shake when awake = dizzy and indignant.
- **Evolution tree:** 1 baby, 1 teen (plump via shape key), **3 adults per pet** picked by dominant care pattern: balanced → best self; spoiled → round and lazy; scruffy/neglected → lovable rebel. No adult is a punishment. **Care stats are recorded from day one**; adult art lands in the first update.
- **Shop (must-ship, smallest form):** a simple item list with prices and a buy button; no shopkeeper yet.
  - **Currency:** **coins**, earned from a daily care allowance (more for balanced care, never taken away) **with randomness**, plus **bones** the pet digs up and brings you (worth a random number of coins). No real money, ever.
  - **Launch stock:** 3 treats (each pet has a secret favourite), 2 toys (squeaky toy; rope for tug-of-war by dragging; the ball is free), 2 home skins per pet. More stock comes with updates.
  - **Prices:** treats cheap (a day's care buys a few, used up); toys a few days (permanent); skins about a week of good care (permanent, the big goal).
- **Awards book:** **stickers** from toy play milestones (first squeak, 50 squeaks, won tug-of-war), care firsts and streaks (first bath, a week of breakfasts) and funny moments (caught 20 treats in a row, got plump, shook dry right next to you). ~24 at launch; some **secret** (silhouette until earned). A **completed page unlocks an exclusive item** you can't buy.
- **Ignoring an alert costs nothing extra**; needs just keep draining.
- **Egg care:** the egg must be kept **stable** and **stroked to keep it warm**. Its "down" follows real gravity (IMU): tilt and it leans; past ~35° it topples out of its nest (30° felt twitchy on hardware); tap or tilt to roll it upright. Toppled = cools twice as fast; never damaged. Shaking it = a dizzy wobble, purely cosmetic.
- **Egg temperature** is shown **on the egg** (frost creeping in when cold; rosy glow + gentle heartbeat wobble when warm) plus a small thermometer (**diegetic UI**).
- **Hatching rules** (Stage 2; *defaults* filled in where the design was silent are marked and tunable in `Tuning.h`):
  1. **Incubation:** the egg accumulates *warm time* while its warmth is above a threshold. *Default:* warmth decays with the same asymmetric multipliers as needs, so nights and school don't freeze it.
  2. **First crack** after ~8 h of warm time (not wall-clock time: a cold egg doesn't progress).
  3. **Hatch day** opens at the **next morning's wake time** from the schedule. *Default:* a crack that lands in the evening still waits for the next morning.
  4. **Attention minutes** (only counted once hatch day is open): cumulative time with the screen on and the egg touched or handled in the last ~10 s, across any number of visits. An idle screen doesn't count.
  5. **Extra cracks at 5 and 10 attention minutes; hatch at 15.** Because only interaction counts, the hatch always happens in front of the player.
  6. **Lifecycle:** egg → hatching → baby. Needs only start draining once the baby hatches.
- **Egg art:** one egg per pet, hinting at what's inside (sausage dog: caramel/cocoa patches; husky: grey cap, white base); crack stages 0–3 and a short hatch sequence; rendered upright, with leaning and rolling done on the device by rotating the sprite.
- **Growth after hatching** (baseline: baby ~3 days, teen ~2 weeks, adult ~4 weeks; held at teen until adult art exists) must **feel dynamic**: **growth points** from good care plus milestones (meals, baths, nights slept, play), within a window (e.g. teen in 10–18 days); telltale signs a day before (restless, appetite spikes); transitions happen in front of the player; the wait for adult art is disguised as a "lazy teen phase".

### Time
- **Real time with catch-up:** on wake, elapsed time is read from the RTC and the sim catches up.
- **Away detection:** a **parent-set schedule** (school hours, bedtime) **plus face-down = nap** (gyro).
- **Device mostly in timer sleep**, woken by the RTC alarm; the pet may **alert** (chirp/buzz) only within the schedule.
- **Alert frequency:** between "rare" and "persistent", **adjustable**.
- **Parent menu** on-device (hidden single-tap sequence + PIN; see touch limits): weekday/weekend profiles, holiday switch.
- **Clock:** NTP sync over home Wi-Fi from the parent menu, manual fallback; logic uses **monotonic time** (clock going backwards = zero elapsed).

### Sound
- **Tooling:** ffmpeg (Homebrew). A **Freesound** API key (kept outside the repo at `~/.config/freesound/api_key`) is approved for filling gaps.
- **Dog voices:** barks, growls, whines and the like, plus obvious sounds (eating, snoring, splashing…).
- **Sourcing:** open-licence recordings, curated per pet. Candidates gathered by [`sounds/fetch_sounds.py`](../sounds/fetch_sounds.py) into `sounds/raw/` (BigSoundBank + Wikimedia Commons). Curate in `sounds/curate.html` (generated by [`sounds/make_curate.py`](../sounds/make_curate.py)): pick pet, role, trim points; export JSON.
- **Curation round 1:** 30 clips picked, saved in [`sounds/curation.json`](../sounds/curation.json): sausage dog 6 (barks, growl-barks, sneeze, splash), husky 8 (talk/howl ×2, barks, grumpy bark, whine, panting, yawn), shared 16 (kibble, crunch, lick, sniff, snore loop, squeaky toys, egg cracks, bath water/bubbles, puppy whine, "2 dogs barking" for when the pets meet). Picks went by character, not breed.
- **Processing:** [`sounds/process_sounds.py`](../sounds/process_sounds.py) regenerates `sounds/processed/` from `curation.json`: mono 16-bit 44.1 kHz WAV masters, cut to the selection, dead air trimmed, loudness-matched (−20 dB mean, limiter holding peaks at −1 dB), click-free fades; bark recordings over 4 s auto-split into single barks. 30 picks → 67 masters. Review in `sounds/review.html`. Device-format export comes later; **baby/teen pitch is done at playback by raising the sample rate**, so no pitched copies are stored.
- **Approved:** the processed set as it stands, including the 23-way split of "2 dogs barking".
- **Optional later trims:** snore (65 s), squeaky toy #2 (16 s), bath water (19 s), bath bubbles (18 s), puppy whine (47 s).
- **Egg sound effects (Stage 3):** [`sounds/export_device.py`](../sounds/export_device.py) builds the device set (16 kHz mono 16-bit, loudness-matched, packed into the asset pack) from original synthesized effects ([`sounds/synth_sfx.py`](../sounds/synth_sfx.py), takes reviewed in `sounds/sfx_review.html`, verdicts in [`sounds/sfx_curation.json`](../sounds/sfx_curation.json)) plus recorded picks. Where the synth didn't read as an egg, recorded candidates were curated in `sounds/sfx_curate.html`; picks and trims are in [`sounds/sfx_clips.json`](../sounds/sfx_clips.json). Only the manifest ([`sounds/raw/sfx_manifest.json`](../sounds/raw/sfx_manifest.json)) is committed; `fetch_sounds.py` downloads the audio, so unpicked CC BY candidates are never redistributed.
- **Egg sound picks:** stroke = a close cat purr (the egg hums back when warmed); topple = the onset of a real egg spun on a table; bump = one knock of a cup on a table; righting = one wooden clack, 9 dB down (a soft tock); strain and hatch pop = neighbouring cuts of one egg-hatching foley (crackle, then the break). Dizzy stays synthesized (take C, 6 dB down).
- **Meal and treat sounds (Stage 5), picked after a listen (2026-12-01):** pour, crunch, lick and sniff are cuts of the curated BigSoundBank clips (cereal into a bowl, a raw carrot crunched, mouth noises, a sniff); the review chose the softer takes: one slow sniff, a softer chew for the husky's crunch, and for the sausage dog's gulp the carrot's big bite slowed to 0.85× with no cartoon swallow. The bonk is synthesized, the springier take with a little boing in its tail. The snap (a treat caught) is a real bite into a rusk, a hard biscuit, cut so the crunch lands within 0.15 s of the catch: the synthesized clack didn't read as anything on its own. The husky's crunch plays on each of its 8 bites, 3 dB under the rest and at a slightly random pitch (0.9–1.1) so it doesn't grate. Picks live in `sounds/sfx_curation.json` (takes, from `sfx_review.html`) and `sounds/sfx_clips.json` (recordings, from `sfx_curate.html`).
- **Stroking sounds (Stage 5), after a listen (2026-12-01):** the grunt and sigh are kept; the review chose the shorter, higher take of the awoo (a "woo" that falls away) and calmer, slower panting. The synthesized boop (too jarring) and flop (read as neither a real flop nor a cartoon one) were replaced by recordings: the flop is a body landing on a bed (alternatives: a cartoon "fwump", a cushion fall; not yet re-heard), and after a listen (2026-12-04) the boop is a muted mouth "pup", a round little pop, rather than the plush-toy squeak; it sits below the sigh and grunt so it stays pleasant when repeated. First picks: the husky's head-scratch "awoo" and polite belly-rub panting are cuts of the curated BigSoundBank "Dog singing #1" and "Dogs Breathing"; the sausage dog's belly-rub grunt is a real dog's groan (Freesound, CC0) played 1.15× faster to read as a small dog, and its polite head-pat sigh is a hound's nose sigh as it settles to sleep (Freesound, CC BY); the boop and the flop onto the rug are synthesized. The pet's noise plays when a stroke starts and every 2.5 s while it goes on. B/C takes of all six are on `sounds/sfx_review.html`.
- **Fit each clip to its moment:** effects share one mixer channel and cut each other off, so each clip is trimmed to the time it gets in play: bump ~0.2 s (three play within half a second), topple under 0.3 s (the first bounce comes at 0.33 s), strain ~0.4 s, hatch pop ~0.35 s.
- **Sound lands with the motion:** the righting tock plays as the egg first stands upright (about 0.3 s after the tap, where its overshoot easing first reaches upright), not at the tap; righting has no landing bump.
- **The stroke purr queues** instead of restarting, so rubbing gives a continuous hum that stops soon after the finger lifts.
- **Never block the frame loop on audio:** a clip queued onto a channel whose queue is full is dropped (M5Unified's `playRaw` would otherwise wait for a slot).
- **The Core2 speaker plays little below ~400 Hz.** A low sound gets "virtual bass": saturation adds harmonics the speaker can play, and the ear infers the missing fundamental (the purr: `PICK_FILTERS` in `export_device.py`).
- **Gaps:** sausage dog has no whine, yawn, panting or happy yip of its own (could borrow, pitched); husky has no growl (Commons large-dog growl is a candidate) and no long howl; nothing yet for drinking/lapping, the bath shake-off, burp, tummy rumble or hiccup (the overfeeding jokes).

### Art
- **Blender, pre-rendered to 2D sprites**; no real-time 3D on device.
- **Division of labour:** Claude scripts all modelling, rigging, rendering and conversion via headless Blender (`bpy`); the builder art-directs (moodboards, render feedback, approval). Fallback: the builder hand-sculpts a face if a pet isn't landing.
- **Moodboards** in a reference-board app (BeeRef suggested: free, open source), one per pet, four sections: shape & proportion, material & colour, faces & expressions, personality & humour. Material and faces shared so the pets feel like one world. Brief: [`docs/moodboard-brief.md`](moodboard-brief.md).
- Premium plush toys are a reference for *qualities* (floppy, squashy, fabric-soft, deadpan faces); the creatures themselves are original designs.
- **View:** ¾ view angled toward the player, head can turn to look at you; each pet has its own **home** background. **Static images for now**, maybe a few more later.
- **Animation:** body frames rendered from Blender, **face as swappable layers** (face region rendered per expression for the same frames, composited on device), procedural squash/stretch and gyro wobble on top.
- **Launch animation list per stage:** idle (breathe, blink, tail wag), walk, eat, sleep, happy bounce, being stroked, sulk, sick, bath shake, plump idle; plus shared egg wobble/crack/hatch.
- **Character over smoothness → limited animation:** strong key poses, holds, 8–12 fps, exaggerated squash & stretch and anticipation.
- **Style chosen: cel-shaded with ink outlines** (toon shading in EEVEE, inverted-hull outlines). Flat colour bands also compress well for flash storage. Exploration in [`art/prototype/style_tests.py`](../art/prototype/style_tests.py).

### Screen budget (Stage 3)
- **The screen is tiny:** 2.0" at 320×240 ≈ 200 ppi ≈ 7.9 px/mm; the whole screen is 41 × 31 mm. A fingertip (~10 mm) covers ~80 px.
- **Design for the hand, not the simulator.** The simulator draws each pixel 2× (`M5GFX_SCALE=2`), so on a laptop it shows the game ~3.5× larger than the device. Judge size and readability at true size.
- **Render at final pixel size.** Sprites come out of Blender at the exact size they're drawn; the device only adds small squash/stretch and rotation (resampling softens ink lines, so no big runtime scaling).
- **Minimum detail:** outlines ≥ 2 px; anything under ~3 px disappears.
- **Hero size:** the egg (and later the baby) is the hero: about 55–60% of the screen height. Stage 2's egg was 88×115 px (11×15 mm), too small.
- **Feedback must spill past the finger:** effects under a stroking finger are hidden, so squash bulges sideways and sparkles, hearts and glow fly outward.
- **Colour is RGB565** (16-bit): smooth gradients band, so glows, frost and shadows are drawn as flat cel bands, which matches the style.
- **Text:** the built-in font at size 1 is 1 mm tall; on-screen text is size 2+ or an icon.

### Sprite storage (Stage 3)
- **One asset pack per pet** (`art/packs/<pet>.pack`), built from the renders by [`art/pack/build_pack.py`](../art/pack/build_pack.py), which documents the format. Standard-library Python only, so no installs.
- **Pixels are RGB565** (the display's own format), cropped to the drawn area, with a position relative to an **anchor** (e.g. where the egg touches the floor) so frames line up. For now the pack is compiled into the firmware ([`firmware/scripts/embed_pack.py`](../firmware/scripts/embed_pack.py), `PET=husky` picks the pet); the data partition comes later.
- **Run-length encoded** per row (skip / run / literal / end-of-row ops); cel bands compress well (egg frames ~2.8× smaller). Decoded on first use into a cache (PSRAM on the device).
- **Transparency is a colour key** (magenta) with alpha cut at 50%: the ink outlines hide the hard edge, so no alpha blending is needed. Rotated/scaled sprites use M5GFX's nearest-neighbour rotate-zoom: the anti-aliased one cost ~25 ms a frame on the ESP32 against ~2 ms, and the jaggies don't show at 200 ppi.
- **Flash budget:** the Core2 has 16 MB; firmware uses ~0.5 MB. A pet's launch art (egg, home, baby + teen animations, face layers) is budgeted at **≤ 6 MB**, in its own data partition (set up with the device in Stage 4). Generated packs are build outputs (gitignored); finished packs go on GitHub Releases.
- **Homes are sprites too:** `home/bg`'s anchor marks where the egg sits, so the layout comes from the art.

### Homes (Stage 3)
- **Picked:** the window homes: *tartan dusk* (sausage dog) and *snowy window* (husky). The other concepts stay in `art/homes/` as alternatives.
- **The tartan bed is one piece:** a rolled tartan ring round a matching cushion. It was a loose blanket with a roll on top, which read as two things, a blanket and a bed.
- **The window** was enlarged ~25% after seeing it on the device; the **night lamp** pool blends in five soft steps (a hard-edged pool looked clunky).
- **Nest rim in front:** each home has a `front` overlay (the nest's front rim) drawn over the egg's base, with the egg sunk 3 px and a two-layer contact shadow, so it sits *in* the nest rather than floating on it.
- **Day and night by the clock:** the day room 08:00–16:00, the night room otherwise (winter daylight; times in `Tuning.h`). The night room is cool blue with a warm night-light pool round the nest; sprites are drawn slightly dimmer and cooler to match.
- **Window weather, random per day:** clear, rain or snow (30% each for rain and snow), the same all day. Drawn as particles clipped to the glass, with the window frame drawn over them so the glazing bars sit in front. Costs ~100 KB of flash per pet in total (two backgrounds + frame overlays).

### Egg feel (Stage 3, tuned on hardware)
- **Tilt:** the IMU lean is smoothed (low-pass), has a 3° dead zone and moves the egg ¾ as far as the device (`Tuning.h`); "slightly too sensitive" before.
- **Rocking, not spinning:** leaning rolls the egg on its curved base (rolling without slipping, `fx::rollOffset`), so the base travels with the lean. Turning it about its centre made the base slide the wrong way.
- **Toppling out of the nest:** a quarter turn onto its side, hopping over the rim (24 px, just clear of it) and bouncing down to lie on the cushion in front of it; righting hops back in. The egg swaps from behind the rim to in front of it at the top of each hop, where nothing overlaps, so the swap can't be seen.
- **Calm, not boisterous:** the juice was dialled down twice on hardware: no full flip on topple, small after-bounces, light screen shake, gentle squash, springs damped to ~0.5. The hatch keeps its big moment. Values live in `EggView.cpp` (presentation only, not gameplay).
- **Hearts** when stroked are bigger (they must read past a fingertip).

### Baby rig and idle (Stage 3)
- **Rigid rig:** each pet is built from separate blobs with their own outline shells, so every blob is parented to one bone (root, body, head, ears, tail chain) like a puppet, with no skinning. The rig build fails if any part is left without a bone. Shared code in [`art/lib/rig.py`](../art/lib/rig.py); bones and part map in each `art/models/<pet>.py`.
- **Size: smaller than the egg it came out of.** The husky baby stands 108 px tall (101 wide), about 0.8 of the egg's 136 px, so it looks as if it fitted inside; at egg height (140 px) it looked too big on the device. The sausage dog is long and low instead: 80 px tall, 211 px long (see below). The camera is fitted to the height automatically, and frames render at final size.
- **Idle loop:** 8 frames at 8 fps (a 1 s loop), in limited animation: breathing (a `Breathe` shape key), a small head lift on the in-breath, ears and tail tips lagging the motion that drives them (follow-through). The husky is busy (quick breaths, two wags a loop); the sausage dog is lazy and smug (one slow wag, a slight head tilt, smug lids and raised brow throughout).
- **Blink as a face layer:** for each idle frame, `baby/idle<i>_blink` holds only the eye region re-rendered with the lids shut (~1-2 KB each), drawn over that frame every 2-5 s for 0.15 s, and held while asleep or napping (breathing then slows to half). Closed eyes are a dark lash line over a fur-coloured lid; an outlined lid read as a blank ball.
- **No bed while awake:** each home also renders an *awake* room with the bed removed (`bed=` name prefixes in `run_window_home`, sprites `home/awake_day/night`). It swaps in at the hatch's pop, hidden in the shake and shards, and the baby stands on the bare floor 7 px below the egg's spot (22 and 13 px sat too low on the device). At bedtime (asleep or napping) the bed is back and the baby is in it, sunk 3 px with the rim in front, as the egg was. Tried and dropped on the way: the baby lying in the nest (an awake puppy in bed looked unnatural), a long bed for the long dog (it hid the dog), and standing in front of the bed (the husky's paws landed on its cushion and it looked like it was floating). Proper sleep poses belong to Stage 5. Costs ~60-70 KB per pet.
- **Cost:** ~70 KB of flash per pet for the idle loop and its blinks.
- **The sausage dog must read as a sausage dog, not a generic brown dog.** What does it: a long, low body with a deep chest, legs barely showing under it, a long narrow snout, long ears hanging below the jaw, a tapering tail carrying on the line of the back, and a camera swung round to see its side (60° from the front, against the husky's 42°), since a 3/4 view from the front hides the length. Picked from four looks (current, camera only, "dachshund", "cartoon"): halfway between the last two, then the tail tipped up and the camera swung back a little so it is 211 px long, not 267 (which spanned the screen and leaves no room to grow longer later).

### Drawing on the device (Stage 3)
- **Only what changed is redrawn** (dirty rectangles, `petcore/Dirty.h`): views report the boxes of whatever moved, merged and cut into strips that fit two 40 KB tiles in fast internal RAM, each sent by DMA while the next is drawn. A whole frame from PSRAM took ~100 ms; regions run at ~27 ms (30 fps).
- **Checked before every device test:** the preview recorder's `REGIONS=1` mode draws through the same path, so its frames show what the device's screen would.

### Baby loop (Stage 5)
- **Vertical slices:** one care action at a time, end to end (props, the baby's animation, the gesture, sound, the need it changes), checked on the device before the next. A slice is done when its new scenes are in the simulator's preview recorder tour too, so the device-path check covers them. Order: feeding and treats; saving the pet (#4); stroking (head pat vs belly rub); sleep (rock the device; the bed returns with a proper sleep pose); bath and shake-dry; needs you can see (icon meters on tap, the B strip as icons).
- **Moods now, stakes later:** Stage 5 shows moods that come straight from the needs (hungry, sleepy, a smelly cloud, plump, sulking with its back turned). Sick, medicine and running away come with daily life in Stage 6.
- **Saving lands early,** right after the first slice, so device testing keeps the same pet across power cycles. The saved format must stay readable as later slices add state.
- **Saving (slice 2):** the whole life (egg, hatch, baby, the routine) is kept, and switching back on carries on exactly as if the device had never been off (catch-up from the save's own clock reading). **Only play is saved:** time alone is replayed by catch-up, so the pet is written within 10 s of being played with (`kSaveMinGapFrames`), at once when the screen goes dark or it reaches a new stage, and not at all while it's left alone; that keeps flash wear tiny. A power cut can lose at most those last seconds: two save slots are written in turn with a checksum, so a half-written save is skipped and the one before it loads. The format grows by appending fields and adding sections (details in `firmware/README.md`, "How saving works"). What's on screen mid-meal or mid-toss isn't saved: food already swallowed is, and an unthrown biscuit stays in the stash. Starting over is development-only for now (`START=egg`); a player-facing "new egg" waits for the stakes in Stage 6.
- **Stroking (slice 3):** stroke the pet with a moving finger. **On the head it's a head pat:** it leans into your hand, eyes closed. **Rubbing its body rolls it over** onto its back, legs in the air, for a belly rub; lift the finger and it rolls back up after a moment. Affection fills **while the finger keeps moving** (about 20 s from empty to full), with hearts floating out past the finger; a single tap is a **boop**: a small reaction and a little affection. **Each pet has a favourite spot** (`PetTraits`): the lazy, smug sausage dog melts for belly rubs (flops over at once, legs paddling, a contented grunt); the boisterous husky loves head scratches (leans in hard, tail a blur, a happy "awoo"). The other spot still works, more politely, for less affection, so finding the favourite is a small discovery. Too much affection (clingy) is a Stage 6 mood. A sleeping or napping pet isn't stroked (the sleep slice decides what a touch does then), and the action strip's "Pet" is a boop. The head is a box from the art (`baby/@headbox0/1`); a touch that starts off the pet never strokes it, so a drag from elsewhere can't. A body rub that brushes the head box only pauses the count to rolling over (found on the device: on the big-headed husky a rub across its body kept clipping the head and never rolled it). **Stroking art:** 8-frame pat and belly loops and a 4-frame roll per pet, plus hearts (`props/heart`, `heart_small`). On its back the face stays upright and turned to camera so it reads at 1x (the husky's first belly pose had an upside-down face and read as a tumble); each shows a pale tummy patch with an ink rim (the husky's soft pink, so it reads at 1x), its legs up in two pairs with shins and paws, not stubs.
- **Sleep (slice 4), decided 2026-12-01:** **B → Sleep brings the bed out** and the pet climbs in; **rock the device gently** and its eyes droop until it drifts off after a few seconds of rocking. A wide-awake pet won't settle and wriggles back out (sleep is for a tired pet or bedtime). **Each sleeps in character:** the lazy sausage dog sprawls on its back, paws in the air, softly snoring; the husky curls up tight, tail over its nose. **A touch while it sleeps** makes it stir (an ear twitch, a sleepy mumble) and settle again; only a shake wakes it early, and then it's grumpy (as already decided for gestures). **It waits for you in the morning:** once it's wake time (or it's rested after a daytime sleep) it dozes on until you tap it, then wakes with a stretch and a yawn and climbs out of bed, a small morning ritual. While it dozes, needs keep draining at the slow sleeping rate, so a pet left until after school isn't punished. **Rocking, as built:** rocking is told apart from holding still, hand tremor and rattling by counting swings of the sideways lean: a reversal of at least 10° at a cradle's pace (0.3–2.5 s a swing). About 4 s of rocking takes its eyes from open to asleep, with slower, heavier blinks and slowing breaths on the way; stop and it perks up again over a few seconds. "Tired" means energy under 75 or bedtime. A pet left in bed unrocked for 12 s climbs back out, and one that isn't sleepy says so ("not sleepy yet") as it wriggles out, so it never looks broken. **A jolt doesn't throw it out of bed** (found on the device: firm rocking jolts a handheld at each turn, which reads as a shake, and the bed slid away mid-lullaby); rough handling just doesn't count as rocking. Being put to bed keeps the screen on (rocking is too gentle to count as a pick-up). Numbers in `Tuning.h` ("Sleep"), to be tuned on the device. **Made visible after the first device try (2026-12-01; "too subtle", the bed "instantly appears"):** asleep, it snores gently every few seconds (each pet its own snore) and with each snore Zs drift up from its head in a diagonal trail, small at the head and growing as they rise ("z Z Z"), flickering out when it wakes. The bed no longer pops in: the packer cuts it out of the two rooms (`home/bed_day/night`) and it slides in from the right as the pet hops up and lands in it, and away again as it hops out. Sounds for drifting off (a contented sigh), stirring (a mumble), a grumpy wake (a grumble), the morning (a yawn) and getting in and out (a rustle). Picked after a listen (2026-12-04): both snores, the yawn and the grumble as first picked; for a stir, two tiny puppy whimpers in a row; for getting in and out of bed, the softer rolling rustle of a comforter pulled up. The sounds: recorded dog snores (one breath per play; the sausage dog's buzzier and louder, the husky's airy and soft, high-passed above 480 Hz so the tiny speaker carries them), a puppy yawn ending in a squeak, a tiny whimper for a stir, a cranky little growl for a grumpy wake and a soft cloth rustle. **Sleep poses (2026-12-04):** the sausage dog asleep on its back in the bed, the belly-rub pose gone limp: front paws flopped on its chest, a hind leg loose in the air, head tipped back with its mouth opening on each snore (its near ear hangs down so the round head doesn't read as a bear's); the husky curled tight side-on, face to camera, its tail wrapped round with the white tip over its nose (a longer tail only the sleep frames show: its real tail is too short to reach). A slow breathing loop, a stir when touched (an ear flick, a paw flex or kick), and the morning ritual (a stretch, a big yawn, up) played in bed before it hops out, ending on its idle pose. The Zs rise from the sleeping head (`baby/@zz`).
- **Bath (slice 5), decided 2026-12-01:** **B → Bath slides a little tub in** (like the bed) and the pet hops in. **Rubbing the pet piles foam** where the finger goes and grubby spots fade; hygiene fills **while the finger scrubs** (about 10 s for a full clean, like stroking fills affection). **A tap on the jug rinses** the foam off, and the pet hops out as the tub slides away, **wet**: dripping, fur droopy. **Shake the device and it shakes itself dry**, droplets spraying, some splashing onto the screen glass; left alone it shakes itself anyway after a while (the "shook dry right next to you" sticker, later). Shake while wet means dry off, not dizzy (one gesture, context decides). **Opposites:** the lazy sausage dog sulks in the water, ears down, merely tolerating it (though it loves foam on its belly); the boisterous husky splashes about and loves it. **The smelly cloud** comes in this slice: wavy green lines rise from the pet when hygiene is low, and go once it's clean. Being wet isn't saved (a power cycle dries it). **Bath sounds, first picks awaiting a listen:** recorded (CC0): a bright tub splash for hopping in and the husky's splashing, a soft soapy sponge squelch for scrubbing (well under the rest, as it repeats every half second), a jug pouring for the rinse, and a real dog shaking itself dry. **Bath art (2026-12-04, after the device try found the drawn jug "ugly" and its animation "crude"):** an aqua enamel tub per pet (round and deep for the husky, chin on the rim; long and shallow for the sausage dog, snout over the far end), in two layers so its near side hides what's sunk in the water, on a contact shadow; a coral jug (it stands out from the tub and both rooms) that lifts off the floor in an arc, leaning back then tipping on the way, pours a stream onto the top of its head (shown at least 0.7 s however little foam there was), then tips back dripping and returns; foam puffs in three sizes.
- **Needs you can see (slice 6), decided 2026-12-03:** the screen belongs to the pet. **A tap on the clock strip at the top (or button A) drops down four icon meters** for a few seconds, then they tuck away. **Each meter is an icon that fills** from the bottom with colour as the need is met (a bone for hunger, a heart for affection, a moon for energy, bubbles for hygiene), with no numbers, and flashes gently when low. **The pet hints too:** when a need gets low, a little thought bubble with that need's icon pops up over it now and then (alongside the smelly cloud). **The B strip becomes icons** (bowl, biscuit, hand, moon, tub): the selected one grows a little and shows its name underneath, so it works for a player who can't read yet. The developer's text HUD (mode line and bars) moves behind a development switch. **Tapping a meter starts that care** (decided 2026-12-04, after the first device try: "cannot interact with it"): the bone brings the bowl, the moon the bed, the bubbles the bath; the heart makes the pet perk up and says "stroke me!". The tapped icon bounces and the card tucks away. **Icon art (2026-12-04, after the device try found the drawn icons "crude"):** rendered in the pets' cel style and judged by silhouette at 1x: a golden bone, the treat's heart, a fat crescent moon, three blue bubbles (bluer than real so a full meter stands apart from the empty grey); for the strip the husky's red bowl from above with kibble, the treat biscuit, an open hand with motion arcs (spaced fingers: touching ones read as a mitten), and the bath's tub with a rubber duck (without it, it read as a cake). Each meter icon has a grey twin with the same outline, so it fills like a glass without breaking its ink; small versions serve the unselected strip slots and the thought bubble; icons never dim at night. Selecting Treat shows its stash in the name ("Treat x3"). **Needs sounds, first picks awaiting a listen:** all quiet recorded cuts, band-limited and rounded: a hand-rub swish slides the card down (its reverse, a little higher and softer, tucks it away), a tongue pop for a meter tap (the loudest of the six, about 9 dB under the pets' noises), one real water bubble for a thought bubble, a soft wood-block tick for each step of the B strip (the quietest, 16 dB under) and a light mouth pop for opening it.
- **Meals (slice 1):** B → Feed → a bowl slides in beside the pet; tap the bowl → kibble pours; the pet eats in character (the sausage dog inhales it in a few big gulps; the husky eats in many messy bites, kibble bouncing onto the floor). Hunger fills gulp by gulp as it eats, not on the tap, and a meal is the same amount of food for both pets. The bowl shows it going down: full, half, low, empty (four states, so each of the sausage dog's three gulps visibly takes food away), and it sits on a small contact shadow like the pet's. Walking away mid-meal keeps what was eaten. **A full pet eats anyway:** food past full turns into a little plumpness.
- **Treats (slice 1):** B → Treat → a biscuit at the bottom of the screen; flick it up. The biscuit waits on the floor just ahead of the pet's face; a toss that arcs and **falls** into its jaws is caught with a snap (only on the way down, like a dog snapping a tossed treat: the mouth is close to the floor, so catching it rising would make a nudge enough). A bad toss bonks its head, or falls short or wide and it eats it off the floor (for now where it lies; trotting over needs walk art). The catch, head and bowl spots come from the art (`baby/@mouth`, `@head`, `@bowl` in the pack). **Every treat gets eaten, whatever the flick**, so a miss is funny, never a loss. Treats give happiness (affection) and are the main source of plumpness. **Daily stash:** until the shop exists, a few treats a day (`kTreatsPerDay`), topped back up (not added to) at each morning's wake time; the shop will later sell extras into the same stash. A secret favourite treat waits for the Stage 7 shop.

## Build plan (ordered stages; dates don't matter)

1. **Foundations:** simulator project, core simulation with tests, time-acceleration debug mode, moodboards, base models of both dogs.
2. **Egg & hatch** in the simulator.
3. **Sprite pipeline + baby art** (Blender → device files, baby animations).
4. **Hardware bring-up** whenever the boards land, alongside the current stage (touch, IMU, speaker, RTC, sleep).
5. **Baby loop on device:** needs, feeding/treats, stroking, sleep, bath + shake-dry, sounds.
6. **Daily life:** schedule, alerts, parent menu, battery.
7. **Shop, currency & awards book.**
8. **Teen & growth system.**
9. **Finish:** second device, soak test with accelerated time, feature freeze, wrap.

After launch: adults, pets meeting, mini-games, more shop stock.

**Field guides:** each stage ends with a field guide for the builder: an interactive page styled as a naturalist's notebook about "the creatures we're building". Sections: what we built, named ideas, a diagram, things to try, and a **GitHub corner** teaching one skill per stage. Each guide has its own stickers to earn.

**Firmware updates:** USB re-flash for launch; over-the-air updates over home Wi-Fi from GitHub Releases from the first update on (a public repo means no login is needed). A failed download must never brick a device.

## Repo, workflow & licences

- **Public GitHub repo**, created in Stage 1, with a neutral name and README; presentable enough to share.
- **Personal context stays out of the repo:** committed files refer to "player 1 / player 2", "the sausage dog / the husky". Anything personal lives in the gitignored `docs/private.md`.
- **Commit sources, not build outputs:** scripts, curation picks, Blender sources committed; anything a script regenerates (processed sounds, renders) gitignored; no Git LFS; finished device asset packs and firmware go on **GitHub Releases**.
- **Third-party sounds:** only clips whose licence allows redistribution are committed (CC0, public domain, CC BY / BY-SA, BigSoundBank's licence, checked 2026-11-23), all credited in [`CREDITS.md`](../CREDITS.md). The fetch script + manifest can recreate any that go missing.
- **Licences:** **MIT** for code; **CC BY-NC 4.0** for original art (pets, homes, stickers); third-party sounds keep their own licences.
- **A branch + pull request per build stage**; merging closes the stage and links its field guide. Small commits within the branch.
- **CI from Stage 1:** GitHub Actions runs host-side tests and builds both pets' firmware on every push; a release workflow attaches per-pet firmware.
- **Tracking:** a GitHub **milestone per stage**, **issues** for tasks and the backlog. This doc stays the source for design decisions.

## Prototype

[`art/prototype/plush_pup.py`](../art/prototype/plush_pup.py) is a plush sausage-dog-inspired pup built entirely from code, proving the scripted-Blender pipeline:

```sh
blender --background --factory-startup --python art/prototype/plush_pup.py
```

Outputs in `art/prototype/renders/`: hero sprite (transparent + soft shadow), normal-vs-plump comparison (one **shape key**), exact 320×240 Core2-size render (+3× blow-up), and an editable `.blend`.

## Decided inside their stages

- ~~Sprite size and on-screen layout (Stage 3).~~ See *Screen budget*.
- ~~Storage format and flash budget (Stage 3).~~ See *Sprite storage*.
- Adult designs per pet (after moodboards; first update).
- Palette (after moodboards).
- Shop and awards-book screens; full sticker list (Stage 7).

## Project backlog

Tracked as GitHub issues, grouped by milestone: [open issues](https://github.com/dancohen88/virtual-pets/issues) · [After launch milestone](https://github.com/dancohen88/virtual-pets/milestone/10). New backlog items go there, not here.
