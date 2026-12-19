// Tidbit case - a tiny classic-computer look: screen up top, the microSD card in the "floppy slot",
// three buttons on top, speaker grille on the side, USB-C charging and the power switch on the back.
//
// Parts (pick one with -D part="..." or change the line below):
//   "front"   the main shell (print face-down, no supports)
//   "front_brim", "back_brim"   the same two, turned the right way and with a tear-off brim: print these
//   "back"    the sloped back cap (print back-down, no supports)
//   "buttons" the bar the three tactile switches snap into
//   "all"     everything laid out for a look
//   "assembled"  how it fits together
//
// All sizes in mm.  Check your parts against the numbers under "parts" before printing.

part = "all";

/* [Body] */
W   = 61;        // width
H   = 72;        // height at the front
D1  = 49;        // depth of the front shell
D2  = 20;        // depth of the back cap
SLOPE = 10;      // how much lower the back cap's top is at the very back
wall = 2.0;      // side / top / bottom walls
face = 2.4;      // the front face
r_out = 5;       // corner rounding
base_h = 8;      // the 128K-style base: sides step in below this height
base_side = 2;   // how far the base steps in at the sides
groove_h = 1.6;  // the shadow line across the front, over the base
groove_d = 1.2;        // shallow, so the base strip joins the rest of the face early in the print

/* [Parts inside] */
oled_pcb   = [27.8, 28.2];     // 0.96" SSD1306 module (width, height)
oled_win   = [24.0, 13.0];     // the visible window (the lit area is 21.7 x 10.9)
oled_win_up = 2.4;             // the lit area's centre sits this far above the board's centre (towards the pins)
screen_z   = 52;               // height of the window's centre
sd_board   = [24.4, 42];       // microSD adapter module (width, length)
sd_x       = 38;               // its centre (right of the middle, like the old floppy slot)
sd_shelf_z = 15;               // top of the shelf it lies on
slot       = [15, 3.0];        // the card slot
speaker_d  = 28.4;             // the round speaker
btn_y      = 31;               // the button row (from the front)
btn_dx     = 11;               // between buttons
btn_hole   = 4.2;              // the tactile switches' round stems are 3.5 mm
tact_h     = 13;               // 6x6 tactile switch, height from its PCB (6x6x13 mm)
stem_out   = 1.5;              // how far the stems stick up through the top

/* [Printing] */
brim_w = 8;                // tear-off brim, measured from what touches the plate
brim_h = 0.2;              // one layer
brim_gap = 0.13;           // it only touches the part at small tabs
edge45 = 1 - cos(45);

$fn = 48;
eps = 0.01;

