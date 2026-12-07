// Tidbit Keyboard - a full-size, 65-key Bluetooth keyboard in the style of the old 128K keyboard.
// MX-style switches on 19.05 mm spacing, hand-wired, with a NodeMCU ESP32 and a LiPo inside.
//
// Too wide for most printers in one piece, so the top prints in two halves that meet along the gaps
// between the keys, and the bottom plate in two halves split somewhere else, so it ties them together.
//
// Parts (-D part="..."):
//   "top_left" "top_right"         the top (switch plate + walls), printed plate-side down
//   "bottom_left" "bottom_right"   the bottom plate, printed flat
//   "bezel"                        the raised frame round the keys (two halves: "bezel_left" "bezel_right")
//   "feet"                         two back feet that tilt it up
//   "cap_1u" "cap_1_5u" "cap_2u"   printable keycaps (or buy blank XDA keycaps)
//   "assembled"                    a picture of the whole thing

part = "assembled";
$fn = 40;
eps = 0.01;

u = 19.05;                  // key spacing
rows = 5;
// the layout: each row is a list of key widths (in u)
LAYOUT = [
  [1,1,1,1,1,1,1,1,1,1,1,1,1,1],          // Esc 1-0 - = Backspace
  [1,1,1,1,1,1,1,1,1,1,1,1,1,1],          // Tab Q-P [ ] \
  [1.5,1,1,1,1,1,1,1,1,1,1,1,1.5],        // Caps A-L ; ' Enter
  [2,1,1,1,1,1,1,1,1,1,1,1,1],            // Shift Z-/ Up Shift
  [1,1,1,1,2,2,2,1,1,1,1],                // Ctrl Fn Alt GUI Space Space Space Alt Left Down Right
];
LABELS = [
  ["esc","1","2","3","4","5","6","7","8","9","0","-","=","del"],
  ["tab","Q","W","E","R","T","Y","U","I","O","P","[","]","\\"],
  ["caps","A","S","D","F","G","H","J","K","L",";","'","return"],
  ["shift","Z","X","C","V","B","N","M",",",".","/","^","shift"],
  ["ctrl","fn","opt","cmd","","","","opt","<","v",">"],
];
KW = 14 * u;  KD = rows * u;
side = 10; back = 14; front = 24;          // borders round the keys (a wider front, like the old one)
W = KW + 2 * side;  D = KD + back + front;
H = 20;                                    // the case height
wall = 2.6;
plate = 4;                                 // plate thickness (1.5 mm round each switch)
r_out = 6;

function rowx(r, i) = i == 0 ? 0 : rowx(r, i - 1) + LAYOUT[r][i - 1] * u;
function keyx(r, i) = side + rowx(r, i);
function keyy(r) = front + (rows - 1 - r) * u;            // row 0 at the back

module rbox(w, d, h, r) { hull() for (x = [r, w - r]) for (y = [r, d - r]) translate([x, y, 0]) cylinder(r = r, h = h); }

// ---------------------------------------------------------------- the top: walls + switch plate (plate at the top)
module top() {
  difference() {
    rbox(W, D, H, r_out);
    translate([wall, wall, -1]) rbox(W - 2 * wall, D - 2 * wall, H - plate + 1, r_out - 2);
    // switch holes (14 mm) and the 1.5 mm ledge each one clips into
    for (r = [0:rows - 1]) for (i = [0:len(LAYOUT[r]) - 1]) {
      cx = keyx(r, i) + LAYOUT[r][i] * u / 2; cy = keyy(r) + u / 2;
      translate([cx - 7, cy - 7, H - plate - 1]) cube([14, 14, plate + 2]);
      translate([cx - 7.8, cy - 7.8, H - plate - 1]) cube([15.6, 15.6, plate - 1.5 + 1]);
    }
    // the little face, pressed into the front border (where the old logo was)
    translate([side + 4, 8, H - 0.6]) linear_extrude(1) face2d(9);
    translate([W - side - 4, 9, H - 0.6]) linear_extrude(1) text("Tidbit", size = 6, font = "Liberation Sans:style=Bold", halign = "right");
    // ports on the back: charging USB-C, the power switch, the ESP32's USB
    translate([W - 60, D - wall - 1, 5.5]) rotate([-90, 0, 0]) linear_extrude(wall + 2) offset(1.6) square([10 - 3.2, 4.4 - 3.2], center = true);
    translate([W - 82, D - wall - 1, 6]) cube([7, wall + 2, 3]);
    translate([W - 120, D - wall - 1, 2]) cube([12, wall + 2, 9]);
  }
  // screw posts under the borders
  for (p = screw_pts()) translate([p[0], p[1], 2]) difference() { cylinder(d = 7, h = H - plate - 2 + eps); cylinder(d = 2.6, h = H); }
}
function screw_pts() = [[side - 1, front / 2], [W / 2 - 40, front / 2], [W / 2 + 40, front / 2], [W - side + 1, front / 2],
                        [side - 1, D - back / 2], [W / 2 - 40, D - back / 2], [W / 2 + 40, D - back / 2], [W - side + 1, D - back / 2]];
