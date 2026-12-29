# FAQ

> **Attribution:** DSQWatch is a modified version of
> [SquachWatch-CYD](https://github.com/skizzophrenic/SquachWatch-CYD) by
> TalkingSasquach and contributors, licensed under the GNU GPL v3.0. This file was
> changed for DSQWatch in December 2026 and stays under the same license, see
> [LICENSE](../LICENSE).

This is the FAQ for DSQWatch, the firmware that turns a cheap ESP32 screen into a pocket-sized "is someone watching me" detector. It is adapted from the SquachWatch FAQ; version numbers in it are SquachWatch's.

Just want to get it onto a board? Start at [How do I install it?](#how-do-i-install-it)

## Contents

- [What is this thing?](#what-is-this-thing)
- [Which board should I buy?](#which-board-should-i-buy)
- [How do I install it?](#how-do-i-install-it)
- [How do I update it?](#how-do-i-update-it)
- [Will I lose my settings if the board is erased?](#will-i-lose-my-settings-if-the-board-is-erased)
- [Does it transmit anything?](#does-it-transmit-anything)
- [What does it store, and who can read it?](#what-does-it-store-and-who-can-read-it)
- [Battery and power](#battery-and-power)
- [Does it make any noise?](#does-it-make-any-noise)
- [An alert popped up. Now what?](#an-alert-popped-up-now-what)
- [False positives](#false-positives)
- [Touch is off, the screen is white, the colours are wrong](#touch-is-off-the-screen-is-white-the-colours-are-wrong)
- [The screens and the buttons](#the-screens-and-the-buttons)
- [Is this legal?](#is-this-legal)
- [Bugs, contributing and the license](#bugs-contributing-and-the-license)

## What is this thing?

DSQWatch listens to the WiFi and Bluetooth around you and flags the specific fingerprints of surveillance gear. Nineteen detection types: Flock Safety cameras, Axon body cams and TASERs, camera glasses (Ray-Ban Meta and friends), Bluetooth card skimmers, Raven gunshot detectors, AirTags, Samsung, Google and Tile trackers, Remote ID drones, plate readers, generic and covert IP cameras, Ring doorbells, deauth floods, evil-twin access points, iBeacons (off by default), hacking hardware like a Flipper Zero or a Pwnagotchi, smart speakers and voice recorders (speakers off by default), and MY ALERT, WiFi names you choose yourself.

It's not magic and it's not X-ray vision. It's a small board doing pattern-matching on radio noise. But it matches real, documented signatures, each with a confidence grade, not vibes. The full per-type breakdown, with sources, lives in [DETECTIONS.md](DETECTIONS.md).

## Which board should I buy?

**The short answer: the 2.8" CYD, ESP32-2432S028R.** It's the original, it's cheap, it's everywhere, and it's what gets tested most. If you want a nicer screen, the 3.2" capacitive (ESP32-2432S032C) is the next step up.

| Board | Touch | Build | Good to know |
|---|---|---|---|
| 2.8" CYD, ST7789 (ESP32-2432S028R) | Resistive | `cyd-fast`, `cyd` | The usual screen. |
| 2.8" CYD, ILI9341 (ESP32-2432S028R) | Resistive | `cyd-ili9341` | The older screen on the same board. |
| 3.2" capacitive (ESP32-2432S032C) | Capacitive | `cyd32c` | Already runs at 80 MHz. |
| 3.5" resistive (ESP32-3248S035R) | Resistive | `cyd35-fast`, `cyd35` | No status light. |
| 3.5" capacitive (ESP32-3248S035C) | Capacitive | `cyd35c-fast` | The same. |

The last letter of the code is the touch: R is resistive (press), C is capacitive (tap).

## How do I install it?

You build it and upload it over USB with [PlatformIO](https://platformio.org/):

1. Plug the board into a computer with a USB cable that carries data (charge-only cables are the number one cause of "it won't connect").
2. In this folder, run `pio run -e cyd-fast -t upload`, with your board's build from the table above in place of `cyd-fast`.
3. Wait. The first build downloads its tools, so it takes a few minutes.

[BUILD.md](BUILD.md) has the slow version.

**Board doesn't show up as a port?** Most CYDs use a CH340 USB chip, and Windows usually needs its driver.

**Shows up but won't connect?** Hold the **BOOT** button on the back while you plug the cable in, then try again. Some boards need that to go into download mode.

On first boot it'll walk you through a touch calibration, a colour check and a page saying what the main buttons do. Then it's detecting.

## How do I update it?

The same way: get the new code, and upload it over USB. The board never updates itself, over the air or otherwise.

Settings and the log stay where they are, because the upload writes only the firmware. That holds for a board coming from an older version with another flash layout too.

## Will I lose my settings if the board is erased?

Not with a microSD card in the board. DSQWatch keeps a copy of your settings on the card and updates it by itself. If the board has been erased, or other firmware has cleaned out its memory, DSQWatch finds the copy the next time it starts and asks: **BRING IT BACK** or **START FRESH**. Your touch setup comes back before it asks, so the buttons work.

- **What comes back:** settings, catch counts, the ignore list, MY ALERTS and the watch list.
- **Settings > SYSTEM > CARD BACKUP** turns it off, and shows when it last saved. **LOAD A SAVE** puts an older one back, or one from another board. Each board has its own file, so one card can go round several.
- START FRESH doesn't throw the old save away. LOAD A SAVE can still get it.

## Does it transmit anything?

Yes, a little, and you should know about it. Here's everything that goes out and how to stop it:

| What | When | How to turn it off |
|---|---|---|
| **Bluetooth scan requests.** To get a device's name, the scanner sometimes asks it for more ("active" scanning). It starts passive and only asks while the room is quiet enough. Like any Bluetooth scanner that asks, the board itself is briefly visible to anything listening for those requests. | While detecting | There's no menu switch for this. |

The WiFi side just listens, and so does the manual **WIFI SCAN**: both ask the radio for a *passive* sweep, which hears the beacons networks send out anyway without sending anything itself. `tools/check_emissions.sh` fails if any scan in the firmware goes active without a line saying why, or if anything sends a WiFi frame of its own.

Nothing else talks. It never joins a network, and boards don't talk to each other either.

## What does it store, and who can read it?

**On the board:**

- **The LOG, across restarts.** Since v1.12.0 the board keeps a "black box" in its flash: about 1,800 sightings and the last hundred or so boots, including what happened if one of them was a crash. After a restart the LOG comes back with the newest sighting of up to 200 devices, in grey so it sits quietly under what's live. **CLR** on the LOG screen clears it.
- **A microSD card, if you put one in.** Every detection is also appended to a daily CSV file on the card. No card, no file; the black box still works. The card also holds a copy of your settings, your ignore list, MY ALERTS and watch list included (Settings > SYSTEM > CARD BACKUP turns that off).
- **Your settings** and the ignore list.

None of this leaves the board unless you plug it in and ask for it.

**Who can read it:** anyone holding the board. There is no lock on it.

## Battery and power

**These boards run off USB.** Plug them into a power bank and off you go.

**The BOOT button:** a press turns the screen off, and only another press turns it back on. That's **POCKET MODE**: a touch won't wake it, so a board in a pocket or a bag stays dark. Alerts still light it for their card and then it goes dark again.

## Does it make any noise?

No. The RGB status light is the loudest it gets, and **STATUS LIGHT** under Settings > ALERTS turns that off too.

## An alert popped up. Now what?

A full-screen alert means one detection matched one signature. The top of the card is the verdict (NEW, MET BEFORE with the regular's name, FOLLOWING, or SPAM FLOOD) next to the type, with chips beside them: AWAY or WITH OWNER for a tracker, how many days you have met a regular, AT NIGHT, and +N MORE when other catches are waiting behind this one. Under that is the trail: the stops you have made since the device was first heard, with the time at each, and a YOU pin at HERE. A row of ticks says why (AWAY, EVERY STOP, how many MIN, CLOSER), the ladder on the right is the last minute of signal, and the four rows under it are who it is, its address, first and last seen, and the confidence. The card closes when you tap it, or by itself after ten seconds, and the next waiting catch takes its place. In a crowd it lets up: only the first card gathers a line, and after a busy run the main screen gets 15 seconds to itself, with a BUSY HERE toast saying how many went straight to the LOG.

**FOLLOWING** is the one to take seriously: heard at three or more of your stops over at least fifteen minutes, and at every stop in between. One stop is where the WiFi around you changes wholesale, so it works on every board. A phone never earns it (its Bluetooth address changes every quarter hour); a tag away from its owner does, because it keeps its address for most of a day.

The buttons:

- **HUNT**: a hot/cold fox hunt for the device: its signal, big, and whether you are getting CLOSER or FARTHER.
- **WATCH**: keep an eye on this device. Its card comes up when it turns up again. The button now says STOP WATCH: tap it to stop.
- **SNOOZE**: quiet about this device for a while. Four chips come up: 10 MIN, 30 MIN, 1 HOUR, 4 HOURS. For good, use IGNORE. Changed your mind? Settings → IGNORED lists what is snoozed too, with a WAKE button.
- **IGNORE**: never alert on this exact device again. It's still logged and counted, with an IGNORED tag on its LOG row. Tap it again (it reads MUTED) or use Settings > ALERTS > IGNORED to undo it.
- **INFO**: what this thing is and why it matched.

**Too many alerts?**

- **AUTO SNOOZE** (Settings > ALERTS): OFF, AFTER 5 or AFTER 10. Past its allowance a device has to come 7 dB closer than it ever has to alert again, and the allowance comes back after thirty minutes. Made for the doorbell across the street that takes your screen every time you walk past.
- **ALERT FILTER**: ALL, MED+ or HIGH ONLY. Lower-confidence matches still go in the LOG; they just don't take over the screen.
- **TYPE FILTER**: switch whole detection types on or off. Smart speakers (LISTENER) and shop beacons (IBEACON) start off; voice recorders (RECORDER) start on.

**Alerting on a WiFi name of your own.** Settings > ALERTS > **MY ALERTS** holds up to eight network names to watch for: police car routers named by unit number, a neighbour's camera, anything with a name. ADD asks for the name, then an optional label (up to 15 characters) that goes on the alert card. Plain text catches names that start with it. `*` stands for anything and `?` for one character: `veh*` catches `veh912`, `veh9??` catches `veh901` but not `veh9012`, and `*-pd-*` catches any name with `-pd-` in it. Upper and lower case are the same. A pattern needs at least two fixed characters, and under three the board warns you it will catch other people's networks too. Anyone can name a router anything, so a match means the name matched, not who owns it.
- **Spam floods.** If a type suddenly produces a pile of addresses that are heard once and never again (somebody's tracker spammer, for example), you get one alert headed SPAM FLOOD, and then that type is logged quietly until five minutes pass without more.

**Keeping an eye on a device.** Tap a row in the LOG and pick **WATCH**. It works on any device, even one that matched nothing. When it comes back you get its alert card, headed **IT IS BACK**, and it stays up until you tap it. A watched device always gets through AUTO SNOOZE and the spam filter. Fair warning: many phones and trackers change their Bluetooth address on purpose to defeat exactly this, so it's best on gear that doesn't.

**How to stop watching.** Two ways: STOP WATCH on its card, or the little WATCH button at the top of the main screen, which opens your WATCH LIST (up to eight, kept across restarts). Pick one and tap REMOVE. The same page lets you name it and choose what you hear about: COMES BACK, LEAVES or MOVES CLOSER.

**WATCH isn't what decides if something is following you.** That's automatic, for every tracker, whether you watch it or not: it counts the places you've stopped and which tags were at each one, and the alert says so when one keeps turning up. WATCH is only for "tell me when this one comes back".

The counters along the top show what's in range right now; tap one to open the closest device of that kind.

## False positives

They happen, and the confidence grade is there so you can tell a solid match from a maybe.

- **High** means the signature has been checked against several independent sources. **Low** means one source, or a signature that other things share. For example, several Flock WiFi prefixes belong to chip makers whose chips are in lots of other gadgets, so those matches are graded Low. If those bother you, set ALERT FILTER to MED+.
- **Why isn't my phone flagged?** Because phones aren't on the list. It matches specific signatures (a Flock prefix, an AirTag's Find My payload, a body cam's network name), not "anything Apple" or "anything nearby". An ordinary phone doesn't match any of them.
- **iPhones showing up as AIRTAG?** Fixed after v1.56.0. iPhones, Macs and AirPods send the same Find My signal a tag does; DSQWatch now reads the part that says which one it is. [DETECTIONS.md](DETECTIONS.md) has the details.
- **What does NOT SET UP mean on an AirTag?** Nobody has linked it to a phone: it's new, or it was reset. It can't follow anyone until somebody sets it up.
- **Your own AirTag or doorbell** is a true positive every single time. IGNORE it.
- Another DSQWatch or an ESP32 Marauder is the same chip as half the smart plugs out there, and neither is flagged as hacking hardware. A nyanBOX is, because it says what it is.

**Found a real false positive?** Open an issue on the DSQWatch repository (not on SquachWatch's) with the type, the confidence, the first half of the address, the name if it had one, and what the thing actually was. A photo of the screen shows full addresses and names, so cover what you want to keep private.

## Touch is off, the screen is white, the colours are wrong

**Taps land in the wrong place.** Go to **Settings > SYSTEM > CALIBRATE TOUCH** and tap and hold each of the five targets for about a second. That's the same calibration you get at first boot (since v1.17.0), where **SKIP** keeps the old one if it was fine.

**Calibrated it into oblivion?** Restart the board and hold your finger anywhere on the screen while it says "Hold anywhere now to reset touch calibration...". No aiming needed.

**Taps sometimes don't count?** A tap in the menus has to be short. A touch held for more than about half a second without moving is ignored, so a slow thumb is not a tap.

**Solid white screen after flashing a 2.8"?** It's not broken. Upload `cyd` instead of `cyd-fast`. Still white? Your board has the other display driver, so upload `cyd-ili9341`.

**Colours wrong (blue where red should be, or everything looks like a negative)?** **Settings > SCREEN > CHECK COLORS** puts red, green and blue on screen with two buttons, INVERT and ORDER; tap until they match. The same two are next to it as **INVERT COLORS** and **COLOR ORDER**. The check also runs once on first boot.

## The screens and the buttons

**The main screen** counts what is in range by kind, with an hour of Bluetooth traffic along the bottom. For every device on its own line, open **LOG**.

**The screen reads my taps badly.** SCAN and LOG light up under your finger and go when you lift it, so if the wrong one lights, slide over to the right one. A press in the gap between two buttons, or below them, counts for the nearest. If taps land in the wrong place, see [touch is off](#touch-is-off-the-screen-is-white-the-colours-are-wrong).

**The words go by too fast.** **Settings > SCREEN > TEXT SIZE > TEXT SPEED**: SLOW keeps pop-up notes and alert cards up half as long again, SLOWER twice as long.

**Why did my CYD get quicker a minute after I installed it?** These boards can read their memory chip twice as fast, but not every chip on every board can keep up. So yours checks: about twenty seconds after it starts, it quietly reads its whole program at both speeds and compares. If every piece matches, it switches over and stays that way. If anything doesn't, it stays at the normal speed. It always starts at the normal speed, so a board can't get stuck. Type `FASTMEM` on the serial console to see what yours decided, or `FASTMEM OFF` to turn it off.

## Is this legal?

Listening to radio that devices are already broadcasting into public air is not hacking into anything. It doesn't break into networks or decrypt anyone's traffic. As covered [above](#does-it-transmit-anything), it does send a few things of its own, the same kind of thing any phone does when it looks for Bluetooth devices.

That said, this is not legal advice. Know your local laws, use your brain, don't do anything stupid.

## Bugs, contributing and the license

**Something's broken?** DSQWatch is an experiment, not a maintained project, so there may be no fix. Open an issue on the DSQWatch repository, not on SquachWatch's: its authors don't support this version. Give the board, the version (it's in the corner of the LOG and SETTINGS screens), what you expected, and what actually happened. A photo helps. If it crashed, type `CRASH` in a serial window for the lines to copy into the report; the crash card on the next boot and **Settings > SYSTEM > DIAGNOSTICS** have the details (DIAGNOSTICS shows the board and build, uptime, memory, the last reset and crash, the touch calibration, frame times, how many Bluetooth devices it has seen, the log and the clock), and a serial log is gold (2,000,000 baud).

**Want to contribute?** PRs welcome, especially new detection signatures with real sources behind them. See [DETECTIONS.md](DETECTIONS.md) for the format. Provenance matters: nobody wants to flag your neighbour's baby monitor as a Flock camera because someone guessed at a prefix.

**License:** DSQWatch is **GPL-3.0** (see [LICENSE](../LICENSE)), like the SquachWatch it is derived from. Fork it, break it. If you ship a changed version, share your source under the same license.

**Any relation to talkingsasquach.com?** Only by descent: DSQWatch is derived from [SquachWatch-CYD](https://github.com/skizzophrenic/SquachWatch-CYD) by TalkingSasquach, who neither maintains nor endorses this version. More about the project is in the [README](../README.md).