module rrect(size, r) {           // a rounded rectangle in XY
  offset(r) offset(-r) square(size);
}
// the outer body: front shell (Y 0..D1) + back cap (Y D1..D1+D2) with a sloped top
module body_outer() {
  difference() {
    body_main();
    for (x = [-1, W - base_side]) translate([x, -1, -1]) cube([base_side + 1, D1 + D2 + 2, base_h + 1]);
  }
}
module body_main() {
  hull() {
    for (x = [r_out, W - r_out]) {
      translate([x, r_out, H - r_out]) sphere(r_out);                 // the front top edge
      translate([x, D1 - r_out, H - r_out]) sphere(r_out);            // flat on top as far as the back cap
      translate([x, r_out, 0]) cylinder(r = r_out, h = 1);
    }
    for (x = [3, W - 3]) {                                            // full width at the back too
      translate([x, D1 + D2 - 3, H - SLOPE - 3]) sphere(3);           // then it slopes down to the back
      translate([x, D1 + D2 - 3, 0]) cylinder(r = 3, h = 1);
    }
    translate([0, r_out, 0]) cube([W, D1 + D2 - r_out, 1]);
    plate_edge(r_out, H - r_out, 0);                                  // 45 degree edges where it sits on the plate,
    plate_edge(3, H - SLOPE - 3, D1 + D2 - eps);                      // instead of a round-over that starts in mid-air
  }
}
module plate_edge(r, ztop, y) {
  rr = r - 2 * r * edge45;                                            // where the 45 degree tangent meets the plate
  translate([0, y + eps, 0]) rotate([90, 0, 0]) linear_extrude(eps) hull() {
    for (x = [r, W - r]) translate([x, ztop]) circle(rr);
    translate([r - rr, 0]) square([W - 2 * (r - rr), 1]);
  }
}
module body_inner() {              // rounded like the outside, so the top corners keep a full wall
  intersection() { body_inner_box(); inner_round(0); }
}
module inner_round(gap) {          // the outside shape moved in by the wall thickness (and a bit more, for the lip)
  t = wall + gap;
  hull() {
    for (x = [r_out, W - r_out]) for (y = [r_out - 4, D1 - r_out]) translate([x, y, H - r_out]) sphere(r_out - t);
    for (x = [3, W - 3]) translate([x, D1 + D2 - 3, H - SLOPE - 3]) sphere(3 - t);
    translate([t, 0, 0]) cube([W - 2 * t, D1 + D2, 1]);
  }
}
module body_inner_box() {
  hull() {
    translate([wall, face, wall]) cube([W - 2 * wall, D1 - face, H - 2 * wall]);
    translate([wall, D1, wall]) cube([W - 2 * wall, eps, H - 2 * wall]);
    translate([wall, D1 + D2 - wall - eps, wall]) cube([W - 2 * wall, eps, H - SLOPE - 2 * wall]);
  }
}
module shell() { difference() { body_outer(); body_inner2(); } }
module body_inner2() {             // the walls step in with the base
  difference() {
    body_inner();
    for (x = [-1, W - base_side - wall]) translate([x, -1, -1]) cube([base_side + wall + 1, D1 + D2 + 2, base_h + wall + 1]);
  }
}

// ---------------------------------------------------------------- front details
module bezel_cut() {                // the "CRT" frame: a thin line pressed into the face.  (It used to be a 1.4 mm deep
  bw = 44; bh = 32; line = 1.0; d = 0.6;    // recess, which left the whole screen surround printing in mid-air.)
  translate([W / 2, -eps, screen_z - 1.6]) rotate([-90, 0, 0]) linear_extrude(d + eps) difference() {
    translate([-bw / 2, -bh / 2]) rrect([bw, bh], 6);
    translate([-bw / 2 + line, -bh / 2 + line]) rrect([bw - 2 * line, bh - 2 * line], 6 - line);
  }
}
module bevel_cut(w, h, d) {         // an opening that widens towards the front at 45 degrees (prints without supports)
  hull() {
    translate([-w / 2 - d, -eps, -h / 2 - d]) cube([w + 2 * d, eps, h + 2 * d]);
    translate([-w / 2, d, -h / 2]) cube([w, eps, h]);
  }
}
module window_cut() {
  translate([W / 2 - oled_win[0] / 2, -1, screen_z - oled_win[1] / 2]) cube([oled_win[0], face + 2, oled_win[1]]);
  translate([W / 2, 0, screen_z]) bevel_cut(oled_win[0], oled_win[1], 1.8);
}
module slot_cut() {
  // a sloped surround, then the slot itself
  translate([sd_x, 0, sd_shelf_z + 2.5]) bevel_cut(slot[0], slot[1], 1.4);
  translate([sd_x - slot[0] / 2, -1, sd_shelf_z + 2.5 - slot[1] / 2]) cube([slot[0], face + 2, slot[1]]);
  // a notch for a fingernail
  translate([sd_x, -eps, sd_shelf_z + 2.5 - slot[1] / 2 - 1.2]) rotate([-90, 0, 0]) cylinder(r1 = 2.6, r2 = 1.2, h = 1.4);
}
module logo_cut() {                 // Tidbit's little smiling face, pressed into the chin
  s = 7; x0 = 8; z0 = 11.5; d = 0.6;
  translate([0, -eps, 0]) rotate([90, 0, 0]) mirror([0, 0, 1]) linear_extrude(d) translate([x0, z0]) {
    difference() { rrect([s, s], 1.6); translate([0.9, 0.9]) rrect([s - 1.8, s - 1.8], 1); }
    translate([2.0, 3.9]) square([0.9, 1.2]);       // eyes
    translate([4.1, 3.9]) square([0.9, 1.2]);
    translate([2.0, 2.0]) square([3.0, 0.7]);       // smile
    translate([1.6, 2.4]) square([0.6, 0.6]);
    translate([4.8, 2.4]) square([0.6, 0.6]);
  }
}

