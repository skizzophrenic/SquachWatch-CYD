// SquachWatch case for the Freenove ESP32-S3 Display 2.8" (FNK0104A/B)
//
// Two printed parts, press-fit, no screws:
//   back  - tub; printed pins on its four posts drop into the board's 3.2 mm
//           holes. Prints floor-down
//   lid   - front frame; crush ribs inside its skirt grip the tub's top step,
//           and four bosses press the board's ends down onto the posts
//
// RESET and BOOT sit either side of the USB-C, facing the back of the board,
// ~10 mm above the floor. Each gets a paperclip hole in the floor with a guide
// tube that steers the clip onto the switch.
//
// Optional power switch in the USB-C end, under the USB-C and above the
// speaker (or in the plain right end), wired into the battery's red lead; its
// lever comes out through a slot in a shallow recess. SS12F15 (eared plate):
// the plate sits flat on the inside of the wall, its two holes over printed
// pegs. SS12D00 (plain body): drops into a holder built up from the floor.
//
// GPS build: the patch antenna lies face-up in a pod (the antenna bulge) on the
// plain right end, under the lid, with the old end wall as a divider between it
// and the board, so the screen and radio aren't over it. The GPS board lies on
// the floor at the right end, and the battery lies on top of it and the speaker.
//
// Numbers are from the board's outline drawing (LCDWIKI ES3C28P spec, fig 5.1,
// in Freenove's repo under Datasheet/ES3C28P_ES2N28P_Specification_V1.0.pdf).
//
// Coordinates: looking at the screen, USB-C end on the left, the edge with the
// SPEAKER / I2C / IO connectors at the bottom. Origin = PCB bottom-left corner.
//
// The default part, "print", lays the tub and the lid side by side as two
// separate bodies, ready to slice. Or render one part:
//   openscad -D 'part="back"' -o squachwatch_freenove_s3_28_back.stl squachwatch_freenove_s3_28_case.scad

part = "print"; // [print, back, bezel, assembly, inside]

/* [Measure these on your board] */
// GPS build: deeper case, with the battery on a second layer (see [GPS and battery])
gps = true;
// Floor top -> PCB back, no GPS. Speaker (10) + tallest part on the PCB back (4.7)
back_clear = 15;
// tallest part on the PCB back
back_parts = 4.7;
// room kept over the standing GPS antenna for parts on the PCB back at the
// right end. If that end of the board's back is bare, 0.5 makes the case 4 mm thinner
ant_over = 4.7;
// RESET/BOOT switch height off the PCB back, actuator included
btn_h = 2.0;

/* [Fit] */
fit = 0.3;          // side gap (the glass is as wide as the PCB)
end_fit = 0.6;      // end gap (USB-C pokes out ~0.3)
bezel_fit = 0.15;   // gap between lid skirt and tub step
rib_interf = 0.2;   // crush-rib bite into the tub step (raise if loose)
pin_d = 3.0;        // locating pins into the 3.2 mm holes
pin_h = 1.3;
wall = 2.2;
floor_t = 2.0;

/* [Bezel] */
bezel_t = 1.2;
skirt_h = 3;
skirt_t = 1.0;
window_margin = 0.25; // beyond the visible window, each side

/* [Openings] */
io_ports = true;    // I2C, IO and UART connectors
sd_slot = true;
sd_slot_w = 19;     // TF slot opening width (the card is 11)
mic_hole = true;
speaker = true;     // pocket + grille

/* [Power switch] */
power_switch = "SS12F15"; // [none, SS12F15, SS12D00]
sw_fit = 0.25;
sw_recess = 1.0;    // outside recess round the slot; thins the wall the lever reaches through
sw_end = "usb";     // [usb, right]
sw_y = 25;          // centred on the end
sw_label = "PWR";   // engraved below the switch (above it clips the USB-C recess); "" for none

