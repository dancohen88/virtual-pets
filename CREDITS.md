# Credits

## Sounds committed to this repository

| File (`sounds/raw/commons/`) | Source | Author | Licence |
|---|---|---|---|
| `Puppy_at_a_night.ogg` | [Wikimedia Commons](https://commons.wikimedia.org/wiki/File:Puppy_at_a_night.ogg) | Knites | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| `Barking_of_a_dog.ogg` | [Wikimedia Commons](https://commons.wikimedia.org/wiki/File:Barking_of_a_dog.ogg) | Amada44 | [CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/) |
| `about_Signalers__Body_Size_by_Virtue_of_Their_Growls_pone_0015175_s007.ogg` | [Wikimedia Commons](https://commons.wikimedia.org/wiki/File:Dogs%27-Expectation-about-Signalers%27-Body-Size-by-Virtue-of-Their-Growls-pone.0015175.s007.ogg), from Faragó et al., *PLoS ONE* 5(12): e15175 | Faragó T, Pongrácz P, Miklósi Á, Huber L, Virányi Z, Range F | [CC BY 2.5](https://creativecommons.org/licenses/by/2.5/) |

Additional sounds: Joseph SARDIN - BigSoundBank.com

**[BigSoundBank](https://bigsoundbank.com)** by **Joseph Sardin**: 35 clips in `sounds/raw/bigsoundbank/` (named by their BigSoundBank ID), used under the [BigSoundBank licence](https://bigsoundbank.com/licenses.html), which permits redistribution (checked 2026-11-23). Each clip's title, description and source page are listed in [`sounds/raw/manifest.json`](sounds/raw/manifest.json).

**Share-alike note:** processed versions of `Barking_of_a_dog.ogg` (trimmed, loudness-matched, device-format) are adaptations and are therefore also CC BY-SA 3.0.

## Recorded egg sound effects in the device build

These recordings are not committed (they are fetched from their source by `sounds/fetch_sounds.py`, listed in [`sounds/raw/sfx_manifest.json`](sounds/raw/sfx_manifest.json)), but excerpts ship inside the firmware's asset packs. Each is trimmed, filtered, loudness-matched and converted to 16 kHz mono by `sounds/export_device.py`.

| Used for | Recording | Author | Licence |
|---|---|---|---|
| Stroke (purr) | ["Cat Purring"](https://freesound.org/people/HenKonen/sounds/757184/) (Freesound) | HenKonen | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Topple | ["Spinning egg (SoundAction 292)"](https://freesound.org/people/alexarje/sounds/863270/) (Freesound) | alexarje | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/); excerpt trimmed and processed |
| Bump | ["Cup on a table"](https://bigsoundbank.com/cup-on-a-table-s0627.html) (BigSoundBank) | Joseph Sardin | [BigSoundBank licence](https://bigsoundbank.com/licenses.html) |
| Righting | ["unknown woodenish bang bang.wav"](https://freesound.org/people/cognito%20perceptu/sounds/17017/) (Freesound) | cognito perceptu | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Strain, hatch pop | ["egg hatching OWI.wav"](https://freesound.org/people/nayahnaidoo/sounds/656049/) (Freesound) | nayahnaidoo | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |

## Recorded meal and treat sounds in the device build

Excerpts of these BigSoundBank clips ship inside the firmware's asset packs, trimmed, loudness-matched and converted to 16 kHz mono by `sounds/export_device.py`. All but the snap's are committed (in `sounds/raw/bigsoundbank/`); the snap's is fetched like the egg recordings above (listed in [`sounds/raw/sfx_manifest.json`](sounds/raw/sfx_manifest.json)). The bonk is synthesized (original).

| Used for | Recording | Author | Licence |
|---|---|---|---|
| Pour | ["Cereal in bowl #1"](https://bigsoundbank.com/cereal-in-bowl-1-s2071.html) (alternative takes: ["Cereal in bowl #2"](https://bigsoundbank.com/cereal-in-bowl-2-s2072.html)) | Joseph Sardin | [BigSoundBank licence](https://bigsoundbank.com/licenses.html) |
| Crunch, gulp | ["Raw carrot crunched #1"](https://bigsoundbank.com/raw-carrot-crunched-1-s1594.html) | Joseph Sardin | [BigSoundBank licence](https://bigsoundbank.com/licenses.html) |
| Lick | ["Mouth Noises #1"](https://bigsoundbank.com/mouth-noises-1-s0352.html) | Joseph Sardin | [BigSoundBank licence](https://bigsoundbank.com/licenses.html) |
| Sniff | ["Sniff"](https://bigsoundbank.com/sniff-s0784.html) | Joseph Sardin | [BigSoundBank licence](https://bigsoundbank.com/licenses.html) |
| Snap (a treat caught) | ["Eat a Rusk"](https://bigsoundbank.com/eat-a-rusk-s0407.html) | Joseph Sardin | [BigSoundBank licence](https://bigsoundbank.com/licenses.html) |

## Recorded stroking sounds in the device build

Excerpts of these recordings ship inside the firmware's asset packs, trimmed, filtered, loudness-matched and converted to 16 kHz mono by `sounds/export_device.py` (the grunt is also played 1.15× faster, the flop's "fwump" 1.4× faster, the boop's wood block 0.8× slower). The BigSoundBank clips are committed (in `sounds/raw/bigsoundbank/`) except the boop's "Coin-Coin", which is fetched; the Freesound ones are fetched like the egg recordings above (listed in [`sounds/raw/sfx_manifest.json`](sounds/raw/sfx_manifest.json)), as Freesound's high-quality MP3 previews. The boop and the flop were first synthesized (original); after a listen both were replaced by recordings, whose three takes each are credited below. Alternative takes are credited too, since the review can ship any of them.

| Used for | Recording | Author | Licence |
|---|---|---|---|
| Awoo (the husky's head scratch), and the husky's alert call (a different cut, played faster) | ["Dog singing #1"](https://bigsoundbank.com/dog-singing-1-s2450.html) (alternative takes: ["Dog singing #2"](https://bigsoundbank.com/dog-singing-2-s2451.html)) | Joseph Sardin | [BigSoundBank licence](https://bigsoundbank.com/licenses.html) |
| Pant (the husky's belly rub) | ["Dogs Breathing"](https://bigsoundbank.com/dogs-breathing-s1547.html) | Joseph Sardin | [BigSoundBank licence](https://bigsoundbank.com/licenses.html) |
| Grunt (the sausage dog's belly rub) | ["Dog groan.wav"](https://freesound.org/people/eZZin/sounds/683970/) (Freesound) | eZZin | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Grunt, alternative takes | ["Short Dog Grunt"](https://freesound.org/people/qubodup/sounds/829503/) and ["Dog Groan"](https://freesound.org/people/qubodup/sounds/827669/) (Freesound) | qubodup | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Sigh (the sausage dog's head pat) | ["Koira, huokauksia, tuhinaa sisällä / A dog, hound, medium-size, starting to sleep, sighing, snorting, licking lips, interior"](https://freesound.org/people/YleArkisto/sounds/274841/) (Freesound) | YleArkisto | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/); excerpt trimmed and processed |
| Sigh, alternative take | ["Dog Exhaling 1_1"](https://freesound.org/people/Joao_Janz/sounds/483695/) (Freesound) | Joao_Janz | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Sigh, alternative take | ["Dog Sleeping, Breathing"](https://freesound.org/people/iainmccurdy/sounds/642326/) (Freesound) | iainmccurdy | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/); excerpt trimmed and processed |
| Flop (the pet rolling onto its back) | ["falling on the bed"](https://freesound.org/people/pauliperez1999/sounds/428772/) (Freesound) | pauliperez1999 | [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/); excerpt trimmed and processed |
| Flop, alternative take | ["Fwump"](https://freesound.org/people/floomatic/sounds/853424/) (Freesound) | floomatic | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Flop, alternative take | ["Fall on the floor (v. cushion)"](https://freesound.org/people/Evinawer/sounds/187569/) (Freesound) | Evinawer | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Boop (a tap on the nose) | ["Coin-Coin (Toy)"](https://bigsoundbank.com/coin-coin-toy-s0364.html) | Joseph Sardin | [BigSoundBank licence](https://bigsoundbank.com/licenses.html) |
| Boop, alternative take | ["Mouth pop 2"](https://freesound.org/people/hollandm/sounds/691907/) (Freesound) | hollandm | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Boop, alternative take | ["Woodblock-soft.wav"](https://freesound.org/people/hollandm/sounds/692828/) (Freesound) | hollandm | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |

## Recorded sleep sounds in the device build

Excerpts of these Freesound recordings ship inside the firmware's asset packs, trimmed, filtered, loudness-matched and converted to 16 kHz mono by `sounds/export_device.py` (the snores are high-passed above ~480 Hz with their quiet out-breath lifted, the yawn and grumble are played 1.15× faster, the grumble's alternative from "Small dog growls" is given virtual bass). They are fetched like the egg recordings above (listed in [`sounds/raw/sfx_manifest.json`](sounds/raw/sfx_manifest.json)), as Freesound's high-quality MP3 previews. The sausage dog's snore alternative take C also layers a tiny whistle, synthesized by `sounds/synth_sfx.py` (original). Alternative takes are credited too, since the review can ship any of them.

| Used for | Recording | Author | Licence |
|---|---|---|---|
| Snore (the sausage dog asleep) | ["French Bulldog snoring"](https://freesound.org/people/daddy_z/sounds/700316/) (Freesound; take C adds the synthesized whistle) | daddy_z | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Snore (the sausage dog), alternative take | ["ronquido tobby.wav"](https://freesound.org/people/laurasduque98/sounds/533761/) (Freesound) | laurasduque98 | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Snore (the husky asleep) | ["Dethan snoring"](https://freesound.org/people/sirdethan/sounds/718996/) (Freesound) | sirdethan | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/); excerpt trimmed and processed |
| Snore (the husky), alternative take | ["Small Dog Snoring 3"](https://freesound.org/people/Filmscore/sounds/516871/) (Freesound) | Filmscore | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Snore (the husky), alternative take | ["Small Dog Snoring"](https://freesound.org/people/hinchinbrook/sounds/509548/) (Freesound) | hinchinbrook | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Yawn (waking in the morning) | ["Malinois Good Morning Yawn Yelp"](https://freesound.org/people/qubodup/sounds/827319/) (Freesound) | qubodup | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Yawn, alternative takes | ["Dog Yawning"](https://freesound.org/people/qubodup/sounds/826022/) and ["Dog Yawn"](https://freesound.org/people/qubodup/sounds/827660/) (Freesound) | qubodup | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Mumble (stirring in its sleep) | ["Chihuahua Puppy Whine"](https://freesound.org/people/AustinXYZ/sounds/350593/) (Freesound) | AustinXYZ | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Mumble, alternative takes | ["bsperan-&-pete668__Jake_the_puppy__cut.wav"](https://freesound.org/people/bsperan/sounds/110817/) (Freesound) | bsperan | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Grumble (shaken awake early) | ["28-PerritoGruñendo.wav"](https://freesound.org/people/Caap/sounds/427149/) (Freesound) | Caap | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Grumble, alternative take | ["Small dog growls"](https://freesound.org/people/smand/sounds/523296/) (Freesound) | smand | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Grumble, alternative take | ["Pug Dog Grunts, Breaths, Snarls"](https://freesound.org/people/EpicWizard/sounds/377001/) (Freesound) | EpicWizard | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Rustle (into and out of bed) | ["Comforter Rustle.wav"](https://freesound.org/people/H0wlr/sounds/404903/) (Freesound; three different swishes are the three takes) | H0wlr | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |

## Recorded bath sounds in the device build

Excerpts of these Freesound recordings ship inside the firmware's asset packs, trimmed, high-passed at 300 Hz, loudness-matched and converted to 16 kHz mono by `sounds/export_device.py`. They are fetched like the egg recordings above (listed in [`sounds/raw/sfx_manifest.json`](sounds/raw/sfx_manifest.json)), as Freesound's high-quality MP3 previews. Alternative takes are credited too, since the review can ship any of them.

| Used for | Recording | Author | Licence |
|---|---|---|---|
| Splash (hopping into the tub, the husky's splashing) | ["Splash"](https://freesound.org/people/swordofkings128/sounds/398032/) (Freesound) | swordofkings128 | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Splash, alternative take | ["water splash 2"](https://freesound.org/people/swordofkings128/sounds/398039/) (Freesound) | swordofkings128 | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Splash, alternative take | ["Small_Splashes.wav"](https://freesound.org/people/N-RAZM/sounds/390391/) (Freesound) | N-RAZM | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Scrub (soapy squelch) | ["squishing and squeezing a wet sponge in a bowl"](https://freesound.org/people/breadparticles/sounds/575332/) (Freesound) | breadparticles | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Scrub, alternative take | ["wetter_rag_rub.wav"](https://freesound.org/people/j1987/sounds/677290/) (Freesound) | j1987 | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Scrub, alternative take | ["Wet Sponge Squeezed 01.wav"](https://freesound.org/people/LilMati/sounds/516104/) (Freesound) | LilMati | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Rinse (the jug) | ["Pouring Water (Short)"](https://freesound.org/people/zembacraftworks/sounds/427392/) (Freesound) | zembacraftworks | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Rinse, alternative take | ["Water Pouring Out of Bucket"](https://freesound.org/people/Breviceps/sounds/508178/) (Freesound) | Breviceps | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Rinse, alternative take | ["pouring bucket"](https://freesound.org/people/13F_Panska_Koprivikova_Klara/sounds/378317/) (Freesound) | 13F_Panska_Koprivikova_Klara | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Shake-off (shaking itself dry) | ["Dog Shake Off"](https://freesound.org/people/qubodup/sounds/827540/) (Freesound) | qubodup | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Shake-off, alternative take | ["Dog shake.wav"](https://freesound.org/people/jedg/sounds/505822/) (Freesound) | jedg | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Shake-off, alternative take | ["DogShakesHimselfWater.wav"](https://freesound.org/people/JKata/sounds/632413/) (Freesound) | JKata | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |

## Recorded needs-card and strip sounds in the device build

Excerpts of these recordings ship inside the firmware's asset packs (the needs card's swishes, the meter tap, the thought bubble, the B strip's tick and open), trimmed, band-limited, loudness-matched and converted to 16 kHz mono by `sounds/export_device.py`. "Water Bubble #2" is committed (in `sounds/raw/bigsoundbank/`); the others are fetched like the egg recordings above (listed in [`sounds/raw/sfx_manifest.json`](sounds/raw/sfx_manifest.json)). Alternative takes are credited too, since the review can ship any of them.

| Used for | Recording | Author | Licence |
|---|---|---|---|
| Card down and up (the needs card slides) | ["Rubbing hands"](https://bigsoundbank.com/rubbing-hands-s0663.html) (BigSoundBank; different strokes are takes A, C and the up swish) | Joseph Sardin | [BigSoundBank licence](https://bigsoundbank.com/licenses.html) |
| Card down and up, alternative takes | ["Comforter Rustle.wav"](https://freesound.org/people/H0wlr/sounds/404903/) (Freesound; two cloth swishes, one reversed) | H0wlr | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Meter tap | ["Pop with tongue.wav"](https://freesound.org/people/Jeffijoe/sounds/172067/) (Freesound) | Jeffijoe | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Meter tap, alternative take and strip open | ["Mouth pop"](https://freesound.org/people/thisusernameis/sounds/768890/) (Freesound; two different pops) | thisusernameis | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Meter tap, alternative take | ["jawsingle2.wav"](https://freesound.org/people/EcoDTR/sounds/27476/) (Freesound) | EcoDTR | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Bubble (a thought bubble pops up) | ["Water Bubble #2"](https://bigsoundbank.com/water-bubble-2-s0183.html) (BigSoundBank; three bubbles are the three takes) | Joseph Sardin | [BigSoundBank licence](https://bigsoundbank.com/licenses.html) |
| Strip step (the selection moves) | ["Woodblock-soft.wav"](https://freesound.org/people/hollandm/sounds/692828/) (Freesound) | hollandm | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Strip step, alternative take | ["Impatient finger tapping #1"](https://bigsoundbank.com/impatient-finger-tapping-1-s1427.html) (BigSoundBank) | Joseph Sardin | [BigSoundBank licence](https://bigsoundbank.com/licenses.html) |
| Strip step, alternative take | ["Teeth clack 2"](https://freesound.org/people/hollandm/sounds/691909/) (Freesound) | hollandm | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Strip open, alternative takes | ["Suction cup on plastic"](https://bigsoundbank.com/suction-cup-on-plastic-s1261.html) and ["Sucker"](https://bigsoundbank.com/sucker-s0928.html) (BigSoundBank) | Joseph Sardin | [BigSoundBank licence](https://bigsoundbank.com/licenses.html) |

## Recorded alert calls in the device build

Excerpts of these recordings ship inside the firmware's asset packs (each pet's pack carries only its own call, as `snd/alert`), trimmed, high-passed at 300 Hz, low-passed at 4.5 kHz, loudness-matched and converted to 16 kHz mono by `sounds/export_device.py` (take C of the sausage dog's call is also played 1.15× faster). The BigSoundBank clips are committed (in `sounds/raw/bigsoundbank/`); Alternative takes are credited too, since the review can ship any of them.

| Used for | Recording | Author | Licence |
|---|---|---|---|
| Alert call (the sausage dog: a quick double bark), and its alternative takes (a triple bark, a second double) | ["Small dog barking"](https://bigsoundbank.com/small-dog-barking-s0612.html) (BigSoundBank; Mudi breed; three different cuts of one recording) | Joseph Sardin | [BigSoundBank licence](https://bigsoundbank.com/licenses.html) |

## Recorded ball and fetch sounds in the device build

Excerpts of these recordings ship inside the firmware's asset packs (the free ball and fetch: the bounce, the wall, the pet's mouth on the ball, the same two heard from out of the room, and the tired-out pant), trimmed, band-limited, muffled for the "far" versions, loudness-matched and converted to 16 kHz mono by `sounds/export_device.py`. The skid and the throw whoosh are synthesized by `sounds/synth_sfx.py` (original); the claws are cut from the dog recordings credited below. The BigSoundBank clips are fetched like the egg recordings above (listed in [`sounds/raw/sfx_manifest.json`](sounds/raw/sfx_manifest.json)); "Dogs Breathing" is committed. Alternative takes are credited too, since the review can ship any of them.

| Used for | Recording | Author | Licence |
|---|---|---|---|
| Ball bounce (and its far version, and the wall bop's alternative take) | ["Tennis Ball: Bounce"](https://bigsoundbank.com/tennis-ball-bounce-s0584.html) (BigSoundBank; different bounces are takes A and B) | Joseph Sardin | [BigSoundBank licence](https://bigsoundbank.com/licenses.html) |
| Ball bounce, alternative take | ["Ball Rebounds"](https://bigsoundbank.com/ball-rebounds-s1045.html) (BigSoundBank) | Joseph Sardin | [BigSoundBank licence](https://bigsoundbank.com/licenses.html) |
| Ball against the back wall, and its alternative take | ["Balloon against wall #1"](https://bigsoundbank.com/balloon-against-wall-1-s1825.html) and ["Balloon against wall #2"](https://bigsoundbank.com/balloon-against-wall-2-s1826.html) (BigSoundBank; both are a ball bouncing off a wall) | Joseph Sardin | [BigSoundBank licence](https://bigsoundbank.com/licenses.html) |
| Ball grab (the pet's mouth on the ball, and its far version) | ["squishing and squeezing a wet sponge in a bowl"](https://freesound.org/people/breadparticles/sounds/575332/) (Freesound; one squish) | breadparticles | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Ball grab, alternative take | ["dog - eat - treat - grab.wav"](https://freesound.org/people/Anthousai/sounds/398730/) (Freesound) | Anthousai | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Ball grab, alternative take | ["Mouth pop"](https://freesound.org/people/thisusernameis/sounds/768890/) (Freesound; another pop) | thisusernameis | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Puff (the sausage dog played out) | ["Dogs Breathing"](https://bigsoundbank.com/dogs-breathing-s1547.html) (BigSoundBank; two cuts are takes A and B) | Joseph Sardin | [BigSoundBank licence](https://bigsoundbank.com/licenses.html) |
| Puff, alternative take | ["A dog groaning, moaning, sniffing, panting and grunting."](https://freesound.org/people/felix.blume/sounds/137981/) (Freesound) | felix.blume | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Claws, the sausage dog's run | ["Dog running on hardwood floor"](https://freesound.org/people/CUeckermann/sounds/444819/) (Freesound; a 0.3 s cut, trimmed and filtered) | CUeckermann | [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/); excerpt trimmed and processed |
| Claws, the sausage dog, alternative take | ["66-PerritoCorre.wav"](https://freesound.org/people/Caap/sounds/427155/) (Freesound; a puppy running, played 1.15x faster) | Caap | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Claws, the sausage dog, alternative take | ["dog_running on wood floor 2.wav"](https://freesound.org/people/15GPanskaBokstefflova_Nicola/sounds/461524/) (Freesound; played 1.15x faster) | 15GPanskaBokstefflova_Nicola | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Claws, the husky's run | ["Dog_Paws.wav"](https://freesound.org/people/Nitromonkey101/sounds/689178/) (Freesound; a 0.3 s cut, trimmed and filtered) | Nitromonkey101 | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Claws, the husky, alternative take | ["Dog running on wood floor.wav"](https://freesound.org/people/221339/sounds/655128/) (Freesound; played 0.9x slower) | 221339 | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/); excerpt trimmed and processed |
| Claws, the husky, alternative take | ["Dog paws on a kitchen floor.mp3"](https://freesound.org/people/Caitlin_100/sounds/384403/) (Freesound; played 0.9x slower) | Caitlin_100 | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |

## Growing-up sounds in the device build

The puppy's pacing and stretching and the "!", tap, build and pop of the moment are synthesized by `sounds/synth_sfx.py` (original, the project's own). The tummy rumble (a growing-up sign) is cut from real stomach recordings (Freesound, listed in [`sounds/raw/sfx_manifest.json`](sounds/raw/sfx_manifest.json), fetched by `sounds/fetch_sounds.py`); excerpts ship in the firmware's asset packs, trimmed, filtered to the speaker's range, loudness-matched and converted to 16 kHz mono by `sounds/export_device.py`. Alternative takes are credited too.

| Used for | Recording | Author | Licence |
|---|---|---|---|
| Tummy rumble (a rising growl burst, stretched to 0.75x speed) | ["16 - Rumble growl stomach.wav"](https://freesound.org/people/14GPanskaMuzatko_Matej/sounds/419790/) (Freesound) | 14GPanskaMuzatko_Matej | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Tummy rumble, alternative take (a swelling growl, played 1.25x faster) | ["stomach growl-PiSh_01.wav"](https://freesound.org/people/XxBirdoxX/sounds/52293/) (Freesound) | XxBirdoxX | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Tummy rumble, alternative take (a squelch and gurgle) | ["Stomach squelch"](https://freesound.org/people/danieldouch/sounds/218094/) (Freesound) | danieldouch | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |

## Tools

Built with [PlatformIO](https://platformio.org), [M5Unified / M5GFX](https://github.com/m5stack/M5Unified), [Blender](https://www.blender.org), and [FFmpeg](https://ffmpeg.org).
