// Tidbit 2 case - the same little classic-computer look as Tidbit, grown up around the Waveshare
// ESP32-P4-WIFI6-Touch-LCD-7B (7" 1024x600 touch screen, 32 MB PSRAM). Screen up top, the microSD "floppy slot"
// in the chin, speaker grille on the right, the board's USB ports and power switch on the left, and
// "Tidbit Computer 32MB" pressed into the back.
//
// Sized for a Bambu Lab A1 mini (180 x 180 x 180 mm): every part prints on its bed with no supports.
//
// Parts (pick one with -D part="..." or change the line below):
//   "front"      the front shell (print face-down)            176 x 172 x 70 mm
//   "back"       the sloped back cap (print back-down)         176 x 158 x 28 mm
//   "sd_holder"  a clip for a microSD extension's socket board behind the floppy slot (print flat)
//   "all"        everything laid out for a look
//   "assembled"  how it fits together
//
// All sizes in mm, from Waveshare's drawings of the board. The one size the drawings don't give is how thick the
// screen is (glass front to the back of the circuit board): "stack" below. Measure yours before printing the back
// cap; the posts that hold the board are made from it (foam pads take up the last millimetre or so).

part = "all";

/* [Body] */
W     = 176;      // width (fits the A1 mini's 180 mm bed with a little to spare)
H     = 172;      // height at the front
D1    = 70;       // depth of the front shell
D2    = 28;       // depth of the back cap
SLOPE = 14;       // how much lower the back cap's top is at the very back
wall  = 2.2;      // side / top / bottom walls
face  = 2.2;      // the front face (same as the walls)
r_out = 6;        // corner rounding
base_h = 14;      // the 128K-style base: the sides step in below this height
base_side = 3;    // how far the base steps in at the sides
groove_h = 2.4;   // the shadow line across the front, over the base
groove_d = 3;

/* [The board (Waveshare drawings)] */
glass   = [164.28, 99.17];      // the touch glass (width, height)
active  = [154.58, 86.42];      // the lit part of the screen
act_off = [3.06, 8.73];         // lit part from the glass's left edge and bottom edge (seen from the front)
pcb     = [164, 97];            // the circuit board behind the glass
holes   = [156, 89];            // its four mounting holes, centre to centre
glass_x = 5.86;                 // the glass's left edge from the case's left side (the USB ports face left)
glass_top = 13;                 // the glass's top edge, this far below the top of the case
stack   = 7.6;                  // glass front to the BACK of the circuit board (measure yours!)
parts_h = 9;                    // the tallest parts on the back of the board (the USB-A socket)

/* [The ports] (heights measured up from the board's bottom edge, seen from the front) */
ports_z = [5, 57];              // USB-A, USB-C and USB-C "UART" on the left edge: one slot for all three
switch_z = [74, 90];            // the ON / OFF slide switch, near the top of the left edge
btn_z = [92.6, 87.9];           // BOOT and RESET: little holes on the right side to poke them with a pin
sd_x  = 0.485;                  // the board's own microSD socket, on its bottom edge (fraction of the board's width)

/* [Chin] */
slot   = [16, 3.2];             // the floppy slot (a microSD extension's socket sits behind it)
slot_x = 118;                   // its centre, right of the middle like the old floppy drive
slot_z = 34;

$fn = 48;
eps = 0.01;

// where things land, from the numbers above
gx0 = glass_x;                       gz1 = H - glass_top;       gz0 = gz1 - glass[1];
ax0 = gx0 + act_off[0];              az0 = gz0 + act_off[1];
px0 = gx0 + (glass[0] - pcb[0]) / 2; pz0 = gz0 + (glass[1] - pcb[1]) / 2;     // the board (centred on the glass)
pcb_back = face + stack;             // y of the board's back

module rrect(size, r) { offset(r) offset(-r) square(size); }

// ---------------------------------------------------------------- the body (same shape as Tidbit's)
module body_main() {
  hull() {
    for (x = [r_out, W - r_out]) {
      translate([x, r_out, H - r_out]) sphere(r_out);
      translate([x, D1 - r_out, H - r_out]) sphere(r_out);
      translate([x, r_out, 0]) cylinder(r = r_out, h = 1);
      translate([x, D1 + D2 - 5, H - SLOPE - 5]) sphere(5);
      translate([x, D1 + D2 - 5, 0]) cylinder(r = 5, h = 1);
    }
  }
}
module body_outer() {
  difference() {
    body_main();
    for (x = [-1, W - base_side]) translate([x, -1, -1]) cube([base_side + 1, D1 + D2 + 2, base_h + 1]);
  }
}
module body_inner() {                 // the outside shape shrunk by the wall (so the rounded edges keep their thickness)
  ri = r_out - wall; rb = 5 - wall;
  hull() {
    for (x = [r_out, W - r_out]) {
      translate([x, r_out, H - r_out]) sphere(ri);
      translate([x, D1 - r_out, H - r_out]) sphere(ri);
      translate([x, r_out, wall]) cylinder(r = ri, h = 1);
      translate([x, D1 + D2 - 5, H - SLOPE - 5]) sphere(rb);
      translate([x, D1 + D2 - 5, wall]) cylinder(r = rb, h = 1);
    }
  }
}
module body_inner2() {
  difference() {
    body_inner();
    for (x = [-1, W - base_side - wall]) translate([x, -1, -1]) cube([base_side + wall + 1, D1 + D2 + 2, base_h + wall + 1]);
  }
}
module shell() { difference() { body_outer(); body_inner2(); } }

