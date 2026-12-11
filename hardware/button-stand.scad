// Stand for a Cardputer-ADV with two 30 mm snap-in arcade buttons. All sizes are in mm.
// Open in OpenSCAD (free), press F6 to render, then F7 to save an STL.
// Print both parts as shown, no supports. The body stands on its side.

part = "body";        // "body" or "lid" (the right side)

// ---- Buttons ----
hole      = 30.2;     // printed holes come out a little small
plate     = 2;        // panel thickness at the hole, thin so the clips can catch
clip_room = 38;       // the panel is thinned to `plate` out to this diameter
bezel     = 35;       // outside of the button, used to space them evenly

// ---- Cardputer slot ----
slot_length = 85;     // the Cardputer is 84 wide
slot_width  = 16.8;   // and 16 thick at the bottom edge
lip  = 2.2;           // front edge of the slot; the keys start at about 3
rest = 22;            // height of the back rest
lean = 25;            // degrees back from straight up

// ---- Box ----
wall   = 3;
cheek  = 6;           // thickness at each end of the slot
fit    = 0.2;         // space around the lid's ring: bigger = looser
plug   = 4;           // how far the lid's ring goes in
cable_z = 24;         // cable hole, measured from the left side

width   = slot_length + 2 * cheek;
gap     = (width - 2 * bezel) / 3;
centers = [gap + bezel / 2, width - gap - bezel / 2];
u = [sin(lean), cos(lean)];     // up along the Cardputer
v = [cos(lean), -sin(lean)];    // from its front to its back
$fn = 96;

// Side view: x = front to back, y = up
front = [0, 22];
top   = [36, 52];
p  = [39, 52];
p0 = p - lip * u;
q0 = p0 + slot_width * v;
q1 = q0 + rest * u;
q2 = q1 + 4 * v;
back = [90, 12];

module outline(slot = true) {
  if (slot) polygon([[0, 0], front, top, p, p0, q0, q1, q2, back, [90, 0]]);
  else      polygon([[0, 0], front, top, p, q1, q2, back, [90, 0]]);
}
module inside() { offset(delta = -wall) outline(); }

slope      = atan2(top[1] - front[1], top[0] - front[0]);
back_slope = atan2(back[1] - q2[1], back[0] - q2[0]);

module body() difference() {
  union() {
    linear_extrude(cheek) outline(false);
    linear_extrude(width - cheek) outline();
  }
  translate([0, 0, wall]) linear_extrude(width) inside();

  // Button holes, thinned from the inside
  for (z = centers) translate([(front[0] + top[0]) / 2, (front[1] + top[1]) / 2, z])
    rotate([0, 0, slope]) rotate([90, 0, 0]) {
      translate([0, 0, -1]) cylinder(h = wall + 2, d = hole);
      translate([0, 0, plate]) cylinder(h = wall - plate + 0.5, d = clip_room);
    }

  // Cable hole in the back
  translate([(q2[0] + back[0]) / 2, (q2[1] + back[1]) / 2, cable_z])
    rotate([0, 0, back_slope]) cube([14, 3 * wall, 10], center = true);
}

module lid() mirror([0, 1, 0]) {
  linear_extrude(cheek) outline(false);
  translate([0, 0, cheek]) linear_extrude(plug) difference() {
    offset(delta = -fit) inside();
    offset(delta = -fit - 2.4) inside();
  }
}

if (part == "body") body();
else lid();