// ---------------------------------------------------------------- inside the front shell
module oled_pocket() {
  pc = screen_z - oled_win_up;                    // the board's centre height
  w = oled_pcb[0] + 0.6; h = oled_pcb[1] + 0.6; t = 1.4; depth = 4;
  translate([W / 2, face, pc]) difference() {
    translate([-w / 2 - t, -0.4, -h / 2 - t]) cube([w + 2 * t, depth + 0.4, h + 2 * t]);
    translate([-w / 2, -eps, -h / 2]) cube([w, depth + 1, h]);
    translate([-11, -eps, h / 2 - 1]) cube([22, depth + 1, t + 2]);      // the pins / wires go out at the top
    translate([-w / 2 - t - 1, 2.2, -h / 2 + 5]) cube([w + 2 * t + 2, depth, h - 10]);   // room for hot glue at the sides
  }
}
module sd_shelf() {
  // a shelf the microSD module lies on, its socket right behind the slot; the battery slides in under it
  len = 34;
  translate([wall - eps, face - eps, sd_shelf_z - 2]) cube([W - 2 * wall + 2 * eps, len, 2]);
  // little fences either side of the module
  for (x = [sd_x - sd_board[0] / 2 - 1.6, sd_x + sd_board[0] / 2 + 0.2]) translate([x, face, sd_shelf_z]) cube([1.4, 16, 2.4]);
  // chamfered braces under the shelf's back edge (no supports needed)
  for (x = [wall, W - wall - 2.5]) translate([x, face, wall]) cube([2.5, 3, sd_shelf_z - wall]);
}
module speaker_mount() {           // a ring on the right wall to glue the speaker into
  translate([W - wall, 24, 34]) rotate([0, -90, 0]) difference() {
    union() {
      cylinder(d = speaker_d + 3.2, h = 2.4);
      intersection() {                             // sloped underside where the ring starts
        cylinder(d1 = speaker_d + 8, d2 = speaker_d + 3.2, h = 2.4);
        translate([-20, -20, 0]) cube([40, 14, 3]);
      }
    }
    translate([0, 0, -1]) cylinder(d = speaker_d + 0.4, h = 5);
  }
}
module grille_slots() {            // centred slots
  for (i = [-3:3]) { L = 8 + (3 - abs(i)) * 5; translate([W - wall - 1, 24 - L / 2, 34 + i * 3.4 - 0.8]) cube([wall + 2, L, 1.6]); }
}
module button_ledges() {           // the button bar rests on these
  zb = H + stem_out - tact_h - 1;                  // the switches sit 1 mm down in the 2 mm bar
  for (x = [wall - eps, W - wall - 3]) translate([x, btn_y - 8, zb - 2]) cube([3 + eps, 16, 2]);
  // a 45 degree wedge under each, so they don't start in mid-air
  for (m = [0, 1]) translate([m * W, 0, 0]) mirror([m, 0, 0]) hull() {
    translate([wall - eps, btn_y - 8, zb - 2]) cube([3, eps, 2]);
    translate([wall - eps, btn_y - 11, zb - 2]) cube([eps, 3, 2]);
  }
}
module button_holes() { for (i = [-1:1]) translate([W / 2 + i * btn_dx, btn_y, H - wall - 1]) cylinder(d = btn_hole, h = wall + 3); }
module button_marks() {           // ◀ ● ▶ pressed into the top beside the holes
  z = H - 0.5;
  translate([W / 2 - btn_dx, btn_y - 5.2, z]) linear_extrude(1) polygon([[-1.4, 0], [1.2, 1.3], [1.2, -1.3]]);
  translate([W / 2, btn_y - 5.2, z]) cylinder(r = 1.2, h = 1);
  translate([W / 2 + btn_dx, btn_y - 5.2, z]) linear_extrude(1) polygon([[1.4, 0], [-1.2, 1.3], [-1.2, -1.3]]);
}

