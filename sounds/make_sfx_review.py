"""Build sfx_review.html: a listening page for judging the device sound effects in context.

Usage (from sounds/):
    python3 make_sfx_review.py              # rebuild the device set + variant takes, then the page
    python3 make_sfx_review.py --no-build   # page only, from what is already in device/
    open sfx_review.html

The page is self-contained (every clip is embedded as a base64 WAV data URI), so it works from
file://. For each effect it shows when the game plays it, takes A (shipped), B and C side by
side (export_device.py --variants), a play button per pitch the game uses, and a verdict.
Verdicts save in the browser; "Download sfx_curation.json" (drop it in sounds/) or "Copy
results" (paste to Claude) gets them out, as with curate.html. An existing sfx_curation.json is
preloaded into the page, so re-running this keeps earlier verdicts.

The "when it plays" lines and the in-game sequences are read off EggView.cpp (frame numbers at
~30 fps); update them here if the juice timing there changes. The meal and treat ones were
written before their firmware: re-read them off the baby's view once it plays them.
"""
import base64
import io
import json
import os
import random
import sys
import wave

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import export_device  # noqa: E402

DEVICE = export_device.OUT
OUT_HTML = os.path.join(HERE, "sfx_review.html")
CURATION = os.path.join(HERE, "sfx_curation.json")

# Channels are petcore/Sounds.h's mixer channels (stroke, effect, ambient, chime, voice). A play
# with interrupt replaces what that channel is playing; without, M5Unified queues it until the
# channel is free (playRaw with stop_current_sound = false), which the page's sequence player
# imitates.

