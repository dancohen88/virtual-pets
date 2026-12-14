"""Build sfx_curate.html: a page for picking REAL RECORDED clips for the device sound effects.

Usage (from sounds/):
    python3 fetch_sounds.py          # once: downloads the candidates into raw/sfx/ (gitignored)
    python3 make_sfx_curate.py
    open sfx_curate.html

The bark-curation workflow (curate.html), aimed at the device sound effects: the candidates are
listed in raw/sfx_manifest.json (source page, author, licence, download url, and which effects
each might suit), plus any committed clip in raw/manifest.json that has an "effects" list. For each target effect the page shows when the game plays it, a play button
for the sound that ships now, and its candidates; each candidate can be played, trimmed (drag on
the waveform, Mark start / Mark end while it plays, or type the times), heard "as the device
would" (cut, loudness-matched by a port of export_device.finish(), at each pitch the game uses)
and dropped into the in-game sequence. Verdicts: Pick (one per effect), Maybe, Reject, + notes.

Every preview is the recording resampled to 16 kHz mono, the device's format, and embedded as a
WAV data URI so the page works from file://. Long recordings show an excerpt (the manifest's
"excerpt" [start, seconds], per effect or "default"); times on the page are always seconds into
the original recording, which is what export_device.py cuts.

Choices save in the browser; "Download sfx_clips.json" (drop it in sounds/) or "Copy results"
(paste to Claude) gets them out. sfx_clips.json is a separate file from sfx_curation.json so
each file has one page writing it (sfx_review.html rewrites sfx_curation.json from its own
state, and would drop fields it doesn't know). An existing sfx_clips.json is preloaded.

What ships: export_device.py replaces an effect with its "pick" (see apply_clip_picks()).
Credit a picked clip in CREDITS.md in the same commit that ships it.
"""
import base64
import io
import json
import math
import os
import struct
import subprocess
import sys
import wave

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import export_device  # noqa: E402
import make_sfx_review  # noqa: E402

RATE = export_device.RATE
RAW = export_device.RAW
MANIFEST = os.path.join(RAW, "sfx_manifest.json")
OUT_HTML = os.path.join(HERE, "sfx_curate.html")
PICKS = export_device.CLIP_PICKS
MAX_PREVIEW_S = 16.0  # longer recordings without an "excerpt" are cut to their first 16 s
PEAK_BINS = 480  # waveform resolution drawn on each card