// screws: M3 x 25 from the back, through the back cap's corner posts into the front shell's corner blocks
screw_pts = [[wall + 4, wall + 4], [W - wall - 4, wall + 4], [wall + 4, H - SLOPE - wall - 4], [W - wall - 4, H - SLOPE - wall - 4]];
module front_blocks() {
  for (p = screw_pts) translate([p[0] - 4, D1 - 8, p[1] - 4]) difference() {
    cube([8, 8, 8]);
    translate([4, -1, 4]) rotate([-90, 0, 0]) cylinder(d = 2.6, h = 10);
  }
  // the upper two only hang on the side walls: a 45 degree wedge under each
  for (m = [0, 1]) translate([m * W, 0, H - SLOPE - wall - 8]) mirror([m, 0, 0]) hull() {
    translate([wall - eps, D1 - 8, 0]) cube([8, eps, 7]);
    translate([wall - eps, D1 - 16, 0]) cube([eps, 8, 7]);
  }
}

module front() {
  difference() {
    union() {
      intersection() { shell(); translate([-1, -1, -1]) cube([W + 2, D1 + 1, H + 2]); }
      intersection() {
        union() { oled_pocket(); sd_shelf(); speaker_mount(); button_ledges(); front_blocks(); groove_backing(); }
        body_outer();
      }
      feet_front();
    }
    bezel_cut(); window_cut(); slot_cut(); logo_cut(); base_groove(); side_vents();
    grille_slots(); button_holes(); button_marks();
  }
}
// the 128K look: a dark shadow line over the base across the front, and vents low on the sides
module base_groove() { translate([-1, -1, base_h]) cube([W + 2, groove_d + 1, groove_h]); }
module groove_backing() { translate([wall, face - 0.5, base_h - 1.5]) cube([W - 2 * wall, groove_d + 1.2, groove_h + 3]); }
module side_vents() {
  for (side = [0, 1]) for (i = [0:8]) translate([side ? W - wall - 1 : -1, 8 + i * 3.2, base_h + 2.5]) cube([wall + 2, 1.4, 7]);
}
module feet_front() { for (x = [7, W - 7]) translate([x, 7, -0.8]) cylinder(d = 7, h = 0.8 + eps); }