# (key, group, when it plays, channel, [(button label, pitch)], source). The first pitch is the
# one the main moment uses; pitch = playback-rate multiplier, as SoundBank::play applies it.
EFFECTS = [
    ("stroke", "warmth",
     "Every time a finger rubs across the egg (at most every 5 frames, so about 5 a second), each "
     "blip at a random pitch between 0.85 and 1.15 so a long rub doesn't sound mechanical; mixed "
     "4 dB under the rest.",
     "stroke", [("1.0", 1.0), ("0.85 lowest", 0.85), ("1.15 highest", 1.15)], "synthesized"),
    ("heartbeat", "warmth",
     "While the egg is warm (warmth 50 or more) and upright: a soft lub-dub every 1.2 s, mixed "
     "12 dB under the rest because it repeats for as long as the egg stays warm.",
     "ambient", [("1.0", 1.0)], "synthesized"),
    ("crack1", "cracks",
     "When the shell gains its 1st crack (after 8 h of warm incubation) and its 3rd (10 attention "
     "minutes into hatch day); cracks alternate crack1, crack2, crack1.",
     "effect", [("1.0", 1.0)], "recorded: BigSoundBank 2205"),
    ("crack2", "cracks",
     "When the shell gains its 2nd crack (5 attention minutes into hatch day); its opening also "
     "forms the start of the hatch pop.",
     "effect", [("1.0", 1.0)], "recorded: BigSoundBank 2206"),
    ("sparkle", "cracks",
     "Layered on top of every crack and of the hatch pop on its own chime channel, and at 1.2 on "
     "top of the fanfare.",
     "chime", [("1.0 cracks, hatch pop", 1.0), ("1.2 fanfare", 1.2)], "synthesized"),
    ("topple", "topple",
     "When the egg is tilted past 35° and falls over: a whoosh into a thud as it tumbles to the "
     "edge of the screen.",
     "effect", [("1.0", 1.0)], "synthesized"),
    ("bump", "topple",
     "Each of the three bounces as a toppled egg lands, rising in pitch as the bounces shrink "
     "(queued behind the whoosh rather than cutting it off), and once at 1.25 when a righted egg "
     "lands back home.",
     "effect", [("1.0 bounce 1", 1.0), ("1.15 bounce 2", 1.15), ("1.3 bounce 3", 1.3),
                ("1.25 righted", 1.25)], "synthesized"),
    ("pop", "topple",
     "When a toppled egg is tilted 15° the other way and rolls back upright, overshooting a little "
     "as it pops up.",
     "effect", [("1.0", 1.0)], "synthesized"),
    ("dizzy", "cold",
     "When the handheld is shaken: the egg swings dizzily for about 2.5 s (a shake does nothing "
     "else).",
     "effect", [("1.0", 1.0)], "synthesized"),
    ("shiver", "cold",
     "While the egg is cold (warmth under 25) and upright: chattering ticks every 1.33 s, mixed "
     "6 dB under the rest.",
     "ambient", [("1.0", 1.0)], "synthesized"),
    ("strain", "hatch",
     "The hatch itself: the egg strains three times, at 1.0, then 1.12, then a deep 0.8 on the "
     "big squash just before the pop.",
     "effect", [("1.0 first", 1.0), ("1.12 second", 1.12), ("0.8 before the pop", 0.8)], "synthesized"),
    ("hatch_pop", "hatch",
     "The moment the shell bursts open (crack2's opening + a big synth pop + a sparkle tail), with "
     "a sparkle on the chime channel too.",
     "effect", [("1.0", 1.0)], "crack2 + synthesized"),
    ("peek", "hatch",
     "The baby peeks out of the shell about 1 s after the pop, pitched up to 1.2 so it sounds like "
     "a baby; the first sound on the voice channel.",
     "voice", [("1.2", 1.2), ("1.0 as recorded (unused)", 1.0)], "recorded: Wikimedia Commons, CC0"),
    ("fanfare", "hatch",
     "The big moment, about 1.9 s after the pop: the shell lands on the baby's head like a hat, "
     "with a 1.2 sparkle on top.",
     "effect", [("1.0", 1.0)], "synthesized"),
    # Meals and treats (Stage 5 slice 1). Planned, not yet read off the firmware: the moments are
    # from docs/design.md, the channels and pitches are suggestions (eating sounds on the voice
    # channel so they never cut the pour off; a random pitch per bite so 8 crunches don't repeat).
    ("sniff", "meal",
     "As the bowl slides in beside the pet: a quick sniff at it.",
     "voice", [("1.0", 1.0), ("1.2 baby pitch", 1.2)], "synthesized"),
    ("pour", "meal",
     "When the bowl is tapped: kibble pours into it (one serving).",
     "effect", [("1.0", 1.0)], "synthesized"),
    ("crunch", "meal",
     "The husky's meal: one crunch on every one of its 8 messy bites (3 dB under the rest because it "
     "repeats), ideally at a random pitch between 0.9 and 1.1.",
     "voice", [("1.0", 1.0), ("0.9 lowest", 0.9), ("1.1 highest", 1.1)], "synthesized"),
    ("lick", "meal",
     "When the bowl is empty: licking it clean.",
     "voice", [("1.0", 1.0), ("1.2 baby pitch", 1.2)], "synthesized"),
    ("gulp", "gulp",
     "The sausage dog's meal: one per gulp, 3 big greedy gulps (a carrot chomp slowed 15% + a "
     "cartoon swallow).",
     "voice", [("1.0", 1.0), ("0.9", 0.9), ("1.1", 1.1)], "recorded chomp (BigSoundBank 1594) + synthesized swallow"),
    ("snap", "treat",
     "A good flick: the biscuit is caught in the mouth with a snap.",
     "effect", [("1.0", 1.0), ("1.2", 1.2)], "synthesized"),
    ("bonk", "treat",
     "A bad flick: the biscuit bonks the pet's head (comic, not painful), then it eats it off the floor.",
     "effect", [("1.0", 1.0), ("1.2", 1.2)], "synthesized"),
    # Stroking (Stage 5 slice 3). Planned before the firmware, from docs/design.md: the favourite
    # spot's noise or the polite one plays as a stroke starts, then about every 2.5 s while it goes
    # on; the flop once as the pet rolls onto its back; the boop on a single tap. Channels and
    # pitches are suggestions (voices on the voice channel, at the baby's 1.2 like the peek).
    ("flop", "stroke_sausage",
     "Rubbing the body rolls the pet onto its back for a belly rub: one soft thump as it lands on the "
     "rug (both pets; the sausage dog flops over at once, it's its favourite).",
     "effect", [("1.0", 1.0), ("1.2", 1.2)], "recorded: a body on a bed (Freesound 428772)"),
    ("grunt", "stroke_sausage",
     "The sausage dog's belly rub, its favourite spot: a contented grunt as the rub starts, then about "
     "every 2.5 s while the finger keeps moving.",
     "voice", [("1.2 baby pitch", 1.2), ("1.0", 1.0)], "recorded"),
    ("sigh", "stroke_sausage",
     "The sausage dog's head pat (polite, not its favourite): a contented sigh through the nose as the "
     "pat starts, then about every 2.5 s.",
     "voice", [("1.2 baby pitch", 1.2), ("1.0", 1.0)], "recorded"),
    ("awoo", "stroke_husky",
     "The husky's head scratch, its favourite spot: a happy 'awoo' as the scratch starts, then about "
     "every 2.5 s while the finger keeps moving.",
     "voice", [("1.2 baby pitch", 1.2), ("1.0", 1.0)], "recorded: BigSoundBank 2450"),
    ("pant", "stroke_husky",
     "The husky's belly rub (polite, not its favourite): happy panting as the rub starts, then about "
     "every 2.5 s; mixed 5 dB under the rest.",
     "voice", [("1.2 baby pitch", 1.2), ("1.0", 1.0)], "recorded: BigSoundBank 1547"),
    ("boop", "stroke_husky",
     "A single tap on the pet (either pet): a boop, a small reaction and a little affection.",
     "effect", [("1.0", 1.0), ("1.2", 1.2)], "recorded: a squeezed plush toy (BigSoundBank 0364)"),
    # Sleep (Stage 5 slice 4). Planned before the firmware, from docs/design.md: a snore on the voice
    # channel every few seconds while the pet sleeps (a gap, not a loop, so it can be interrupted
    # by the stir/grumble/yawn voices); the rustle on the effect channel as it climbs in and out of
    # bed; the voices at the baby's 1.2 like the other voices. Channels and timings are suggestions.
    ("rustle", "sleep_bed",
     "Getting into bed (as the bed comes out and the pet climbs in) and out of it again in the morning: a "
     "soft fabric rustle, once each time.",
     "effect", [("1.0", 1.0), ("1.2", 1.2)], "recorded: Freesound 404903"),
    ("snore_sausage", "sleep_bed",
     "The sausage dog asleep on its back: one snore (an in-snore and a soft out-breath) every few seconds "
     "all night; the louder, comic snorer. 6 dB under the rest because it repeats.",
     "voice", [("1.2 baby pitch", 1.2), ("1.0", 1.0)], "recorded: Freesound 700316"),
    ("snore_husky", "sleep_bed",
     "The husky curled up asleep: one softer, breathier snore every few seconds all night; 9 dB under the "
     "rest because it repeats.",
     "voice", [("1.2 baby pitch", 1.2), ("1.0", 1.0)], "recorded: Freesound 718996"),
    ("mumble", "sleep_stir",
     "A tap on the sleeping pet before wake time: it stirs, murmurs sleepily and settles again (an ear "
     "twitch); quiet.",
     "voice", [("1.2 baby pitch", 1.2), ("1.0", 1.0)], "recorded: Freesound 350593"),
    ("grumble", "sleep_grumpy",
     "Shaken awake early: a short cranky grumble as the pet jolts awake grumpy (a cranky puppy, not "
     "aggressive).",
     "voice", [("1.2 baby pitch", 1.2), ("1.0", 1.0)], "recorded: Freesound 427149"),
    ("yawn", "sleep_morning",
     "Wake time, a tap on the dozing pet: it wakes with a stretch and a yawn with a little squeak on the "
     "end, then climbs out of bed (both pets).",
     "voice", [("1.2 baby pitch", 1.2), ("1.0", 1.0)], "recorded: Freesound 827319"),
    # Bath (Stage 5 slice 5), read off BathScene.cpp: all four on the effect channel at pitch 1.0 except the
    # husky's splashes (0.9-1.1, queued, not interrupting).
    ("bath_splash", "bath_hop",
     "The husky hops into the tub (interrupting what plays), then splashes about every 1.6 to 2.6 s while it "
     "is in (queued, at a random pitch from 0.9 to 1.1). Mixed 5 dB under the rest because it repeats.",
     "effect", [("1.0", 1.0), ("0.9 lowest", 0.9), ("1.1 highest", 1.1)], "recorded: Freesound 398032"),
    ("scrub", "bath_scrub",
     "Every 0.5 s while a finger scrubs the pet in the tub (queued, not interrupting): a soft soapy squelch. "
     "Mixed 9 dB under the rest because it repeats a lot.",
     "effect", [("1.0", 1.0)], "recorded: Freesound 575332"),
    ("rinse", "bath_rinse",
     "A tap on the jug pours water over the pet's head for 1.2 s: the pour, interrupting what plays.",
     "effect", [("1.0", 1.0)], "recorded: Freesound 427392"),
    ("shake_off", "bath_shake",
     "Shaking the device (or leaving it) after the bath: the wet pet shakes itself dry, interrupting what "
     "plays; about a second of flappy ears and spray.",
     "effect", [("1.0", 1.0)], "recorded: Freesound 827540"),
    # Needs you can see (Stage 5 slice 6), planned before the firmware (docs/design.md): small interface
    # sounds on the effect channel, never interrupting the pet's own voice; all well under the rest.
    ("card_down", "needs_card",
     "A tap on the clock strip (or button A): the four icon meters slide down from the top, about 0.2 s. "
     "Mixed 8 dB under the rest.",
     "effect", [("1.0", 1.0)], "recorded: BigSoundBank 0663 (hands rubbing)"),
    ("card_up", "needs_card",
     "The meters tuck back away after a few seconds: the same slide, softer (11 dB under the rest) and "
     "higher, so it reads as going up.",
     "effect", [("1.0", 1.0)], "recorded: BigSoundBank 0663 (hands rubbing), reversed"),
    ("meter_tap", "needs_taps",
     "A tap on a meter icon: it bounces and that care starts. A soft round pop (9 dB under the rest); it "
     "can be tapped several times in a row.",
     "effect", [("1.0", 1.0), ("1.15", 1.15)], "recorded: Freesound 172067 (a tongue pop)"),
    ("bubble", "needs_bubble",
     "A thought bubble with a need's icon pops up over the pet now and then when a need is low: a gentle "
     "bubbly blip (9 dB under the rest), at the baby's 1.2 like the pet's voices.",
     "effect", [("1.0", 1.0), ("1.2 baby pitch", 1.2)], "recorded: BigSoundBank 0183 (a water bubble)"),
    ("strip_move", "needs_strip",
     "The B strip's selection steps to the next icon (it grows and shows its name): a very quiet tick, "
     "16 dB under the rest.",
     "effect", [("1.0", 1.0)], "recorded: Freesound 692828 (a soft wood block)"),
    ("strip_open", "needs_strip",
     "B opens the strip of icons (bowl, biscuit, hand, moon, tub): a soft pop, 13 dB under the rest.",
     "effect", [("1.0", 1.0)], "recorded: Freesound 768890 (a mouth pop)"),
    # Alert calls (Stage 6), read off App::callIfDue: with the screen dark, "snd/alert" plays once on the
    # voice channel (pitch 1.0, interrupting) with a 150 ms buzz, at most every 30 min at the
    # Persistent level. Each pet's pack carries only its own call, named "alert".
    ("alert_sausage", "alert_sausage",
     "The sausage dog needs something and the screen is dark: its call, a cheeky 'hey, you', with a buzz "
     "(not heard here). Heard from across a room, so 1 dB above the other voices; at most every 30 min.",
     "voice", [("1.0", 1.0), ("1.2 baby pitch", 1.2)], "recorded"),
    ("alert_husky", "alert_husky",
     "The husky needs something and the screen is dark: its call, a talky 'a-woo', with a buzz (not heard "
     "here). 1 dB above the other voices; at most every 30 min.",
     "voice", [("1.0", 1.0), ("1.2 baby pitch", 1.2)], "recorded"),
    # Shop and sticker book (Stage 7), read off docs/design.md: synthesized, all three takes ours.
    ("cant_afford", "shop_nope",
     "Buying with too few coins: the price and counter shake and it says 'Need N more'. A gentle, soft "
     "'nope' under 0.5 s: friendly, not a buzzer, not sad. (The old bonk was 'terrible'.)",
     "effect", [("1.0", 1.0)], "synthesized"),
    ("page_turn", "book_pages",
     "Turning a sticker-book page with A or C: a short, quiet paper flick (10 dB under the rest).",
     "effect", [("1.0", 1.0), ("0.9", 0.9), ("1.1", 1.1)], "synthesized"),
    # Fetch and the free ball (Stage 7, issue #22), read off the design.md bullet: timings are guesses until
    # the firmware plays them. FeedScene's treat flick plays nothing on the throw itself, hence ball_throw.
    ("ball_throw", "ball_room",
     "OPTIONAL: the flick, the moment the ball leaves a finger (the treat flick plays nothing today). A light, "
     "quiet whoosh; a plain tap's gentle toss could play it at pitch 1.2 and a hard flick at 0.9.",
     "effect", [("1.0", 1.0), ("0.9 hard flick", 0.9), ("1.2 gentle toss", 1.2)], "synthesized"),
    ("ball_bounce", "ball_room",
     "Every time the ball bounces on the wooden floor (a gentle flick bounces a couple of times, then rolls): "
     "the firmware varies the pitch a little (0.9 to 1.1) and lowers it as the bounces shrink; 3 dB under the rest.",
     "effect", [("1.0", 1.0), ("0.9 low", 0.9), ("1.1 high", 1.1)], "recorded: BigSoundBank 0584"),
    ("ball_wall", "ball_wall",
     "A hard flick up the screen: the ball hits the room's back wall (a soft, round bop, never the egg's "
     "bonk) and drops back to bounce on the floor.",
     "effect", [("1.0", 1.0), ("0.9", 0.9), ("1.1", 1.1)], "recorded: BigSoundBank 1825"),
    ("ball_grab", "ball_room",
     "The pet's mouth closes on the felt tennis ball (picking it up, and again when the sausage dog snatches it "
     "back): a soft, squishy mouthing, not a crunch.",
     "effect", [("1.0", 1.0), ("0.9", 0.9), ("1.1", 1.1)], "recorded: Freesound 575332"),
    ("ball_bounce_far", "ball_out",
     "A long flick sends the ball out of the room: the same bounce heard from out of sight, duller, quieter and "
     "a little roomy (10 dB under the near bounce), once or twice as it lands.",
     "effect", [("1.0", 1.0), ("0.9", 0.9), ("1.1", 1.1)], "recorded: BigSoundBank 0584, muffled"),
    ("ball_grab_far", "ball_out",
     "Out of the room the pet gets the ball: the mouthing heard from out of sight, just before it runs back "
     "in carrying it.",
     "effect", [("1.0", 1.0), ("0.9", 0.9), ("1.1", 1.1)], "recorded: Freesound 575332, muffled"),
    ("patter_sausage", "ball_sausage",
     "While the sausage dog runs after the ball and back with it: a small dog's claws scampering on wooden "
     "boards, one 0.3 s burst of about three quick ticks, repeated every 0.27 to 0.3 s for as long as it runs; "
     "10 dB under the rest. Its own pack only. REDONE from recordings (the synthesized claws were rejected "
     "twice: 'nothing like a dog skittering around'); the 'Fetch: the run' scene plays both dogs back to back.",
     "effect", [("1.0", 1.0), ("0.95", 0.95), ("1.05", 1.05)], "recorded: Freesound 444819"),
    ("patter_husky", "ball_husky",
     "While the husky runs after the ball and back with it: heavier bounding, pads thudding under the claw "
     "ticks, a 0.3 s burst of two uneven strides repeated every 0.3 s for as long as it runs; 8 dB under the "
     "rest. Its own pack only. REDONE from recordings (the synthesized claws were rejected twice).",
     "effect", [("1.0", 1.0), ("0.95", 0.95), ("1.05", 1.05)], "recorded: Freesound 689178"),
    ("skid_husky", "ball_husky",
     "The husky runs back so fast it skids past you on the boards, braking: a scrape of claws, then a soft pad "
     "thump. Its own pack only.",
     "effect", [("1.0", 1.0)], "synthesized"),
    ("puff_sausage", "ball_tired",
     "After about 5 fetches the sausage dog is played out: it flops down panting (one tired puff, a touch above "
     "the stroking pant). The husky reuses its pant. Its own pack only.",
     "voice", [("1.0", 1.0), ("1.2 baby pitch", 1.2)], "recorded: BigSoundBank 1547"),
    # Growing up (Stage 8, issue #34), read off docs/design.md and the mockup (art/growup/): timings are guesses
    # until the firmware plays them. All synthesized. The speaker plays almost nothing under ~400 Hz, so the
    # tummy and the stretch read through mid-frequency formants and bubbles (500-1500 Hz), not bass, and the
    # soft paws are a 500-900 Hz pad, not a click.
    ("pace_sausage", "grow_signs",
     "The day before it grows: the puppy trots a few steps off and back, restless; one clip per trip (about "
     "1.5 s each way). Soft padding paws on a wooden floor, light and quick, no claws (the fetch patter was "
     "'a skittering insect'). Its own pack only; 9 dB under the rest.",
     "effect", [("1.0", 1.0), ("0.95", 0.95), ("1.05", 1.05)], "synthesized"),
    ("pace_husky", "grow_signs",
     "The same trot for the husky puppy: a little heavier and rounder, slower strides. Its own pack only; "
     "8 dB under the rest.",
     "effect", [("1.0", 1.0), ("0.95", 0.95), ("1.05", 1.05)], "synthesized"),
    ("tummy_rumble", "grow_signs",
     "Its tummy rumbles and it jolts: a real stomach growl, gurgly and squelchy (the synthesized grumble was "
     "rejected twice: 'nothing like a grumbling tummy'). REDONE from recordings of real stomachs, cut and "
     "filtered so the growl's harmonics, bubbles and squelch sit in the mids (nothing under 400 Hz). The "
     "'Growing up: the tummy' scene plays it twice, with the jolt's pace after it. Shared.",
     "voice", [("1.0", 1.0), ("1.2 baby pitch", 1.2)], "recorded: Freesound 419790"),
    ("stretch_sausage", "grow_signs",
     "A big stretch up tall, then a wobble: a groan that rises ('nnnngh') and a contented release, no "
     "cracks, pops or creaks (the strain 'sounded like cracking'). The sausage dog's: smaller, higher. Its "
     "own pack only.",
     "voice", [("1.0", 1.0), ("1.2 baby pitch", 1.2)], "synthesized"),
    ("stretch_husky", "grow_signs",
     "The same stretch for the husky: bigger, longer, deeper, with a breathier sigh. Its own pack only.",
     "voice", [("1.0", 1.0), ("1.2 baby pitch", 1.2)], "synthesized"),
    ("grow_ready", "grow_moment",
     "A bouncing '!' appears over the puppy's head: something is about to happen. A bright, curious "
     "'ding-ding!' and a rising twinkle (the boop was 'underwhelming'). About 0.6 s. Shared.",
     "effect", [("1.0", 1.0)], "synthesized"),
    ("grow_tap", "grow_moment",
     "The player taps the pet and the moment begins: an exciting whoosh-up shimmer, about 0.5 s. Shared.",
     "effect", [("1.0", 1.0)], "synthesized"),
    ("grow_build", "grow_moment",
     "About 3 s while the puppy glows and pulses faster and faster: a shimmering riser whose pulses speed "
     "up from 3 to 17 a second, climbing to a peak (not the heartbeat). Shared; 4 dB under the rest so it "
     "doesn't drown the pop.",
     "effect", [("1.0", 1.0)], "synthesized"),
    ("grow_pop", "grow_moment",
     "The white flash where the puppy becomes the teen: a magical burst, bigger and brighter than the hatch "
     "pop, about 0.6 s. The fanfare and sparkle follow it unchanged. Shared.",
     "effect", [("1.0", 1.0)], "synthesized"),
]