# The effects being re-sourced, in page order, with what a good clip looks like. The in-game
# description, channel and pitches come from make_sfx_review.EFFECTS (one source of truth).
TARGETS = [
    ("stroke", "warmth", "One short swish or tap, about 0.05 to 0.15 s: it retriggers about 5 times a second while "
     "rubbing and each one cuts the last off, so mark a single grain of the rub, not the whole gesture. "
     "Then try ▶ Rub."),
    ("topple", "topple", "About 0.3 to 0.7 s: the lean and fall, a short roll into a thud. The three bumps follow it, "
     "so it doesn't need to bounce itself."),
    ("bump", "topple", "One short knock, about 0.05 to 0.2 s. The game replays it at 1.0, 1.15 and 1.3 as the bounces "
     "shrink, and at 1.25 when a righted egg lands home."),
    ("pop", "topple", "About 0.15 to 0.4 s: the egg rocking back upright, a little overshoot, settling."),
    ("strain", "hatch", "About 0.2 to 0.5 s of effort or creak, played three times (1.0, 1.12, then a deep 0.8) "
     "just before the shell bursts."),
    ("hatch_pop", "hatch", "About 0.3 to 0.8 s: the shell giving way. A picked clip replaces the whole crack + pop + "
     "sparkle composite (the chime-channel sparkle still plays on top in game)."),
    ("snap", "treat", "About 0.1 to 0.4 s: jaws snapping shut on a biscuit caught in mid-air. Nothing else plays "
     "on a catch, so a crisp bite with a little crunch in it is fine; mark one snap, not a run of chewing."),
    # Stroking: each voice repeats every 2.5 s while a stroke goes on, so mark one clean noise with a
    # little air either side, never the start of the next one.
    ("grunt", "stroke_sausage", "About 0.4 to 0.9 s: one contented grunt or groan from a small dog, a happy "
     "'mmmh', not a growl. Big dogs can work: the pick is played 1.15x faster (export_device.PICK_FILTERS)."),
    ("sigh", "stroke_sausage", "About 0.4 to 0.8 s: one soft, contented sigh out through the nose, a dog "
     "settling, not a snort or a sniff."),
    ("awoo", "stroke_husky", "About 0.5 to 1.0 s: one happy 'awoo' or talky grumble. Nothing piercing: a tiny "
     "speaker makes high, loud notes shrill."),
    ("pant", "stroke_husky", "About 0.8 to 1.5 s of happy panting, cut between breaths so it repeats cleanly; "
     "quiet-ish (it's the polite spot)."),
    ("flop", "stroke_sausage", "About 0.25 to 0.45 s: a body flopping down, real (a dog or a person on a bed, sofa, "
     "cushion, rug) or a cartoon 'fwump'. The speaker can't play below ~400 Hz, so mark the landing with its "
     "mid-range body and fabric rustle (the HP 250 filter in export_device.PICK_FILTERS is applied)."),
    ("boop", "stroke_boops", "About 0.1 to 0.2 s: one gentle, warm nose boop that is still pleasant on the tenth "
     "repeat: a rounded attack, little top end, a modest pitch. A softly squeezed plush toy, a muted mouth pop or "
     "a soft wood 'pok' work; nothing shrill (try ▶ In game for ten in a row)."),
    # Sleep: the snores repeat every few seconds all night, so each is ONE breath, cut from a clean
    # stretch (the recording's own silence either side is fine: export trims it).
    ("snore_sausage", "sleep_bed", "About 1.2 to 1.6 s: ONE breath of a small dog's snore, an in-snore (a buzz or "
     "rattle) and a soft out-breath. The speaker can't play below ~400 Hz, so it is the buzz's upper harmonics "
     "and the whistle or breathiness that carry; export lifts the quiet out-breath. Comic is good; it must stay "
     "pleasant on the 20th repeat (try ▶ In game)."),
    ("snore_husky", "sleep_bed", "About 1.2 to 1.8 s: ONE breath of a softer, breathier snore, mostly airy swell "
     "rather than buzz. Cute, never gross or harsh; it repeats all night."),
    ("rustle", "sleep_bed", "About 0.3 to 0.5 s: one soft cloth or blanket swish with a clean start and end."),
    ("mumble", "sleep_stir", "About 0.3 to 0.6 s: a tiny sleepy murmur, whimper or soft 'mrrf'; quiet."),
    ("grumble", "sleep_grumpy", "About 0.4 to 0.8 s: a short grumpy little growl-grumble, a cranky puppy, not "
     "aggressive. A small dog's mid-range growl reads on the speaker; the pick is played 1.15x faster."),
    ("yawn", "sleep_morning", "About 0.8 to 1.5 s: a puppy yawn, ideally with a little squeak or yelp at the end. "
     "A big dog works: the pick is played 1.15x faster."),
    # Bath: the scrub repeats every 0.5 s and the splash every ~2 s, so both want a clean one-shot.
    ("bath_splash", "bath_hop", "About 0.3 to 0.6 s: one small, bright water splash with a short fizzy tail; it "
     "repeats every ~2 s at pitches 0.9-1.1, so nothing heavy or glugging. Try ▶ In game."),
    ("scrub", "bath_scrub", "About 0.25 to 0.45 s: one soft soapy squelch or lather rub; quiet. It plays every "
     "0.5 s for as long as a finger scrubs, so subtle beats punchy (try ten in a row)."),
    ("rinse", "bath_rinse", "About 1.0 to 1.4 s: water poured from a jug or bucket over the pet, a steady pour "
     "that fades out cleanly."),
    ("shake_off", "bath_shake", "About 0.8 to 1.2 s: a wet dog shaking itself dry, the flappy-ears 'brrrr' with "
     "spray; a real recording is ideal."),
    # Needs UI (slice 6): interface sounds under the pets' noises, all soft and rounded; nothing squeaky.
    ("card_down", "needs_card", "About 0.2 to 0.3 s: a soft swish as the needs card slides down; a dry cloth or "
     "hand swish with a gentle swell and fall, no sharp edge."),
    ("card_up", "needs_card", "About 0.15 to 0.3 s: the same swish, softer or reversed, as the card tucks away."),
    ("meter_tap", "needs_taps", "About 0.08 to 0.15 s: one soft round pop or tick for tapping a meter icon; "
     "pleasant when repeated, no squeak or ping."),
    ("bubble", "needs_bubble", "About 0.1 to 0.3 s: a gentle bubbly blip as a thought bubble pops up; a real "
     "water bubble works. Nothing shrill."),
    ("strip_move", "needs_strip", "About 0.05 to 0.1 s: a very quiet dry tick as the B strip's selection steps."),
    ("strip_open", "needs_strip", "About 0.05 to 0.1 s: a soft click or light pop as the B strip opens."),
    # Shop and sticker book (Stage 7): the shipped takes are synthesized; mark a recording to replace them.
    ("cant_afford", "shop_nope", "About 0.2 to 0.45 s: a gentle, soft 'nope' for not having enough coins: two "
     "soft downward notes, a muted wood tap pair or a friendly 'mm-mm'. Not a buzzer, not an error ping, not sad."),
    ("page_turn", "book_pages", "About 0.1 to 0.3 s: one paper page flicked over, a soft dry swish with a tiny "
     "tick as it lands; quiet, nothing crinkly or rustling on."),
    # Growing up (Stage 8, issue #34): the pace, stretch and the moment's sounds are synthesized (no recorded
    # candidates, no TARGETS); the tummy was redone from stomach recordings after its synthesis was rejected.
    # Fetch and the free ball (Stage 7, issue #22). The skid and ball_throw are synthesized; the claws
    # (patter_*, redone from recordings after two rejected syntheses) and these are the recorded ones.
    ("ball_bounce", "ball_room", "About 0.1 to 0.2 s: ONE tennis-ball bounce on a wooden floor, a round dry 'tok'. "
     "It plays on every bounce (a few in a row) at pitches 0.9 to 1.1, so nothing ringing, squeaky or cartoon."),
    ("ball_wall", "ball_wall", "About 0.1 to 0.3 s: a ball hitting a wall, a soft, pleasant, round thud or 'bop'. "
     "The egg's bonk was called terrible: no boing, no spring, no hollow wood block; the pick is played 0.85x "
     "slower and low-passed (export_device.PICK_FILTERS)."),
    ("ball_grab", "ball_room", "About 0.1 to 0.3 s: a dog's mouth closing on a felt tennis ball, a soft squishy "
     "mouthing. Not a crunch or a bite (the snap is a biscuit); a muffled squish, mouth pop or soft lip smack."),
    ("ball_bounce_far", "ball_out", "The same bounce heard from out of the room: mark the same cut as ball_bounce; "
     "export muffles it (low-pass 1.4 kHz, echoes), so any clean single bounce works."),
    ("ball_grab_far", "ball_out", "The same mouthing heard from out of the room: mark the same cut as ball_grab; "
     "export muffles it."),
    ("patter_sausage", "ball_sausage", "About 0.3 s (one FetchScene loop period): a small dog's claws scampering on "
     "boards, three or four quick light ticks, played again every 0.27 s; the pick is high-passed at 450 Hz."),
    ("patter_husky", "ball_husky", "About 0.3 s: a bigger dog bounding on boards, pad thuds under the claw ticks, "
     "two or three uneven strides, played again every 0.3 s; high-passed at 450 Hz."),
    ("tummy_rumble", "grow_tummy", "About 0.8 to 1.5 s: a real stomach growl or gurgle. The speaker drops off below "
     "~400 Hz, so pick one whose harmonics, bubbles and squelch run through the mids (400-1600 Hz); the pick is "
     "high-passed at 400 Hz."),
    ("puff_sausage", "ball_tired", "About 0.8 to 1.2 s of tired-out panting from a small dog, quick breaths cut "
     "between pants; a touch heavier than the stroking pant (the pick is played 1.3x faster)."),
    # Alert calls (Stage 6): the pet calls you when the screen is dark; heard across a room, at most every
    # 30 min, so noticeable but not harsh. Both pets' packs name theirs "snd/alert".
    ("alert_sausage", "alert_sausage", "About 0.5 to 1.2 s: the sausage dog's cheeky 'hey, you': a single bark or a "
     "quick double, bright, not a howl or a growl. Small dogs work best; everything above ~400 Hz (the speaker's "
     "floor) is what carries."),
    ("alert_husky", "alert_husky", "About 0.5 to 1.2 s: the husky 'talking': a short 'awoo-woo' or a bright double "
     "bark, conversational and calling you, not a long mournful howl. The fundamental should sit above ~400 Hz."),
]