/* [SS12F15: from the Vimex SS-12F15 datasheet] */
f_plate_l = 19.6;   // mounting plate, ears included
f_plate_h = 4.6;
f_plate_t = 0.5;    // 0.45 on the datasheet
f_hole_pitch = 15.0; // hole centre to centre
f_hole_d = 2.2;      // pegs are 0.4 smaller
f_peg_proud = 0.8;   // peg left standing past the plate, to glue or melt over
f_body_l = 11.5;
f_body_w = 5.67;     // measured (5.5 on the datasheet)
f_body_d = 5.0;      // behind the plate, lugs not included
f_lever = 3.0;       // square
f_lever_h = 5.0;     // above the plate (measured; the knob length varies by order)
f_travel = 3.2;      // lever throw, end to end

/* [SS12D00] */
// body: length (slide direction), height, depth
sw_l = 8.6;
sw_h = 3.6;
sw_d = 3.5;
sw_lever_w = 2.0;   // lever size along the slide
sw_lever_t = 1.6;   // lever size across the slide
sw_travel = 2.0;    // lever throw, end to end
sw_pin_span = 5.1;  // outer pins, 2 x 2.54 pitch

/* [Lettering] */
logo = "SQUACHWATCH";   // engraved on the back; "" for none
logo_size = 4.6;
logo_len = 36;          // engraving length
logo_center = [61, 25]; // beside the speaker grille, over the battery space

/* [Speaker] */
spk_l = 40.35;   // measured; the frame adds 0.4 clearance each side
spk_w = 28.3;
spk_d = 9.89;
spk_across = true;       // long side across the case, leaving more battery room
spk_center = [23, 25];   // clear of the RESET/BOOT guide tubes and the posts
// speaker footprint along the case's x (length) and y (width)
spk_x = spk_across ? spk_w : spk_l;
spk_y = spk_across ? spk_l : spk_w;

/* [GPS and battery] */
// "pod": face-up in a bulge on the right end, beside the board rather than
// under it, behind a divider wall (sees the whole sky lying screen-up).
// "end": on edge against the right end wall inside the main case, face out
// (half the sky). "floor": face down on the floor with the GPS board on its
// back (sees out the back only)
ant_mount = "pod";  // [pod, end, floor]
pod_r = 4;          // pod's outside corner radius
pod_fillet = 3;     // fillet where the pod meets the case
pod_label = "GPS";  // engraved on the lid over the pod; "" for none
bat = [66.1, 36.38, 10.05];        // LiPo, flat on top of the floor layer
ant = [25.25, 25.25, 8.37];        // ceramic patch: width, height, thickness
gps_pcb = [26.18, 35.64, 3.59];    // GPS board (x, y, t)
// pod: u.FL socket centre on the GPS board (GY-GPS6MV2): in from the edge
// opposite the pin header, and in from the nearer long edge. Estimated from a photo
gps_sock = [3, 9];
ant_reach = 27;     // the antenna cable's longest stretch, socket to the middle of its back
// floor mount: antenna + board stacked beside the speaker
gps_center = [54, 25];

/* [Hidden] */
$fn = 48;
eps = 0.01;

// ---- board (outline drawing) ----
pcb_l = 86;  pcb_w = 50;  pcb_t = 1.6;  pcb_r = 3.5;
hole_d = 3.2;
holes = [[4, 4], [82, 4], [4, 46], [82, 46]];      // 78 x 42
// glass stack above the PCB: glue 0.5 + LCD 2.3 + glue 0.5 + touch 1.0
stack = 4.3;
glass_x0 = 8.58;  glass_l = 69.2;                   // 8.22 from the right end
va_x0 = pcb_l - 10.96 - 58.05;  va_l = 58.05;       // visible window
va_y0 = 3.2;  va_w = 43.6;

// edge features (from the drawing's back view, mirrored top-to-bottom)
usb_y = 25;
btns = [[3.26, 13.44], [3.26, 36.57]];             // RESET, BOOT
i2c_x = 49.9;   io_x = 67.75;                        // bottom edge (y = 0)
uart_x = 35.0;  sd_x = 50.97;                        // top edge (y = 50)
mic = [82, 10];

