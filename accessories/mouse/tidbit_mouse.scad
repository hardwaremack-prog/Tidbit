// Tidbit Mouse - a one-button Bluetooth mouse shaped like the old boxy one.
// ESP32-C3 SuperMini + PMW3610 optical sensor + one big microswitch + a small LiPo.
//
// Parts (-D part="..."):
//   "top"     the shell with the big button built in (a flexing flap). Print it top-face down.
//   "base"    the bottom: sensor window, posts for the boards, the switch block. Print flat.
//   "assembled" / "layout"   pictures
//
// Check the PMW3610 module and its lens before printing: the sensor's lens should end up about
// 2.4 mm above the desk (lens_gap). Change sensor_post_h if yours sits differently.

part = "assembled";
$fn = 40;
eps = 0.01;

L = 98;          // length (y: 0 = your palm, L = the front with the button)
Wd = 61;         // width
Hm = 31;         // height
r = 7;
wall = 2;
base_t = 2.2;    // the bottom plate

// the button: a flap in the top, hinged at the back, free at the front
btn = [38, 30];  btn_front = 8;     // size, and how far its front edge is from the shell's front
slot = 1.2;

// inside
sensor_board = [31.5, 23.5];  sensor_post_h = 4.0;   lens_window = [15, 11];  sensor_y = 44;   // the board lies sideways
switch_body = [12.8, 5.8, 6.5];                      // Omron D2F-01F style microswitch
c3 = [22.6, 18];                                     // ESP32-C3 SuperMini
batt = [30, 20, 6];                                  // 602030 LiPo, 500 mAh

module rrect(w, d, rr) { offset(rr) offset(-rr) square([w, d]); }
module body(inset = 0) {
  hull() {
    translate([inset, inset, inset > 0 ? base_t : 0]) linear_extrude(1) rrect(Wd - 2 * inset, L - 2 * inset, r - inset);
    translate([inset + 3, inset + 3, Hm - 1 - inset]) linear_extrude(1) rrect(Wd - 2 * inset - 6, L - 2 * inset - 16, r - 3);   // flat top, set back at the front
    translate([inset + 3, L - inset - 6, Hm - 9 - inset]) linear_extrude(1) rrect(Wd - 2 * inset - 6, 3, 1.5);                 // the sloped front
  }
}
module top() {
  difference() {
    body(0);
    body(wall);
    translate([-1, -1, -1]) cube([Wd + 2, L + 2, base_t + 1]);                      // the base goes here
    // the button flap: a U-shaped slot, so it flexes at the back
    bx = (Wd - btn[0]) / 2; by = L - btn_front - 16 - btn[1];
    translate([0, 0, Hm - 5]) linear_extrude(10) difference() {
      translate([bx - slot, by]) square([btn[0] + 2 * slot, btn[1] + slot]);
      translate([bx, by]) square([btn[0], btn[1]]);
    }
    // a shallow line across the back of the button, so it bends there
    translate([bx, by - 0.6, Hm - 0.8]) cube([btn[0], 1.2, 1]);
    // charging USB-C at the front, where the old cord came out
    translate([Wd / 2, L - 1, base_t + 3.2]) rotate([-90, 0, 0]) linear_extrude(wall + 3) offset(1.6) square([10 - 3.2, 4.4 - 3.2], center = true);
    // the face on top, near your palm
    translate([Wd / 2 - 4, 12, Hm - 0.6]) linear_extrude(1) face2d(8);
  }
  // the nub under the button that presses the switch
  bx = (Wd - btn[0]) / 2; by = L - btn_front - 16 - btn[1];
  translate([Wd / 2, nub_y(), Hm - wall - 3.5]) cylinder(d = 4, h = 3.5 + 0.6);
  // screw posts
  intersection() { body(0); for (p = posts()) translate([p[0], p[1], base_t]) difference() { cylinder(d = 6.5, h = Hm); cylinder(d = 2.4, h = Hm - base_t - 4); } }
}
function nub_y() = L - btn_front - 16 - 12;          // where the button presses the switch
function posts() = [[8, 10], [Wd - 8, 10], [8, L - 16], [Wd - 8, L - 16]];
module face2d(s) {
  difference() { offset(1.4) offset(-1.4) square([s, s]); translate([0.9, 0.9]) offset(0.9) offset(-0.9) square([s - 1.8, s - 1.8]); }
  translate([s * 0.3, s * 0.55]) square([s * 0.12, s * 0.17]);
  translate([s * 0.58, s * 0.55]) square([s * 0.12, s * 0.17]);
  translate([s * 0.28, s * 0.28]) square([s * 0.44, s * 0.09]);
}