def rub():
    """A 2.4 s rub: a stroke every 0.2 s at the game's random pitch. Seeded, so takes A, B and C
    hear the same pitches (a controlled comparison: only the take changes)."""
    rng = random.Random(3)
    return [[round(0.2 * k, 3), "stroke", round(rng.uniform(0.85, 1.15), 3), "stroke", True] for k in range(12)]


def bites(sound, n, start, gap):
    """`n` bites of `sound` every `gap` seconds from `start`, each at a random pitch in 0.9-1.1
    (seeded, so every take hears the same pitches)."""
    rng = random.Random(5)
    return [[round(start + gap * k, 3), sound, round(rng.uniform(0.9, 1.1), 3), "voice", True] for k in range(n)]


def snores(sound, n, start, gap, pitch=1.2):
    """`n` snores of `sound` from `start`, about every `gap` seconds with a little jitter (seeded, so
    every take hears the same gaps): the game plays one every few seconds, not on a metronome."""
    rng = random.Random(9)
    out, t = [], start
    for _ in range(n):
        out.append([round(t, 3), sound, pitch, "voice", False])
        t += gap + rng.uniform(-0.4, 0.4)
    return out


def scrubs(n, start=0.0, gap=0.5):
    """`n` scrubs every `gap` seconds from `start`, as BathScene plays them (queued, pitch 1.0)."""
    return [[round(start + gap * k, 3), "scrub", 1.0, "effect", False] for k in range(n)]