// ---- derived ----
cav_x0 = -end_fit;  cav_y0 = -fit;
cav_l = pcb_l + 2 * end_fit;  cav_w = pcb_w + 2 * fit;
cav_y1 = cav_y0 + cav_w;
out_x0 = cav_x0 - wall;  out_y0 = cav_y0 - wall;
out_l = cav_l + 2 * wall; out_w = cav_w + 2 * wall;
out_y1 = out_y0 + out_w;

ant_end = gps && ant_mount == "end";
ant_pod = gps && ant_mount == "pod";
// floor layer under the battery: speaker, GPS board (and the antenna, floor-mounted)
low_layer = max(speaker ? spk_d : 0, gps_pcb[2] + (gps && ant_mount == "floor" ? ant[2] : 0));
z_bat = floor_t + low_layer + 0.5;              // battery underside
gps_clear = max(low_layer + 0.5 + bat[2] + 0.5 + back_parts,
                ant_end ? ant[0] + 0.3 + ant_over : 0);
z_pcb_bot = floor_t + (gps ? gps_clear : back_clear);
// right end: antenna face on the wall's inside, guides either side of it
ant_x0 = pcb_l + end_fit - ant[2] - 0.3;       // antenna's back face
ant_guide_h = low_layer;   // the battery overhangs the guides
// battery: up against the antenna (end mount) or the right-hand posts (pod),
// clear of the switch lugs at the USB end; or centred under the board
bat_center = [ant_end ? ant_x0 - 0.5 - bat[0] / 2
            : ant_pod ? holes[1][0] - 3.25 - 0.5 - bat[0] / 2 : 43.5, 25];
// pod: board lengthwise against the divider, between the right-hand posts,
// with its antenna socket next to the cable slot
gps_pcb_center = ant_end ? [57.5, 25]
               : ant_pod ? [pcb_l + end_fit - 0.5 - gps_pcb[1] / 2, 25] : gps_center;
gps_pcb_size = ant_pod ? [gps_pcb[1], gps_pcb[0], gps_pcb[2]] : gps_pcb;
// GPS board underside. Pod: lifted on corner posts to just under the battery,
// so the antenna's short cable reaches up to the pod
gps_z0 = floor_t + (ant_mount == "floor" ? ant[2] : ant_pod ? low_layer - gps_pcb[2] : 0);
z_pcb_top = z_pcb_bot + pcb_t;
z_glass = z_pcb_top + stack;
tub_h = z_glass;
step = skirt_t + bezel_fit;

// antenna pod past the right end wall, which becomes the divider. Square
// cavity; the antenna rests face-up on a ledge round it, 0.3 under the lid
pod_in = ant[0] + 0.8;
pod_x0 = pcb_l + end_fit + wall;          // cavity, past the divider
pod_x1 = pod_x0 + pod_in;
pod_ow = pod_in + 2 * wall;
ant_z = z_glass - 0.3 - ant[2];           // antenna underside
pod_ledge = 1.6;                          // 1.2 under the antenna's edge
slot_w = 10;                              // cable slot through the divider; wide, as the socket is off-centre
// antenna cable: from the u.FL plug (~2.2 above the board's underside) to the
// middle of the antenna's back, in a straight line
gps_sock_pos = [pcb_l + end_fit - 0.5 - gps_sock[0], 25 - gps_pcb[0] / 2 + gps_sock[1], gps_z0 + 2.2];
ant_cable = norm([pod_x0 + 0.4 + ant[0] / 2, 25, ant_z] - gps_sock_pos);

z_usb = z_pcb_bot - 1.6;
z_io = z_pcb_bot - 1.6;
z_sd = z_pcb_bot - 1.0;

// paperclip guide: hole through the floor, tube up to just under the switch
clip_d = 1.6;                         // a standard paperclip is ~1 mm
tube_d = 4.2;
tube_top = z_pcb_bot - btn_h - 0.6;
funnel_d = 4.0;                       // countersink on the outside

