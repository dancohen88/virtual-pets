# Project agents

Claude Code subagents defined for this repo, in [`.claude/agents/`](../.claude/agents/). Each
does one recurring job with fixed instructions, so it is checked the same way every time.
This page records why each exists and how to tell whether it still earns its place.

One-off work (building a stage's first firmware, rigging a model) uses improvised agents
instead: a definition only pays off for a job that keeps coming back.

## Register

| Agent | Job | Run when | Added | Next review |
|---|---|---|---|---|
| [`pr-guard`](../.claude/agents/pr-guard.md) | Checks what a push or pull request would publish: personal context (the judgement layer behind the pre-push hook), sound credits, a device-path-check report | Before every push and every pull request (with the drafted text) | 2026-11-29 | After the first update |
| [`device-path-check`](../.claude/agents/device-path-check.md) | Records the preview tour through both render paths for both pets, diffs them, looks at the frames | Before flashing a build whose drawing changed | 2026-11-29 | After the first update |
| [`sound-picks`](../.claude/agents/sound-picks.md) | Sources, builds and credits a slice's device sounds, with B/C takes and review scenes. Runs on Sonnet: a scripted pipeline whose output is reviewed by ear | Each slice that needs new sounds | 2026-12-01 | After the first update |
| [`pet-art`](../.claude/agents/pet-art.md) | Blender pose and prop passes for both pets, wired into the packs, with a review page. Pinned to Opus: art quality comes first | Each slice that needs new art | 2026-12-01 | After the first update |

## Reviewing an agent

At each review, answer five questions per agent and record the outcome below.

1. **Still valid?** Do its instructions match the repo today: file paths, commands, the
   checks' rules, `device-path-check`'s known baseline? Stale instructions are the usual way
   an agent quietly stops working.
2. **Performing?** How often did it run since the last review, and what did it find? A real
   catch (or a credible near miss) is the strongest evidence. A run that missed something
   later found by hand counts against it. Evidence: each session's transcript in
   `~/.claude/projects/<this project>/` records every agent launch and its report.
3. **Still required?** Is the risk still there? (For example, `pr-guard` matters while the
   repo is public; `device-path-check` matters while the device draws through dirty regions.)
   Has something else taken the job over, such as a CI check or a test?
4. **Worth its cost?** Time per run against what it caught. A check that never fires may still
   be worth it if a miss would be expensive (a private detail published); one that is slow and
   finds nothing a test would not is a candidate to retire.
5. **Right model?** Is its `model:` still the cheapest one that does the job well? Recheck
   whenever a new Claude model comes out. Art stays on the top model: art quality comes first.

Outcomes: **keep**, **revise** (say what changed), or **retire** (delete the file, move it
to the history below with the reason).

Checks that need no judgement don't belong in an agent: the exact private terms are blocked
by the pre-push hook (`.githooks/pre-push`), and game-core purity is a CI step
(`.github/workflows/ci.yml`). Agents keep the judgement calls.

## Run log

Agents are read-only, so the session that runs one adds the line. Session transcripts are
deleted after about a month, so this table is the lasting record a review relies on.

| Date | Agent | Commit | Verdict | Caught / notes |
|---|---|---|---|---|
| 2026-11-29 | pr-guard (stand-in) | c933c55 | PASS | Docs-only commit: proves little |
| 2026-11-29 | device-path-check (stand-in) | 73ec821 | DO NOT FLASH | False alarm from the first, prose baseline; led to exact baseline files |
| 2026-11-29 | device-path-check (stale definition) | 73ec821 | FLASH OK | 0 new for both pets |
| 2026-11-29 | pre-push hook (fault test) | planted | BLOCKED | Caught a planted private term and a non-noreply email; as designed, missed an indirect date hint |
| 2026-11-29 | pr-guard (stand-in, blind fault test) | planted | FAIL | Caught all planted faults (a name, an occasion via a date, relationship and age hints, a bad email, an uncredited clip). But one hit named the occasion in plain words: tightened to fixed labels only |
| 2026-11-29 | device-path-check (stand-in, blind fault test) | 94f5d37 + planted | DO NOT FLASH | Caught a planted half-height dirty rectangle: 28 new frames per pet, cause identified, egg baseline still KNOWN |
| 2026-12-01 | sound-picks (first run, Sonnet) | c9e0437 | 3 takes each for flop and boop | Replaced the two sounds the builder rejected with recordings; credits and review scenes complete, checked by analysis. ~134K tokens, 16 min (the Opus sound jobs used 210-290K output tokens). Awaiting the builder's ears |
| 2026-12-01 | pet-art (first run, Opus) | b7a9d2a | Husky belly-up and roll redone | Fixed the lead's critique (tilted, upside-down face, bunched paws): lies flat, face upright, tummy patch with an ink rim, paws in pairs; all other outputs pixel-identical up to EEVEE noise. Caught and fixed a shape-key leak into the pat frames. Self-reported weaknesses: ball paws, a paw touching the cheek, faint pink, a jump between roll2 and roll3. ~189K tokens, 29 min |
| 2026-12-01 | device-path-check | 18fe971 | FLASH OK | 0 new for both pets; new stroke beats pixel-exact across paths; 4 baseline frames now fixed. Not covered: the in-bed rocking state (not in the tour) |
| 2026-12-01 | sound-picks (Sonnet) | 100487a | 6 sleep sounds, 3 takes each | Snores per pet, yawn, mumble, grumble, rustle; 13 credit rows. Flagged its own doubts (sausage snore thin on the speaker, husky snores lack an out-breath). ~169K tokens, 16 min. Awaiting the builder's ears |
| 2026-12-03 | sound-picks (Sonnet) | 5867f1e | 4 bath sounds, 3 takes each | Splash, scrub, rinse, shake-off, all CC0; skipped the curated bath clips as the wrong shape. Cut off by the usage limit once, resumed and finished. ~109K tokens. Awaiting the builder's ears |
| 2026-12-03 | pet-art (Opus) | 370adba | Legs on both pets' belly-up poses | Husky and sausage dog legs now read in the air, husky tummy pink at 1x, paw off the face, smoother roll; frames JSONs byte-identical. Interrupted three times (usage limit, then the computer sleeping twice); the lead finished the last step (packs) and did not get its final pixel compare |
| 2026-12-04 | device-path-check | 81faf79 | DO NOT FLASH | Real catch: the needs card's ink outline sat 1 px outside its dirty box (outline missing or stale on the device), plus a 1 px column at the sliding bed's edge (drawn at a fractional x, box from a whole one). Fixed; the lead re-ran the same diff: 0 new for both pets, 5 baseline frames now fixed and dropped |
| 2026-12-04 | device-path-check | a6a71e8 | FLASH OK | 0 new for both pets after the needs card and bed fixes; husky flashed |
| 2026-12-04 | device-path-check | 664151a | FLASH OK | 0 new; noted the meter bounce and "not sleepy yet" hint aren't in the tour; husky reflashed |
| 2026-12-04 | sound-picks (Sonnet) | 288cf04 | 6 needs-card and strip sounds, 3 takes each | All recorded cuts from clips already on disk (no Freesound key, so no downloads); 10 credit rows covering every take; flagged its own doubts (reversed swish may read as a suck, mouth pops may sound wet, bubble short, strip tick maybe inaudible). Awaiting the builder's ears |
| 2026-12-04 | pet-art (Opus) | 4e24b76 | UI icons (8, grey twins, small versions) and bath props (two-layer tub per pet, 6-frame jug, foam, drop) | Read well at 1x on the lead's check; existing outputs unchanged up to EEVEE noise (5 pack entries one RGB565 step). Self-reported weaknesses: tiny foam on the tub water, two pour frames nearly identical, the sausage dog's jug over the tub handle (the lead stepped it clear in the firmware), stream between the husky's ears. ~247K tokens, 35 min |
| 2026-12-04 | device-path-check | 08e6814 | FLASH OK | 0 new for both pets with the bath and icon art; checked the rinse and strip closely; flagged a dark mark that was the jug's baked drips (intended). Reused a stale scratch folder at first, noticed and re-ran clean. Husky flashed |
| 2026-12-04 | pet-art (Opus) | c18dc5c | Sleep, stir and wake frames for both pets, @zz and sleep head box | Curled husky reads as a dog at 1x; frames JSONs identical, PNGs within EEVEE noise. Caught its own mis-measured points and re-rendered. Self-reported weaknesses: the sausage dog's wake jumps from back to side, the husky's stir paw is lost against its cheek, the rim hides the husky's play-bow legs, the tipped-back sausage head still a little round. ~238K tokens, 43 min |
| 2026-12-04 | device-path-check | 9de3564 | FLASH OK | 0 new for both pets with the sleep poses; checked bed rim, Zs, stir and wake at contact-sheet scale; noted the bed's last slide frame swapping to the bedless room (expected) |
| 2026-12-04 | device-path-check | 8ed1e49 | FLASH OK | 0 new for both pets with the one care panel; looked at all 28 care frames per pet (slide, selection pad, low-meter flash, bounce, tuck-away). Noted stale PNGs from removed beats in the scratch folder (excluded from the diff counts) |
| 2026-12-04 | device-path-check | 9631e4f | FLASH OK | 0 new for both pets with the bowl hunger meter; checked the bubble, panel and flash rings. Noted the tour only shows the bowl empty (the recorded pet is hungry), so its colour fill is never recorded; said the grey bowl reads like a disc at 1x (the builder accepted grey for empty) |
| 2026-12-04 | pr-guard | 5cecd4a | PASS WITH OPEN ITEMS | Stage 5 first push and PR draft: all 54 commits, files, credits and PR text clean. Open items: no device credits screen yet for the BigSoundBank line (issue #7, Stage 6); didn't open the guide PNGs (recorder frames, no text but the clock) |
| 2026-12-05 | sound-picks (Sonnet) | ecbe103 | Alert call per pet (`snd/alert`): sausage dog double bark (BigSoundBank 0612), husky talky "a-woo" (Commons CC0) | Judged by spectrogram only (no listening); B/C takes on the review page. Caught that both packs shared one sound list, which would have dropped the alert on the next rebuild; added per-pet lists (wired into `packs.json` by hand). Flagged the husky clip's Pexels-derived CC0 as the least certain provenance. ~131K tokens, 6 min |
| 2026-12-05 | device-path-check | 60ece67 | FLASH OK | 0 new for both pets with the credits screen and parent menu (11 new beats): each replaces the room cleanly and the room returns whole; text legible. Noted no beats for shop/awards (no views yet) and that the simulator can't exercise deep sleep, timer wakes or alerts. Sausage dog flashed |
| 2026-12-05 | pr-guard | c35ea36 | PASS WITH OPEN ITEMS | Stage 6 first push and PR draft: 14 commits, images, guide, credits clean; the only PIN literal is the simulator demo. Flagged two mild timing hints ("before it's given", "the day after launch"), reworded before the push; confirmed drawing files identical to the device-path-checked 60ece67 |
| 2026-12-05 | sound-picks (Sonnet) | a7de371 | Husky alert replaced: a faster, cut-off rising "a-woo" from BigSoundBank "Dog singing" (B/C from "Dog singing #2") | Removed every trace of the doubtful Commons clip (grep clean); no new credit rows needed. Judged by numbers only. ~37K tokens, 1 min |
| 2026-12-07 | sound-picks (Sonnet) | 9bfebaa | Shop "can't afford" (`cant_afford`, a soft two-note "bu-bup"; wood-tap and "mm-mm" takes) and `page_turn` (paper flick), 3 takes each | Synthesized, so no credits; skipped a menu tick and pointed to `strip_move` instead. Judged by analysis only. ~61K tokens, 2 min. Awaiting the builder's ears |
| 2026-12-07 | pet-art (Opus) | dc457df | Stage 7 UI icons: medicine, more, 5 shop items (+ `_sm` list versions), coin, battery | Ran alongside two other pet-art runs in separate file lanes (no packs.json edits; entries handed back). Reused the sticker run's squeaky chicken; built its own rope (the props one read as a sweet), so the two ropes need reconciling. Lead's check: all read at 1x except the rope (still a stripy sweet at 24 px) and jerky (reads as bacon). Suggested firmware use of `_sm` and coin art, done by the lead. ~170K tokens, 18 min |
| 2026-12-07 | pet-art (Opus, resumed) | e93e1ff | UI icons round 2: layout A sizes (96 / 40 md / 68 chk, each drawn 1:1), bigger medicine and battery, three treasure-chest More candidates; mockup rebuilt in layout A with the real cant_afford takes | Resumed rather than restarted, so no cold start. Found and fixed a stale-transform bug in its own script. Flagged the battery overrunning its redraw box (fixed by the lead). ~62K more tokens (232K total), 11 min |
| 2026-12-07 | pet-art (Opus) | dc457df | Pet looks for both pets: sick (ice bag), medicine (spoon, yuck), sulk (back turned, peek, huff), plump, wet, with blinks and @spoon | Third parallel run, in its own scripts (looks_common.py, <pet>_looks.py) opening the saved .blend read-only, so model scripts untouched; all existing renders byte-identical. Sausage dog sulks lying down (sitting floated its paws). Lead's check: all read at 1x; the sausage dog's back-turned head is a plain ball. Left the two polish notes (they change existing outputs). ~215K tokens, 37 min |
| 2026-12-08 | pet-art (Opus, resumed) | 9b1c345 | Looks fix: the sausage dog's near ear sank into its head (sick, medicine, wet, sulk); the sick dog floated ~10 px; a gloss stripe on the wet ear; the husky's ice bag hid its far ear | The builder caught the ear. The lead's own blind tweak (wrong axis) made it worse, so it went back to the agent that knew the rig: a sign error in its roll values, checked by counting the ear's visible pixels against idle0. Cut off once by the usage limit, resumed. Lead's check: whole ears with outlines at 3x and in the room. ~260K tokens, 15 min |
| 2026-12-08 | device-path-check | 9b1c345 | DO NOT FLASH | 12 new frames, all on sprites drawn scaled (the shop's selected shelf item, the check and bounce previews, a book thumbnail row, a 1 px treat_bonk speck): the known per-tile rounding of scaled drawing, identical by eye in the lead's 3x compare. The builder accepted them into the baseline; re-run 0 new for both pets. Noted the battery cue has no beat in the tour. Sausage dog flashed |
| 2026-12-08 | pet-art (Opus) | (this commit) | Sausage dog eating: the snout goes down into the bowl (head tipped 35-41 deg and lifted off the neck so the nose clears the floor; bowl nudged; near ear hung clear; the far eye's catchlight, a white speck, hidden) | The builder said the head didn't sit over the bowl. Verified every other output unchanged to render noise; husky pack byte-identical. Lead's check in the simulator: the snout reads in the bowl at 1x. Its own note: the nose is hidden while chewing, so a jaw shape key would read better. ~135K tokens, 15 min |
| 2026-12-07 | pet-art (Opus) | b07732f | Stage 7 stickers: 24 per pet (big 156 px and 48 px thumb, white rim) plus the shared album; new props ball, squeaky_chicken, rope_toy | The longest run of the three parallel ones; owned packs.json, so the lead merged the icons and looks entries after it. Sprite names unpadded (`sticker/0_big`), firmware adjusted. Lead's check in the sim: book, silhouettes and the moment all read for both pets. Its own notes: the sausage dog's thumbs lean on their props, Rub-a-dub's mud reads as spots, husky Roly-poly hides its legs. ~290K context, 47 min of its final stretch |
| 2026-12-08 | pet-art (Opus, resumed) | (this commit) | Sticker round 2: Roly-poly with legs, Splash as a random spray, Old pals as a "30" calendar, First squeak clamped in the jaws, a per-sticker face table (13 sausage dog, 5 husky), mockup notes keyed per build | Cut off once by the usage limit and resumed; nothing half-applied. The builder's paste mixed in round-1 notes (localStorage), so the lead filtered them against old transcripts first; fixed at the source. Lead's check: all four read at 1x, First squeak thumb only just. ~330K tokens in total |
| 2026-12-08 | pet-art (Opus) | (this commit) | Treat art (#21): three thrown treats (cheese, jerky, cookie), the treat tin and its lid, a one-shot excited loop per pet (sausage dog wiggle, husky hop-spin) | Made the tin 304 px, not the briefed 250, since four 74 px cells couldn't fit a 320 px screen; gave its clear inside as points, and the lead re-laid the cells at 68 px with the shop's 40 px pictures. All older entries byte-identical. Kept the sausage dog's near ear whole by flapping it towards the camera only. Lead's check in the simulator at 2x: the tin, the treats and both excited loops read. Its own notes: the wiggle is mostly hump and tail, the husky's crouch and landing look alike, jerky is faint on the night floor. ~262K tokens, 24 min |
| 2026-12-08 | device-path-check | 7856e09 | DO NOT FLASH | 6 new frames (4 sausage dog, 2 husky): more_shop_poor 041 renamed 048 as the beat grew, the shop's scaled cheese in more_shop_soon, a 1 px floor line by the thrown treat, and rotate-zoom seams round the treat at the mouth. Lead's 2x compare: identical by eye. The builder accepted them into the baseline; re-diff 0 new for both pets. Room whole after the tin closes, husky hop-spin clean. Noted: the tin's closing isn't in the tour, and one sim run segfaulted on exit (rerun identical). Sausage dog flashed, then the husky |
| 2026-12-12 | sound-picks (Sonnet) | (this commit) | Ball and fetch (#22), 3 takes each: ball_bounce, ball_wall (a soft bop, replacing the "terrible" egg bonk), ball_grab (a squishy mouthing), far twins of the bounce and grab for the off-screen fetch, patter per pet, skid_husky, puff_sausage, an optional ball_throw | No Freesound key, so BigSoundBank plus clips already in the manifest; patters, skid and throw synthesized (no clean claws-on-wood recording). Added per-pet extras (PET_ONLY in export_device.py); 8 credit rows; ~92 KB in all. Its own doubts: wall A comes from a "balloon" clip, grab A is a wet sponge, the synth claws may sound artificial. Judged by analysis only. ~126K tokens, 8 min. Awaiting the builder's ears |
| 2026-12-12 | pet-art (Opus) | (this commit) | Ball and fetch art (#22): a 24 px ball in four 45° roll frames; per pet a side-on run and carry, 3/4-to-side turns (plain and carrying), a grab with its bite frame, a drop with its release frame, a ready play bow and a puffed pant (both with blink layers), the husky's skid; grab and drop points | Fixed `rig.contact()` to skip non-mesh children. Packs grow ~0.3 MB each. The skid has no dust, so the firmware draws puffs; the sausage dog's snatch is its drop played backwards, no new frames. Lead's check at 2x and in the recorded tour: both pets read, one fix (the skid art carries the ball, so the scene stopped drawing a second). Its own notes: the sausage dog's front-on turn hides its body, the husky's bite shows only a sliver of ball, its play bow hides the front paws. ~307K tokens |
| 2026-12-13 | device-path-check | ba9442a | FLASH OK | 0 new for both pets (sausage dog 771 compared, 66 known; husky 742, 61), none in the ball or fetch beats; matches the lead's own diff. Looked at the fetch frames on contact sheets (about a third read in full): moving and mirrored edges, off-screen exits and returns, the ball and its shadow, the speech bubbles and the skid dust all clean. Noted: no recorder beat for the shop's ball or for several changed scenes (bath, sleep, stroke), covered only by beats of the same name. Husky flashed, then the sausage dog (both at 1877cba) |
| 2026-12-13 | pr-guard | a5f0618 | PASS WITH OPEN ITEMS | Stage 7 PR (49 commits, no remote branch yet). Personal context PASS (diff, messages, title, body); sound credits PASS (every new pick credited, the BigSoundBank line on the device); device path UNCONFIRMED, since FLASH OK was at ba9442a and 1877cba changed text-buffer sizes after. The lead re-diffed at HEAD: 0 new for both pets. Noted: `.vscode/` has no ignore entry |
| 2026-12-13 | pr-guard | 3db4da8 | PASS WITH OPEN ITEMS | The README rewrite, firmware README refresh and docs/pets.png (image viewed: nothing personal), plus the updated PR #26 body. Open item: "at school" in the README hinted at an age group; the lead changed it to "away" |
| 2026-12-13 | pr-guard | 3550cd4 | PASS WITH OPEN ITEMS | The fetch play-test fixes PR (2 commits: TEST=kit ends a sulk; the ball always picks up, tired bubbles). Personal context PASS (diff, messages, title, body; the test schedule's `holiday` is code); sound credits N/A; device path UNCONFIRMED, as device-path-check was still running at 3550cd4 (its result goes in the PR body before merging) |
| 2026-12-13 | device-path-check | 3550cd4 | FLASH OK | 0 new for both pets (sausage dog 771 compared, 66 known; husky 742, 61). The played-out bubbles ("Puff puff", "Phew!") checked in an extra every-frame run: drawn whole, on screen, gone cleanly; two husky skid-dust frames outside the saved tour differ by 7 px (rotated-sprite rounding). Noted: the saved tour never holds a bubble frame, and no beat shows "Too tired" (tests cover it). Sausage dog flashed (TEST=kit) |
| 2026-12-13 | pr-guard | ebbd254 | PASS WITH OPEN ITEMS | Pushing the device-path run-log line to PR #27 and its updated body (both pets play-tested on the device). Personal context PASS; sound credits N/A; device path CONFIRMED (FLASH OK at 3550cd4, only docs since). Open item: `.vscode/` has no ignore entry |
| 2026-12-13 | pr-guard | 2d86e71 | PASS | The `.vscode/` ignore PR (.gitignore only). Personal context PASS; sound credits and device path N/A. No open items |
| 2026-12-13 | pet-art (Opus) | 02d8353 | Teen look concepts (#30): A growth spurt, B just older, C lazy teen, and P puppy (added mid-run, the builder's idea: today's art as the teen) per pet, each plump too, on a true-size review page | `TEEN=` option on both model scripts; baby outputs unchanged (PNGs within 1/255, JSONs identical). Lead's check: A and C read older at 1x, B mostly reads bigger; the puppies read but lose the sausage dog's smug lids, and the husky puppy's head is smaller than a fingertip. Estimated that most launch loops have constants tuned by hand to today's proportions (camera fit, eat, stroke, sleep, bath, fetch). ~251K tokens, 23 min |
| 2026-12-13 | pet-art (Opus) | af98967 | The puppy (#32): every launch loop and point for both pets, today's rig scaled down about its feet (the sausage dog with concept "P"), under the baby/ names; today's art listed as the teen group. Same frame counts, fps and blinks. Review page art/teen/renders/puppy_review.html | Teen frames unchanged (EEVEE noise, worst 1/255; JSONs identical). Packs ~3.95 and ~4.0 MB. Fixed on the way: the sausage dog's teddy-bear face on its back, a wet sheen disc, the husky's clumped back paws, highlights through shut lids. Open for the builder: the husky puppy's head box covers most of it (belly rubs land on the head), the sausage dog puppy sinks low in the tub. Reviewed by eye: reads as a puppy, same dogs. ~3.9M wall-clock ms (64 min) |
| 2026-12-13 | device-path-check | af98967 | DO NOT FLASH (new rounding only) | Puppy art and growing up. Sausage dog 868 compared, 66 differ (8 new); husky 839, 70 (12 new). Every new one is scaled/rotated-sprite rounding: 1-7 px, the spinning treat (134 px) and the shop cheese (320 px, identical by eye when zoomed); 11 known frames now match. Puppy clean in every sampled scene; no teen-group beat outside the moment. To re-run on the final art after the puppy fixes, then the baseline update is the builder's call |
| 2026-12-14 | pet-art (Opus) | 56c5711 | Puppy fixes after review: the husky puppy's head box cut to its head (55% of its pixels outside, 33% with the 10 px slop; was 29%/6%), its back paws apart, both puppies' medicine spoons scaled to them, and inherited husky flaws (an eye on the silhouette in sulk 4 and the medicine yuck; the widow's peak poking past the crown, trimmed in the model for teen and puppy) | Stopped once on a usage limit and was resumed. The peak trim changed forehead shading on most teen husky frames (60-320 px each, nothing moves); every other teen frame within 1/255, all frames JSONs identical except the puppy husky's head box and both @spoon points. Reviewed by eye |
| 2026-12-14 | device-path-check | 56c5711 | DO NOT FLASH (rounding only) | Final puppy art. Sausage dog 868 compared, 66 differ (8 new); husky 839, 69 (12 new). The same rounding as the last run recurs (shop cheese 320 px, spinning treat 99 px, 1 px treat and sleep specks, grow_moment_102), nothing else. Husky features placed from the smaller head box (boop, Zs, bath jug, bubble, ball, "!") all sit right. Awaiting the builder's call on the baseline |
| 2026-12-14 | sound-picks (Sonnet) | (this commit) | Redo of the rejected patter_sausage, patter_husky and tummy_rumble from real recordings, A/B/C each; new review scenes fetch_run and grow_tummy | Freesound public previews (no API key), 9 clips: 7 CC0, 2 CC BY (credited; the device credits screen already points to CREDITS.md). 400-450 Hz high-pass for the small speaker; quiet sources pre-gained so the trim keeps them. Its doubts: the tummy may read as a mid-range grr, the 0.9x husky slowdowns are a guess. Judged by analysis only. ~130K tokens, 10 min. Awaiting the builder's ears |
| 2026-12-14 | device-path-check (Sonnet) | 0ef86c1 | FLASH OK: sausage dog 871 frames, 65 differ (0 new); husky 839, 82 (0 new). Pack read through a PackSource, picture cache budget | Flagged that the recorded tour drives views directly and never trimmed the cache, so the result didn't cover dropping pictures. The lead made the recorder trim between frames and added IMAGE_BUDGET to the sim: at 150 KB (under one background) both pets match their untrimmed runs pixel for pixel on both paths, 0 new against the accepted lists. ~32K tokens, 8 min |
| 2026-12-14 | pr-guard (Sonnet) | 417577c | PASS WITH OPEN ITEMS | Stage 8 PR, 04bdae7..fecf2fa (22 commits): personal context, sound credits and device path all pass. Open items were reading checks only: the last device-path row is FLASH OK at 0ef86c1, and the field-guide link is the published one. ~29K tokens, under 1 min |
| 2026-12-14 | pr-guard (Sonnet) | (this commit) | PASS WITH OPEN ITEMS | After-Stage-8 wrap-up PR (d0d5b71..3a7995a, 3 commits, docs only): personal context PASS, sound credits and device path N/A. Open items: a glance at the build-plan timing lines by someone who knows the private details; the lead also reworded its own review line so it no longer quotes an old hint |
| 2026-12-15 | device-path-check (Sonnet) | 81dc9c9 | FLASH OK | First run with the teen's tour (#40): 0 new for both pets after the teen treat seams were accepted; it looked at every teen_* beat (mouth, bowl, head box). It flagged a segfault at exit in the husky REGIONS=1 run; not reproduced in 13 runs (incl. 6 parallel and MallocScribble), likely two `pio run -t exec` relinking the binary under each other. ~31K tokens, 3 min |
| 2026-12-15 | device-path-check (Sonnet) | 34c59a1 | FLASH OK | The egg guide (#41) and the treat slide (#37): 0 new for both pets after the hand seams were accepted. Looked at every guide beat (card, hand, bubbles, nothing stale after the card) and confirmed no hatching text anywhere; no exit crash this time. ~ 3 min |
| 2026-12-16 | device-path-check (Sonnet) | 92ce021 | DO NOT FLASH (4 new, 1-2 px) | Treat steering, sick tint and sick hints: every sick_* and care_bed beat matches pixel for pixel, so the new vertical-flip path is exact. 4 new 1-2 px specks, all on the moving biscuit in teen treat beats, plus 6 old treat diffs now fixed: the steered positions moved the known rotate-zoom rounding to other frames. Builder accepted: baselines rewritten from this run, then re-checked at 0 new for both pets. ~46K tokens, 3 min |
| 2026-12-16 | device-path-check (Sonnet) | 1c6a8c3 | DO NOT FLASH (3 new, 1-2 px) | Room text in pills (#44 groundwork): hint pill, button bar, clock pill and the panel's label pill come and go with nothing stale in meal, bath, treat and care beats. 3 new 1-2 px specks on the flying biscuit and 4 fixed: the hint's dirty rects change the region tiling, so the known rounding moves. Viewed only some sheets (not the husky's bath/treat or teen beats). ~50K tokens, 3 min |
| 2026-12-16 | device-path-check (Sonnet) | 17444d1 | DO NOT FLASH (3 new, 1-2 px) | Cheap polish fixes (#44): inked star sparkles, keycaps by the sick hint's hand, 8 px bubble margins and the shop's presents all clean in both paths, nothing stale. The same 3 biscuit specks as the run before (baseline not yet refreshed), 4 fixed. Looked at the husky's treat and teen beats this time; the cure's hearts have no beat. ~3 min |
| 2026-12-16 | device-path-check (Sonnet) | 56d4458 | DO NOT FLASH (3 new) | The hatch poof, roomier clock pill and pill badge: hatch_poof clean in both paths for both pets (no stale cloud, bits or drop trails). New: treat_bought_006 at 99 px (the cookie drawn 1 px left on the region path, the same frame and count as the baseline before ac43a06) and two 1 px specks; the lead confirmed the cookie at 8x. ~40K tokens, 3 min |
| 2026-12-17 | device-path-check (Sonnet) | 63c3ea4 | DO NOT FLASH (2 new, 1-2 px) | No bottom key bar while feeding and the wet pet's drips following it: meal, treat and bath beats clean in both paths, nothing left where the bar was. New: a 1 px speck on sausage_dog treat_favourite_012 and 2 px on husky teen_treat_catch_012 (rotated-treat rounding); 2 fixed. Found stale frames from the day before in its scratch folder, cleared them and reran. ~25K tokens, 6 min |
| 2026-12-17 | device-path-check (Sonnet) | c9026ae | DO NOT FLASH (5 new, 1-2 px) | The treat steered over its whole flight: catch, bought and favourite beats smooth into the jaws in both paths, no trail along the new path. The new specks are rotated-treat rounding at the moved positions; 8 baseline frames now match. ~6 min |
| 2026-12-17 | device-path-check (Sonnet) | b095296 | DO NOT FLASH (52 new) | **A real catch:** treat_bonk_078 drew the pet facing right on the device path while it had turned left to eat a missed treat (5458 px): a flip of the same picture wasn't redrawn now that eating mirrors; fixed with a test. The rest 1-3 px rotate-zoom specks, plus three 18-19 px single rows at the floor line (the mirrored pet's bottom edge rounding, checked by the lead). Looked at the new treat_wide and treat_behind beats, adult only. ~3 min |
| 2026-12-17 | device-path-check (Sonnet) | b28d4fa | FLASH OK as reported, but 51 new by the rule | The flip fix confirmed: treat_bonk_078 now matches. The rest as expected: 1-3 px rotate-zoom specks and the three floor rows. It called FLASH OK while leaving frames labelled NEW, against its own rule (new differences mean DO NOT FLASH until the baseline is accepted): the lead treated it as DO NOT FLASH. ~3 min |
| 2026-12-17 | device-path-check (Sonnet) | ef3ada8 | FLASH OK (0 new) | The smell lines' own dirty box and the narrower bath box: smelly, bath_tub, rinse, wet and shake identical in both paths for both pets and ages. Noted a gap: smell lines only show while the pet stands still, so their following a trotting pet is not covered by the tour. ~4 min |
| 2026-12-17 | device-path-check (Sonnet) | 4806367 | FLASH OK (0 new) | Pictures' pixels through the PSRAM allocator hook: both pets match the baseline exactly, as expected for a change that moves no pixels. ~5 min |
| 2026-12-17 | device-path-check (Sonnet) | 15ab4fe | FLASH OK (0 new) | The sick guide's "Let me sleep" only once dosed: every sick beat (poorly, medicine, bed, woken, eat, better) matches in both paths for both pets and ages, and "Still poorly..." shows after the medicine. It inferred, without reading the recorder, that the undosed branch is covered. ~9 min |
| 2026-12-17 | device-path-check (Sonnet) | f23841d | FLASH OK (0 new) | The growing-up gate (auto-start only when touched lately): no pixels move, as expected. It looked at the grow beats in the region run for both pets (signs, the "!", the moment, the teen after): clean. The tour starts the moment with a tap, so the gate itself is covered by the host test, not the tour. ~6 min |
| 2026-12-17 | pr-guard (Sonnet) | 7215fee | PASS WITH OPEN ITEMS | Stage 9 branch, first push as a draft pull request (f421e67..7215fee, 60 commits) with the drafted body and the field guide's text: personal context PASS (noreply on every commit, no hits in text, file names or alt text), sound credits N/A, device path confirmed at f23841d. Open item closed by the lead: the credits screen's BigSoundBank line is in Credits.h. Images' drawn text unchecked by it (the lead had looked at the three new ones). ~20 s |
| 2026-12-17 | pr-guard (Sonnet) | f5cc637 | PASS WITH OPEN ITEMS | Recheck before the first push: the run-log and launch-procedure commits, the updated PR body and the #42 soak findings comment. Personal context PASS; credits N/A; device path confirmed. Open item only advisory (launch wording in docs/launch.md is neutral, kept). ~1 min |
| 2026-12-17 | device-path-check (Sonnet) | 61c5316 | FLASH OK (0 new) | The care panel as a floating cream tray (rounded, shadow via the new shadeRect) and the husky's green sick look (code tint plus re-rendered sick and medicine loops). No care, mood or sick frame differs between paths; it looked at the tray up, sliding and tucked away (no residue) and the sick husky (loop and tinted poses the same green, ice bag blue). The lead looked at the key frames too. ~3 min |
| 2026-12-17 | pr-guard (Sonnet) | 417de02 | PASS | The tray and sick-colour commits (ba08de3..417de02) for the open draft PR: personal context PASS (noreply throughout, no hits in code, art scripts, the mockup or the docs), credits N/A, device path confirmed at 61c5316. ~1 min |
| 2026-12-13 | sound-picks (Sonnet) | 55e8786 | Growing up (#34), A/B/C takes: pace_sausage, pace_husky, tummy_rumble, stretch_sausage, stretch_husky, grow_ready, grow_tap, grow_build, grow_pop; two review scenes (signs, moment) | All synthesized (no Freesound key), so no credits; the tummy and stretches are built from mid-range formants because the speaker drops below ~400 Hz, and the agent itself flags them as the likeliest re-rolls. Pace clips 8-9 dB under the rest. Judged by analysis only. ~87K tokens, 3 min. Awaiting the builder's ears |
| 2026-12-21 | pr-guard (Sonnet, effort high) | 00e193a | PASS | Three commits for the open PR #45 (8731125..00e193a: launch docs, agents pin their effort, CLAUDE.md trim) plus the PR text: personal context PASS, credits N/A, device path N/A. Two weak notes, neither a fail: f7a008b dates past agent runs; docs/launch.md's device port names were already published. First run with `effort: high` set in the definition: the transcript shows every request sent at high (before, Sonnet agents always ran at medium). ~20K tokens, 12 s |
| 2026-12-21 | pr-guard (Sonnet, effort high) | 4198876 | PASS WITH OPEN ITEMS | The updated PR #45 description (no new commits): personal context PASS, credits N/A, device path confirmed (15 runs this stage, last FLASH OK at 61c5316, matching the log). Open items only unverifiable-from-repo facts: the 430-test count (the lead read it in the CI log) and the device readings carried over from the old body. ~27K tokens, 23 s |
| 2026-12-22 | device-path-check (Sonnet) | 1570d3c | FLASH OK | The egg screens' smaller redraw boxes (1fb7ca7) and the approved baselines: 0 new, 0 missing for both pets; egg, card and hatch frames looked at, no stale pixels. Notes, none new here: `diff_frames.py` keys frames by beat and number, so repeated beat names collapse (8 and 4 frames skipped; it compared those by full name, identical); hatch_053/054 show a 1-2 px cream strip at the right and bottom edges in both paths (the screen shake); the low-battery cue and the App's own header and hint boxes are never recorded. ~94K tokens, 3 min |
| 2026-12-22 | device-path-check (Sonnet) | fee4e55 | FLASH OK | The sausage dog's larger window (#43), run on the change before it was committed: 0 new, 0 missing for both pets; rain and snow stay inside the glass, no stale strip from the old window, pets pass in front cleanly. Four recordings run at once from the built simulator. Not covered: window weather with the puppy or teen in the room, day snow, the low-battery cue |
| 2026-12-23 | pr-guard (Sonnet) | 698d027 | PASS WITH OPEN ITEMS | The dry run's 19 commits, the new PR #45 description and the results comment for #43: personal context PASS, credits N/A. Device path unconfirmed after fee4e55: no drawing code changed, but the cold new egg changes the welcome beats; the PR text now says so instead of claiming nothing drawn had changed. Also caught the comment saying one check was skipped where its table showed more. Both reworded |
| 2026-12-23 | pr-guard (Sonnet) | b822d09 | PASS WITH OPEN ITEMS | The Stage 9 field guide and README row: personal context PASS, credits and device path N/A (no firmware, pack or sound changes since 698d027). It asked for sources for the guide's dry-run figures (76 minutes, four calls 90 s apart, seven faults, 5.13 V and 64 mA on USB); each was then matched to the #43 results or the recorded readings. ~60K tokens, 1 min |

"Stand-in" means a general-purpose agent following the agent's file, because the session had
loaded an older copy of the definition: editing an agent's file takes effect in the next
session, as a running session keeps the version it first loaded.

## Review history

**2026-12-17, end of Stage 9** (evidence: the run log above, 2026-12-15 to 2026-12-17; transcripts not re-read)
- `device-path-check`: 14 runs: 8 FLASH OK, 6 DO NOT FLASH. One real catch: a pet turned to
  eat a missed treat was drawn facing the old way on the device path (5,458 px), a flip
  that wasn't redrawn; fixed with a test before any device saw it. The other DO NOT FLASH
  runs were 1-5 px specks on rotated, moving treats, each accepted into the baseline: real
  cost, since every one asks the builder to approve a baseline rewrite. Once it reported
  FLASH OK while frames were labelled NEW (the lead overruled it). Still valid and required
  while the device draws through dirty regions; Sonnet does the job. **Revised:** the
  verdict now follows `diff_frames.py`'s exit code, so it can't be argued past. Open, for
  the builder after launch: whether frames under about 5 px on beats already known for
  rotate-zoom rounding should report as specks rather than block. Known tour gaps: smell
  lines following a trotting pet; the growing-up auto-start (host-tested only).
- `pr-guard`: no runs since the Stage 8 pull request; the Stage 9 pull request runs it next.
  Still valid (its paths all exist) and required while the repo is public. **Keep.**
- `pet-art`, `sound-picks`: no runs this stage. Stage 9 needed no new poses or sounds; its art
  and UI work was mockups from improvised briefs (the polish review, the hatch ending, the
  care tray). Both stay for the first update's toys and home skins (#23, #24), which need
  both. Paths still valid. **Keep**, pet-art on Opus, sound-picks on Sonnet.
- **Improvised agents this stage:** an Opus polish review of every tour frame (#44), Sonnet
  field-guide drafting, Opus mockups. A `git worktree` let the lead write a change while a
  device-path check built from the main folder, so the check stayed valid.
- Next review: after the first update.

**2026-12-14, end of Stage 8** (evidence: the run log above, 2026-12-05 to 2026-12-14; transcripts not re-read)
- `pr-guard`: 7 runs, all PASS or PASS WITH OPEN ITEMS. One real catch: a phrase in the README
  rewrite that hinted at the players' ages (reworded before the push). Still valid (its checks
  covered the new sound credits and the device-path rule). Still required while the repo is
  public; quick on Sonnet. **Keep.**
- `device-path-check`: 8 runs: 4 FLASH OK, 4 DO NOT FLASH, each of those for new rounding on
  scaled or rotated sprites (once also a renumbered frame), which the builder accepted into
  the baseline. Its best find
  was a coverage gap, not a pixel: the recorded tour drove the views directly and never
  trimmed the new picture cache, so the lead made the recorder trim. Still valid and
  required while the device draws through dirty regions. Gap for Stage 9: the teen appears
  in the tour only at the end of the growing-up moment, and it now ships at launch, so the
  recorder needs teen beats (care, feeding, fetch). **Keep** on Sonnet.
- `sound-picks`: 6 runs, every clip credited and licence-checked. Three synthesized body
  sounds (the fetch claws twice, the tummy rumble once) were rejected by ear; the redo from
  real recordings was kept. **Revised:** body and surface sounds start from recordings;
  Freesound's public previews stand in when there's no key. The listening backlog is clear:
  the builder kept the last batch on 2026-12-14.
- `pet-art`: 12 runs on Opus across Stages 7-8 (several resumed after usage limits, as the
  progress-note revision intended). Strong art; the misses were found by eye afterwards (the
  sausage dog's sunken ear, the husky puppy's oversized head box), each fixed by a
  follow-up run that measured its fix in pixels. Still valid. **Keep**, on Opus: art
  quality first.
- Next review: end of Stage 9.

**2026-12-05, end of Stage 6** (evidence: the run log above; transcripts not re-read)
- `pr-guard`: 1 real run (Stage 5, PASS WITH OPEN ITEMS) plus the blind test. Still valid: its
  credits-screen rule was written conditionally and now applies (#7 is built this stage).
  Still required while the repo is public; a miss would be expensive, so a quiet record is
  fine. Sonnet still right (it passed the blind privacy test). **Keep.**
- `device-path-check`: about 12 runs since 2026-12-01, cheap, and one real catch (the needs
  card's outline 1 px outside its dirty box, 81faf79), which would have shown on the device.
  Still required while the device draws through dirty regions. Valid: its rule for new tour
  beats covers the credits and parent-menu frames added this stage. **Keep.**
- `sound-picks`: 5 runs, all delivered complete and credited at ~110-170K tokens on Sonnet,
  and the last one caught that both packs shared one sound list. But it broke its own "never
  run build_pack.py" rule, because nothing covered pet-only sounds; and it accepted a
  Pexels-derived "CC0" clip. **Revised:** per-pet sound lists (`sounds_<pet>.json`) in the
  recipe, the lead rebuilds packs, licences checked at their origin, a missing Freesound key
  reported. The real bottleneck is listening: four batches still await the builder's ears.
- `pet-art`: 4 runs on Opus (~190-250K tokens each), good art judged at 1x, honest
  self-reported weaknesses. Interrupted 4 times over 2 runs (usage limits, the computer
  sleeping), once leaving the lead to finish. **Revised:** one pet at a time with a progress
  note in the scratchpad, so a resumed run carries on. Stays on Opus: art quality first.
- **Improvised agents this stage** (four Sonnet briefs: panel fixes + credits, parent menu,
  and the two above were defined): worktree isolation starts the agent's worktree from
  `main`, not the current stage branch, so briefs must have it `git reset --hard
  <stage branch>` first; changes come back as a patch applied with `git apply -3`.
- Next review: end of Stage 8 (after the reflash a few days after launch).

**2026-11-29, test runs at creation**
- `pr-guard`: run on the Stage 5 plan commit. PASS, and it reported hits by category without
  repeating private details, as intended. Keep.
- `device-path-check`: the first run flagged the `cold_40` and `cold_22` frames as new. The
  fault was in its instructions, not the build: the baseline was described in words and
  missed those beats. **Revised:** the baseline is now an exact list of frames per pet
  (`art/pack/region_baseline/`), checked by `diff_frames.py --baseline`, so the verdict no
  longer depends on the agent's judgement. The second run gave FLASH OK, with 0 new
  differences for both pets. Keep.

**2026-11-29, after a critical review of the setup**
- Exact-term checks moved to the pre-push hook and game-core purity to CI, since neither needs
  judgement. `pr-guard` now runs before every push (not only the first), checks the drafted
  pull request text and relies on a `device-path-check` report for the device path.
- Region baselines are keyed by beat and frame, so they survive the recorder renumbering.
- Blind fault tests in throwaway worktrees: all three checks caught their planted faults (run
  log above). `pr-guard` revised: hits are reported with fixed labels only, after a hit
  named a private detail in its explanation. Keep all three.