def splashes(times, seed=11):
    """Husky splashes at the given seconds, each at a random pitch from 0.9 to 1.1 (seeded, so every
    take hears the same pitches), queued like the game's."""
    rng = random.Random(seed)
    return [[t, "bath_splash", round(rng.uniform(0.9, 1.1), 3), "effect", False] for t in times]


# Each sequence event: [seconds, sound, pitch, channel, interrupt], timed from EggView.cpp at
# 30 fps (hit-stop frames included: the hatch timeline pauses 5 frames at the pop).
GROUPS = [
    ("warmth", "Stroking and warmth",
     "A rub over a warm egg: 12 strokes at the game's random pitches over a heartbeat every 1.2 s.",
     rub() + [[0.0, "heartbeat", 1.0, "ambient", False], [1.2, "heartbeat", 1.0, "ambient", False],
              [2.4, "heartbeat", 1.0, "ambient", False]]),
    ("cracks", "Cracks",
     "The three cracks back to back (really hours, then minutes apart), each with its sparkle.",
     [[0.0, "crack1", 1.0, "effect", True], [0.0, "sparkle", 1.0, "chime", False],
      [1.4, "crack2", 1.0, "effect", True], [1.4, "sparkle", 1.0, "chime", False],
      [2.8, "crack1", 1.0, "effect", True], [2.8, "sparkle", 1.0, "chime", False]]),
    ("topple", "Topple and righting",
     "Topple whoosh, then bumps at 1.0, 1.15, 1.3 as it bounces (the first waits for the whoosh "
     "to finish); a pause; the righting pop and the 1.25 bump as it lands home.",
     [[0.0, "topple", 1.0, "effect", True], [0.367, "bump", 1.0, "effect", False],
      [0.7, "bump", 1.15, "effect", False], [0.867, "bump", 1.3, "effect", False],
      [2.2, "pop", 1.0, "effect", True], [2.733, "bump", 1.25, "effect", False]]),
    ("cold", "Dizzy and cold",
     "A shake's dizzy wobble, then (a separate moment) a cold egg shivering every 1.33 s.",
     [[0.0, "dizzy", 1.0, "effect", True], [1.4, "shiver", 1.0, "ambient", False],
      [2.733, "shiver", 1.0, "ambient", False], [4.067, "shiver", 1.0, "ambient", False]]),
    ("hatch", "Hatch",
     "The full 3.6 s hatch: strain ×3 (1.0, 1.12, 0.8), the pop + sparkle, the baby's peek at "
     "1.2, then the fanfare + a 1.2 sparkle.",
     [[0.033, "strain", 1.0, "effect", True], [0.7, "strain", 1.12, "effect", True],
      [1.3, "strain", 0.8, "effect", True], [1.7, "hatch_pop", 1.0, "effect", True],
      [1.7, "sparkle", 1.0, "chime", False], [2.733, "peek", 1.2, "voice", True],
      [3.6, "fanfare", 1.0, "effect", True], [3.6, "sparkle", 1.2, "chime", False]]),
    ("meal", "Meal: the husky",
     "A guess at the timing (the firmware isn't written yet): the bowl slides in and gets a sniff, a "
     "tap pours the kibble, 8 messy bites at random pitches, then a lick of the empty bowl.",
     [[0.0, "sniff", 1.0, "voice", True], [0.8, "pour", 1.0, "effect", True]]
     + bites("crunch", 8, 1.8, 0.38) + [[1.8 + 8 * 0.38 + 0.3, "lick", 1.0, "voice", True]]),
    ("gulp", "Meal: the sausage dog",
     "The same meal for the sausage dog: sniff, pour, then the whole bowl in 3 big gulps and a lick.",
     [[0.0, "sniff", 1.0, "voice", True], [0.8, "pour", 1.0, "effect", True]]
     + bites("gulp", 3, 1.8, 0.65) + [[1.8 + 3 * 0.65 + 0.2, "lick", 1.0, "voice", True]]),
    ("treat", "Treats",
     "Three flicks, as FeedScene plays them: a catch (the snap alone: it's the whole reward); a bonk "
     "off the head, the biscuit drops and it pounces on it (a crunch 0.6 s after it lands); a short "
     "toss that lands on the floor, pounced on the same way.",
     [[0.5, "snap", 1.0, "effect", True],
      [2.0, "bonk", 1.0, "effect", True], [3.0, "crunch", 1.0, "effect", True],
      [4.5, "crunch", 1.0, "effect", True]]),
    ("stroke_sausage", "Stroking: the sausage dog",
     "A guess at the timing (the firmware isn't written yet): a boop; then a belly rub, its favourite: it "
     "flops over at once and grunts as the rub starts and every 2.5 s; it rolls back up, then a polite "
     "head pat with a sigh every 2.5 s.",
     [[0.0, "boop", 1.0, "effect", True], [1.0, "flop", 1.0, "effect", True],
      [1.35, "grunt", 1.2, "voice", True], [3.85, "grunt", 1.2, "voice", True], [6.35, "grunt", 1.2, "voice", True],
      [8.6, "sigh", 1.2, "voice", True], [11.1, "sigh", 1.2, "voice", True]]),
    ("stroke_husky", "Stroking: the husky",
     "The same for the husky: a boop; a head scratch, its favourite, with an awoo as it starts and every "
     "2.5 s; then a polite belly rub: it rolls over (the flop) and pants every 2.5 s.",
     [[0.0, "boop", 1.0, "effect", True], [1.0, "awoo", 1.2, "voice", True], [3.5, "awoo", 1.2, "voice", True],
      [6.0, "awoo", 1.2, "voice", True], [8.3, "flop", 1.0, "effect", True],
      [8.6, "pant", 1.2, "voice", True], [11.1, "pant", 1.2, "voice", True]]),
    ("stroke_boops", "Stroking: ten boops in a row",
     "A player tapping the nose over and over (about 3 a second, as fast as a finger goes), then slower "
     "ones with a sigh between: the boop has to stay pleasant on the tenth.",
     [[0.35 * i, "boop", 1.0 if i % 3 else 1.2, "effect", True] for i in range(10)]
     + [[4.2, "boop", 1.0, "effect", True], [5.4, "sigh", 1.2, "voice", True], [6.6, "boop", 1.0, "effect", True]]),
    # Sleep (Stage 5 slice 4): timings are guesses until the firmware plays them (the sleeping pet's
    # snore gap is "every few seconds", here about 3.5 s).
    ("sleep_bed", "Sleep: going to bed",
     "The bed comes out and the pet climbs in (the rustle), then it snores off: three sausage-dog snores, "
     "then (a different pet) three husky ones, about 3.5 s apart.",
     [[0.0, "rustle", 1.0, "effect", True]] + snores("snore_sausage", 3, 1.8, 3.5)
     + snores("snore_husky", 3, 13.0, 3.5)),
    ("sleep_stir", "Sleep: stirring",
     "A tap on the sleeping pet before wake time: a snore, then it stirs and murmurs, and settles into "
     "another snore. Husky first, then the sausage dog.",
     [[0.0, "snore_husky", 1.2, "voice", False], [2.6, "mumble", 1.2, "voice", True],
      [5.2, "snore_husky", 1.2, "voice", False],
      [9.5, "snore_sausage", 1.2, "voice", False], [12.1, "mumble", 1.2, "voice", True],
      [14.7, "snore_sausage", 1.2, "voice", False]]),
    ("sleep_grumpy", "Sleep: woken grumpy",
     "Shaken awake early: a snore, then a cranky grumble. Sausage dog first, then the husky.",
     [[0.0, "snore_sausage", 1.2, "voice", False], [3.0, "grumble", 1.2, "voice", True],
      [7.5, "snore_husky", 1.2, "voice", False], [10.5, "grumble", 1.2, "voice", True]]),
    ("sleep_morning", "Sleep: morning",
     "Wake time: a snore, a tap on the dozing pet, a yawn, and the rustle as it climbs out of bed. Husky "
     "first, then the sausage dog (the yawn is shared).",
     [[0.0, "snore_husky", 1.2, "voice", False], [3.6, "yawn", 1.2, "voice", True],
      [5.2, "rustle", 1.0, "effect", True],
      [9.0, "snore_sausage", 1.2, "voice", False], [12.6, "yawn", 1.2, "voice", True],
      [14.2, "rustle", 1.0, "effect", True]]),
    ("sleep_repeat_sausage", "Sleep: eight snores, the sausage dog",
     "A night's snoring compressed: the sausage dog's snore eight times, about 3.5 s apart. Is the "
     "eighth (let alone the 200th) still pleasant, or does it grate?",
     snores("snore_sausage", 8, 0.0, 3.5)),
    ("sleep_repeat_husky", "Sleep: eight snores, the husky",
     "The same eight repeats for the husky's softer snore.",
     snores("snore_husky", 8, 0.0, 3.5)),
    # Bath (Stage 5 slice 5), timings from BathScene.cpp: the scrub every 0.5 s, the splash every 1.6-2.6 s.
    ("bath_hop", "Bath: hopping into the tub",
     "The husky hops in with a splash, then splashes about twice more at the game's random pitches and "
     "gaps.",
     [[0.0, "bath_splash", 1.0, "effect", True]] + splashes([2.0, 4.1])),
    ("bath_scrub", "Bath: scrubbing",
     "A finger scrubs for 4 s (a scrub every 0.5 s) while the husky splashes twice: the squelch must "
     "stay soft under the splashes.",
     scrubs(8) + splashes([0.8, 2.9])),
    ("bath_rinse", "Bath: rinsing",
     "A tap on the jug: water pours over the pet's head for 1.2 s.",
     [[0.0, "rinse", 1.0, "effect", True]]),
    ("bath_shake", "Bath: the shake-off",
     "The wet pet shakes itself dry.",
     [[0.0, "shake_off", 1.0, "effect", True]]),
    ("bath_wash", "Bath: the whole wash",
     "Hop in, scrub for 4 s with two splashes, rinse, then the shake-off: the whole slice's sound in order.",
     [[0.0, "bath_splash", 1.0, "effect", True]] + scrubs(8, 1.0) + splashes([2.0, 4.0])
     + [[5.4, "rinse", 1.0, "effect", True], [7.4, "shake_off", 1.0, "effect", True]]),
    ("bath_repeat_scrub", "Bath: ten scrubs",
     "Repetition check: ten scrubs in a row, 0.5 s apart, as in a long scrub. Is it still pleasant on the "
     "tenth?",
     scrubs(10)),
    ("bath_repeat_splash", "Bath: ten splashes",
     "Repetition check: the husky's splash ten times, about 2 s apart at random pitches.",
     splashes([2.0 * k for k in range(10)], seed=13)),
    # Needs you can see (Stage 5 slice 6): timings are guesses until the firmware plays them.
    ("needs_card", "Needs: the card",
     "A tap on the strip: the meters slide down; a few seconds later they tuck away.",
     [[0.0, "card_down", 1.0, "effect", True], [3.5, "card_up", 1.0, "effect", True]]),
    ("needs_taps", "Needs: tapping meters",
     "The card slides down, then a player taps the bone, the heart and the moon in turn, and the bone "
     "three times quickly: the tap has to stay pleasant repeated.",
     [[0.0, "card_down", 1.0, "effect", True], [1.0, "meter_tap", 1.0, "effect", True],
      [2.0, "meter_tap", 1.0, "effect", True], [3.0, "meter_tap", 1.0, "effect", True],
      [4.2, "meter_tap", 1.0, "effect", True], [4.5, "meter_tap", 1.15, "effect", True],
      [4.8, "meter_tap", 1.0, "effect", True], [6.0, "card_up", 1.0, "effect", True]]),
    ("needs_bubble", "Needs: thought bubbles",
     "Three thought bubbles over the pet a few seconds apart (hunger, then bath, then sleep), the baby's "
     "pitch; the second with the sausage dog's sigh to hear it under a pet noise.",
     [[0.0, "bubble", 1.2, "effect", True], [4.0, "bubble", 1.2, "effect", True],
      [4.1, "sigh", 1.2, "voice", True], [8.0, "bubble", 1.2, "effect", True]]),
    ("needs_strip", "Needs: the B strip",
     "B opens the strip, the selection steps right through the five icons (bowl, biscuit, hand, moon, tub) "
     "and back to the start, then it opens again: the step has to stay barely there.",
     [[0.0, "strip_open", 1.0, "effect", True]]
     + [[0.7 + 0.5 * k, "strip_move", 1.0, "effect", True] for k in range(5)]
     + [[4.0, "strip_open", 1.0, "effect", True]]),
    ("needs_repeat_move", "Needs: twenty strip steps",
     "Repetition check: a player flicking through the strip, a step every 0.25 s.",
     [[0.25 * k, "strip_move", 1.0, "effect", True] for k in range(20)]),
    ("needs_repeat_tap", "Needs: ten meter taps",
     "Repetition check: ten taps in a row, 0.35 s apart (as fast as a finger goes).",
     [[0.35 * k, "meter_tap", 1.0 if k % 3 else 1.15, "effect", True] for k in range(10)]),
    # Alert calls (Stage 6): one call, then the same call at the Persistent level's next check, with
    # the pet's other voices for loudness (the call should be noticed but not startling next to them).
    ("alert_sausage", "Alert: the sausage dog",
     "The call alone; then, 4 s later, its grunt and sigh for loudness (the call should sit a touch above "
     "them); then the call again, as at the Persistent level's next check.",
     [[0.0, "alert_sausage", 1.0, "voice", True], [4.0, "grunt", 1.0, "voice", True],
      [6.0, "sigh", 1.0, "voice", True], [9.0, "alert_sausage", 1.0, "voice", True]]),
    ("alert_husky", "Alert: the husky",
     "The call alone; then, 4 s later, its awoo and yawn for loudness (the call should sit a touch above "
     "them); then the call again, as at the Persistent level's next check.",
     [[0.0, "alert_husky", 1.0, "voice", True], [4.0, "awoo", 1.0, "voice", True],
      [6.0, "yawn", 1.0, "voice", True], [9.0, "alert_husky", 1.0, "voice", True]]),
    # Shop and sticker book (Stage 7): timings are guesses until the firmware plays them.
    ("shop_nope", "Shop: not enough coins",
     "Three tries at an item too dear: the nope, again a second later, then a third as a player mashes B. "
     "It must stay friendly on the third.",
     [[0.0, "cant_afford", 1.0, "effect", True], [1.4, "cant_afford", 1.0, "effect", True],
      [2.4, "cant_afford", 1.0, "effect", True]]),
    ("book_pages", "Sticker book: turning pages",
     "A player flicks through four pages with A/C, then back one; the last turn follows a sparkle (a new "
     "page's sticker) for loudness.",
     [[0.0, "page_turn", 1.0, "effect", True], [0.7, "page_turn", 1.0, "effect", True],
      [1.3, "page_turn", 0.9, "effect", True], [1.9, "page_turn", 1.1, "effect", True],
      [2.8, "page_turn", 1.0, "effect", True], [4.0, "sparkle", 1.0, "chime", True]]),
    # Fetch and the free ball (Stage 7, issue #22): timings are guesses until the firmware plays them.
    ("ball_room", "Ball: a gentle flick (the husky)",
     "Flick and let go (the whoosh), the ball bounces three times as the bounces shrink and rolls; the husky "
     "trots over, takes it in its mouth, trots back and drops it near you (one more bounce), then 'Again!'.",
     [[0.0, "ball_throw", 1.0, "effect", True],
      [0.38, "ball_bounce", 1.0, "effect", True], [0.78, "ball_bounce", 0.95, "effect", False],
      [1.1, "ball_bounce", 0.9, "effect", False]]
     + [[1.0 + 0.3 * k, "patter_husky", 1.0, "effect", False] for k in range(5)]
     + [[2.55, "ball_grab", 1.0, "effect", True]]
     + [[2.9 + 0.3 * k, "patter_husky", 1.0, "effect", False] for k in range(4)]
     + [[4.1, "ball_bounce", 1.0, "effect", False], [4.4, "ball_bounce", 0.9, "effect", False],
        [4.9, "alert_husky", 1.0, "voice", True]]),
    ("ball_sausage", "Ball: fetch, the sausage dog",
     "A gentle flick; the sausage dog's tiny quick patter after it, the grab, back with it, the drop; then, as "
     "you reach for it, the snatch back ('Mine!' with the grab) and a second, longer run after the drop.",
     [[0.0, "ball_throw", 1.0, "effect", True], [0.35, "ball_bounce", 1.0, "effect", True],
      [0.72, "ball_bounce", 0.95, "effect", False], [1.0, "ball_bounce", 0.9, "effect", False]]
     + [[0.9 + 0.27 * k, "patter_sausage", 1.0, "effect", False] for k in range(5)]
     + [[2.3, "ball_grab", 1.1, "effect", True]]
     + [[2.6 + 0.27 * k, "patter_sausage", 1.0, "effect", False] for k in range(4)]
     + [[3.8, "ball_bounce", 1.0, "effect", False], [4.1, "ball_bounce", 0.9, "effect", False],
        [4.7, "ball_grab", 1.1, "effect", True], [4.75, "grunt", 1.2, "voice", True]]
     + [[5.3 + 0.27 * k, "patter_sausage", 1.0, "effect", False] for k in range(3)]),
    ("ball_husky", "Ball: the husky skids",
     "The husky runs back with the ball so fast it skids past: the run, the skid, the drop (a bounce), then "
     "'Again!' and the run back out.",
     [[0.0, "ball_grab", 1.0, "effect", True]]
     + [[0.4 + 0.3 * k, "patter_husky", 1.0, "effect", False] for k in range(3)]
     + [[1.35, "skid_husky", 1.0, "effect", True], [2.1, "ball_bounce", 1.0, "effect", True],
        [2.4, "ball_bounce", 0.9, "effect", False], [2.9, "alert_husky", 1.0, "voice", True]]
     + [[3.8 + 0.3 * k, "patter_husky", 1.0, "effect", False] for k in range(3)]),
    ("fetch_run", "Fetch: the run, both dogs",
     "Just the claws, to judge them as dogs: the sausage dog's quick scamper (eight bursts, every 0.28 s), a "
     "pause, then the husky's heavier bounding (eight bursts, every 0.3 s), as FetchScene loops them while a "
     "pet runs. Does each read instantly as a dog running on boards?",
     [[0.28 * k, "patter_sausage", 1.0, "effect", k == 0] for k in range(8)]
     + [[3.6 + 0.3 * k, "patter_husky", 1.0, "effect", k == 0] for k in range(8)]),
    ("ball_wall", "Ball: a hard flick up (the back wall)",
     "A hard flick up the screen: the whoosh, a beat later the ball hits the back wall (the soft bop), falls "
     "and bounces twice on the floor. Three flicks in a row, to hear whether the wall bop stays pleasant.",
     [[3.0 * k + dt, s, p, "effect", True]
      for k in range(3) for dt, s, p in ((0.0, "ball_throw", 0.9), (0.3, "ball_wall", 1.0 + 0.05 * (k - 1)),
                                         (0.75, "ball_bounce", 1.0), (1.1, "ball_bounce", 0.9))]),
    ("ball_out", "Ball: out of the room",
     "A long flick: the ball leaves the room (the whoosh); you hear it land twice out of sight; the husky "
     "dashes off (the patter fades with distance in the game, not here); a muffled pick-up; it comes back in "
     "carrying it and drops it (a near bounce).",
     [[0.0, "ball_throw", 0.9, "effect", True],
      [0.6, "ball_bounce_far", 1.0, "effect", True], [1.05, "ball_bounce_far", 0.9, "effect", False]]
     + [[0.5 + 0.3 * k, "patter_husky", 1.0, "effect", False] for k in range(4)]
     + [[2.6, "ball_grab_far", 1.0, "effect", True]]
     + [[3.3 + 0.3 * k, "patter_husky", 1.0, "effect", False] for k in range(3)]
     + [[4.4, "ball_bounce", 1.0, "effect", False], [4.7, "ball_bounce", 0.9, "effect", False]]),
    ("ball_tired", "Ball: played out, or won't fetch",
     "After the 5th fetch the sausage dog is played out and flops down panting; then (a separate moment) the "
     "husky's pant, the sound it reuses; then a sulking pet that watches the ball go and sighs.",
     [[0.0, "flop", 1.0, "effect", True], [0.35, "puff_sausage", 1.0, "voice", True],
      [3.0, "pant", 1.0, "voice", True],
      [6.0, "ball_throw", 1.0, "effect", True], [6.4, "ball_bounce", 1.0, "effect", False],
      [6.8, "ball_bounce", 0.9, "effect", False], [7.8, "sigh", 1.0, "voice", True]]),
    # Growing up (Stage 8, issue #34): timings are guesses until the firmware plays them.
    ("grow_signs", "Growing up: the signs",
     "The day before it grows, shown now and then. The sausage dog paces off and back (a trip each way), its "
     "tummy rumbles with a jolt, it stretches up tall; then (from 9 s) the husky's own pacing, the same shared "
     "tummy rumble and its stretch. Mid frequencies only: the speaker can't play below ~400 Hz.",
     [[0.0, "pace_sausage", 1.0, "effect", True], [1.9, "pace_sausage", 1.0, "effect", True],
      [4.0, "tummy_rumble", 1.0, "voice", True], [6.0, "stretch_sausage", 1.0, "voice", True],
      [9.5, "pace_husky", 1.0, "effect", True], [11.4, "pace_husky", 1.0, "effect", True],
      [13.5, "tummy_rumble", 1.0, "voice", True], [15.5, "stretch_husky", 1.0, "voice", True]]),
    ("grow_tummy", "Growing up: the tummy",
     "The tummy rumble on its own, twice (the second at the baby pitch, 1.2), then in context: it rumbles, "
     "the pet jolts and paces a trip. Does it say 'stomach' at once, with no motor buzz or bass?",
     [[0.0, "tummy_rumble", 1.0, "voice", True], [2.2, "tummy_rumble", 1.2, "voice", True],
      [4.6, "tummy_rumble", 1.0, "voice", True], [5.6, "pace_sausage", 1.0, "effect", True]]),
    ("grow_moment", "Growing up: the moment",
     "In order: the '!' appears (ready), the player taps (tap), the glow builds for 3 s (build), the white "
     "flash (pop), then the existing fanfare with its 1.2 sparkle. Is the build exciting but clearly below "
     "the pop, and does the pop beat the hatch pop (heard for comparison at the end)?",
     [[0.0, "grow_ready", 1.0, "effect", True], [1.6, "grow_tap", 1.0, "effect", True],
      [2.2, "grow_build", 1.0, "effect", True], [5.2, "grow_pop", 1.0, "effect", True],
      [5.2, "sparkle", 1.0, "chime", False],
      [6.4, "fanfare", 1.0, "effect", True], [6.4, "sparkle", 1.2, "chime", False],
      [9.5, "hatch_pop", 1.0, "effect", True]]),
]