// power switch, drawn at the right end (lever out through the end wall, pins
// pointing inwards) and mirrored to the USB-C end by sw_place()
sw_x_in = cav_x0 + cav_l;             // inside face of the right end wall
sw_x_out = sw_x_in + wall;
sw_f = power_switch == "SS12F15";
sw_on = sw_f || power_switch == "SS12D00";
sw_usb = sw_end == "usb";
// at the USB end it sits 1 mm above the speaker; at the right end, low
sw_base = floor_t + (sw_usb && speaker ? spk_d + 1.0 : (sw_f ? 1.0 : 1.5));
sw_z = sw_base + (sw_f ? f_body_w : sw_h) / 2;
sw_slot_w = sw_f ? f_lever + f_travel + 0.6 : sw_lever_w + sw_travel + 0.6;
sw_slot_h = sw_f ? f_lever + 0.6 : sw_lever_t + 0.6;
sw_pk_l = sw_l + 2 * sw_fit;          // pocket along y
sw_pk_d = sw_d + sw_fit;              // pocket along x
sw_blk_y = sw_pk_l + 2 * 1.4;
sw_blk_d = sw_pk_d + 1.2;
sw_blk_top = sw_z + sw_h / 2;

// right end of the outside (the pod's end, with the pod)
out_x1 = ant_pod ? pod_x1 + wall : out_x0 + out_l;

if (sw_on && !sw_usb && (ant_end || ant_pod))
    echo("WARNING: the power switch and the GPS antenna are both at the right end; set sw_end = usb");

echo(str("Case: ", out_x1 - out_x0, " x ", out_w, " x ", z_glass + bezel_t, " mm"));
if (ant_pod) {
    echo(str("GPS antenna cable: ", round(ant_cable * 10) / 10, " mm straight, socket to antenna; it stretches ", ant_reach));
    if (ant_cable > ant_reach - 2)
        echo("WARNING: the GPS antenna cable won't reach (or is too tight); get a longer u.FL pigtail");
}

module rr2d(w, h, r) offset(r = r) offset(delta = -r) square([w, h]);
module main2d(inset = 0)
    translate([out_x0 + inset, out_y0 + inset])
        rr2d(out_l - 2 * inset, out_w - 2 * inset, max(0.5, pcb_r + fit + wall - inset));
// case outline, with the pod filleted onto the right end
module outer2d(inset = 0)
    if (!ant_pod) main2d(inset);
    else offset(delta = -inset) offset(r = -pod_fillet) offset(delta = pod_fillet) union() {
        main2d();
        translate([pod_x0 - 8, 25 - pod_ow / 2]) rr2d(out_x1 - pod_x0 + 8, pod_ow, pod_r);
    }
module pod2d(inset = 0)
    translate([pod_x0 + inset, 25 - pod_in / 2 + inset]) rr2d(pod_in - 2 * inset, pod_in - 2 * inset, 1);
module cav2d() translate([cav_x0, cav_y0]) rr2d(cav_l, cav_w, pcb_r + fit);
module win2d(grow = 0) {
    m = window_margin + grow;
    translate([va_x0 - m, va_y0 - m]) square([va_l + 2 * m, va_w + 2 * m]);
}
module rbox(w, h, r) translate([-w / 2, -h / 2]) rr2d(w, h, min(r, h / 2 - 0.01));
// port through a wall: along x (left/right walls) or y (front/back walls)
module port_x(cy, cz, w, h, x0, x1, r = 1)
    translate([x0, cy, cz]) rotate([0, 90, 0]) rotate([0, 0, 90]) linear_extrude(x1 - x0) rbox(w, h, r);
module port_y(cx, cz, w, h, y0, y1, r = 1)
    translate([cx, y1, cz]) rotate([90, 0, 0]) linear_extrude(y1 - y0) rbox(w, h, r);

