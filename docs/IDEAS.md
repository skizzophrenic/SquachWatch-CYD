# Ideas

Things worth building. A few have shipped since they were written down; those
are marked with the version they shipped in and kept here for the record.
Each one carries what it would
cost, because on this board that is the deciding factor: there is about 310 KB
of firmware space and only about 52 KB of working memory free (both after
v1.12.0 gave back 108 KB and 6 KB), and the screen already takes 50 ms a frame.

Nothing here is a commitment. Cross one off or add one whenever.

## HUNT, scored

The HUNT screen already shows a live signal-strength gauge for one device.
Turn a hunt into a round: the clock starts when you pick a target, and stops
when you get within a set strength. It keeps your best time per type.

**Cost:** tiny, since the screen exists. A timer, one best-time table, and an
end-of-round card. Maybe 2 KB.

**Payoff:** it is the closest thing here to a real-world game, and it makes a
good clip — walking around while the bar climbs.

## Smaller ones

- **Detection streaks.** Days in a row with at least one detection, and the
  longest run ever. Almost free.
- **A day chart.** Detections per hour for the last month, drawn on the desk.
  Needs the black box, then it is tiny.
- **Devices seen before.** "This tag has been near you on four different
  days." The genuinely useful one, and the one to be careful with: many
  trackers change their address, so it has to be tested before it is claimed.
  *Partly shipped in v1.19.0 as the regulars: a device seen on three
  different days gets a name on its LOG row.*

## Faster frames on the ESP32-S3 boards

The overlapped frame push (`frame_push.h`, v1.15.0) is off on both S3 boards:
it drives the ESP32's SPI registers directly, and the S3 lays them out
differently -- the watch's first frame through it came out white. They use the
library's plain `pushSprite()` instead. On the Freenove S3 2.8" that is 40 ms a
frame on the wire at 40 MHz against about 31 ms of actual bytes, the rest spent
converting a line while the bus waits: 14-17 fps on the main screen. Porting
the push to the S3's registers is worth roughly 5-8 fps there, and the watch
gets it too. The clock is not the way: 80 MHz garbles that panel.

## Rules of thumb for anything here

- **Working memory, not firmware space, is the limit.** Anything that needs a
  second screen buffer is not cheap.
- **Nothing may stop detection.** The radios keep running, or the board
  stops being what it is.