module face2d(s) {
  difference() { offset(1.5) offset(-1.5) square([s, s]); translate([1, 1]) offset(1) offset(-1) square([s - 2, s - 2]); }
  translate([s * 0.3, s * 0.55]) square([s * 0.12, s * 0.17]);
  translate([s * 0.58, s * 0.55]) square([s * 0.12, s * 0.17]);
  translate([s * 0.28, s * 0.28]) square([s * 0.44, s * 0.09]);
}

// where the top splits: along the gaps between keys nearest the middle of each row (a zig-zag)
function split_x(r) = let(xs = [for (i = [1:len(LAYOUT[r]) - 1]) keyx(r, i)], best = [for (x = xs) abs(x - W / 2)])
  xs[search(min(best), best)[0]];
module split_shape(left) {
  pts = concat([[left ? -1 : W + 1, -1]],
               [for (r = [rows - 1:-1:0]) each [[split_x(r), r == rows - 1 ? -1 : keyy(r)], [split_x(r), r == 0 ? D + 1 : keyy(r) + u]]],
               [[left ? -1 : W + 1, D + 1]]);
  translate([0, 0, -1]) linear_extrude(H + 3) polygon(pts);
}
module top_half(left) { intersection() { top(); split_shape(left); } }

// ---------------------------------------------------------------- the bottom plate (split somewhere else)
bsplit = W / 2 + 22;
module bottom() {
  difference() {
    translate([wall + 0.3, wall + 0.3, 0]) rbox(W - 2 * wall - 0.6, D - 2 * wall - 0.6, 2, r_out - 2);
    for (p = screw_pts()) translate([p[0], p[1], -1]) { cylinder(d = 3.3, h = 4); cylinder(d1 = 6.4, d2 = 3.3, h = 1.6); }
  }
  // little front feet
  for (x = [30, W - 30]) translate([x, 14, -1.5]) cylinder(d = 10, h = 1.5 + eps);
  // a joining strip across the split, glued on top
}
module bottom_half(left) { intersection() { bottom(); translate(left ? [-1, -1, -5] : [bsplit, -1, -5]) cube([left ? bsplit + 1 : W, D + 2, 20]); } }
module feet() { for (i = [0, 1]) translate([i * 30, 0, 0]) difference() { hull() { cylinder(d = 14, h = 8); translate([0, 12, 0]) cylinder(d = 14, h = 2); } translate([0, 0, -1]) cylinder(d = 3.3, h = 20); } }

// ---------------------------------------------------------------- the raised frame round the keys (the old keyboard's well)
module bezel() {
  difference() {
    translate([side - 6, front - 6, 0]) rbox(KW + 12, KD + 12, 3, 4);
    translate([side - 0.6, front - 0.6, -1]) rbox(KW + 1.2, KD + 1.2, 5, 1.5);
  }
}

// ---------------------------------------------------------------- printable keycaps (MX stem)
module keycap(w) {
  L = w * u - 1.2; h = 7.4;
  difference() {
    hull() { translate([0, 0, 0]) rbox(L, u - 1.2, 0.01, 1.5); translate([(L - (L - 5.4)) / 2, 2.7, h]) rbox(L - 5.4, u - 1.2 - 5.4, 0.01, 2); }
    hull() { translate([1.6, 1.6, -0.01]) rbox(L - 3.2, u - 1.2 - 3.2, 0.01, 1); translate([(L - (L - 8)) / 2, 4, h - 1.6]) rbox(L - 8, u - 1.2 - 8, 0.01, 1.4); }
  }
  for (sx = (w >= 2 ? [L / 2] : [L / 2])) translate([sx, (u - 1.2) / 2, 0]) difference() {
    translate([0, 0, 0.6]) cylinder(d = 5.6, h = h - 1.2);
    translate([-2.075, -0.675, -0.1]) cube([4.15, 1.35, 4.2]);
    translate([-0.675, -2.075, -0.1]) cube([1.35, 4.15, 4.2]);
  }
}

module assembled() {
  color("#e9e2d3") top();
  color("#ddd5c4") translate([0, 0, H]) bezel();
  color("#d0c8b6") translate([0, 0, 0]) bottom();
  for (r = [0:rows - 1]) for (i = [0:len(LAYOUT[r]) - 1]) {
    x = keyx(r, i); y = keyy(r); w = LAYOUT[r][i];
    color("#a9a59c") translate([x + 0.6, y + 0.6, H + 5]) keycap(w);
    color("#4a4844") translate([x + w * u / 2, y + u / 2 - 2, H + 12.5]) linear_extrude(0.3) text(LABELS[r][i], size = len(LABELS[r][i]) > 1 ? 2.6 : 4, font = "Liberation Sans", halign = "center");
  }
}

if (part == "top_left") rotate([180, 0, 0]) top_half(true);
else if (part == "top_right") rotate([180, 0, 0]) top_half(false);
else if (part == "bottom_left") bottom_half(true);
else if (part == "bottom_right") bottom_half(false);
else if (part == "bezel_left") intersection() { bezel(); split_shape(true); }
else if (part == "bezel_right") intersection() { bezel(); split_shape(false); }
else if (part == "feet") feet();
else if (part == "cap_1u") rotate([180, 0, 0]) keycap(1);
else if (part == "cap_1_5u") rotate([180, 0, 0]) keycap(1.5);
else if (part == "cap_2u") rotate([180, 0, 0]) keycap(2);
else assembled();