// ---------------- back ----------------
module back() {
    difference() {
        union() {
            difference() {
                union() {
                    linear_extrude(tub_h - skirt_h) outer2d();
                    linear_extrude(tub_h) outer2d(step);
                }
                translate([0, 0, floor_t]) linear_extrude(tub_h) cav2d();
                if (ant_pod) translate([0, 0, floor_t]) linear_extrude(tub_h) pod2d();
            }
            for (h = holes) translate([h[0], h[1], floor_t - eps]) {
                cylinder(d = 6.5, h = z_pcb_bot - floor_t + eps);
                // pin into the board's hole, chamfered tip
                translate([0, 0, z_pcb_bot - floor_t]) {
                    cylinder(d = pin_d, h = pin_h - 0.4);
                    translate([0, 0, pin_h - 0.4]) cylinder(d1 = pin_d, d2 = pin_d - 0.6, h = 0.4);
                }
            }
            for (b = btns) translate([b[0], b[1], floor_t - eps])
                cylinder(d = tube_d, h = tube_top - floor_t + eps);
            if (speaker) locator(spk_center, spk_x, spk_y);
            if (gps && ant_mount == "floor") locator(gps_center, ant[0], ant[1]);
            if (ant_pod) gps_cradle();
            if (ant_end) antenna_guides();
            if (ant_pod) antenna_ledge();
            if (sw_on) sw_place() switch_holder();
        }

        for (b = btns) translate([b[0], b[1], 0]) {
            translate([0, 0, -1]) cylinder(d = clip_d, h = tube_top + 2, $fn = 20);
            translate([0, 0, -eps]) cylinder(d1 = funnel_d, d2 = clip_d, h = (funnel_d - clip_d) / 2);
        }
        // labels next to the paperclip holes
        for (i = [0, 1]) translate([btns[i][0] + 6.5, btns[i][1], -eps])
            linear_extrude(0.5) mirror([1, 0]) rotate(90)
                text(["RST", "BOOT"][i], size = 2.6, halign = "center", valign = "center",
                     font = "Liberation Sans:style=Bold");

        // USB-C on the left end, with a shallow recess for the overmold
        port_x(usb_y, z_usb, 9.6, 3.8, out_x0 - 1, 0, 1.6);
        port_x(usb_y, z_usb - 0.2, 12.8, 6.8, out_x0 - 1, out_x0 + 1.2, 2.5);

        if (io_ports) {
            for (x = [i2c_x, io_x]) port_y(x, z_io, 8.0, 4.5, out_y0 - 1, cav_y0 + 1);
            port_y(uart_x, z_io, 8.0, 4.5, cav_y1 - 1, out_y1 + 1);
        }

        if (sd_slot) {
            // 19 mm, not 13: on the first print the card sat 2-3 mm off the
            // slot's centre (2026-10-17), and the drawing's position is a
            // scaled reading. 3 mm of slack each side, scoop to match.
            translate([sd_x - sd_slot_w / 2, cav_y1 - 1, z_sd - 1.5]) cube([sd_slot_w, wall + 2, 3]);
            // a shallow thumb recess around the slot, 1.7 deep, so a thumb
            // reaches the card's edge (as on the Waveshare case, 2026-10-19)
            translate([sd_x, out_y1 + 5 - 1.7, z_sd]) scale([2.4, 1, 1.1]) sphere(r = 5);
        }

        // name on the back, reading right way round with the case face-down
        if (logo != "")
            translate([logo_center[0], logo_center[1], -eps]) linear_extrude(0.6) mirror([1, 0])
                resize([logo_len, 0], auto = true)
                    text(logo, size = logo_size, halign = "center", valign = "center",
                         font = "Liberation Sans:style=Bold");

        if (speaker) grille();
        if (sw_on) sw_place() switch_cuts();
        // antenna cable through the divider; open at the top so the plug drops in
        if (ant_pod) translate([pod_x0 - wall - 1, 25 - slot_w / 2, floor_t + 2])
            cube([wall + 1 + pod_ledge + 0.1, slot_w, tub_h]);
    }
}

// ledge round the pod's cavity for the antenna to sit on, 45 degrees underneath
// so it prints without supports
module antenna_ledge()
    difference() {
        translate([0, 0, ant_z - pod_ledge]) linear_extrude(pod_ledge) offset(delta = eps) pod2d();
        hull() {
            translate([0, 0, ant_z - pod_ledge - eps]) linear_extrude(eps) pod2d();
            translate([0, 0, ant_z]) linear_extrude(eps) pod2d(pod_ledge);
        }
    }