// ---------------------------------------------------------------- the back cap
usbc_x = 38.5; usbc_z = 5.3;         // the TP4056 module's USB-C (lying on the floor, socket at the back)
switch_x = 17; switch_z = 9;         // the slide switch
mcu_usb_z = 36; mcu_usb_y = D1 + D2 - wall - 4.5;   // the ESP32 board's own USB, on the left side
// Screws: four #6 x 1 inch (25 mm) drywall screws, fine thread.  NOT LONGER: the two lower ones point at the battery.
screw_hole = 4.3;        // the thread passes freely through the back (3.4 - 4.0 mm) and bites into the front
screw_head = 8.8;        // the bugle head is 8.0 - 8.5 mm
screw_sink = 2.0;        // the head sits this far below the surface...
screw_cone = 3.2;        // ...on a cone this long
module screw_pads() {    // solid corners round the heads, out to the full width (the base steps in 2 mm there)
  for (p = screw_pts) translate([p[0], D1 + D2, p[1]]) rotate([90, 0, 0]) {
    cylinder(d = 11.8, h = 7);
    translate([0, 0, 7 - eps]) cylinder(d1 = 11.8, d2 = 8, h = 2);
  }
}
module back() {
  difference() {
    union() {
      screw_pads();
      intersection() { shell(); translate([-1, D1, -1]) cube([W + 2, D2 + 2, H + 2]); }
      intersection() {
        union() {
          // corner posts for the screws
          for (p = screw_pts) translate([p[0], D1, p[1]]) rotate([-90, 0, 0]) cylinder(d = 8.3, h = D2);
          // a ledge the ESP32 board stands on (it's stuck to the back with foam tape)
          translate([wall + 10, D1 + D2 - wall - 7, 19]) cube([W - 2 * wall - 20, 7, 2]);
          // rails the charger board sits between
          for (dx = [-10, 8.8]) translate([usbc_x + dx, D1 + D2 - wall - 28, wall]) cube([1.2, 28, 2.5]);
          // a lip that slides into the front shell, following its rounded corners
          intersection() { lip(); union() {
            inner_round(0.3);
            translate([-1, D1, -1]) cube([W + 2, D2 + 2, H + 2]);
          } }
        }
        body_outer();
      }
      feet_back();
    }
    for (p = screw_pts) translate([p[0], D1 - 1, p[1]]) rotate([-90, 0, 0]) {
      cylinder(d = screw_hole, h = D2 + 3);
      translate([0, 0, D2 + 1 - screw_sink - screw_cone]) cylinder(d1 = screw_hole, d2 = screw_head, h = screw_cone + eps);   // countersink
      translate([0, 0, D2 + 1 - screw_sink]) cylinder(d = screw_head, h = screw_sink + 1);
    }
    // USB-C (charging)
    translate([usbc_x, D1 + D2 - wall - 1, usbc_z]) rotate([-90, 0, 0]) linear_extrude(wall + 2) offset(1.6) square([10 - 3.2, 4.4 - 3.2], center = true);
    // the slide switch: a slot for its lever and a pocket for the body inside
    translate([switch_x - 3.5, D1 + D2 - wall - 1, switch_z - 1.5]) cube([7, wall + 2, 3]);
    // the ESP32 board's USB, for flashing and updates (left side)
    translate([-1, mcu_usb_y - 6, mcu_usb_z - 4.5]) cube([wall + 2, 12, 9]);
    // the name on the back, pressed into the plastic (reads right from behind)
    back_label();
    // vents on the sloped top, like the old ones
    for (i = [0:4]) translate([W / 2 - 18, D1 + 3 + i * 3.2, H - SLOPE * (3 + i * 3.2) / D2 - 6]) cube([36, 1.6, 10]);
  }
}
label2 = "512K";
label_font = "Liberation Sans:style=Bold";
module back_label() {          // big, bold and 1.2 mm deep (the wall is 2 mm)
  translate([W / 2, D1 + D2 + eps, 0]) rotate([90, 0, 0]) mirror([1, 0, 0]) linear_extrude(1.2 + eps) {
    translate([0, 38.2]) text("Tidbit", size = 8.6, font = label_font, halign = "center", spacing = 1.06);
    translate([0, 28.0]) text("Computer", size = 6.9, font = label_font, halign = "center", spacing = 1.06);
    translate([0, 15.0]) text(label2, size = 9.6, font = label_font, halign = "center", spacing = 1.06);
  }
  // a rounded frame around it, like an old maker's plate
  translate([W / 2, D1 + D2 + eps, 30.8]) rotate([90, 0, 0]) linear_extrude(0.8 + eps) difference() {
    offset(3) square([46, 32], center = true);
    offset(2) square([46, 32], center = true);
  }
}
module lip() {
  difference() {
    union() {
      translate([wall + 0.3, D1 - 4, base_h + 0.5]) cube([W - 2 * wall - 0.6, 6, H - wall - base_h - 3.2]);
      translate([wall - 1, D1, base_h]) cube([W - 2 * wall + 2, 2, H - wall - base_h - 1]);     // joins it to the cap's walls
    }
    translate([wall + 1.8, D1 - 5, wall + 1.8]) cube([W - 2 * wall - 3.6, 8, H - 2 * wall - 6]);
    for (p = screw_pts) translate([p[0] - 4.5, D1 - 5, p[1] - 4.5]) cube([9, 5, 9]);
    translate([usbc_x - 10.5, D1 - 5, -1]) cube([21, 8, wall + 6]);      // the charger board passes under here
  }
}
module feet_back() { for (x = [7, W - 7]) translate([x, D1 + D2 - 9, -0.8]) cylinder(d = 7, h = 0.8 + eps); }

// ---------------------------------------------------------------- the button bar
// 6x6x13 mm tactile switches press into it; their legs go through, bend them flat and solder wires on
bar = [W - 2 * wall - 0.6, 16, 2];
module buttons() {
  difference() {
    translate([-bar[0] / 2, -bar[1] / 2, 0]) cube(bar);
    for (i = [-1:1]) translate([i * btn_dx, 0, 0]) {
      translate([-3.1, -3.1, 1]) cube([6.2, 6.2, 2]);                       // the switch's body
      for (sx = [-1, 1]) for (sy = [-1, 1]) translate([sx * 3.25, sy * 2.25, -1]) cylinder(d = 1.3, h = 4);   // its legs
    }
    for (x = [-bar[0] / 2 + 6, bar[0] / 2 - 6]) translate([x, 0, -1]) cylinder(d = 3, h = 4);    // glue / zip-tie holes
  }
}