def wav_uri(samples):
    buf = io.BytesIO()
    with wave.open(buf, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(samples)
    return "data:audio/wav;base64," + base64.b64encode(buf.getvalue()).decode("ascii")


def preview(path, off, dur):
    """[off, off+dur) of a recording as 16 kHz mono s16le, cut with the same ffmpeg input seek
    export_device.decode_raw() uses, so a time marked here is the time cut there."""
    cut = ["-ss", f"{off:.3f}"] if off else []
    return subprocess.run(["ffmpeg", "-v", "error", *cut, "-t", f"{dur:.3f}", "-i", path,
                           "-ar", str(RATE), "-ac", "1", "-f", "s16le", "-"],
                          capture_output=True, check=True).stdout


def peaks(raw):
    """Max |sample| per bin, scaled so the loudest bin is 1, for drawing the waveform without
    decoding the audio (scaled, so a quiet recording's shape is still visible)."""
    n = len(raw) // 2
    s = struct.unpack(f"<{n}h", raw[: n * 2])
    step = max(1, math.ceil(n / PEAK_BINS))
    bins = [max(abs(v) for v in s[i:i + step]) for i in range(0, n, step)]
    top = max(bins, default=0) or 1
    return [round(v / top, 3) for v in bins]


def duration(path):
    r = subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", path],
                       capture_output=True, text=True, check=True)
    return float(r.stdout.strip())


def shipped():
    """The device set as it ships now (sounds/device/), building it first if it's missing."""
    if not os.path.exists(os.path.join(export_device.OUT, "sounds.json")):
        export_device.write(export_device.build())
    meta = json.load(open(os.path.join(export_device.OUT, "sounds.json")))
    out = {}
    for name, m in meta.items():
        raw = open(os.path.join(export_device.OUT, m["file"]), "rb").read()
        out[name] = {"uri": wav_uri(raw), "ms": m["ms"]}
    return out


def offsets():
    """Per-sound loudness offsets as export_device applies them, volume verdicts included, so the
    page's finish() lands each candidate exactly where the shipped sound sits."""
    export_device.apply_verdicts({})  # only its OFFSET_DB side effect matters for an empty dict
    return dict(export_device.OFFSET_DB)