// the switch is modelled at the right end; mirror it to the USB-C end
module sw_place()
    if (sw_usb) translate([pcb_l / 2, 0, 0]) mirror([1, 0, 0]) translate([-pcb_l / 2, 0, 0]) children();
    else children();

// GPS antenna on edge against the right end wall: a guide each side and a low
// lip in front stop it tipping inwards; foam tape holds it to the wall
module antenna_guides() {
    g = 0.3; t = 1.6;
    for (s = [-1, 1])
        translate([ant_x0 - g, 25 + s * (ant[1] / 2 + g) + (s < 0 ? -t : 0), floor_t - eps])
            cube([pcb_l + end_fit - ant_x0 + g + eps, t, ant_guide_h]);
    translate([ant_x0 - g - t, 25 - ant[1] / 2 - g - t, floor_t - eps])
        cube([t, ant[1] + 2 * g + 2 * t, 3]);
}

// SS12F15: two pegs on the inside of the end wall go through the plate's
// holes. SS12D00: a block on the floor that the switch drops into from above,
// lever into the wall slot, pins out through the gap at the back
module switch_holder() {
    if (sw_f) for (s = [-1, 1])
        translate([sw_x_in - f_plate_t - f_peg_proud, sw_y + s * f_hole_pitch / 2, sw_z])
            rotate([0, 90, 0]) cylinder(d = f_hole_d - 0.4, h = f_plate_t + f_peg_proud + eps, $fn = 24);
    else translate([sw_x_in - sw_blk_d, sw_y - sw_blk_y / 2, floor_t - eps])
        cube([sw_blk_d + eps, sw_blk_y, sw_blk_top - floor_t + eps]);
}

module switch_cuts() {
    if (!sw_f) {
        // pocket for the body, open at the top
        translate([sw_x_in - sw_pk_d, sw_y - sw_pk_l / 2, sw_z - sw_h / 2 - sw_fit])
            cube([sw_pk_d + eps, sw_pk_l, sw_h + 2]);
        // gap for the pins in the holder's back lip
        translate([sw_x_in - sw_blk_d - 1, sw_y - (sw_pin_span + 1.2) / 2, sw_z - sw_h / 2 - sw_fit])
            cube([sw_blk_d, sw_pin_span + 1.2, sw_h + 2]);
    }
    // lever slot, and the recess round it on the outside
    port_x(sw_y, sw_z, sw_slot_w, sw_slot_h, sw_x_in - 1, sw_x_out + 1, 0.5);
    port_x(sw_y, sw_z, sw_slot_w + 6, sw_slot_h + 4.5, sw_x_out - sw_recess, sw_x_out + 1, 1.5);
    if (sw_label != "")
        translate([sw_x_out - 0.4, sw_y, sw_z - (sw_slot_h + 4.5) / 2 - 2.2])
            rotate([90, 0, 90]) linear_extrude(1) mirror([sw_usb ? 1 : 0, 0])
                text(sw_label, size = 2.4, halign = "center", valign = "center",
                     font = "Liberation Sans:style=Bold");
}

// pod: four corner posts hold the GPS board up under the battery, with a lip
// round each corner to keep it in place; the middle stays clear for its parts
// underneath and the wires at the header end
module gps_cradle() {
    g = 0.4; t = 1.2; c = 4; lip = 1.5;
    sx = gps_pcb_size[0]; sy = gps_pcb_size[1];
    x0 = gps_pcb_center[0] - sx / 2; y0 = gps_pcb_center[1] - sy / 2;
    for (i = [0, 1], j = [0, 1]) {
        cx = x0 + i * sx; cy = y0 + j * sy;     // board corner
        dx = i ? -1 : 1; dy = j ? -1 : 1;       // pointing in under the board
        difference() {
            translate([min(cx - dx * (g + t), cx + dx * c), min(cy - dy * (g + t), cy + dy * c), floor_t - eps])
                cube([c + g + t, c + g + t, gps_z0 + lip - floor_t + eps]);
            translate([min(cx - dx * g, cx + dx * (c + 1)), min(cy - dy * g, cy + dy * (c + 1)), gps_z0])
                cube([c + 1 + g, c + 1 + g, lip + 1]);
        }
    }
}

