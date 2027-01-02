# FAQ

Hey. It's me, the Sasquach. Yes, I know how to use GitHub. No, I don't know why that surprises people every time.

This is the FAQ for SquachWatch, the firmware that turns a cheap ESP32 screen into a pocket-sized "is someone watching me" detector. Answers first, jokes second. Mostly.

Just want to flash a board and go? **[Open the web flasher](https://squachwatch.com/)**. Want to poke at it before you buy anything? **[Try the emulator in your browser](https://squachwatch.com/emulator/)**.

## Contents

- [What is this thing?](#what-is-this-thing)
- [Which board should I buy?](#which-board-should-i-buy)
- [How do I install it?](#how-do-i-install-it)
- [How do I update it?](#how-do-i-update-it)
- [I swap firmware with Launcher. Will I lose my settings?](#i-swap-firmware-with-launcher-will-i-lose-my-settings)
- [Does it transmit anything?](#does-it-transmit-anything)
- [What does it store, and who can read it?](#what-does-it-store-and-who-can-read-it)
- [Battery and power](#battery-and-power)
- [Does it make any noise?](#does-it-make-any-noise)
- [An alert popped up. Now what?](#an-alert-popped-up-now-what)
- [False positives](#false-positives)
- [SquachMesh and squads](#squachmesh-and-squads)
- [Touch is off, the screen is white, the colours are wrong](#touch-is-off-the-screen-is-white-the-colours-are-wrong)
- [GPS and LoRa](#gps-and-lora)
- [What's with the Sasquach on the screen?](#whats-with-the-sasquach-on-the-screen)
- [What's NEWSROOM?](#whats-newsroom)
- [Movies and games from an SD card?](#movies-and-games-from-an-sd-card)
- [What's the FIELD GUIDE?](#whats-the-field-guide)
- [Is this legal?](#is-this-legal)
- [Bugs, contributing and the license](#bugs-contributing-and-the-license)

## What is this thing?

SquachWatch listens to the WiFi and Bluetooth around you and flags the specific fingerprints of surveillance gear. Nineteen detection types: Flock Safety cameras, Axon body cams and TASERs, camera glasses (Ray-Ban Meta and friends), Bluetooth card skimmers, Raven gunshot detectors, AirTags, Samsung, Google and Tile trackers, Remote ID drones, plate readers, generic and covert IP cameras, Ring doorbells, deauth floods, evil-twin access points, iBeacons (off by default), hacking hardware like a Flipper Zero or a Pwnagotchi, LoRaWAN networks (on the LoRa boards), and MY ALERT, WiFi names you choose yourself.

It's not magic and it's not X-ray vision. It's a small board doing pattern-matching on radio noise, wearing a mascot costume. But it matches real, documented signatures, each with a confidence grade, not vibes. The full per-type breakdown, with sources, lives in [DETECTIONS.md](DETECTIONS.md).

## Which board should I buy?

**The short answer: the 2.8" CYD, ESP32-2432S028R.** It's the original, it's cheap, it's everywhere, and it's what I test on most. If you want a bigger, nicer screen without a BETA label, the 3.2" capacitive (ESP32-2432S032C) is the next step up.

Everything on the [web flasher](https://squachwatch.com/), with the names it uses:

| Board | Touch | On the flasher | Good to know |
|---|---|---|---|
| 2.8" CYD, ST7789 (ESP32-2432S028R) | Resistive | Yes | The usual screen. The 80 MHz box is ticked by default. |
| DIYmalls 2.8" (JC2432W328C) | Capacitive | Yes | Named flasher option; shares the ST7789 `cyd` / `cyd-fast` firmware, which detects touch at startup. [Hardware and battery notes](DIYMALLS-28.md). |
| 2.8" CYD, ILI9341 (ESP32-2432S028R) | Resistive | Yes | The older screen on the same board. Also the build for the ESP32-32E 2.8" (E32R28T). Leave 80 MHz unticked. |
| 3.2" resistive (Freenove FNK0103) | Resistive | Yes | |
| 3.2" capacitive (ESP32-2432S032C) | Capacitive | Yes (NEW) | Already runs at 80 MHz. |
| 3.5" resistive (ESP32-3248S035R) | Resistive | Yes | 80 MHz only. Also the build for the ESP32-32E 3.5" (E32R35T). |
| 3.5" capacitive (ESP32-3248S035C) | Capacitive | Yes | 80 MHz only. Contributed by VV-B0Y. |
| AWOK 2.4" (ESP32 Marauder v6.1) | Resistive | Yes | No rotate button; it stays in one orientation. |
| RL Phantom 2.4" (ESP32-2432S024R) | Resistive | Yes | Only the resistive one (R). The capacitive one isn't on the flasher. |
| Freenove ESP32-S3 2.8" (FNK0104) | Capacitive | Yes | The release notes name the FNK0104B, the touch version. Leave 80 MHz unticked: some of these screens flicker or tear at 80. |
| Elecrow CrowPanel Advance 7.0 | Capacitive | BETA | Draws the small-screen layout doubled. Has a buzzer. Notes in [CROWPANEL7.md](CROWPANEL7.md). |
| RockBase NM-CYD-C5 2.8" (ESP32-C5) | Resistive | Yes | The only board that scans 5 GHz WiFi too. Contributed by quietradio. Notes in [NM-CYD-C5.md](NM-CYD-C5.md). |
| M5Stack StickS3 | None, two buttons | Yes | Tiny 1.14" screen, landscape only. Front click next, front hold select, side click back, side hold home. Shake and knock poke Squachy. Controls in [SMALL-BOARDS.md](SMALL-BOARDS.md). |
| M5Stack Cardputer ADV | None, keyboard | Yes | Not the original Cardputer. Arrows move, ENTER presses, ESC goes back, hold ESC for home, letters are hotkeys. Optional EXT screen and Grove GPS for wardriving. Controls in [SMALL-BOARDS.md](SMALL-BOARDS.md). |
| LilyGo T-Watch S3 / S3 Plus | Capacitive | Yes | On your wrist. Battery, buzz, LoRa listening; the S3 Plus adds GPS. |
| M5Stack Tab5 | Capacitive | Test builds only (`?lab=1`) | Experimental. A 5" tablet whose radio is a separate chip that needs our firmware first. Notes in [TAB5.md](TAB5.md). |

Not sure which one you've got? Type the code on the back into the flasher's box. `JC2432W328C` selects the named DIYmalls option; `ESP32-2432S028R` selects the original CYD entry. For that CYD family, the last letter is the touch: R is resistive (press), C is capacitive (tap).

BETA means it runs the whole firmware but hasn't earned the right to be boring yet. A board loses BETA when all three are true:

1. It has been on the flasher for at least two releases.
2. Someone has run the current release on the real board: it boots, touch or buttons work, it scans, and it stays up a full day without a crash.
3. No open bug report is about that board alone.

Community boards start on the hidden test list (`?lab=1`) and move to the public list once their owner says the flasher install works; they keep BETA until they pass the same three checks.

## How do I install it?

1. Plug the board into a computer with a USB cable that carries data (charge-only cables are the number one cause of "it won't connect").
2. Open [squachwatch.com](https://squachwatch.com/) in Firefox, Chrome, Edge or another Chromium browser. It has to be a computer: phones and tablets can't flash, whatever browser they run.
3. Pick your board, hit **CONNECT & INSTALL**, pick the port, wait.

**Not sure which board you have?** Type what you know into the search box (the code on the back, the maker, "keyboard", "gps lora"), or plug it in and press **PLUG IN & FIND MY BOARD**: the flasher reads the chip and picks the board for you. A board already running SquachWatch can show its own link too: **Settings > WIFI > UPDATE FIRMWARE > USB LINK** puts a QR code on the screen for `squachwatch.com/?board=<its build>`, which opens the flasher with it picked.

No compiler, no IDE, no account.

**Board doesn't show up as a port?** Most CYDs use a CH340 USB chip, and Windows usually needs its driver. The flasher links it for Windows, macOS and Linux.

**Shows up but won't connect?** Hold the **BOOT** button on the back while you plug the cable in, then try again. Some boards need that to go into download mode.

**On the newest build and stuck in a boot loop?** The flasher can install an older release too. Flash the one before it and [tell me](https://github.com/skizzophrenic/SquachWatch-CYD/issues).

On first boot it'll walk you through a touch calibration, a colour check and a quick intro from Squachy. Then it's detecting. Leave the flasher page open until it says the clock is set: it sends the board the time and your time zone once the board reaches its main screen.

Want to build from source instead? Grab [PlatformIO](https://platformio.org/) and follow [BUILD.md](BUILD.md).

**Got a Cardputer Zero?** It isn't flashed: SquachWatch is a Linux app on it. Pick **M5Stack Cardputer Zero** on the flasher (under LINUX APP) to download it, then copy it over and `sudo apt install` it, as the page shows. **It needs a USB WiFi adapter that supports monitor mode** plugged into the Zero; the Zero's own WiFi can't do it, so without one SquachWatch only sees Bluetooth. Steps in the [README](../README.md#cardputer-zero).

## How do I update it?

Go to **Settings > WIFI > UPDATE FIRMWARE** (Settings > SYSTEM on the StickS3 and the Cardputer ADV). The screen shows the version you're running and offers:

- **UPDATE OVER WIFI.** Joins one of your saved WiFi networks (or asks you to pick one and type the password), checks squachwatch.com, and shows UPDATE AVAILABLE or YOU'RE UP TO DATE. Tap INSTALL. Detection and Bluetooth stay off until the board restarts.
- **UPDATE OVER BLUETOOTH (BETA).** Only on the S3 boards (T-Watch, StickS3, Cardputer ADV, Freenove S3, T-Deck Plus, CrowPanel); the CYDs dropped it in v1.22.0 to free up memory. Open [squachwatch.com/update](https://squachwatch.com/update/) in Chrome or Edge on a computer, or Chrome on Android, and type the code the board shows. Brave blocks website Bluetooth, and iPhone and iPad browsers can't do it at all.
- **UPDATE SQUAD.** Once one board is updated, this tells every squad board in range to update to the same version. More on that in [SquachMesh and squads](#squachmesh-and-squads).
- **GO BACK TO.** Goes back to the version in the other firmware slot. Your settings stay. (Not on the classic ESP32 CYDs from v1.54.0, or a Marauder V8 or ZLX-ESP32-2 on the newer layout: they have one big slot and a small updater, so there is no second copy to go back to.)

Or just run the web flasher again. That always works, and it's the answer to any "it won't update" problem.

**Things worth knowing:**

- Every update has to be signed for your exact board, or it's refused. An older release than the one you're running is refused too; reinstalling the same one is allowed, because that's a repair.
- **Classic CYDs updating to v1.54.0 over WiFi** get **MOVE + UPDATE**: the board moves onto a new storage layout (a small updater plus one bigger SquachWatch, about 900 KB more room) and then updates. Keep it plugged in. For about a tenth of a second it rewrites its storage map, and losing power at that exact moment means one USB install at squachwatch.com. Settings, log and history come along. The USB flasher installs the new layout directly.
- **Marauder V8 and ZLX-ESP32-2:** the release after v1.56.0 gives them the same kind of layout, with much more room. They need one USB install at squachwatch.com to get it. Until then WiFi updates keep working for as long as the new version still fits the old layout; when it doesn't, the board says so and nothing changes.
- After a new version starts, **leave it on for 30 seconds** so it can confirm itself. If it doesn't make it, it rolls back to the old one on its own.
- If you have a saved WiFi network, the board checks for a newer release for a few seconds at boot and tells you (it never installs on its own). The WIFI button then says so. Don't want that? **UPDATE CHECK** next to it turns it off.
- Since v1.33.0, a failed WiFi update says why: the network wants you to sign in first, the network blocks squachwatch.com, the site didn't answer in time, the site is having trouble, the site wants a secure link the board can't make, the release can't be installed over the air yet, or the board ran out of memory. Each one says what to try, and some add a short code in brackets, like "(name lookup failed)", which is worth pasting into a bug report. When the router can't look up squachwatch.com, the board tries the site's fixed addresses on its own. Every failure message also tells you whether your current version is untouched (it almost always is).
- **Stuck on v1.13 through v1.19?** WiFi updates on those versions stall partway through. Use the USB flasher once and WiFi updates work again after that.

## I swap firmware with Launcher. Will I lose my settings?

Not with a microSD card in the board (the release after v1.56.0 and later). SquachWatch keeps a copy of your settings and unlocks on the card and updates it by itself. If the board has been erased, or other firmware has cleaned out its memory, SquachWatch finds the copy the next time it starts and asks: **BRING IT BACK** or **START FRESH**. Your touch setup comes back before it asks, so the buttons work.

- **What comes back:** settings, outfits, pets, trophies, catch counts, the ignore list, MY ALERTS and the watch list.
- **What is never on the card:** WiFi passwords, your squad's phrase and key, your PIN, the WiGLE key and LoRa keys. You set those up again.
- **Settings > SYSTEM > CARD BACKUP** turns it off, and shows when it last saved. **LOAD A SAVE** puts an older one back, or one from another board. Each board has its own file, so one card can go round several.
- START FRESH doesn't throw the old save away. LOAD A SAVE can still get it.

**It says SETTINGS WON'T SAVE.** Every firmware you try keeps its settings in the same small corner of the board, and none of them clean up after themselves. Once that corner is full, nothing new can be saved. SquachWatch notices when it starts and offers to clear out what the other firmware left behind. Your SquachWatch settings, Launcher's and the board's own are left alone.

**Putting SquachWatch on with [Launcher](https://github.com/bmorcelli/Launcher)** (bmorcelli's firmware switcher):

1. Put Launcher on the board from [its own web page](https://bmorcelli.github.io/Launcher/), over USB. It replaces what's on the board.
2. Download your board's `-firmware.bin` from the [latest release](https://github.com/skizzophrenic/SquachWatch-CYD/releases/latest). For a 2.8" CYD on the new layout that's `cyd-next-firmware.bin`, or `cyd-ili9341-next-firmware.bin` for the ILI9341 screen. Take the file that ends in `-firmware.bin` and nothing else: the others are for a USB install.
3. Give it to Launcher: copy it to the SD card, or open Launcher's WebUI on your phone or PC and upload it there. No card shuffling with the second one.
4. To get back to Launcher, restart the board and tap the middle of the screen while Launcher's logo is up.

**What's different under Launcher:** updates are Launcher's job, so UPDATE FIRMWARE points you to it (SquachWatch won't write over your other firmware). On the classic CYDs the start-up video and some of NEWSROOM's fancy lettering and art are missing, because they live in the small updater program that Launcher replaces. Detection is exactly the same.

## Does it transmit anything?

Yes, a little, and I'd rather you hear it from me. Older versions of this FAQ said "100% receive-only". That stopped being true a while ago. Here's everything that goes out and how to stop it:

| What | When | How to turn it off |
|---|---|---|
| **Bluetooth scan requests.** To get a device's name, the scanner sometimes asks it for more ("active" scanning). It starts passive and only asks while the room is quiet enough. Like any Bluetooth scanner that asks, the board itself is briefly visible to anything listening for those requests. | While detecting | There's no menu switch for this. |
| **A short WiFi visit at boot.** If you've saved a WiFi network, the board joins it for a few seconds at boot, asks squachwatch.com for the latest version of its build, sets its clock over the internet, and lets go before detection starts. | Every boot, only with a saved network | **UPDATE CHECK** to OFF (Settings > WIFI), or remove your networks under **WIFI NETWORKS**. |
| **NEWSROOM headlines.** With NEWS FEED on, the same boot visit also asks news.squachwatch.com for about a dozen headlines (Hacker News, CISA, EFF, OWASP releases), cleaned up there first. Nothing is sent but the request. | Every boot, only with NEWS FEED on and a saved network | It's **off by default**. Settings > WIFI > **NEWS FEED**. |
| **WiFi for an update you asked for.** | Only when you tap UPDATE OVER WIFI, or accept a squad update | Don't tap it. |
| **A Bluetooth update server.** S3 boards only. | Only while the UPDATE OVER BLUETOOTH screen is open | Leave that screen. |
| **SquachMesh adverts.** A Bluetooth advert every 1.5 seconds with a fixed address, your Squachy's name and outfit. Messages, heads-ups and squad updates ride on it. | Only with **TRANSMIT** on | It's **off by default**, behind a warning screen that literally says THIS MAKES YOU TRACKABLE. Settings > SQUAD > TRANSMIT. |
| **HUMAN SENSING pings.** The board joins your saved WiFi network and pings the router about fifty times a second to watch the signal change. | Only while the HUMAN SENSING screen is on (SLEEP turns the screen off but keeps sensing) | **BACK** on that screen, or **O** on the T-Deck. |
| **SAY HI to a Pwnagotchi.** The message you picked, sent the way Pwnagotchis greet each other: a small WiFi broadcast, about six a second. It carries the message and a made-up identity and address, new every time, and nothing of this board's. | Only after you tap **SAY HI** on a Pwnagotchi's card and pick a message, for a minute at most, and only while that screen is open | Don't tap it. **STOP** or **BACK** ends it early. |
| **LoRa from the T-Deck Plus.** Your chat messages and private messages, delivery receipts for private messages sent to you, a Meshtastic name card (NodeInfo) before your first text and again with a text three or more hours later, and a MeshCore advert before a private message. | Only with **LORA TX** on | LORA TX is **OFF by default** (Settings > TOOLS > LORA TX, or LORA SETTINGS > TX POWER). SAY YOUR NAME OFF sends a number instead of your name. |
| **LoRa ONLINE LOOKUPS** (T-Deck Plus). Asks public websites about LoRa nodes it heard: callsigns, the OGN database, a MeshCore feed. Plain HTTP, and only while the board is already on WiFi for an update; it never joins WiFi for this. | Only with ONLINE LOOKUPS and one of its sources on | All **OFF by default**, in LORA SETTINGS. |

Apart from that one, the WiFi detection just listens, and so does the manual **WIFI SCAN**: both ask the radio for a *passive* sweep, which hears the beacons networks send out anyway without sending anything itself.

That last part is new, and the old behaviour belongs in this table even though it is now gone. Until this release the manual WiFi sweep used Arduino's default scan, which is an **active** one: it sent a probe request on every channel, with this board's address in it, every time you opened that screen. It was never a deliberate choice -- the setting is the third argument of a function that was being called with one -- and this table, which promises you everything that goes out, never mentioned it. It is passive now, and `tools/check_emissions.sh` fails the build if any scan in the firmware goes back to active without a line saying why.

LoRa on the watches only listens; only the T-Deck Plus can send, as above. Nothing else talks.

**PRIVACY MODE** (Settings > SYSTEM) is not a radio switch. It's for filming: addresses show as AA:BB:CC:XX:XX:XX and device and network names are cut to three characters, on the screen only. The log keeps the real values.

## What does it store, and who can read it?

**On the board:**

- **The LOG, across restarts.** Since v1.12.0 the board keeps a "black box" in its flash: about 1,800 sightings and the last hundred or so boots, including what happened if one of them was a crash. After a restart the LOG comes back with the newest sighting of up to 200 devices, in grey so it sits quietly under what's live. **CLR** on the LOG screen clears it.
- **A microSD card, if you put one in.** Every detection is also appended to a daily CSV file on the card. No card, no file; the black box still works. The card also holds a copy of your settings and unlocks, your ignore list, MY ALERTS and watch list included (Settings > SYSTEM > CARD BACKUP turns that off). No passwords, keys or PIN are in it.
- **Your settings**, the ignore list, saved WiFi passwords (up to six networks) and, if you use SquachMesh, your squad phrase and key.
- **With WARDRIVE on** (boards with GPS), a log of every network and device it heard with where it heard them: in the board's own flash on the T-Watch S3 Plus, T-Deck Plus and Wio Tracker, or as a WiGLE file on the SD card on the other boards. See [GPS and LoRa](#gps-and-lora).
- **With a WiGLE key sent to it** (T-Deck Plus, T-Watch S3 Plus, Freenove S3 GPS builds), your WiGLE API name and token, so UPLOAD NOW can send the log. It only ever goes to api.wigle.net, over HTTPS, over your saved WiFi. A duress wipe forgets it.

None of this leaves the board unless you plug it in and ask for it.

**Who can read it:** anyone holding the board, unless you lock it. **Settings > SECURITY** has:

- **PIN LOCK** with a 4, 6 or 8 digit PIN, **AUTO-LOCK** (on sleep, or after 1 to 30 idle minutes) and **LOCK AT BOOT** (on by default once you set a PIN, so a reset does not unlock it). Detection keeps running while locked; **ALERTS LOCKED** decides how much an alert shows to a stranger (FULL, TYPE ONLY or NONE).
- **DURESS PIN.** A second PIN that looks like it unlocks the board, but first wipes it: the squad phrase and key, saved WiFi passwords, the ignore list, MY ALERTS, the devices seen on several days, the LoRa DM keys and names, the black box log and crash history, the SD card's log, settings copies and wardrive files (uploaded ones too), the wardrive log kept in flash, the WiGLE key and the FIELD JOURNAL. Then it restarts quietly and comes up looking like an ordinary, empty SquachWatch. Your other settings survive the wipe.
- **WIPE AFTER 10.** The same wipe after ten wrong guesses.

Be honest with yourself about what the PIN does: it stops a snoop who picks the board up. It does not stop someone with a USB cable and some time, because the flash can be read directly. The board tells you this when you set the PIN, too.

## Battery and power

**Most boards run off USB.** Plug them into a power bank and off you go. Settings > SYSTEM > **LAST RUN** tells you how long the previous power-up lasted, which is the easiest way to find out what your battery is really worth.

**POWER SAVER** (Settings) has the knobs: a master switch, SCREEN TIMEOUT, how far to dim, the frame rate when idle, the CPU clock, and whether an alert wakes the screen. It's off by default on everything except the watch.

**CHARGE MODE** (Settings, every board except the watch) turns off the radios, the status light and the screen so a battery charges faster. Tap the dark screen to see how long it's been charging; tap again while that shows to wake the board.

**The BOOT button** on the CYD-style boards: a short press turns the screen off, and only another press turns it back on. That's **POCKET MODE**: a touch won't wake it, so a board in a pocket or a bag stays dark. Alerts still light it for their card and then it goes dark again. Hold BOOT for about a second to start CHARGE MODE. On the Freenove ESP32-S3 3.5", which has a battery connector, holding BOOT is the power switch instead: at about a second it says KEEP HOLDING, at three it powers off, and a press of BOOT turns it back on. CHARGE MODE is on the Settings list there.

**The T-Deck Plus** does POCKET MODE on its trackball: hold it down for 2 seconds and the screen goes dark; press it to wake.

**The speaker.** The Freenove ESP32-S3 2.8" and 3.5", the T-Deck Plus, the Tab5, the StickS3 and the Cardputer ADV have one, and so do the MeowKit and the Wio Tracker. **SOUND** in Settings opens a page of its own:
  - **SOUNDS**: OFF (the default), ALERTS (a device you've never seen, a watch-list hit, a squad alert, a low battery) or ALL (those plus messages, visitors, throws and landings, the pets, and the cable).
  - **VOLUME**: 0-100% on its - and + buttons; each press plays a sample.
  - **SOUND SET**: LATE NIGHT (the default), SQUACHY TALKS, DEEP WOODS, TOONS, CONTROL ROOM or CLASSIC, the original beeps.
  - **PICK EACH SOUND**: trackers, cameras, police and the rest each get their own, from any set, or SILENT. A tap picks the next one and plays it.
  - **HOW OFTEN**: CALM (each kind of device speaks once, then rests two minutes), RARE (only the serious ones) or EVERY ONE. Police, watch-list hits and the other must-hear alerts always play. Flock cameras and plate readers use the camera sound. The police sound is for officers' own gear, and plays again while its card is up.
  - **MOVIES AND BUMPERS**: their own switch and their own volume, so a film can have sound while the board itself stays quiet.

  Nothing but a film you started plays while the screen is dimmed or at night (11 pm to 5 am), except a watch-list hit.

**The battery lamp.** On every board that can read its battery, the little lava lamp under the menu button is the charge: the wax stands as high as the battery is full, with the percent under it. It is cyan above half, magenta below, and red at 15% and under, when it flickers and says PLUG IN. On the cable a cord runs to a wall outlet and the wax speeds up. How long the battery will last is under **Settings → SYSTEM → BATTERY**; that is worked out from watching it, so it takes ten minutes or more to appear. The Freenove boards work out the cable from the battery voltage jumping when you plug in, so it can take a few seconds to notice. Boards with no battery don't show a lamp. On the Freenove S3s and the 4.0" CYD a new battery's lamp takes a while to turn up: the charger there holds an empty socket at the same voltage as a full battery, so the board waits until you've run off the battery down to about 60%. After that it remembers, restarts included. Rather not have it? **Settings → SCREEN → LAVA LAMP: OFF**.

The DIYmalls JC2432W328C has a physical BAT connector and battery switch, but the board's battery-sensing circuit and charger have not been verified. SquachWatch does not show a battery percentage for it, and USB power must not be taken as evidence that USB charging is supported. See the [JC2432W328C hardware guide](DIYMALLS-28.md) before connecting a battery.

**On the T-Watch:**

- POWER SAVER is on by default. On battery the screen times out whatever you set; on the charger it stays lit like a desk clock.
- The crown turns the screen off, and only the crown turns it back on (POCKET MODE).
- **WATCH SETTINGS** (Settings > TOOLS) shows the BATTERY and has the battery knobs: RADIOS (how much of the time WiFi gets; Bluetooth is always on by default), BLE LISTEN, SLEEP CPU and BUZZ.
- **TAGS + RINGS** is set to LOG ONLY by default, so trackers and Ring cameras are logged without waking the screen or buzzing. A day out otherwise means a lot of AirTags in passing cars.

## Does it make any noise?

Mostly no. The exceptions:

- **Boards with a speaker** (the Freenove ESP32-S3 2.8" and 3.5", the T-Deck Plus, the StickS3 and the Cardputer ADV). **SOUND** in Settings is OFF until you change it; see [the speaker](#battery-and-power) above. On the T-Deck, **MESSAGE SOUND** in LORA SETTINGS is the ding for a new LoRa message.
- **The T-Watch buzzes.** A double tap per alert (at most one every 10 seconds), three long buzzes for a device you're watching, and one buzz for a new LoRa message. **BUZZ** in WATCH SETTINGS sets it to OFF, HIGH, MED (the default) or LOW.
- **The CrowPanel 7" has a buzzer.** It's off by default. **BUZZER** under Settings > ALERTS set to NEW ONLY gives one chirp for a device the board hasn't seen before, never at night (11 pm to 5 am, once the clock is set), never while the screen is dimmed, and never at boot.

Nothing else makes a sound. On the classic CYDs the RGB status light is the loudest it gets, and **STATUS LIGHT** under Settings > ALERTS turns that off too.

## An alert popped up. Now what?

A full-screen alert means one detection matched one signature. The top of the card is the verdict (NEW, MET BEFORE with the regular's name, FOLLOWING, or SPAM FLOOD) next to the type, with chips beside them: AWAY or WITH OWNER for a tracker, how many days you have met a regular, AT NIGHT, and +N MORE when other catches are waiting behind this one. Under that is the trail: the stops you have made since the device was first heard, with the time at each and the distance between them when the board knows it, and a YOU pin at HERE. A row of ticks says why (AWAY, EVERY STOP, how many MIN, CLOSER), the ladder on the right is the last minute of signal, and the four rows under it are who it is, its address, first and last seen, and the confidence. The card closes when you tap it, or by itself after ten seconds, and the next waiting catch takes its place. In a crowd it lets up: only the first card gathers a line, and after a busy run the main screen gets 15 seconds to itself, with a BUSY HERE toast saying how many went straight to the LOG.

**Can the card look different?** Yes: Settings > ALERTS > ALERT CARD has eleven skins (SUNSET 95, NEON DESKTOP, SYSTEM 7, GLASS, TILING, BEOS, AMIGA, NEXTSTEP, XP LUNA, AQUA, TERMINAL) as well as the TRAIL card itself. STYLE shows a made-up card with arrows to step through them, like OUTFIT; OPEN WITH ANIMATION and SUNSET BEHIND are the other two. Every skin takes its colours from your theme. Small screens always show TRAIL.

**FOLLOWING** is the one to take seriously: heard at three or more of your stops over at least fifteen minutes, and at every stop in between. One stop is where the WiFi around you changes wholesale, or 300 m on a board with a GPS fix, so it works on every board. A phone never earns it (its Bluetooth address changes every quarter hour); a tag away from its owner does, because it keeps its address for most of a day.

The buttons:

- **RING** (trackers, on the S3 and C5 boards) or **HUNT**: make the tag beep, or a hot/cold fox hunt for the device, GETTING WARMER or GETTING COLDER as you move, with TURN to find which way to go.
- **WATCH**: keep an eye on this device. You get LOCKED ON when it turns up again. The button now says STOP WATCH: tap it to stop.
- **SNOOZE**: quiet about this device for a while. Four chips come up: 10 MIN, 30 MIN, 1 HOUR, 4 HOURS. For good, use IGNORE. Changed your mind? Settings → IGNORED lists what is snoozed too, with a WAKE button.
- **IGNORE**: never alert on this exact device again. It's still logged and counted, with an IGNORED tag on its LOG row. Tap it again (it reads MUTED) or use Settings > ALERTS > IGNORED to undo it.
- **INFO**: what this thing is and why it matched.

**Too many alerts?**

- **AUTO SNOOZE** (Settings > ALERTS): OFF, AFTER 5 or AFTER 10. Past its allowance a device has to come 7 dB closer than it ever has to alert again, and the allowance comes back after thirty minutes. Made for the doorbell across the street that takes your screen every time you walk past.
- **ALERT FILTER**: ALL, MED+ or HIGH ONLY. Lower-confidence matches still go in the LOG; they just don't take over the screen.
- **TYPE FILTER**: switch whole detection types on or off. Smart speakers (LISTENER) and shop beacons (IBEACON) start off; voice recorders (RECORDER) start on.

**Alerting on a WiFi name of your own.** Settings > ALERTS > **MY ALERTS** holds up to eight network names to watch for: police car routers named by unit number, a neighbour's camera, anything with a name. ADD asks for the name, then an optional label (up to 15 characters) that goes on the alert card. Plain text catches names that start with it. `*` stands for anything and `?` for one character: `veh*` catches `veh912`, `veh9??` catches `veh901` but not `veh9012`, and `*-pd-*` catches any name with `-pd-` in it. Upper and lower case are the same. A pattern needs at least two fixed characters, and under three the board warns you it will catch other people's networks too. Anyone can name a router anything, so a match means the name matched, not who owns it. The 5 GHz boards (the C5s) hear it on both bands.
- **Spam floods.** If a type suddenly produces a pile of addresses that are heard once and never again (somebody's tracker spammer, for example), you get one alert with a "SPAM: N FAKE TAGS" banner, and then that type is logged quietly until five minutes pass without more.

**Keeping an eye on a device.** Tap a row in the LOG and pick **WATCH**. It works on any device, even one that matched nothing. When it comes back you get **LOCKED ON**: a radar scope with the signal and whether it's getting CLOSER or FURTHER, and it stays up until you tap it. A watched device always gets through AUTO SNOOZE and the spam filter. Fair warning: many phones and trackers change their Bluetooth address on purpose to defeat exactly this, so it's best on gear that doesn't.

**How to stop watching.** Three ways: STOP WATCH on its card, REMOVE FROM WATCH LIST when it locks on, or the little WATCH button at the top of the main screen, which opens your WATCH LIST (up to eight, kept across restarts). Pick one and tap REMOVE. The same page lets you name it and choose what you hear about: COMES BACK, LEAVES or MOVES CLOSER. ADD puts a device on it by its address, typed in, even one the board has never heard.

**WATCH isn't what decides if something is following you.** That's automatic, for every tracker, whether you watch it or not: it counts the places you've stopped and which tags were at each one, and the alert says so when one keeps turning up. WATCH is only for "tell me when this one comes back".

The counters along the top show what's in range right now; tap one to open the closest device of that kind.

## False positives

They happen, and the confidence grade is there so you can tell a solid match from a maybe.

- **High** means the signature has been checked against several independent sources. **Low** means one source, or a signature that other things share. For example, several Flock WiFi prefixes belong to chip makers whose chips are in lots of other gadgets, so those matches are graded Low. If those bother you, set ALERT FILTER to MED+.
- **Why isn't my phone flagged?** Because phones aren't on the list. It matches specific signatures (a Flock prefix, an AirTag's Find My payload, a body cam's network name), not "anything Apple" or "anything nearby". An ordinary phone doesn't match any of them.
- **iPhones showing up as AIRTAG?** Fixed after v1.56.0. iPhones, Macs and AirPods send the same Find My signal a tag does; SquachWatch now reads the part that says which one it is. [DETECTIONS.md](DETECTIONS.md) has the details.
- **What does NOT SET UP mean on an AirTag?** Nobody has linked it to a phone: it's new, or it was reset. It can't follow anyone until somebody sets it up.
- **Your own AirTag or doorbell** is a true positive every single time. IGNORE it.
- **Can I make a tracker beep?** On the S3 and C5 boards, yes: RING on a tracker's alert card, or RING IT on its LOG row. The board connects for a few seconds and asks it to play its sound. Trackers only beep for strangers while they're away from their owner's phone (that's the anti-stalking design), so a tracker next to its owner will usually answer IT SAID NO or NO ANSWER. The CYDs don't have RING; it needs memory they haven't got.
- Another SquachWatch or an ESP32 Marauder is the same chip as half the smart plugs out there, and neither is flagged as hacking hardware. A nyanBOX is, because it says what it is.

**Found a real false positive?** [Open an issue](https://github.com/skizzophrenic/SquachWatch-CYD/issues) with the type, the confidence, the first half of the address, the name if it had one, and what the thing actually was. Turn on PRIVACY MODE before you take a photo of the screen.

## SquachMesh and squads

SquachMesh lets SquachWatches see each other. When two meet, the other board's Squachy walks onto your screen for a visit. With a squad, you can also send messages.

It's opt-in and has two switches under **Settings > SQUAD**:

- **DETECT** only listens for other boards. It sends nothing.
- **TRANSMIT** broadcasts your Squachy. Before it turns on, a warning screen explains exactly what goes out: an advert every 1.5 seconds with a Bluetooth address that never changes, plus your Squachy's name and outfit. Anyone with a scanner can log that address with a time and place, and because it never changes, those sightings join up. That's the same trick this device warns you about, so think about it.

**A squad** is a group of boards that share a five-word phrase. On the PHRASE screen, ROLL makes a new one; read it to a friend and they ENTER the same five words. Or skip the reading: **ADD TO SQUAD** (the ADD button on the SQUAD screen) adds a board that's right next to you, and both screens show four digits to compare so nobody in the middle can sneak in. With **SHOW PHRASE** off, the phrase is never shown, and the squad only grows in person.

A squad gets you:

- **Messages**: ready-made lines or up to 48 typed characters. SEND on the SQUAD screen opens the message screen, and you'll see READ when they open it.
- **HEADS-UP**: when your board catches something serious (Flock, Axon, a skimmer, Raven, a plate reader, a deauth flood, an evil twin or a hacking tool, never trackers), your squad gets an eight-second banner. On by default; HEADS-UP in the SquachMesh menu turns it off.
- **Update nudges**: a board that hears a squad member running a newer version tells you who. **UPDATE SQUAD** updates every squad board in range at once (each one gets a countdown with NOW and SKIP, and can optionally borrow your WiFi). A board only accepts this with **REMOTE UPDATE** on, in Settings > SECURITY. It's on by default.

**What's encrypted:** messages, read receipts, heads-ups, squad hellos and update nudges (including a shared WiFi password) are sealed with AES-128-CCM, using a key stretched from your phrase. **What isn't:** the advert itself (the fixed address, name and outfit), and the fact that you sent something and when. Anyone with your five words can read your squad's messages, so share them like a house key.

## Touch is off, the screen is white, the colours are wrong

**Taps land in the wrong place.** Go to **Settings > SYSTEM > CALIBRATE TOUCH** and tap and hold each of the five targets for about a second. That's the same calibration you get at first boot (since v1.17.0), where **SKIP** keeps the old one if it was fine. One calibration covers all four rotations.

**Calibrated it into oblivion?** Restart the board and hold your finger anywhere on the screen while it says "Hold anywhere now to reset touch calibration...". No aiming needed.

**Taps sometimes don't count?** A tap in the menus has to be short. A touch held for more than about half a second without moving is ignored, so a slow thumb is not a tap.

**Rotation:** the icon in the top-right corner turns the screen. **ROTATION LOCK** under Settings > SCREEN hides it. The Settings icon is top-left.

**Solid white screen after flashing a 2.8"?** It's not broken. Flash again with the 80 MHz box unticked. Still white? Your board has the other display driver, so pick the other 2.8" option (ILI9341 instead of ST7789, or the other way round).

**Colours wrong (blue where red should be, or everything looks like a negative)?** **Settings > SCREEN > CHECK COLORS** puts red, green and blue on screen with two buttons, INVERT and ORDER; tap until they match. The same two are next to it as **INVERT COLORS** and **COLOR ORDER**. The check also runs once on first boot.

## GPS and LoRa

**GPS** comes on the **T-Watch S3 Plus**, the **T-Deck Plus** and the **Marauder V8**. The **Cardputer ADV** takes a Grove GPS (see [SMALL-BOARDS.md](SMALL-BOARDS.md)). The 2.8" and 3.5" CYDs find a GPS module by themselves when its TX is wired to GPIO 35 (wiring in [PINOUT.md](PINOUT.md#gps-module-on-a-cyd)). The Freenove ESP32-S3 2.8" takes one with its own GPS build, which you build yourself. Every one of them sets its clock from the GPS once it has a fix.

**The pin at the top of the home screen** is the GPS. Amber and hopping, it is still looking, and the number is how many satellites it can hear. Green and standing still, it knows where you are, and the number is how many satellites it is using. Go outside or to a window if it stays amber. No pin means no GPS is talking.

**WARDRIVE** turns the GPS and the log on together: every WiFi network and Bluetooth device it hears, with position, logged only while it has a fresh fix. On the watch it is in WATCH SETTINGS, and the log lives in the watch's own flash: up to 125,000 sightings across restarts, saved as a file by **DOWNLOAD WIGLE FILE** on the web flasher (desktop Chrome or Edge), ready for [wigle.net](https://wigle.net/uploads). The log stays on the watch until you clear it, and a duress wipe takes it with everything else. The T-Deck Plus and the Wio Tracker L2 Pro do the same from Settings: their log lives in their own flash too, up to 64,000 sightings, no card needed, and **DOWNLOAD WIGLE FILE** saves it the same way. (Before this, they wrote to the SD card; files already there stay on the card.) On the other boards WARDRIVE is in Settings and writes a WiGLE file straight to the SD card (`/wigle-YYYYMMDD-HHMM.csv`), so those need a card in. Wardriving was marked not road-tested when it shipped in v1.25.0, so treat it as new.

**Uploading to WiGLE.** WARDRIVE opens a page with the GPS, this drive's counts and the file. Every board can upload through the web flasher's **UPLOAD TO WIGLE**, which sends the files straight from your browser to WiGLE with your API name and token. The T-Deck Plus, T-Watch S3 Plus and Freenove S3 GPS builds can also do it themselves: **SEND KEY TO MY BOARD** gives them the key over the cable, then **UPLOAD NOW** sends what is new over your saved WiFi, and **AUTO UPLOAD** does it on the charger. The CYDs and the Cardputer have no room for the HTTPS it needs.

**SEEN AT.** Anything the LOG kept with a GPS position shows it: tap the device in the LOG to open its card, tap INFO, and it starts with SEEN AT and where.

**LoRa** is on the T-Watch S3, the S3 Plus, the T-Deck Plus and the Wio Tracker L2 Pro. It decodes the public channels of Meshtastic and MeshCore, using the EU 868, US 915 or AU 915 band depending on your time zone. **LORA** (WATCH SETTINGS on the watch, Settings > TOOLS on the other two) picks BOTH, MESHTASTIC, MESHCORE, LORAWAN (alerts for LoRaWAN networks in range, no mesh chats) or OFF, and **LORA CHATS** shows what was said, one tab per network. The watches only listen. The T-Deck and the L2 Pro can also send, once you turn on LORA TX; that and the rest of their LoRa page are in [LORA.md](LORA.md#on-the-lilygo-t-deck-plus).

## What's with the Sasquach on the screen?

That's Squachy. The detection is the *why*, Squachy is the *fun*. He reacts to what the board catches, cracks jokes when nothing's happening, grows through stages as your lifetime catch count climbs (his fur changes at 25, 100 and 500 catches, and at 500 he is a Legend with a flame aura), and earns outfits and pets along the way. Some of those you earn by catching things; some are hidden, and I'm not telling you where. Tap him. He likes that.

**Why is it snowing?** It's December. From the 1st to the 26th he gets snow, string lights and a Santa hat over whatever he's wearing. The first time it comes on, a card offers to turn it off; it's also **SEASONAL** under **Settings > SCREEN**. It goes by the board's clock, which the web flasher sets after every install.

Under **Settings > TROPHIES**: the SQUACHY-DEX (a card per detection type with your record), BINGO, the field journal and Squachy's diary.

**Can it do more than find gadgets?** Yes. **MODE** on the main screen, then **RADIO TOOLS**: **HUMAN SENSING** feels people move with nothing but WiFi, and **SPECTRUM** shows the radio waves around you. Each needs the whole radio, so alerts pause while one is open; both say so and ask first. MODE also has NEWSROOM (his TV show), the desk clock and SERIOUS MODE.

**The buttons are too small, or the screen reads my taps badly.** **Settings > SYSTEM > BIGGER BUTTONS** shows half as many at twice the size. SCAN, LOG and MODE light up under your finger and go when you lift it, so if the wrong one lights, slide over to the right one. A press in the gap between two buttons, or below them, counts for the nearest. If taps land in the wrong place, see [touch is off](#touch-is-off-the-screen-is-white-the-colours-are-wrong).

**Can I change how the buttons look?** Yes: **Settings > SCREEN > BUTTON STYLE** has six, and CLASSIC is the plain outlines from before.

**The words go by too fast.** **Settings > SCREEN > TEXT SIZE > TEXT SPEED**: SLOW keeps everything up half as long again, SLOWER twice as long. It covers his bubbles, the pets, pop-up notes, alert cards and the NEWSROOM. The remote's SPEED button still works on top of it.

**Why did my CYD get quicker a minute after I installed it?** The classic boards can read their memory chip twice as fast, but not every chip on every board can keep up. So yours checks: about twenty seconds after it starts, it quietly reads its whole program at both speeds and compares. If every piece matches, it switches over and stays that way. If anything doesn't, it stays at the normal speed. It always starts at the normal speed, so a board can't get stuck. Type `FASTMEM` on the serial console to see what yours decided, or `FASTMEM OFF` to turn it off.

**Don't want him?** Use **TERMINAL MODE**: the **MODE** button on the main screen, then **TERMINAL**. On the StickS3 it's **Settings > BEHAVIOR > TERMINAL MODE**. It used to be called BORING MODE. It swaps him for a dashboard built for the tool itself: a LOG you can sort by time, kind, device or signal, an AIR graph, COUNTS by kind and the LATEST catch, with WATCH, HUNT, INFO and IGNORE a tap away. Detection is exactly the same, and it stays that way through restarts. MODE and then SQUACHY brings him back.

## What's NEWSROOM?

The first stop on **MODE**, straight from the main screen: the detection log as a late-night newscast. Every device in the room is a guest on the monitor, a serious catch is BREAKING NEWS, there are field reports, the signal weather, commercials, viewer mail from your squad and a band, and every third episode the cast goes to the movies. Detection is exactly the same as on any other screen. The [README](../README.md#newsroom) has the full tour.

**It keeps interrupting with BREAKING NEWS.** It shouldn't, much: BREAKING only runs the first time the show sees a device, and again if a tracker starts following you. When it does, tap **YAH, I KNOW** in the ticker to snooze that device for an hour. Three or more at once share one ROUNDUP card.

**It's 3 AM and the news turned into something weird.** That's **[sw] squachwatch**, the late-night block: white words on black, a call-in hour, a cooking show that sets itself on fire, infomercials for nothing. It runs 3 to 6 AM, and with no clock set, for twenty minutes about every two hours. **NEXT** goes back to the news, and the faint **[sw]** in the remote's bottom-left corner turns it on or off whenever you like.

**Someone keeps hijacking the show.** That's the WE INTERRUPT THIS PROGRAM bit, about once an hour: one of the cast up close for a few seconds, then the show carries on. Tap to send it away early. It never cuts into movie night, BREAKING NEWS or [sw].

**What's playing on movie night?** Every third episode, one of twenty-seven little features, picked to match what your board heard, with the cast heckling from the back row. Twelve are parodies (Pulp Firmware, The Mactrix, The Boonies, Back to the Factory and friends). They're built in and need no SD card; **SWT3K** on the remote plays nothing else. (The parodies came after v1.56.0.)

**How do I skip something?** Tap any empty spot for the remote and press **NEXT**, or turn a segment off for good with the remote's segment keys. On the T-Deck, roll the trackball right.

**Can I turn off the VHS look?** Yes: the remote's **SHOWS** page, **VHS LOOK**. Off is a clean picture with no scanlines, color slip, wobble or glitches, and it stays off until you turn it back on. (After v1.56.0.)

**How do I get back to the normal screen?** Hold anywhere for a second and a half. The **MODE** chip on the show steps on to TERMINAL MODE instead, then the desk, then Squachy.

**Where do the real headlines come from?** Nowhere, until you turn on **NEWS FEED** in Settings > WIFI. Then, once per boot, the board asks news.squachwatch.com for about a dozen headlines (CISA, EFF, Hacker News, OWASP releases), cleaned up and with politics filtered out. See [Does it transmit anything?](#does-it-transmit-anything) for exactly what that request carries.

**Why isn't it on my board?** On the StickS3 it's Settings > BEHAVIOR > NEWSROOM, since its MODE button is the keychain mode. A classic CYD still on the old two-slot layout needs its [MOVE + UPDATE](#how-do-i-update-it) first.

## Movies and games from an SD card?

Yes, on boards with NEWSROOM and a microSD slot: that's **SquachWatch Theater**, part of NEWSROOM since v1.56.0. Download a movie pack (the flasher's MOVIE PACK button under your board, or the zips on the [v1.55.2 release page](https://github.com/skizzophrenic/SquachWatch-CYD/releases/tag/v1.55.2)), unzip it so the `theater` folder sits at the top of a FAT32 card, put the card in and restart. Tap the show for the remote: **MOVIES** and **GAMES** list what's on the card, **SWT3K** is the show's own movie night and needs no card.

**Which pack?** The regular pack is for the classic ESP32 boards (the CYDs and friends); the HD pack is for the S3 boards (Freenove S3, T-Deck Plus, MeowKit, Wio Tracker) and the Tab5. The flasher only shows the one your board plays. The S3 boards can play the regular pack too, it just looks softer.

**What's in it?** Five short films with the back row heckling all the way through (Tears of Steel is (CC) Blender Foundation, mango.blender.org), five games where you pick what happens next (THE THING IN THE PINES is the long one: a campfire horror with nine endings), and bumpers for between the shows. You don't need all of it; delete what you don't want, and keep each film's files together (`.sqr`, `.wav`, `.cap`, `.txt`, and `.sqg` for a game).

**Is there sound?** On the S3 boards with a speaker (Freenove S3, T-Deck Plus, MeowKit, Wio Tracker), if the film has a `.wav` beside it: Tears of Steel in the HD pack does, the others are silent. **SOUND** on the remote turns it on and off. The classic CYDs and the Tab5 play films without sound.

**It says NO SD CARD or the list is empty.** On a 2.8" CYD coming from v1.56.0 or older, pull the USB cable for five seconds first: the old versions could hang a good card, and only cutting the power wakes it up. Cards over 32 GB come formatted exFAT, which the board can't read: format it FAT32 with a tool like Rufus (that erases the card). The `theater` folder belongs at the top of the card. If unzipping put it inside another folder, the board looks one folder down too (the release after v1.56.0); before that, move it up yourself. No NEWSROOM at all on a classic CYD? It's still on the old layout: run MOVE + UPDATE from Settings, one time.

**Can I make my own?** Yes: `tools/theater/` has the scripts that turn a video into a reel, its audio into a soundtrack, and a story into a game. The web emulator has no card, so test on the board. **Stuck in a game?** Tap **TV** on the strip at the bottom for the remote, then NEWSROOM.

## What's the FIELD GUIDE?

A book on the SD card for when you're in a jam (**BETA**, new in v2.0). Lost, no power, a pan on fire, a flat tire, a tornado warning, a tracker in your bag, no internet, a board that won't flash. It asks a short question, you tap yes or no, and it gives you the next thing to do. It also ties knots for you, finds north from the sun, converts units, reads resistors, shows what's inside an AirTag and a doorbell, and holds up big phrases in twelve languages for when nobody around you speaks yours. None of it needs WiFi or a phone.

**Which boards?** The 2.8" CYD (ESP32-2432S028R), in all four of its builds, and the Seeed Wio Tracker L2 Pro. Others after v2.0.

**How do I get it?** Download `field_guide.sqb` (13 MB) with the flasher's FIELD GUIDE button or from the [v2.0.0 release page](https://github.com/skizzophrenic/SquachWatch-CYD/releases/tag/v2.0.0). Copy that one file to the top of a FAT32 card, or into the `theater` folder if the movies are on there. Don't rename it. Put the card in and restart. Then it's **MODE > FIELD GUIDE**.

**I don't see the button.** It only shows up when the board finds the file, so check the card first. Cards over 32 GB come formatted exFAT, which the board can't read: format it FAT32 (that erases the card). Cheap no-name cards and the ones given away at conferences fail a lot, so try another one.

**Whose advice is it?** Not ours. Every page names who it came from (the National Weather Service, the CDC, the National Park Service, the U.S. Army's survival book and so on), and **WHO SAYS SO?** tells you where to read the original. We put it into short words that fit the screen. They didn't write those words or approve them. A few pages are plain know-how and say so.

**Can I trust the phrases?** Most are word for word from Wikivoyage and Wiktionary, and we made the rest politer. They've been checked with Google Translate, not by native speakers. If you speak one of the twelve and something's off, please [open an issue](https://github.com/skizzophrenic/SquachWatch-CYD/issues).

**Is there first aid in it?** No. For that, call for help, and take a real class when you have a free Saturday.

**Will alerts still come through?** Yes. An alert opens over the page, and closing it puts you back where you were.

## Is this legal?

Listening to radio that devices are already broadcasting into public air is not hacking into anything. It doesn't break into networks or decrypt anyone's traffic. As covered [above](#does-it-transmit-anything), it does send a few things of its own, the same kind of thing any phone does when it looks for Bluetooth devices or joins WiFi.

That said, I'm a hairy cryptid mascot, not a lawyer. Know your local laws, use your brain, don't do anything stupid.

## Bugs, contributing and the license

**Something's broken?** [Open an issue](https://github.com/skizzophrenic/SquachWatch-CYD/issues). Tell me the board, the version (it's on the UPDATE FIRMWARE screen), what you expected, and what actually happened. A photo helps. If it crashed, type `CRASH` in a serial window for the lines to copy into the report; the crash card on the next boot and **Settings > SYSTEM > DIAGNOSTICS** have the details (DIAGNOSTICS shows the board and build, uptime, memory, the last reset and crash, the touch calibration, frame times, how many Bluetooth devices it has seen, the log, the clock, GPS and wardriving, and SquachMesh traffic), and a serial log is gold (the speed for your board is the `monitor_speed` in [platformio.ini](../platformio.ini)). Your board not on the flasher? Same place.

**Want to contribute?** PRs welcome, especially new detection signatures with real sources behind them. See [DETECTIONS.md](DETECTIONS.md) for the format. I take provenance seriously: I don't want to flag your neighbour's baby monitor as a Flock camera because someone guessed at a prefix. Several boards on the list above came from contributors, too.

**License:** SquachWatch is **GPL-3.0** (see [LICENSE](../LICENSE)). Fork it, break it, make it weirder. If you ship a changed version, share your source under the same license.

**Any relation to talkingsasquach.com?** Yes. That's me, the actual channel. This device and the whole SquachWare vaporwave look belong to that brand. More about the project is in the [README](../README.md).

---

Stay squachy out there.