// ---------------------------------------------------------------- where the parts go (for the README picture)
module layout() {
  // the shell cut in half so the inside shows
  color("#e9e2d3") intersection() { union() { front(); back(); } translate([-1, -1, -2]) cube([W / 2 - 6, 100, 100]); }
  pc = screen_z - oled_win_up;
  color("#1d6fb8") translate([W / 2 - oled_pcb[0] / 2, face + 0.2, pc - oled_pcb[1] / 2]) cube([oled_pcb[0], 3, oled_pcb[1]]);         // OLED
  color("#7a5cc0") translate([sd_x - sd_board[0] / 2, face + 0.2, sd_shelf_z]) cube([sd_board[0], sd_board[1], 3.5]);                  // microSD module
  color("#3a9d5d") translate([(W - 50) / 2, face + groove_d + 1, wall]) cube([50, 34, 6]);                                                         // LiPo battery
  color("#d34b3a") translate([wall + 2, D1 + D2 - wall - 0.8 - 4.8, 21]) cube([51.5, 4.8, 28.3]);                                       // ESP32 board
  color("#e0a92c") translate([usbc_x - 8.6, D1 + D2 - wall - 28, wall]) cube([17.2, 28, 3.5]);                                         // TP4056 charger
  color("#e07b2c") translate([wall + 2, 8, sd_shelf_z]) cube([17, 36, 6]);                                                               // MT3608 boost
  color("#444") translate([W - wall - 5.5, 24, 34]) rotate([0, 90, 0]) cylinder(d = speaker_d - 0.4, h = 5);                           // speaker
  color("#999") translate([W / 2, btn_y, H + stem_out - tact_h - 1]) buttons();                                                          // button bar
  for (i = [-1:1]) color("#222") translate([W / 2 + i * btn_dx - 3, btn_y - 3, H + stem_out - tact_h]) { cube([6, 6, 3.5]); translate([3, 3, 0]) cylinder(d = 3.5, h = tact_h); }
}