// low corner fence on the floor that locates a part (speaker, GPS antenna);
// gaps mid-side for wires and fingers
module locator(c, sx, sy) {
    g = 0.4; r = 1.2; h = 2.5;
    translate([c[0], c[1], floor_t - eps])
        linear_extrude(h) difference() {
            offset(r = r) square([sx + 2 * g, sy + 2 * g], center = true);
            square([sx + 2 * g, sy + 2 * g], center = true);
            square([6, sy + 10], center = true);
            square([sx + 10, 6], center = true);
        }
}

module grille() {
    p = 2.6; d = 1.6;
    gx = spk_x - 8; gy = spk_y - 7;
    for (i = [0 : floor(gx / p)], j = [0 : floor(gy / (p * 0.866))]) {
        x = -gx / 2 + i * p + (j % 2) * p / 2;
        y = -gy / 2 + j * p * 0.866;
        if (abs(x) <= gx / 2)
            translate([spk_center[0] + x, spk_center[1] + y, -1]) cylinder(d = d, h = floor_t + 2, $fn = 16);
    }
}

// ---------------- bezel ----------------
module bezel() {
    difference() {
        union() {
            translate([0, 0, z_glass]) linear_extrude(bezel_t) outer2d();
            translate([0, 0, z_glass - skirt_h]) linear_extrude(skirt_h + eps)
                difference() { outer2d(); outer2d(skirt_t); }
            // bosses clamp the PCB ends, outside the glass
            for (h = holes) translate([h[0], h[1], z_pcb_top + 0.1])
                cylinder(d = 5.6, h = z_glass - z_pcb_top);
            crush_ribs();
        }
        // pry notch on the plain right end (the pod's end), for getting the lid off
        translate([out_x1 - skirt_t - 1, out_y0 + out_w / 2 - 5, z_glass - skirt_h - 1])
            cube([skirt_t + 2, 10, 2.2]);
        // label over the antenna, engraved in the face (printed face-down)
        if (ant_pod && pod_label != "")
            translate([pod_x0 + pod_in / 2, 25, z_glass + bezel_t - 0.4]) linear_extrude(1)
                text(pod_label, size = 4, halign = "center", valign = "center",
                     font = "Liberation Sans:style=Bold");
        hull() {
            translate([0, 0, z_glass - eps]) linear_extrude(eps) win2d(0);
            translate([0, 0, z_glass + bezel_t]) linear_extrude(eps * 2) win2d(bezel_t * 0.8);
        }
        if (mic_hole) translate([mic[0], mic[1], z_glass - 1]) cylinder(d = 1.6, h = bezel_t + 2);
    }
}

// vertical ribs inside the lid's skirt; they bite into the tub's step
module crush_ribs() {
    rh = bezel_fit + rib_interf;
    z0 = z_glass - skirt_h + 0.8;            // lead-in below the ribs
    ix0 = out_x0 + skirt_t;  ix1 = out_x0 + out_l - skirt_t;
    iy0 = out_y0 + skirt_t;  iy1 = out_y1 - skirt_t;
    for (f = [0.25, 0.5, 0.75]) {            // long sides
        x = ix0 + (ix1 - ix0) * f;
        translate([x - 0.5, iy0 - eps, z0]) cube([1, rh + eps, z_glass - z0 + eps]);
        translate([x - 0.5, iy1 - rh, z0]) cube([1, rh + eps, z_glass - z0 + eps]);
    }
    for (f = [1 / 3, 2 / 3]) {               // short ends
        y = iy0 + (iy1 - iy0) * f;
        translate([ix0 - eps, y - 0.5, z0]) cube([rh + eps, 1, z_glass - z0 + eps]);
        if (!ant_pod) translate([ix1 - rh, y - 0.5, z0]) cube([rh + eps, 1, z_glass - z0 + eps]);
    }
    // with the pod, the right-end ribs are on the pod's end, either side of the notch
    if (ant_pod) for (s = [-1, 1])
        translate([out_x1 - skirt_t - rh, 25 + s * pod_in / 4 - 0.5, z0])
            cube([rh + eps, 1, z_glass - z0 + eps]);
}