def main():
    manifest = json.load(open(MANIFEST, encoding="utf-8"))
    # Committed pet-sound clips (raw/manifest.json) tagged with "effects" are candidates too.
    with open(os.path.join(RAW, "manifest.json"), encoding="utf-8") as f:
        manifest += [dict(c, author=c.get("author", "Joseph Sardin"),
                          licence_url=c.get("licence_url", "https://bigsoundbank.com/licenses.html"))
                     for c in json.load(f) if c.get("effects")]
    missing = [c["file"] for c in manifest if not os.path.exists(os.path.join(RAW, c["file"]))]
    if missing:
        sys.exit(f"{len(missing)} candidate recordings missing (e.g. raw/{missing[0]}): run python3 fetch_sounds.py")
    effects = {e[0]: e for e in make_sfx_review.EFFECTS}
    groups = {g[0]: g for g in make_sfx_review.GROUPS}

    sources, previews, cards = {}, {}, []
    for c in manifest:
        path = os.path.join(RAW, c["file"])
        total = duration(path)
        sources[c["key"]] = {k: c.get(k, "") for k in
                             ("title", "desc", "length", "source", "author", "licence", "licence_url", "page", "copy")}
        for eff in c["effects"]:
            ex = c.get("excerpt", {})
            off, dur = ex.get(eff) or ex.get("default") or (0.0, MAX_PREVIEW_S)
            pid = f"{c['key']}@{off:g}"
            if pid not in previews:
                raw = preview(path, off, dur)
                got = round(len(raw) / 2 / RATE, 3)
                # "excerpt": the preview is only part of the recording, so a pick must mark an end
                previews[pid] = {"uri": wav_uri(raw), "off": off, "dur": got, "peaks": peaks(raw),
                                 "excerpt": off > 0 or got < total - 0.05}
            cards.append({"effect": eff, "key": c["key"], "why": c.get("why", ""), "pid": pid})

    picks = export_device.recorded_picks()
    targets = []
    for key, gid, hint in TARGETS:
        _, _, when, channel, pitches, source = effects[key]
        if key in picks:
            source = f"recorded: {picks[key][0]['source']} {picks[key][0]['key']} (picked here)"
        _, gtitle, gdesc, events = groups[gid]
        targets.append({"key": key, "when": when, "channel": channel, "pitches": pitches, "source": source,
                        "hint": hint, "group": gtitle, "groupdesc": gdesc, "events": events})

    preload = json.load(open(PICKS, encoding="utf-8")) if os.path.exists(PICKS) else []
    consts = {"RATE": RATE, "TARGET_RMS_DB": export_device.TARGET_RMS_DB, "PEAK_DB": export_device.PEAK_DB,
              "TRIM_DB": export_device.TRIM_DB, "FADE_IN_S": export_device.FADE_IN_S,
              "FADE_OUT_S": export_device.FADE_OUT_S, "LONG_PICK_S": export_device.LONG_PICK_S,
              "OFFSET_DB": offsets()}
    page = PAGE
    for name, value in (("__TARGETS__", targets), ("__SOURCES__", sources), ("__PREVIEWS__", previews),
                        ("__CARDS__", cards), ("__SHIPPED__", shipped()), ("__PRELOAD__", preload),
                        ("__CONSTS__", consts)):
        page = page.replace(name, make_sfx_review.js(value))
    with open(OUT_HTML, "w", encoding="utf-8") as f:
        f.write(page)
    print(f"wrote {os.path.relpath(OUT_HTML)} ({len(page) / 1024 / 1024:.1f} MB, {len(cards)} candidates for "
          f"{len(targets)} effects from {len(sources)} recordings"
          f"{f', {len(preload)} saved rows preloaded' if preload else ''})")