// ---------------------------------------------------------------- front details
module window_cut() {                 // the lit part, with 1 mm to spare all round
  translate([ax0 - 1, -1, az0 - 1]) cube([active[0] + 2, face + 2, active[1] + 2]);
}
module bezel_cut() {                  // a shallow sloped "CRT" recess around the screen
  bw = active[0] + 8; bh = active[1] + 12; d = 1.4;
  translate([ax0 + active[0] / 2, -eps, az0 + active[1] / 2]) rotate([-90, 0, 0])
    linear_extrude(d + eps, scale = [(bw - 4) / bw, (bh - 4) / bh]) translate([-bw / 2, -bh / 2]) rrect([bw, bh], 7);
}
module slot_cut() {
  translate([slot_x, -eps, slot_z]) rotate([-90, 0, 0]) linear_extrude(1) translate([-(slot[0] + 10) / 2, -(slot[1] + 6) / 2]) rrect([slot[0] + 10, slot[1] + 6], 2.5);
  translate([slot_x - slot[0] / 2, -1, slot_z - slot[1] / 2]) cube([slot[0], face + 2, slot[1]]);
  translate([slot_x, -eps, slot_z - slot[1] / 2 - 2]) rotate([-90, 0, 0]) cylinder(r = 3, h = 1);   // fingernail notch
}
module logo_cut() {                   // Tidbit's little smiling face, pressed into the chin
  s = 16; x0 = 16; z0 = 26; d = 0.8;
  translate([0, -eps, 0]) rotate([90, 0, 0]) mirror([0, 0, 1]) linear_extrude(d) translate([x0, z0]) {
    difference() { rrect([s, s], 3.6); translate([2, 2]) rrect([s - 4, s - 4], 2.2); }
    translate([4.6, 8.9]) square([2, 2.7]);           // eyes
    translate([9.4, 8.9]) square([2, 2.7]);
    translate([4.6, 4.6]) square([6.8, 1.6]);         // smile
    translate([3.7, 5.5]) square([1.4, 1.4]);
    translate([10.9, 5.5]) square([1.4, 1.4]);
  }
  translate([0, -eps, 0]) rotate([90, 0, 0]) mirror([0, 0, 1]) linear_extrude(d)
    translate([x0 + s + 4, z0 + 3]) text("2", size = 10, font = "Liberation Sans:style=Bold");
}
module base_groove() { translate([-1, -1, base_h]) cube([W + 2, groove_d + 1, groove_h]); }
module groove_backing() { translate([wall, face - 0.5, base_h - 2]) cube([W - 2 * wall, groove_d + 1.6, groove_h + 4]); }
module side_vents() {
  for (side = [0, 1]) for (i = [0:13]) translate([side ? W - wall - 1 : -1, 12 + i * 4, base_h + 3]) cube([wall + 2, 1.8, 8]);
}
module feet_front() { for (x = [14, W - 14]) translate([x, 12, -0.8]) cylinder(d = 12, h = 0.8 + eps); }