module base() {
  difference() {
    union() {
      linear_extrude(base_t) offset(-0.3) rrect(Wd, L, r);
      // posts the sensor board screws onto (M2), lifting it so the lens sits right
      for (dx = [-1, 1]) translate([Wd / 2 + dx * (sensor_board[0] / 2 - 2.5), sensor_y, 0]) cylinder(d = 5, h = base_t + sensor_post_h);
      // the microswitch block, under the button's nub
      translate([Wd / 2 - switch_body[0] / 2 - 2, nub_y() - switch_body[1] / 2 - 2, 0]) difference() {
        cube([switch_body[0] + 4, switch_body[1] + 4, Hm - wall - 3.5 - switch_body[2] - 1.2]);
        translate([2, 2, Hm - wall - 3.5 - switch_body[2] - 1.2 - 3]) cube([switch_body[0], switch_body[1], 10]);
      }
      // a fence for the battery and one for the C3 board
      translate([2.5, 10.5, 0]) difference() { cube([batt[0] + 3, batt[1] + 3, base_t + 3]); translate([1.5, 1.5, base_t]) cube([batt[0], batt[1], 10]); }
      translate([Wd - c3[0] - 5.5, 12, 0]) difference() { cube([c3[0] + 3, c3[1] + 3, base_t + 2]); translate([1.5, 1.5, base_t]) cube([c3[0], c3[1], 10]); }
      // rails for the USB-C charger board at the front
      for (dx = [-9.9, 8.7]) translate([Wd / 2 + dx, L - wall - 28, 0]) cube([1.2, 26, base_t + 2]);
    }
    // the sensor's window (the lens pokes into it)
    translate([Wd / 2 - lens_window[0] / 2, sensor_y - lens_window[1] / 2, -1]) cube([lens_window[0], lens_window[1], base_t + 2]);
    for (dx = [-1, 1]) translate([Wd / 2 + dx * (sensor_board[0] / 2 - 2.5), sensor_y, -1]) cylinder(d = 1.8, h = 20);
    // screw holes (countersunk from below)
    for (p = posts()) translate([p[0], p[1], -1]) { cylinder(d = 2.8, h = 5); cylinder(d1 = 5.6, d2 = 2.8, h = 1.6); }
    // the power switch, underneath
    translate([Wd / 2 - 3.5, 8, -1]) cube([7, 3, base_t + 2]);
    // pockets for stick-on PTFE mouse feet
    for (p = [[Wd / 2, 6, 30, 4], [Wd / 2, L - 7, 30, 4]]) translate([p[0] - p[2] / 2, p[1] - p[3] / 2, -eps]) cube([p[2], p[3], 0.4]);
  }
}

module assembled() {
  color("#efe9dc") top();
  color("#ddd5c4") base();
}
module layout() {
  color("#efe9dc") intersection() { top(); translate([-1, -1, -1]) cube([Wd / 2 - 8, L + 2, 50]); }
  color("#ddd5c4") base();
  color("#1b5fa8") translate([Wd / 2 - sensor_board[0] / 2, sensor_y - sensor_board[1] / 2, base_t + sensor_post_h]) cube([sensor_board[0], sensor_board[1], 1.6]);
  color("#444") translate([Wd / 2 - 7, sensor_y - 5.5, base_t + 0.4]) cube([14, 11, sensor_post_h - 0.4]);
  color("#2a2a2a") translate([Wd / 2 - switch_body[0] / 2, nub_y() - switch_body[1] / 2, Hm - wall - 3.5 - switch_body[2] - 1.2]) cube(switch_body);
  color("#2e7d4f") translate([Wd / 2 - 8.6, L - wall - 27, base_t]) cube([17.2, 27, 1.6]);
  color("#c9ccd2") translate([Wd / 2 - 4.5, L - wall - 7, base_t + 1.6]) cube([9, 7, 3.2]);
  color("#c9ccd2") translate([4, 12, base_t]) cube(batt);
  color("#1b2a4a") translate([Wd - c3[0] - 4, 13.5, base_t]) cube([c3[0], c3[1], 1.6]);
}

if (part == "top") rotate([180, 0, 0]) top();
else if (part == "base") base();
else if (part == "layout") layout();
else assembled();