// ---------------- mock board for the assembly view ----------------
module board() {
    color("#1a1a1a") translate([0, 0, z_pcb_bot]) linear_extrude(pcb_t) difference() {
        rr2d(pcb_l, pcb_w, pcb_r);
        for (h = holes) translate(h) circle(d = hole_d);
    }
    color("#222") translate([glass_x0, 0, z_pcb_top]) cube([glass_l, pcb_w, stack]);
    color("#3a6ea5") translate([0, 0, z_glass]) linear_extrude(0.05) win2d(-window_margin);
    color("silver") port_x(usb_y, z_usb, 8.9, 3.2, -0.3, 7);
    if (speaker) color("#666") translate([spk_center[0] - spk_x / 2, spk_center[1] - spk_y / 2, floor_t])
        cube([spk_x, spk_y, spk_d]);
    if (ant_end) color("#d8c9a0") translate([ant_x0, 25 - ant[1] / 2, floor_t])
        cube([ant[2], ant[1], ant[0]]);
    else if (ant_pod) color("#d8c9a0") translate([pod_x0 + 0.4, 25 - ant[1] / 2, ant_z])
        cube([ant[0], ant[1], ant[2]]);
    else if (gps) color("#d8c9a0") translate([gps_center[0] - ant[0] / 2, gps_center[1] - ant[1] / 2, floor_t])
        cube(ant);
    if (gps) {
        color("#2e7d32") translate([gps_pcb_center[0] - gps_pcb_size[0] / 2,
                                    gps_pcb_center[1] - gps_pcb_size[1] / 2,
                                    gps_z0])
            cube(gps_pcb_size);
        color("#9aa4ad") translate([bat_center[0] - bat[0] / 2, bat_center[1] - bat[1] / 2, z_bat])
            cube(bat);
    }
    sw_place() switch_mock();
}

module switch_mock() {
    if (sw_f) color("#2a4d8f") {
        translate([sw_x_in - f_plate_t, sw_y - f_plate_l / 2, sw_z - f_plate_h / 2])
            cube([f_plate_t, f_plate_l, f_plate_h]);
        translate([sw_x_in - f_plate_t - f_body_d, sw_y - f_body_l / 2, sw_z - f_body_w / 2])
            cube([f_body_d, f_body_l, f_body_w]);
        translate([sw_x_in - eps, sw_y - f_lever / 2 - f_travel / 2, sw_z - f_lever / 2])
            cube([f_lever_h, f_lever, f_lever]);
    } else if (sw_on) color("#2a4d8f") {
        translate([sw_x_in - sw_d, sw_y - sw_l / 2, sw_z - sw_h / 2]) cube([sw_d, sw_l, sw_h]);
        translate([sw_x_in - eps, sw_y - sw_lever_w / 2 - sw_travel / 2, sw_z - sw_lever_t / 2])
            cube([wall - sw_recess + 1.8, sw_lever_w, sw_lever_t]);
    }
}

module bezel_print() translate([0, 0, z_glass + bezel_t]) rotate([180, 0, 0]) bezel();

if (part == "back") back();
else if (part == "bezel") bezel_print();
else if (part == "print") {        // tub + lid as two separate pieces
    back();
    translate([0, 2 * out_y1 + 8, 0]) bezel_print();
}
else if (part == "inside") {      // tub with its front wall cut away, parts in
    color("#e8e2d0") difference() {
        back();
        translate([-10, -10, -1]) cube([150, 14, 80]);
        // and the pod's front wall
        if (ant_pod) translate([pod_x0 - wall - eps, -10, -1]) cube([50, 10 + 25 - pod_in / 2 + eps, 80]);
    }
    intersection() {
        board();
        union() {
            translate([-10, -10, 0]) cube([150, 80, z_pcb_bot - eps]);
            if (ant_pod) translate([pod_x0 - eps, -10, 0]) cube([50, 80, 80]);   // the antenna
        }
    }
}
else {
    color("#e8e2d0") back();
    board();
    color("#c9b98f") translate([0, 0, 10]) bezel();
}