// ---------------------------------------------------------------- see-through, for the poster
module xray() {
  pc = screen_z - oled_win_up;
  // the parts, a little more detailed
  translate([W / 2 - oled_pcb[0] / 2, face + 0.2, pc - oled_pcb[1] / 2]) {                       // OLED
    color("#1d5fa8") translate([0, 1.6, 0]) cube([oled_pcb[0], 1.4, oled_pcb[1]]);
    color("#101018") translate([0.8, 0, 5]) cube([oled_pcb[0] - 1.6, 1.6, 16]);
    color("#e8c838") for (i = [0:3]) translate([8.6 + i * 2.54, 1.6, oled_pcb[1] - 2.5]) cube([0.7, 9, 0.7]);
  }
  translate([sd_x - sd_board[0] / 2, face + 0.2, sd_shelf_z]) {                                  // microSD module + card
    color("#2a5fb0") cube([sd_board[0], sd_board[1], 1.6]);
    color("#c9ccd2") translate([sd_board[0] / 2 - 7, 0, 1.6]) cube([14, 15, 1.8]);
    color("#7b4fc9") translate([sd_board[0] / 2 - 5.5, -2.6, 2.1]) cube([11, 15, 0.8]);
    color("#e8c838") for (i = [0:5]) translate([3 + i * 2.54 + 2, sd_board[1] - 2, -6]) cube([0.7, 0.7, 6]);
  }
  color("#b8c4cf") translate([(W - 50) / 2, face + groove_d + 1, wall]) cube([50, 34, 6]);        // battery
  color("#d7263d") translate([(W - 50) / 2 + 44, face + groove_d + 35, wall + 2]) cube([1.2, 8, 1.2]);
  translate([wall + 2, D1 + D2 - wall - 0.8 - 4.8, 21]) {                                         // ESP32 board
    color("#1b2a4a") translate([0, 3.2, 0]) cube([51.5, 1.6, 28.3]);
    color("#c9ccd2") translate([16, 0, 4]) cube([18, 3.2, 20]);
    color("#a8acb3") translate([-1, 1, 11]) cube([6, 3, 7.6]);
    color("#e8c838") for (r = [0, 1]) for (i = [0:18]) translate([2 + i * 2.54, -8, 1.3 + r * 25.4]) cube([0.6, 11, 0.6]);
  }
  color("#2e7d4f") translate([usbc_x - 8.6, D1 + D2 - wall - 28, wall]) cube([17.2, 28, 1.6]);   // TP4056
  color("#c9ccd2") translate([usbc_x - 4.5, D1 + D2 - wall - 7, wall + 1.6]) cube([9, 7, 3.2]);
  translate([wall + 2, 8, sd_shelf_z]) { color("#2a5fb0") cube([17, 36, 1.6]); color("#333") translate([4, 14, 1.6]) cube([9, 9, 4]); }   // boost
  translate([W - wall - 5.5, 24, 34]) rotate([0, 90, 0]) { color("#222") cylinder(d = speaker_d - 0.4, h = 4); color("#b0b4ba") translate([0, 0, 4]) cylinder(d = 10, h = 1.2); }
  color("#7b4fc9") translate([wall + 24, 20, sd_shelf_z]) cube([16, 12, 1.6]);                     // amp
  color("#b9b1a2") translate([W / 2, btn_y, H + stem_out - tact_h - 1]) buttons();
  for (i = [-1:1]) translate([W / 2 + i * btn_dx - 3, btn_y - 3, H + stem_out - tact_h]) { color("#333") cube([6, 6, 3.5]); color("#222") translate([3, 3, 0]) cylinder(d = 3.5, h = tact_h); }
  if ($show_shell) { color("#efe9dc") front(); color("#e6dfd0") back(); }
}
$show_shell = true;

// ---------------------------------------------------------------- ready for the plate, with a tear-off brim
module front_flat() { rotate([90, 0, 0]) front(); }
module back_flat()  { rotate([-90, 0, 0]) translate([0, -D1 - D2, 0]) back(); }
module footprint() { offset(-1) offset(1) projection(cut = true) translate([0, 0, -brim_h / 2]) children(); }
module outline_only() { difference() { offset(brim_w) children(); offset(brim_gap) children(); offset(-1) hull() children(); } }   // outside only, none in the holes
module with_brim(cx, cy) {
  children();
  linear_extrude(brim_h) {
      outline_only() footprint() children();
      intersection() {                              // the tabs that hold it on
        difference() { offset(0.6) footprint() children(); offset(-0.4) footprint() children(); offset(-1) hull() footprint() children(); }
        union() {
          for (i = [-2:2]) translate([cx + i * 10 - 0.4, cy - 60]) square([0.8, 120]);
          for (i = [-3:3]) translate([cx - 60, cy + i * 10 - 0.4]) square([120, 0.8]);
        }
      }
  }
}

// ---------------------------------------------------------------- what to show
if (part == "front") front();
else if (part == "back") rotate([-90, 0, 0]) translate([0, -D1 - D2, 0]) back();
else if (part == "buttons") buttons();
else if (part == "front_print") translate([0, 0, 0]) rotate([90, 0, 0]) front();
else if (part == "front_brim") with_brim(W / 2, -H / 2) front_flat();
else if (part == "back_brim") with_brim(W / 2, (H - SLOPE) / 2) back_flat();
else if (part == "layout") layout();
else if (part == "xray") xray();
else if (part == "xray_parts") { $show_shell = false; xray(); }
else if (part == "xray_shell") { color("#efe9dc") front(); color("#e6dfd0") back(); }
else if (part == "assembled") { color("#e9e2d3") front(); color("#d8cfbd") back();
  color("#222") translate([W / 2 - oled_win[0] / 2, face + 0.2, screen_z - oled_win[1] / 2]) cube([oled_win[0], 0.4, oled_win[1]]); }
else { color("#e9e2d3") front(); color("#d8cfbd") translate([W + 15, 0, 0]) back(); color("#b9b1a2") translate([W / 2, -30, 0]) buttons(); }