PAGE = r"""<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Sound picks</title>
<style>
:root{--bg:#faf6f1;--card:#fff;--ink:#2b211b;--muted:#7a6a5e;--line:#e8ddd2;--accent:#c7743a;--husk:#3d6f9e;--both:#6b8e4e;--rej:#a33;--wave:#b9a898;--sel:rgba(199,116,58,.18)}
@media (prefers-color-scheme:dark){:root{--bg:#1c1814;--card:#26211c;--ink:#f1e9e1;--muted:#a8998c;--line:#3a322b;--accent:#e0955c;--husk:#7fb0dd;--both:#9cc27a;--rej:#e07070;--wave:#6f6257;--sel:rgba(224,149,92,.22)}}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--ink);font:15px/1.45 system-ui,-apple-system,sans-serif}
header{position:sticky;top:0;z-index:2;background:var(--bg);border-bottom:1px solid var(--line);padding:12px 16px;display:flex;flex-wrap:wrap;gap:8px 16px;align-items:center}
h1{font-size:18px;margin:0;flex:1 1 auto}.stats{color:var(--muted);font-size:13px}
button{font:inherit;border:1px solid var(--line);background:var(--card);color:var(--ink);border-radius:8px;padding:5px 10px;cursor:pointer}
button:hover{border-color:var(--accent)}button.on{color:#fff;border-color:transparent;background:var(--accent)}
button.on[data-v=pick]{background:var(--both)}button.on[data-v=maybe]{background:var(--husk)}button.on[data-v=reject]{background:var(--rej)}
main{max-width:980px;margin:0 auto;padding:16px}
h2{font-size:15px;text-transform:uppercase;letter-spacing:.06em;color:var(--muted);margin:32px 0 4px}
.eff{background:var(--card);border:1px solid var(--line);border-left:4px solid var(--accent);border-radius:12px;padding:12px 14px;margin:0 0 12px}
.eff .title{font-weight:600;font-family:ui-monospace,Menlo,monospace}.eff .hint{margin:6px 0 0}
.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:12px 14px;margin:0 0 10px}
.card.reject{opacity:.5}.card.pick{border-color:var(--both);box-shadow:0 0 0 1px var(--both)}
.top{display:flex;gap:8px;align-items:baseline;flex-wrap:wrap}.ctitle{font-weight:600}
.meta{color:var(--muted);font-size:13px}.meta a{color:inherit}.why{margin:4px 0 6px}
canvas{display:block;width:100%;height:64px;margin:8px 0 4px;border:1px solid var(--line);border-radius:8px;cursor:crosshair;touch-action:none;background:var(--bg)}
.row{display:flex;flex-wrap:wrap;gap:6px;align-items:center;margin-top:6px}.row label{font-size:13px;color:var(--muted)}
.row .pl{font-size:13px;padding:3px 8px}
input[type=text]{font:inherit;border:1px solid var(--line);background:var(--bg);color:var(--ink);border-radius:8px;padding:4px 8px;min-width:0;flex:1 1 160px}
input[type=number]{font:inherit;font-size:13px;width:84px;border:1px solid var(--line);background:var(--bg);color:var(--ink);border-radius:8px;padding:3px 6px;font-variant-numeric:tabular-nums}
.tv{font-variant-numeric:tabular-nums;font-size:13px;color:var(--muted)}.warn{color:var(--rej);font-size:13px}
.hint{color:var(--muted);font-size:13px;margin:0 0 12px}.ctl{display:flex;gap:6px;align-items:center;font-size:13px;color:var(--muted)}
input[type=range]{width:90px;accent-color:var(--accent)}
</style></head><body>
<header><h1>Sound picks</h1><span class="stats" id="stats"></span>
<span class="ctl"><label for="vol">Volume</label><input type="range" id="vol" min="0" max="1" step="0.05"></span>
<button id="tiny" title="Rolls off the lows below ~400 Hz, roughly what the device's ~1 W speaker can't play">Tiny-speaker filter</button>
<button id="stop">■ Stop</button><button id="copy">Copy results</button><button id="dl">Download sfx_clips.json</button></header>
<main>
<p class="hint">Real recordings to replace synthesized sounds (the egg, the treat catch, the stroking noises). Each section starts with the effect as it ships now; below it are candidates, already at the
device's 16 kHz mono. <b>▶ Play</b> plays the recording (or its excerpt) as recorded. To trim, <b>drag across the waveform</b>, or press <b>Mark start</b> / <b>Mark end</b> while it plays,
or type the times (seconds into the original recording). A click on the waveform plays from that point. The <b>▶ 1.0</b>-style buttons play just the selection <i>as the device would</i>:
silence trimmed, loudness-matched to the shipped set, at each pitch the game uses; <b>▶ In game</b> drops it into the real moment with every other sound as shipped.
Judge at <b>low volume</b> on laptop speakers, or with the tiny-speaker filter. <b>Pick</b> one clip per effect (nothing changes for effects with no pick);
<b>Maybe</b> keeps a shortlist. Choices save in this browser; when done, <b>Download sfx_clips.json</b> into <code>sounds/</code>, or <b>Copy results</b> and paste them to Claude.</p>
<div id="list"></div></main>
<script>
const TARGETS = __TARGETS__;
const SOURCES = __SOURCES__;
const PREVIEWS = __PREVIEWS__;
const CARDS = __CARDS__;
const SHIPPED = __SHIPPED__;
const PRELOAD = __PRELOAD__;
const C = __CONSTS__;
const KEY = "pet-sfx-curate-v1";
const VERDICTS = [["pick", "✓ Pick"], ["maybe", "Maybe"], ["reject", "✗ Reject"]];
const id = c => c.effect + "|" + c.key;

// State: start from sfx_clips.json (baked in when the page was built), then let this browser's
// saved copy win wherever it was edited more recently (same rule as sfx_review.html).
let state = {};
for (const r of PRELOAD) state[r.effect + "|" + r.key] = { verdict: r.verdict || null, start: r.start ?? null, end: r.end ?? null, notes: r.notes || "", updated: r.updated || "" };
let saved = {}; try { saved = JSON.parse(localStorage.getItem(KEY) || "{}"); } catch (e) {}
for (const [k, s] of Object.entries(saved)) if (!state[k] || (s.updated || "") > (state[k].updated || "")) state[k] = s;
let prefs = { vol: 0.35, tiny: false }; try { Object.assign(prefs, JSON.parse(localStorage.getItem(KEY + "-prefs") || "{}")); } catch (e) {}
const save = () => { try { localStorage.setItem(KEY, JSON.stringify(state)); localStorage.setItem(KEY + "-prefs", JSON.stringify(prefs)); } catch (e) {} stats(); };
const esc = s => String(s ?? "").replace(/[&<>"]/g, c => ({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;"}[c]));
const fmt = t => t == null ? "–" : t.toFixed(3) + " s";

// --- audio: Web Audio, as in sfx_review.html. A 16 kHz context where the browser allows it, so
// decoded buffers hold exactly the device's samples; pitch = playbackRate, like the device
// raising its sample rate.
let ctx, out, hp; const buffers = {}; let live = [];
function audio() {
  if (ctx) return ctx;
  const AC = window.AudioContext || window.webkitAudioContext;
  try { ctx = new AC({ sampleRate: C.RATE }); } catch (e) { ctx = new AC(); }
  out = ctx.createGain(); hp = ctx.createBiquadFilter(); hp.type = "highpass"; hp.frequency.value = 400; hp.Q.value = 0.8;
  route(); out.gain.value = prefs.vol; return ctx;
}
function route() { if (!ctx) return; out.disconnect(); hp.disconnect(); if (prefs.tiny) { out.connect(hp); hp.connect(ctx.destination); } else out.connect(ctx.destination); }
async function decode(uri) {
  if (!buffers[uri]) buffers[uri] = audio().decodeAudioData(Uint8Array.from(atob(uri.split(",")[1]), c => c.charCodeAt(0)).buffer);
  return buffers[uri];
}
function stopAll() { for (const s of live) { try { s.stop(); } catch (e) {} } live = []; for (const c of cardsUi) c.stopped(); }
function start(buf, pitch, when, offset) {
  const s = ctx.createBufferSource(); s.buffer = buf; s.playbackRate.value = pitch; s.connect(out); s.start(when, offset || 0);
  live.push(s); s.onended = () => { live = live.filter(x => x !== s); }; return s;
}

// --- export_device.finish(), ported: trim silence, gated-RMS loudness to the shipped target
// (with the sound's offset), soft-knee limit, short fades. So a candidate is heard at the level it
// would ship at: a louder clip otherwise tends to sound "better" just for being louder.
const db = x => Math.pow(10, x / 20);
function finish(name, x, R) {
  let peak = 1e-9; for (const v of x) peak = Math.max(peak, Math.abs(v));
  const thr = Math.max(db(C.TRIM_DB) * peak / db(-1.0), db(C.TRIM_DB));
  let lo = x.findIndex(v => Math.abs(v) > thr); if (lo < 0) lo = 0;
  let hi = x.length; for (let i = x.length - 1; i >= 0; i--) if (Math.abs(x[i]) > thr) { hi = i + 1; break; }
  const s = Float32Array.from(x.subarray(Math.max(0, lo - Math.floor(0.002 * R)), Math.min(x.length, hi + Math.floor(0.01 * R))));
  const blk = Math.floor(R / 50), rms = [];
  for (let i = 0; i < s.length; i += blk) { const e = Math.min(s.length, i + blk); let a = 0; for (let j = i; j < e; j++) a += s[j] * s[j]; rms.push(Math.sqrt(a / (e - i))); }
  const top = Math.max(0, ...rms), keep = rms.filter(r => r > top * db(-30));
  const g = keep.length ? Math.sqrt(keep.reduce((a, r) => a + r * r, 0) / keep.length) : 1e-9;
  const gain = db(C.TARGET_RMS_DB + (C.OFFSET_DB[name] || 0)) / g, ceil = db(C.PEAK_DB), knee = 0.6 * ceil;
  for (let i = 0; i < s.length; i++) {
    let a = Math.abs(s[i] * gain);
    if (a > knee) a = knee + (ceil - knee) * Math.tanh((a - knee) / (ceil - knee));
    s[i] = Math.sign(s[i]) * a;
  }
  const nIn = Math.floor(C.FADE_IN_S * R), nOut = Math.floor(C.FADE_OUT_S * R);
  for (let i = 0; i < Math.min(nIn, s.length); i++) s[i] *= i / nIn;
  for (let i = 0; i < Math.min(nOut, s.length); i++) s[s.length - 1 - i] *= i / nOut;
  return s;
}

// --- sequences: the game's mixer (interrupt replaces what a channel plays, otherwise it waits).
async function playSeq(events, bufOf) {
  stopAll();
  const bufs = await Promise.all(events.map(e => bufOf(e[1])));
  await ctx.resume();
  const t0 = ctx.currentTime + 0.05, chan = {};
  events.forEach(([t, name, pitch, ch, interrupt], i) => {
    const c = chan[ch] ||= { src: null, until: 0 }, at = t0 + t;
    let when = at;
    if (interrupt) { if (c.src && c.until > at) c.src.stop(at); }
    else when = Math.max(at, c.until);
    c.src = start(bufs[i], pitch, when); c.until = when + bufs[i].duration / pitch;
  });
}
const shippedBuf = name => decode(SHIPPED[name].uri);
async function playShipped(name, pitch) { stopAll(); const b = await shippedBuf(name); await ctx.resume(); start(b, pitch, ctx.currentTime + 0.02); }
function rubEvents(events) { return events.filter(e => e[1] === "stroke"); }

// --- the page
const list = document.getElementById("list");
const cardsUi = [];
const pickedFor = eff => CARDS.find(c => c.effect === eff && state[id(c)]?.verdict === "pick");

for (const T of TARGETS) {
  const h = document.createElement("h2"); h.textContent = T.key + " · " + T.group; list.appendChild(h);
  const eff = document.createElement("div"); eff.className = "eff";
  eff.innerHTML = `<div class="top"><span class="title">${esc(T.key)}</span>
      <span class="meta">ships now: ${SHIPPED[T.key].ms} ms, ${esc(T.source)} · ${esc(T.channel)} channel</span></div>
    <div class="why">${esc(T.when)}</div>
    <div class="row"><span class="meta">▶ Shipped now:</span>${T.pitches.map(([l, p]) => `<button class="pl" data-p="${p}">▶ ${esc(l)}</button>`).join("")}
      <button class="pl seq-a">▶ In game: shipped</button><button class="pl seq-p">▶ In game: my picks</button></div>
    <p class="hint hint2"><b>What to look for:</b> ${esc(T.hint)}<br><span class="meta">In game: ${esc(T.groupdesc)}</span></p>`;
  eff.querySelectorAll("[data-p]").forEach(b => b.onclick = () => playShipped(T.key, parseFloat(b.dataset.p)));
  eff.querySelector(".seq-a").onclick = () => playSeq(T.events, shippedBuf);
  eff.querySelector(".seq-p").onclick = () => playSeq(T.events, name => { const c = pickedFor(name); return c ? cardsUi.find(u => u.card === c).finished() : shippedBuf(name); });
  list.appendChild(eff);
  for (const c of CARDS.filter(c => c.effect === T.key)) list.appendChild(makeCard(c, T));
}

function makeCard(c, T) {
  const S = SOURCES[c.key], P = PREVIEWS[c.pid], k = id(c);
  const s = state[k] ||= { verdict: null, start: null, end: null, notes: "", updated: "" };
  const el = document.createElement("div"); el.className = "card";
  el.innerHTML = `<div class="top"><span class="ctitle">${esc(S.title)}</span>
      <span class="meta">${esc(S.length)} · <a href="${esc(S.page)}" target="_blank" rel="noopener">${esc(S.source)}</a> · ${esc(S.author)} ·
      <a href="${esc(S.licence_url)}" target="_blank" rel="noopener">${esc(S.licence.replace(/ \(verify.*\)/, ""))}</a></span></div>
    <div class="why">${esc(c.why)}</div>
    <div class="meta">${esc(S.desc)}${P.excerpt ? ` · showing ${P.off.toFixed(1)}–${(P.off + P.dur).toFixed(1)} s of the recording` : ""}</div>
    <canvas width="960" height="64" aria-label="waveform: drag to select, click to play from there"></canvas>
    <div class="row"><button class="play">▶ Play</button><button class="ms">Mark start</button><button class="me">Mark end</button>
      <label>start</label><input type="number" class="ns" step="0.005" min="0"><label>end</label><input type="number" class="ne" step="0.005" min="0">
      <button class="cl">Clear</button><span class="tv"></span></div>
    <div class="row"><span class="meta">Selection as the device plays it:</span>${T.pitches.map(([l, p]) => `<button class="pl" data-p="${p}">▶ ${esc(l)}</button>`).join("")}
      ${T.key === "stroke" ? `<button class="pl rub">▶ Rub</button>` : ""}<button class="pl seq">▶ In game</button></div>
    <div class="row">${VERDICTS.map(([v, l]) => `<button data-v="${v}">${v === "pick" ? l + " for " + esc(T.key) : l}</button>`).join("")}
      <label>Notes</label><input type="text" class="notes" placeholder="what's good or wrong about it"></div>
    <div class="row"><span class="warn"></span></div>`;
  const cv = el.querySelector("canvas"), g = cv.getContext("2d"), tv = el.querySelector(".tv"), warn = el.querySelector(".warn");
  const ns = el.querySelector(".ns"), ne = el.querySelector(".ne"), notes = el.querySelector(".notes"), play = el.querySelector(".play");
  // Times: t = seconds into the ORIGINAL recording; the preview buffer starts at P.off.
  let cursor = s.start ?? P.off, src = null, playT0 = 0, playFrom = 0, raf = 0, fin = null, finKey = "";
  const pos = () => src ? Math.min(P.off + P.dur, playFrom + (ctx.currentTime - playT0)) : cursor;
  const color = v => getComputedStyle(document.documentElement).getPropertyValue(v).trim();
  function draw() {
    const W = cv.width, H = cv.height, x = t => (t - P.off) / P.dur * W;
    g.clearRect(0, 0, W, H);
    if (s.start != null || s.end != null) { g.fillStyle = color("--sel"); const a = x(s.start ?? P.off), b = x(s.end ?? P.off + P.dur); g.fillRect(a, 0, Math.max(1, b - a), H); }
    g.fillStyle = color("--wave"); const n = P.peaks.length;
    P.peaks.forEach((p, i) => { const h = Math.max(1, p * (H - 4)); g.fillRect(i / n * W, (H - h) / 2, Math.ceil(W / n), h); });
    g.fillStyle = color("--accent");
    for (const t of [s.start, s.end]) if (t != null) g.fillRect(x(t) - 1, 0, 2, H);
    g.fillStyle = color("--ink"); g.fillRect(x(pos()), 0, 1.5, H);
  }
  const tick = () => { draw(); if (src) raf = requestAnimationFrame(tick); };
  const stopped = () => { if (src) { cursor = pos(); src = null; } play.textContent = "▶ Play"; cancelAnimationFrame(raf); draw(); };
  async function playFromT(t, until) {
    stopAll();
    const buf = await decode(P.uri); await ctx.resume();
    const from = Math.max(P.off, Math.min(t, P.off + P.dur - 0.01));
    const sn = start(buf, 1, ctx.currentTime + 0.02, from - P.off);
    if (until != null) sn.stop(ctx.currentTime + 0.02 + Math.max(0.01, until - from));
    src = sn; playT0 = ctx.currentTime + 0.02; playFrom = from; play.textContent = "■ Pause";
    sn.onended = () => { live = live.filter(x => x !== sn); if (src === sn) stopped(); };
    tick();
  }
  // The selection, cut and finished at 16 kHz like export_device.py does (cached until it changes).
  async function finished() {
    const buf = await decode(P.uri), R = buf.sampleRate, fk = `${s.start}|${s.end}|${R}`;
    if (fin && finKey === fk) return fin;
    const a = Math.max(0, Math.round(((s.start ?? P.off) - P.off) * R)), b = Math.min(buf.length, Math.round(((s.end ?? P.off + P.dur) - P.off) * R));
    const x = finish(c.effect, buf.getChannelData(0).subarray(a, Math.max(a + 1, b)), R);
    fin = ctx.createBuffer(1, x.length, R); fin.copyToChannel(x, 0); finKey = fk; return fin;
  }
  const touch = () => { s.updated = new Date().toISOString(); paint(); save(); };
  function paint() {
    el.querySelectorAll("[data-v]").forEach(b => b.classList.toggle("on", b.dataset.v === s.verdict));
    el.classList.toggle("reject", s.verdict === "reject"); el.classList.toggle("pick", s.verdict === "pick");
    if (document.activeElement !== ns) ns.value = s.start == null ? "" : s.start.toFixed(3);
    if (document.activeElement !== ne) ne.value = s.end == null ? "" : s.end.toFixed(3);
    const bad = s.start != null && s.end != null && s.end <= s.start;
    const len = (s.end ?? P.off + P.dur) - (s.start ?? P.off);
    tv.textContent = bad ? "" : (s.start == null && s.end == null ? `no selection: all ${len.toFixed(2)} s` : `selection ${len.toFixed(3)} s`);
    const w = [];
    if (bad) w.push("end is before start: re-mark");
    if (s.verdict === "pick" && s.end == null && P.excerpt) w.push("mark an end: this shows only part of the recording, and without an end the rest would ship too");
    else if (s.verdict === "pick" && !bad && len > C.LONG_PICK_S) w.push(`long for a one-shot effect (${len.toFixed(1)} s): trim it?`);
    warn.textContent = w.join(" · ");
    draw();
  }
  play.onclick = () => { if (src) { stopAll(); return; } playFromT(cursor >= P.off + P.dur - 0.02 ? P.off : cursor); };
  const mark = which => { const t = +pos().toFixed(3); s[which] = t; if (!src) cursor = t; touch(); };
  el.querySelector(".ms").onclick = () => mark("start");
  el.querySelector(".me").onclick = () => mark("end");
  el.querySelector(".cl").onclick = () => { s.start = s.end = null; touch(); };
  const num = (inp, which) => inp.onchange = () => { const v = parseFloat(inp.value); s[which] = isNaN(v) ? null : Math.max(0, v); touch(); };
  num(ns, "start"); num(ne, "end");
  el.querySelectorAll("[data-p]").forEach(b => b.onclick = async () => { stopAll(); const f = await finished(); await ctx.resume(); start(f, parseFloat(b.dataset.p), ctx.currentTime + 0.02); });
  const rub = el.querySelector(".rub");
  if (rub) rub.onclick = () => playSeq(rubEvents(T.events), () => finished());
  el.querySelector(".seq").onclick = () => playSeq(T.events, name => name === c.effect ? finished() : shippedBuf(name));
  el.querySelectorAll("[data-v]").forEach(b => b.onclick = () => {
    const v = s.verdict === b.dataset.v ? null : b.dataset.v;
    if (v === "pick") for (const u of cardsUi) if (u.card !== c && u.card.effect === c.effect && state[id(u.card)].verdict === "pick") u.unpick();
    s.verdict = v; touch();
  });
  notes.value = s.notes; notes.oninput = () => { s.notes = notes.value; touch(); };
  // Waveform: drag to select, click to play from that point.
  const tAt = e => { const r = cv.getBoundingClientRect(); return +(P.off + Math.max(0, Math.min(1, (e.clientX - r.left) / r.width)) * P.dur).toFixed(3); };
  let down = null;
  cv.onpointerdown = e => { down = { x: e.clientX, t: tAt(e) }; cv.setPointerCapture(e.pointerId); };
  cv.onpointermove = e => { if (!down || Math.abs(e.clientX - down.x) < 4) return; const t = tAt(e); s.start = Math.min(down.t, t); s.end = Math.max(down.t, t); paint(); };
  cv.onpointerup = e => {
    if (!down) return; const moved = Math.abs(e.clientX - down.x) >= 4, t0 = down.t; down = null;
    if (moved) { touch(); cursor = s.start; playFromT(s.start, s.end); } else { cursor = t0; playFromT(t0); }
  };
  const ui = { card: c, stopped, finished, unpick: () => { s.verdict = null; touch(); } };
  cardsUi.push(ui); paint();
  if (window.matchMedia) matchMedia("(prefers-color-scheme: dark)").addEventListener?.("change", draw);
  return el;
}

function results() {
  return CARDS.map(c => ({ c, s: state[id(c)] })).filter(({ s }) => s && (s.verdict || s.notes))
    // start: an unmarked start means the start of what the card shows (an excerpt may not begin at 0)
    .map(({ c, s }) => ({ effect: c.effect, key: c.key, title: SOURCES[c.key].title, verdict: s.verdict,
      start: s.start ?? (PREVIEWS[c.pid].off || null), end: s.end, notes: s.notes, updated: s.updated }))
    // Rows for clips this page has no card for (e.g. the meal sounds, cut from raw/manifest.json
    // clips) pass through unchanged, so saving from here never drops them from sfx_clips.json.
    .concat(PRELOAD.filter(r => !CARDS.some(c => c.effect === r.effect && c.key === r.key)));
}
function stats() {
  const picked = TARGETS.filter(T => pickedFor(T.key)).length, v = Object.values(state);
  document.getElementById("stats").textContent = `${picked} of ${TARGETS.length} effects picked · ${v.filter(s => s.verdict === "maybe").length} maybe · ${v.filter(s => s.verdict === "reject").length} rejected`;
}
const vol = document.getElementById("vol"), tiny = document.getElementById("tiny");
vol.value = prefs.vol; vol.oninput = () => { prefs.vol = parseFloat(vol.value); if (out) out.gain.value = prefs.vol; save(); };
tiny.classList.toggle("on", prefs.tiny);
tiny.onclick = () => { prefs.tiny = !prefs.tiny; tiny.classList.toggle("on", prefs.tiny); route(); save(); };
document.getElementById("stop").onclick = stopAll;
document.getElementById("copy").onclick = async e => { const t = JSON.stringify(results(), null, 1);
  try { await navigator.clipboard.writeText(t); e.target.textContent = "Copied ✓"; } catch (_) { prompt("Copy this:", t); } setTimeout(() => e.target.textContent = "Copy results", 1500); };
document.getElementById("dl").onclick = () => { const a = document.createElement("a");
  a.href = URL.createObjectURL(new Blob([JSON.stringify(results(), null, 1) + "\n"], { type: "application/json" })); a.download = "sfx_clips.json"; a.click(); };
stats();
</script></body></html>"""


if __name__ == "__main__":
    main()