// ---------------------------------------------------------------- inside the front shell
// corner guides that hold the glass square behind the window (the middles of each edge stay clear for the
// flat cables); the glass rests against the inside of the front face
module glass_guides() {
  c = 0.5; t = 1.8; L = 18; dpt = stack - 1.6 + 2;          // as deep as the glass + panel, plus a bit
  x0 = gx0 - c; x1 = gx0 + glass[0] + c; z0 = gz0 - c; z1 = gz1 + c;
  for (cx = [0, 1]) for (cz = [0, 1]) {
    xa = cx ? x1 : x0 - t; za = cz ? z1 : z0 - t;
    translate([cx ? x1 - L : x0 - t, face - eps, za]) cube([L + t, dpt, t]);       // along the top / bottom
    translate([xa, face - eps, cz ? z1 - L : z0 - t]) cube([t, dpt, L + t]);       // along the sides
  }
}
module speaker_cradle() {            // two ledges and a back stop on the right of the chin for the board's speaker
  translate([W - wall - 46, face - eps, wall - 0.5]) difference() { cube([44, 34, 3]); translate([4, 8, -1]) cube([36, 22, 5]); }
}
module grille_slots() {              // on the right side, low in the chin
  for (i = [-4:4]) { L = 14 + (4 - abs(i)) * 6; translate([W - wall - 1, face + 19 - L / 2, 46 + i * 4.4 - 1]) cube([wall + 2, L, 2]); }
}
module sd_ledge() {                   // the microSD extension's socket board lies on this, right behind the slot
  translate([slot_x - 16, face - eps, slot_z - slot[1] / 2 - 2.2 - 2]) cube([32, 26, 2]);
  for (x = [slot_x - 16, slot_x + 14]) translate([x, face - eps, wall - 0.5]) cube([2, 3, slot_z - slot[1] / 2 - 2.2 - wall + 0.5]);
}
module port_cuts() {
  // left side: one rounded slot for USB-A, USB-C and USB-C UART (room for the plugs' bodies to reach in)
  translate([-1, pcb_back - 1, pz0 + ports_z[0]]) cube([wall + 2, parts_h + 5, ports_z[1] - ports_z[0]]);
  // the ON / OFF switch
  translate([-1, pcb_back - 1, pz0 + switch_z[0]]) cube([wall + 2, 9, switch_z[1] - switch_z[0]]);
  // BOOT and RESET: pin holes on the right side
  for (z = btn_z) translate([W - wall - 1, pcb_back + 1.6, pz0 + z]) rotate([0, 90, 0]) cylinder(d = 3.2, h = wall + 2);
}
// screws: M3 x 30 from the back, through the back cap's corner posts into blocks in the front shell's corners
screw_pts = [[wall + 7, base_h + wall + 7], [W - wall - 7, base_h + wall + 7], [wall + 7, H - SLOPE - wall - 7], [W - wall - 7, H - SLOPE - wall - 7]];
module front_blocks() {
  // each block reaches the side wall, and slopes away underneath at 45 degrees so it prints face-down unsupported
  for (p = screw_pts) {
    left = p[0] < W / 2;
    xw = left ? wall - eps : W - wall + eps;            // the wall it hangs from
    xa = left ? xw : p[0] - 6; xb = left ? p[0] + 6 : xw;
    difference() {
      hull() {
        translate([xa, D1 - 12, p[1] - 6]) cube([xb - xa, 12, 12]);
        translate([left ? xw : xw - 0.1, D1 - 12 - (xb - xa), p[1] - 6]) cube([0.1, 12 + xb - xa, 12]);
      }
      translate([p[0], D1 - 16, p[1]]) rotate([-90, 0, 0]) cylinder(d = 2.6, h = 18);
    }
  }
}
module front() {
  difference() {
    union() {
      intersection() { shell(); translate([-1, -1, -1]) cube([W + 2, D1 + 1, H + 2]); }
      intersection() {
        union() { glass_guides(); speaker_cradle(); sd_ledge(); front_blocks(); groove_backing(); }
        body_outer();
      }
      feet_front();
    }
    window_cut(); bezel_cut(); slot_cut(); logo_cut(); base_groove(); side_vents();
    grille_slots(); port_cuts();
  }
}