def wav_uri(raw, rate):
    """A .raw clip (s16le mono) as a WAV data URI: the same samples, plus a 44-byte header."""
    buf = io.BytesIO()
    with wave.open(buf, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(raw)
    return "data:audio/wav;base64," + base64.b64encode(buf.getvalue()).decode("ascii")


def load_takes():
    """{"stroke": {"a": {...}, "b": {...}, "c": {...}}, ...} with ms, description and data URI."""
    shipped = json.load(open(os.path.join(DEVICE, "sounds.json")))
    variants = json.load(open(os.path.join(export_device.VARIANTS_OUT, "variants.json")))
    takes = {}
    for key, *_ in EFFECTS:
        m = shipped[key]
        raw = open(os.path.join(DEVICE, m["file"]), "rb").read()
        takes[key] = {"a": {"ms": m["ms"], "desc": "shipped (what export_device.py writes)",
                            "uri": wav_uri(raw, m["rate"])}}
    for vkey, m in variants.items():
        raw = open(os.path.join(export_device.VARIANTS_OUT, m["file"]), "rb").read()
        takes[m["of"]][m["take"]] = {"ms": m["ms"], "desc": m["desc"], "uri": wav_uri(raw, m["rate"]), "file": vkey}
    return takes


PAGE = r"""<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Sound effect review</title>
<style>
:root{--bg:#faf6f1;--card:#fff;--ink:#2b211b;--muted:#7a6a5e;--line:#e8ddd2;--accent:#c7743a;--husk:#3d6f9e;--both:#6b8e4e;--rej:#a33}
@media (prefers-color-scheme:dark){:root{--bg:#1c1814;--card:#26211c;--ink:#f1e9e1;--muted:#a8998c;--line:#3a322b;--accent:#e0955c;--husk:#7fb0dd;--both:#9cc27a;--rej:#e07070}}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--ink);font:15px/1.45 system-ui,-apple-system,sans-serif}
header{position:sticky;top:0;z-index:2;background:var(--bg);border-bottom:1px solid var(--line);padding:12px 16px;display:flex;flex-wrap:wrap;gap:8px 16px;align-items:center}
h1{font-size:18px;margin:0;flex:1 1 auto}.stats{color:var(--muted);font-size:13px}
button{font:inherit;border:1px solid var(--line);background:var(--card);color:var(--ink);border-radius:8px;padding:5px 10px;cursor:pointer}
button:hover{border-color:var(--accent)}button.on{color:#fff;border-color:transparent;background:var(--accent)}
button.on[data-v=keep]{background:var(--both)}button.on[data-v=b],button.on[data-v=c]{background:var(--husk)}button.on[data-v=replace]{background:var(--rej)}
button.on[data-vol=right]{background:var(--both)}
main{max-width:980px;margin:0 auto;padding:16px}
h2{font-size:15px;text-transform:uppercase;letter-spacing:.06em;color:var(--muted);margin:28px 0 4px}
.seq{display:flex;flex-wrap:wrap;gap:6px;align-items:center;margin:0 0 10px}.seq p{margin:0 0 4px;flex:1 1 100%;color:var(--muted);font-size:13px}
.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:12px 14px;margin:0 0 10px}
.top{display:flex;gap:8px;align-items:baseline;flex-wrap:wrap}.title{font-weight:600;font-family:ui-monospace,Menlo,monospace}
.meta{color:var(--muted);font-size:13px}.when{margin:4px 0 8px}
.takes{display:grid;grid-template-columns:repeat(auto-fit,minmax(220px,1fr));gap:8px;margin:0 0 8px}
.take{border:1px solid var(--line);border-radius:10px;padding:8px 10px}.take.picked{border-color:var(--husk);box-shadow:0 0 0 1px var(--husk)}
.take b{font-size:13px}.take .meta{margin:2px 0 6px}.take .pl{font-size:13px;padding:3px 8px;margin:0 4px 4px 0}
.row{display:flex;flex-wrap:wrap;gap:6px;align-items:center;margin-top:6px}.row label{font-size:13px;color:var(--muted)}
input[type=text]{font:inherit;border:1px solid var(--line);background:var(--bg);color:var(--ink);border-radius:8px;padding:4px 8px;min-width:0;flex:1 1 160px}
input[type=text].need{border-color:var(--rej)}.warn{color:var(--rej);font-size:13px}
.hint{color:var(--muted);font-size:13px;margin:0 0 12px}.ctl{display:flex;gap:6px;align-items:center;font-size:13px;color:var(--muted)}
input[type=range]{width:90px;accent-color:var(--accent)}
</style></head><body>
<header><h1>Sound effect review</h1><span class="stats" id="stats"></span>
<span class="ctl"><label for="vol">Volume</label><input type="range" id="vol" min="0" max="1" step="0.05"></span>
<button id="tiny" title="Rolls off the lows below ~400 Hz, roughly what the device's ~1 W speaker can't play">Tiny-speaker filter</button>
<button id="stop">■ Stop</button><button id="copy">Copy results</button><button id="dl">Download sfx_curation.json</button></header>
<main>
<p class="hint">Each effect has three takes: <b>A</b> is what ships, <b>B</b> and <b>C</b> are alternatives at the same loudness. Every ▶ plays the clip
exactly as the device does, at each pitch the game uses (pitch = a faster sample rate, so higher is also shorter). The <b>in game order</b> buttons replay a moment
with its real timing and mixer channels, using one take throughout, or <b>my picks</b>.
The device speaker is a tiny ~1 W mono speaker that barely plays bass, so judge at <b>low volume</b> on laptop speakers (not headphones), or switch on the tiny-speaker filter.
Choices save in this browser; when done, <b>Download sfx_curation.json</b> into <code>sounds/</code>, or <b>Copy results</b> and paste them to Claude.</p>
<div id="list"></div></main>
<script>
const EFFECTS = __EFFECTS__;
const GROUPS = __GROUPS__;
const TAKES = __TAKES__;
const PRELOAD = __PRELOAD__;
const KEY = "pet-sfx-review-v1";
const VERDICTS = [["keep", "Keep A"], ["b", "Pick B"], ["c", "Pick C"], ["tweak", "Tweak (say how)"], ["replace", "Replace with a recorded clip"]];
const VOLUMES = [["quiet", "Too quiet"], ["right", "Right"], ["loud", "Too loud"]];

// Verdicts: start from sfx_curation.json (baked in when the page was built), then let this
// browser's saved copy win wherever it was edited more recently.
let state = {};
for (const r of PRELOAD) state[r.key] = { verdict: r.verdict || null, volume: r.volume || null, notes: r.notes || "", updated: r.updated || "" };
let saved = {}; try { saved = JSON.parse(localStorage.getItem(KEY) || "{}"); } catch (e) {}
for (const [k, s] of Object.entries(saved)) if (!state[k] || (s.updated || "") > (state[k].updated || "")) state[k] = s;
let prefs = { vol: 0.35, tiny: false }; try { Object.assign(prefs, JSON.parse(localStorage.getItem(KEY + "-prefs") || "{}")); } catch (e) {}
const save = () => { try { localStorage.setItem(KEY, JSON.stringify(state)); localStorage.setItem(KEY + "-prefs", JSON.stringify(prefs)); } catch (e) {} stats(); };
const esc = s => String(s).replace(/[&<>"]/g, c => ({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;"}[c]));

// --- audio: Web Audio rather than <audio>, so pitch can be a true resample (playbackRate on a
// buffer source changes speed and pitch together, like the device raising its sample rate)
// and sequences can be scheduled on the audio clock, which is sample-accurate where timers jitter.
let ctx, out, hp; const buffers = {}; let live = [];
function audio() {
  if (ctx) return ctx;
  ctx = new (window.AudioContext || window.webkitAudioContext)();
  out = ctx.createGain(); hp = ctx.createBiquadFilter(); hp.type = "highpass"; hp.frequency.value = 400; hp.Q.value = 0.8;
  out.connect(ctx.destination); route(); out.gain.value = prefs.vol; return ctx;
}
function route() { if (!ctx) return; out.disconnect(); hp.disconnect(); if (prefs.tiny) { out.connect(hp); hp.connect(ctx.destination); } else out.connect(ctx.destination); }
async function buffer(name, take) {
  const t = (TAKES[name][take] ? take : "a"), id = name + "_" + t;
  if (!buffers[id]) {
    const bytes = Uint8Array.from(atob(TAKES[name][t].uri.split(",")[1]), c => c.charCodeAt(0));
    buffers[id] = await audio().decodeAudioData(bytes.buffer);
  }
  return buffers[id];
}
function stopAll() { for (const s of live) { try { s.stop(); } catch (e) {} } live = []; }
function start(buf, pitch, when) {
  const s = ctx.createBufferSource(); s.buffer = buf; s.playbackRate.value = pitch; s.connect(out); s.start(when);
  live.push(s); s.onended = () => { live = live.filter(x => x !== s); }; return s;
}
async function playOne(name, take, pitch) { stopAll(); const b = await buffer(name, take); await ctx.resume(); start(b, pitch, ctx.currentTime + 0.02); }
async function playSeq(events, takeOf) {
  stopAll();
  const bufs = await Promise.all(events.map(e => buffer(e[1], takeOf(e[1]))));
  await ctx.resume();
  const t0 = ctx.currentTime + 0.05, chan = {};
  events.forEach(([t, name, pitch, ch, interrupt], i) => {
    // The device's mixer: interrupt replaces what the channel plays; otherwise wait for it.
    const c = chan[ch] ||= { src: null, until: 0 }, at = t0 + t;
    let when = at;
    if (interrupt) { if (c.src && c.until > at) c.src.stop(at); }
    else when = Math.max(at, c.until);
    c.src = start(bufs[i], pitch, when); c.until = when + bufs[i].duration / pitch;
  });
}

// --- the page
const list = document.getElementById("list");
const chosen = k => ({ b: "b", c: "c" })[state[k]?.verdict] || "a";
const paints = [];
for (const [gid, gtitle, gdesc, events] of GROUPS) {
  const h = document.createElement("h2"); h.textContent = gtitle; list.appendChild(h);
  const seq = document.createElement("div"); seq.className = "seq";
  seq.innerHTML = `<p>${esc(gdesc)}</p><span class="meta">▶ In game order:</span>` +
    ["a", "b", "c", "picks"].map(t => `<button data-t="${t}">${t === "picks" ? "My picks" : t.toUpperCase()}</button>`).join("");
  seq.querySelectorAll("[data-t]").forEach(b => b.onclick = () => playSeq(events, b.dataset.t === "picks" ? chosen : () => b.dataset.t));
  list.appendChild(seq);
  for (const [key, group, when, channel, pitches, source] of EFFECTS.filter(e => e[1] === gid)) {
    const s = state[key] ||= { verdict: null, volume: null, notes: "", updated: "" };
    const el = document.createElement("div"); el.className = "card";
    const takes = ["a", "b", "c"].filter(t => TAKES[key][t]);
    el.innerHTML = `<div class="top"><span class="title">${esc(key)}</span>
        <span class="meta">${TAKES[key].a.ms} ms · ${esc(channel)} channel · ${esc(source)}</span></div>
      <div class="when">${esc(when)}</div>
      <div class="takes">${takes.map(t => `<div class="take" data-take="${t}"><b>${t.toUpperCase()}</b>
        <div class="meta">${esc(TAKES[key][t].desc)} · ${TAKES[key][t].ms} ms</div>
        ${pitches.map(([label, p]) => `<button class="pl" data-p="${p}">▶ ${esc(label)}</button>`).join("")}</div>`).join("")}</div>
      <div class="row">${VERDICTS.map(([v, l]) => `<button data-v="${v}">${v === "replace" && source.startsWith("recorded") ? "Replace with another recorded clip" : l}</button>`).join("")}</div>
      <div class="row"><label>Volume feel</label>${VOLUMES.map(([v, l]) => `<button data-vol="${v}">${l}</button>`).join("")}</div>
      <div class="row"><label>Notes</label><input type="text" class="notes" placeholder="what to change, or what clip to look for"><span class="warn"></span></div>`;
    el.querySelectorAll(".take").forEach(box => box.querySelectorAll(".pl").forEach(b =>
      b.onclick = () => playOne(key, box.dataset.take, parseFloat(b.dataset.p))));
    const notes = el.querySelector(".notes"), warn = el.querySelector(".warn");
    const touch = () => { s.updated = new Date().toISOString(); paint(); save(); };
    const paint = () => {
      el.querySelectorAll("[data-v]").forEach(b => b.classList.toggle("on", b.dataset.v === s.verdict));
      el.querySelectorAll("[data-vol]").forEach(b => b.classList.toggle("on", b.dataset.vol === s.volume));
      el.querySelectorAll(".take").forEach(b => b.classList.toggle("picked", !!s.verdict && b.dataset.take === chosen(key)));
      const need = (s.verdict === "tweak" || s.verdict === "replace") && !s.notes.trim();
      notes.classList.toggle("need", need); warn.textContent = need ? (s.verdict === "tweak" ? "say what to tweak" : "say what to look for") : "";
    };
    el.querySelectorAll("[data-v]").forEach(b => b.onclick = () => { s.verdict = s.verdict === b.dataset.v ? null : b.dataset.v; touch(); });
    el.querySelectorAll("[data-vol]").forEach(b => b.onclick = () => { s.volume = s.volume === b.dataset.vol ? null : b.dataset.vol; touch(); });
    notes.value = s.notes; notes.oninput = () => { s.notes = notes.value; touch(); };
    paint(); paints.push(paint); list.appendChild(el);
  }
}

function results() {
  return EFFECTS.map(([key]) => {
    const s = state[key], t = chosen(key), r = { key, verdict: s.verdict, volume: s.volume, notes: s.notes, updated: s.updated };
    if (t !== "a") { r.take = TAKES[key][t].file; r.take_desc = TAKES[key][t].desc; }
    return r;
  }).filter(r => r.verdict || r.volume || r.notes);
}
function stats() {
  const v = EFFECTS.map(([k]) => state[k] || {}), done = v.filter(s => s.verdict).length;
  const need = v.filter(s => (s.verdict === "tweak" || s.verdict === "replace") && !(s.notes || "").trim()).length;
  document.getElementById("stats").textContent = `${done} decided · ${EFFECTS.length - done} to go` + (need ? ` · ${need} need notes` : "");
}
const vol = document.getElementById("vol"), tiny = document.getElementById("tiny");
vol.value = prefs.vol; vol.oninput = () => { prefs.vol = parseFloat(vol.value); if (out) out.gain.value = prefs.vol; save(); };
tiny.classList.toggle("on", prefs.tiny);
tiny.onclick = () => { prefs.tiny = !prefs.tiny; tiny.classList.toggle("on", prefs.tiny); route(); save(); };
document.getElementById("stop").onclick = stopAll;
document.getElementById("copy").onclick = async e => { const t = JSON.stringify(results(), null, 1);
  try { await navigator.clipboard.writeText(t); e.target.textContent = "Copied ✓"; } catch (_) { prompt("Copy this:", t); } setTimeout(() => e.target.textContent = "Copy results", 1500); };
document.getElementById("dl").onclick = () => { const a = document.createElement("a");
  a.href = URL.createObjectURL(new Blob([JSON.stringify(results(), null, 1) + "\n"], { type: "application/json" })); a.download = "sfx_curation.json"; a.click(); };
stats();
</script></body></html>"""


def js(value):
    # "</" escaped so no string inside the data can close the <script> early.
    return json.dumps(value, ensure_ascii=False).replace("</", "<\\/")


def main():
    if "--no-build" not in sys.argv:
        export_device.write(export_device.build())
        export_device.write_variants(export_device.build_variants())
    preload = json.load(open(CURATION, encoding="utf-8")) if os.path.exists(CURATION) else []
    # A recorded pick from sfx_curate.html (sfx_clips.json) is what ships as take A: say so.
    picks = export_device.recorded_picks()
    effects = [e[:5] + (f"recorded: {picks[e[0]][0]['source']} {picks[e[0]][0]['key']}",) if e[0] in picks else e
               for e in EFFECTS]
    page = PAGE
    for name, value in (("__EFFECTS__", effects), ("__GROUPS__", GROUPS), ("__TAKES__", load_takes()),
                        ("__PRELOAD__", preload)):
        page = page.replace(name, js(value))
    with open(OUT_HTML, "w", encoding="utf-8") as f:
        f.write(page)
    print(f"wrote {os.path.relpath(OUT_HTML)} ({len(page) / 1024:.0f} KB, {len(EFFECTS)} effects"
          f"{f', {len(preload)} saved verdicts preloaded' if preload else ''})")


if __name__ == "__main__":
    main()
