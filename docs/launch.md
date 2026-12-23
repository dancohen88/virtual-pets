# Launch: the dry run and the final flash

Two procedures for each Core2 (#43): a **dry run** that rehearses launch at accelerated time,
on battery, and the **final flash** that readies a device for launch. Run every command from
`firmware/`. Do one device at a time and identify it by **both** its port and its boot log's
pack line:

| Pet | Port | Pack line | `PET` |
|---|---|---|---|
| Sausage dog | `/dev/cu.usbserial-5C8D0178331` | 587 sprites, 4046572 bytes | (none) |
| Husky | `/dev/cu.usbserial-5C9A0592071` | 593 sprites, 4054724 bytes | `PET=husky` |

Below, `$PORT` is the device's port and `$PET` its `PET=` setting (empty for the sausage dog).
`esptool` is `~/.platformio/packages/tool-esptool/esptool`. Close any serial logger on the
port first: only one program can hold it.

**Why erase the save rather than use `START=egg`:** a device with no save boots into a new
egg (`Save: none, a new egg`), so one flash does it. Erasing also clears the soak's fast-clock
anchor (a `SPEED` build stores one) and any save stamped with a clock that ran ahead, which a
normal build would otherwise see as being in the future. It clears the PIN, schedule and
alert level too, so the parent menu sets them again.

**Why `--after no-reset`:** by default `esptool` restarts the device after erasing, and the *old*
firmware then boots on the blank save and writes its own back (its fast-clock anchor, perhaps an
egg) before the new build arrives. Without the restart, the next thing to run is the new build. Go
straight on to the flash.

## The dry run (accelerated, on battery)

Everything in game time runs 60 times faster: a game day is 24 real minutes.

1. **Charge** the device fully (it can take a couple of hours from low).
2. **Back up the save** (the soak pet, to compare later):
   `esptool --port $PORT --baud 115200 read-flash 0x9000 0x5000 nvs_backups/<pet>-<date>-before-dryrun.bin`
3. **Erase the save:** `esptool --port $PORT --after no-reset erase-region 0x9000 0x5000`
4. **Flash at speed:** `SPEED=60 $PET pio run -e core2 -t upload --upload-port $PORT` (about 90 s).
5. **Read the boot log** (reset and read the serial port for 20 s). Expect the pet's pack line,
   `Clock: SPEED=60`, and `Save: none, a new egg` (or `loaded the saved pet`, if the egg was
   already saved on the flash's own first boot).
6. **Parent menu** (knock A, A, A, C within 3 s): choose a PIN (entered twice), set the
   weekday and weekend times and Alerts to Normal. Note what the clock shows.
7. **The welcome card:** it greets every time the screen comes on. Tap to begin, and watch the
   demonstration (the hand stroking the egg).
8. **Box it:** unplug USB and leave it untouched on battery. The screen dims after 20 s, goes
   dark after 60 s, and the device deep-sleeps 2 minutes after that. Leave it **about 72
   minutes** (3 game days). To tell that it slept: after the tap, plug it in and
   read the serial monitor. Within 30 s it prints `Power: started by a touch, from deep sleep`.
   If it says `power on or reset`, either it was only dark or opening the monitor restarted it
   (then "ago" is only seconds). How quickly the screen lights doesn't tell you.
9. **Launch morning:** tap to wake. Check that the card still greets (it counts only screen-on
   time, 2 hours of it), and that the cold egg says "Brrr! Stroke me". Tip it over and check
   "Oops! Tap me up".
10. **First crack:** keep it warm by stroking whenever it asks. The first crack comes after
    8 game hours of warm time, **about 8 real minutes** (the egg cools quickly at this speed).
11. **Hatch day:** it opens at the next morning's wake time from the schedule, 15 to 20 real
    minutes later depending on the times you set. Leave it boxed meanwhile, so the deep-sleep
    wake is tested again.
12. **The hatch:** on hatch day, handle it. Attention counts only while touched, 15 game minutes
    (**about 15 real seconds**), with cracks at 5 and 10. Expect the poof and the puppy.
13. **Alerts and sleep:** box it again for **about 30 minutes**. A sleeping device wakes every
    30 game minutes to check and barks with a buzz when a need is low (at most every 90 game
    minutes on Normal). Listen for it, then wake it and look after the puppy.
14. **Battery (optional, overnight):** leave it on battery until the low-battery cue (15%)
    shows, and then until it switches itself off cleanly (3%). Plug in and check the pet
    loads.
15. **Write down what happened** in #43: each step as expected or not, with the boot log.

## The final flash (for launch)

Do this **by the afternoon** of the day before launch, or days before. The welcome card counts only
screen-on time, so a device readied early still greets the players.

**Not in the evening:** a new egg starts warm (80), so its 8 hours of incubation start at once and
run until it cools to 50. In the day that takes 2.5 hours. At night, in school hours or face-down it
cools far slower and could reach the first crack in its box, before anyone sees it. So flash it at
least 2.5 hours before bedtime, turn Holiday on straight away if it's a school day, and don't leave
it face-down or stroke it until it's cold. Those first 2.5 hours count, so the players' first crack
comes after about 5.5 warm hours, not 8.

1. **Charge** the device fully.
2. **Back up the save** (the dry run's pet, for reference):
   `esptool --port $PORT --baud 115200 read-flash 0x9000 0x5000 nvs_backups/<pet>-<date>-before-launch.bin`
3. **Erase the save:** `esptool --port $PORT --after no-reset erase-region 0x9000 0x5000`
4. **Flash a normal build**, with **no `SPEED` or `START`**: `$PET pio run -e core2 -t upload --upload-port $PORT`.
   The build prints a `dev_flags:` line for any development switch: there must be none.
5. **Read the boot log.** Expect the pet's pack line, a `Clock:` line with today's date and
   time (`set from this build's stamp` on the flash's own boot, `kept from the RTC` after the
   reset that reading the log causes), and `Save: none, a new egg`, with no `SPEED`. If the
   reset came after the flash's first boot, the save line says `loaded the saved pet`: the new
   egg was saved on that first boot.
6. **Check the clock** on the screen against a real clock. If it's off, set it in the parent
   menu's Date & time.
7. **Parent menu:** choose the PIN (write it down somewhere private), set the weekday and
   weekend times for the real routine, Holiday if it applies, and Alerts.
8. **A short look:** the card greets, tap to begin, then leave it. A few minutes of screen-on
   time uses little of the card's 2 hours.
9. **Box it** on battery: it deep-sleeps after about 3 minutes untouched. It can sit for
   days; on launch morning a tap wakes it. Check once that it slept: after 5 minutes untouched,
   tap it, plug it in within 2 minutes and read the serial log without restarting the device (open
   the port with DTR and RTS both on). It should say `started by a touch, from deep sleep`. Then box
   it again. If a tap ever doesn't wake it, its battery ran down and it switched itself off: charge
   it, and press the power button.