// ---------------------------------------------------------------- the back cap
// posts from the back that press the board (and the glass) forward against the front: one at each of the
// board's mounting holes, with a pin that goes into the hole. Stick a 1-2 mm foam pad on each post's end.
post_d = 8; pin_d = 2.4; foam = 1.5;
module board_posts() {
  for (sx = [-1, 1]) for (sz = [-1, 1]) {
    x = px0 + pcb[0] / 2 + sx * holes[0] / 2; z = pz0 + pcb[1] / 2 + sz * holes[1] / 2;
    translate([x, pcb_back + foam, z]) rotate([-90, 0, 0]) {
      cylinder(d = post_d, h = D1 + D2 - pcb_back - foam);
      translate([0, 0, -foam - 3]) cylinder(d = pin_d, h = foam + 3 + eps);
    }
  }
}
module back() {
  difference() {
    union() {
      intersection() { shell(); translate([-1, D1, -1]) cube([W + 2, D2 + 2, H + 2]); }
      intersection() {
        union() {
          for (p = screw_pts) translate([p[0], D1, p[1]]) rotate([-90, 0, 0]) cylinder(d = 9, h = D2);
          lip();
        }
        body_outer_lip();
      }
      board_posts();
      feet_back();
    }
    for (p = screw_pts) translate([p[0], D1 - 1, p[1]]) rotate([-90, 0, 0]) {
      cylinder(d = 3.3, h = D2 + 3);
      translate([0, 0, D2 - 1.6]) cylinder(d1 = 3.3, d2 = 6.6, h = 1.7 + eps);   // countersink
    }
    back_label();
    // vents on the sloped top, like the old ones
    for (i = [0:5]) translate([W / 2 - 50, D1 + 3 + i * 3.6, H - SLOPE * (3 + i * 3.6) / D2 - 10]) cube([100, 1.8, 14]);
    // and a row low on the back
    for (i = [0:11]) translate([W / 2 - 55 + i * 10, D1 + D2 - wall - 1, base_h + 6]) cube([2, wall + 2, 14]);
  }
}
label1 = "Tidbit Computer";     // the name on the back
label2 = "32MB";
label_font = "Liberation Sans:style=Bold";
module back_label() {
  zc = (H - SLOPE) * 0.62;
  translate([W / 2, D1 + D2 + eps, zc]) rotate([90, 0, 0]) mirror([1, 0, 0]) linear_extrude(0.8) {
    text(label1, size = 9, font = label_font, halign = "center", valign = "baseline");
    translate([0, -19]) text(label2, size = 14, font = label_font, halign = "center", valign = "baseline");
  }
  // a thin rounded frame around it, like an old maker's plate
  translate([W / 2, D1 + D2 + eps, zc - 5]) rotate([90, 0, 0]) linear_extrude(0.6) difference() {
    offset(5) square([96, 30], center = true);
    offset(4) square([96, 30], center = true);
  }
}
module lip() {
  difference() {
    translate([wall + 0.3, D1 - 5, base_h + wall + 0.5]) cube([W - 2 * wall - 0.6, 7, H - 2 * wall - base_h - 2]);
    translate([wall + 2.2, D1 - 6, base_h + wall + 2.4]) cube([W - 2 * wall - 4.4, 9, H - 2 * wall - base_h - 6]);
    for (p = screw_pts) translate([p[0] - 7, D1 - 6, p[1] - 7]) cube([14, 6.5, 14]);
  }
}
module body_outer_lip() { hull() { body_outer(); translate([0, D1 - 5, 0]) cube([W, 1, H]); } }
module feet_back() { for (x = [14, W - 14]) translate([x, D1 + D2 - 12, -0.8]) cylinder(d = 12, h = 0.8 + eps); }

// ---------------------------------------------------------------- microSD extension socket clip
// For a "TF / microSD extension cable": its plug goes in the board's own slot, its socket board sits behind the
// floppy slot. This clip holds the socket board down on the ledge (glue or two dabs of hot glue).
module sd_holder() {
  difference() { cube([32, 22, 4]); translate([4, -1, -1]) cube([24, 19, 3.4]); translate([10, 10, -1]) cube([12, 20, 6]); }
}

// ---------------------------------------------------------------- the board, for the pictures
glass_color = "#111318";
module board() {
  color(glass_color) translate([gx0, face, gz0]) cube([glass[0], 1.2, glass[1]]);                   // glass
  color("#2a2c33") translate([gx0 + 0.5, face + 1.2, gz0 + 0.5]) cube([glass[0] - 1, stack - 2.8, glass[1] - 1]);
  color("#1f5fa8") translate([px0, pcb_back - 1.6, pz0]) cube([pcb[0], 1.6, pcb[1]]);              // circuit board
  color("#c9ccd2") translate([px0 - 1, pcb_back, pz0 + 41]) cube([14, 7, 13]);                   // USB-A
  for (z = [25, 10]) color("#c9ccd2") translate([px0 - 0.5, pcb_back, pz0 + z]) cube([7.5, 3.2, 9]);   // USB-C x2
  color("#e9e5da") translate([px0 + pcb[0] - 62, pcb_back, pz0 + 30]) cube([42, 1, 60]);        // battery area
  color("#d8d8d8") translate([px0 + 54, pcb_back, pz0 + 52]) cube([18, 3, 18]);                  // the P4 module
}
module assembled() {
  color("#ece5d6") front(); color("#ddd3bf") back(); board();
}

// ---------------------------------------------------------------- what to show
if (part == "front") rotate([90, 0, 0]) front();                     // face-down on the bed
else if (part == "back") rotate([-90, 0, 0]) translate([0, -D1 - D2, 0]) back();
else if (part == "sd_holder") sd_holder();
else if (part == "assembled") assembled();
else if (part == "board") board();
else if (part == "front_view") { color("#ece5d6") front(); board(); }
else if (part == "back_view") { color("#ddd3bf") back(); }
else { color("#ece5d6") front(); color("#ddd3bf") translate([W + 20, 0, 0]) back(); }
