# Case: Freenove ESP32-S3 Display 2.8" (FNK0104A / FNK0104B)

A two-part, **press-fit** printed case (tub + separate lid) for the
[`freenove-s3` build](../../docs/PINOUT.md). It needs no screws or other
hardware. Outside size is 91.6 × 55 × 39.4 mm with the GPS layout (the default), or 91.6 × 55 × 24 mm without it (`gps = false`).

| File | What |
|---|---|
| `squachwatch_freenove_s3_28_case.scad` | Parametric source (OpenSCAD 2021+) |
| `squachwatch_freenove_s3_28_print_plate.stl` | Tub and lid side by side as separate pieces, ready to slice |
| `squachwatch_freenove_s3_28_back.stl` | Just the tub. Print floor-down, no supports |
| `squachwatch_freenove_s3_28_lid.stl` | Just the lid (front frame). Print face-down, no supports |

![assembly, with the power switch below the USB-C](preview_assembly.png)

![inside: speaker and GPS board on the floor, battery across them, GPS antenna standing at the right end, switch under the USB-C](preview_inside.png)

![back, with SQUACHWATCH and the paperclip holes](preview_bottom.png)

The dimensions come from the board's outline drawing, figure 5.1 in
`Datasheet/ES3C28P_ES2N28P_Specification_V1.0.pdf` in
[Freenove's repo](https://github.com/Freenove/Freenove_ESP32_S3_Display). The drawing gives:

- the PCB at 86 × 50 mm, with Ø3.2 holes on a 78 × 42 mm pattern
- the stack above the PCB: glue, LCD, glue and touch glass add up to 4.3 mm
- the parts on the back at up to 4.7 mm tall
- the connector positions

## What it has

- **Press-fit, no screws.** Printed pins on the tub's four posts drop into the board's corner holes. The lid's skirt slides over a step at the top of the tub and crush ribs inside it grip, while four bosses under the lid press the board's ends down onto the posts. A pry notch on the plain right end lets you get the lid off again without damage.
- **Buttons:** RESET and BOOT sit either side of the USB-C (RESET on the right, BOOT on the left, looking at the USB end with the screen up). They face the back of the board, about 13 mm above the floor, so each gets a labelled **paperclip hole** in the floor. A guide tube inside steers the clip onto the switch. BOOT is GPIO0, the firmware's button.
- **SQUACHWATCH** is engraved on the back beside the speaker grille (`logo`; set it to `""` to leave it off).
- **Openings:** USB-C on the left end; I2C and IO on the bottom edge; UART and the TF slot (with a finger scoop) on the top edge.
- **Mic:** a hole in the lid over the front-facing mic.
- **Speaker:** a pocket and grille for the 40.35 × 28.3 × 9.89 mm speaker, turned across the case at the USB-C end so the rest of the floor stays free (`spk_across`). Change `spk_l`, `spk_w`, `spk_d` and `spk_center` if yours is different. The speaker plugs into the PH1.25 SPEAKER header.
- **GPS and battery** (`gps`, on by default): the tub is deeper, with the battery on a second layer.
  - **Antenna:** the 25 × 25 × 8.4 mm GPS patch antenna stands on edge against the inside of the plain right end wall, **face out**. Two guides and a low lip keep it upright; a dab of hot glue on each guide holds it. Keep foam tape off its face, since the battery sits only 0.5 mm behind it. Lying screen-up it sees half the sky through that end, and all of it when the right end points up. That's better than face-down on the floor, which only sees the table. `ant_mount = "floor"` puts it back on the floor (case 36.8 mm).
  - **GPS board:** the 35.6 × 26.2 × 3.6 mm board lies on the floor beside the speaker.
  - **Battery:** the 66.1 × 36.4 × 10 mm LiPo lies flat across the speaker and GPS board, just under the display board, butted against the antenna. It plugs into the MX1.25 BAT header; check the polarity against Freenove's diagram.
  - Sizes and positions are in the `[GPS and battery]` section.
- **Battery, without GPS** (`gps = false`): room beside the speaker for a LiPo of about 40 × 45 × 10 mm.
- **Power switch** (`power_switch`): a slide switch in the USB-C end, centred under the USB-C and just above the speaker, with "PWR" between the two (`sw_end = "right"` moves it to the plain end, but not with the antenna there). Its lever comes out through a slot in a shallow recess. Choose the switch with `power_switch`:
  - `"SS12F15"` (the default) is the version with a mounting plate and two ears (plate 19.59 × 4.6 × 0.5 mm, body 10 × 5.67 mm, 3 × 3 mm lever standing 5 mm proud). The plate sits flat on the inside of the end wall, with its two holes over printed pegs. To fix it, put a dab of glue or melt the peg tips over with a soldering iron. The lever stands about 2.8 mm past the case. **Measure the hole spacing first**: `f_hole_pitch` (14.0) and `f_hole_d` (2.4) were scaled from a product photo. The body and solder lugs stand about 9 mm in from the wall, which leaves about 3 mm between the lugs and the battery: solder the wires on and bend them up or down, not straight back.
  - `"SS12D00"` is the plain-body version (8.6 × 3.6 × 3.5 mm). It drops into a holder built up from the floor. Get the 4 mm lever (G4), because the G3's lever barely clears the case.
  - `"none"` leaves the switch out.

  Wire the switch into the battery's **red** lead: battery + to the middle lug, and one outer lug to the + of the BAT plug. With the switch off, USB still powers the board but **the battery doesn't charge**.

## Before printing

- `btn_h`: the height of the RESET/BOOT switches off the PCB back, actuator included. I used 2.0 mm. The guide tubes stop 0.6 mm short of the switch, so if a tube touches it, raise this. Only the tub changes.
- **Depth with GPS:** the floor-to-board gap (30.25 mm) is set by the standing antenna: 25.25 + 0.3, plus `ant_over` (4.7 mm), the room kept above it for parts on the board's back. If the right end of your board's back has nothing tall on it, set `ant_over` to 0.5 and the case gets about 4 mm thinner. `back_parts` (4.7) is the tallest part on the PCB back. `back_clear` (15 mm, the 10 mm speaker plus 4.7) is used instead when `gps = false`; with no speaker or battery, about 6 is enough. `io_ports`, `sd_slot`, `mic_hole` and `speaker` each turn their feature off.
- **Lid fit:** `rib_interf` (0.2 mm) is how hard the crush ribs grip. Raise it if the lid is loose, lower it if it won't go on. Only the lid changes.

## Build

```bash
openscad -o squachwatch_freenove_s3_28_print_plate.stl squachwatch_freenove_s3_28_case.scad
openscad -D 'part="back"'  -o squachwatch_freenove_s3_28_back.stl squachwatch_freenove_s3_28_case.scad
openscad -D 'part="bezel"' -o squachwatch_freenove_s3_28_lid.stl  squachwatch_freenove_s3_28_case.scad
```

The default part, `print`, renders the tub and the lid as two separate bodies, so OpenSCAD's F6 then Export STL gives you a ready plate. `part="assembly"` shows everything exploded with a mock board, and `part="inside"` shows the tub with its front wall cut away and the parts in place. Both are for looking, not printing.

## Assembly

1. Put the speaker face-down in its pocket. Stand the GPS antenna face-out between the guides at the right end,, face flat on the wall, and glue it to the guides. Stick the GPS board on the floor beside the speaker. Fit the switch on its pegs at the USB-C end and wire it. Then lay the battery across the speaker and GPS board, with foam tape under it. Plug everything in. Without GPS, the battery goes on the floor beside the speaker.
2. Lower the board in, screen up, so the four pins drop into its corner holes.
3. Press the lid straight down until it sits flush. To open it, put a fingernail or a flat tool in the pry notch and lift.

Print in PLA or PETG, with 0.2 mm layers and 3 walls.
