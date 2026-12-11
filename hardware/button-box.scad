// Round box for one 30 mm snap-in arcade button (Sanwa OBSF-30 style). All sizes are in mm.
// Open in OpenSCAD (free), press F6 to render, then F7 to save an STL.
// Print both parts as shown, flat side down, no supports.
//   shell: the top with the button hole and the walls (prints top-down)
//   cap:   the bottom; its ring pushes into the shell
// The cable leaves through the notch at the bottom edge; line the cap's notch up with it.
// The small hole in the cap is for pushing it out again with a pen.

part = "shell";        // "shell", "cap" or "test" (a small plate to check the button fit first)

// ---- Button ----
hole      = 30.2;      // button hole; printed holes come out a little small
plate     = 2;         // top thickness at the hole: snap-in clips need a thin panel
clip_room = 38;        // the top is thinned to `plate` out to this diameter

// ---- Box ----
outer   = 60;          // outside diameter
wall    = 2.4;
top     = 3;           // top thickness away from the hole
height  = 44;          // shell height; room under the button is height - top (41 mm)
chamfer = 1.5;         // edge around the top

// ---- Cap ----
cap_plate = 3;
ring      = 4;         // height of the ring that pushes into the shell
ring_wall = 2;
fit       = 0.15;      // space on each side between the ring and the wall: bigger = looser

// ---- Cable ----
cable_width  = 7;
cable_height = 5.5;

$fn = 120;
R  = outer / 2;
Ri = R - wall;

module shell() {
  difference() {
    rotate_extrude() polygon([
      [hole/2, 0], [R - chamfer, 0], [R, chamfer], [R, height],
      [Ri, height], [Ri, top], [clip_room/2, top], [clip_room/2, plate], [hole/2, plate]]);
    // cable notch at the open edge
    translate([R - wall - 1, -cable_width/2, height - cable_height]) cube([wall + 2, cable_width, cable_height + 1]);
  }
}

module cap() {
  rp = Ri - fit;
  difference() {
    union() {
      cylinder(h = cap_plate, r = R);
      translate([0, 0, cap_plate]) difference() {
        cylinder(h = ring, r = rp);
        translate([0, 0, -1]) cylinder(h = ring + 2, r = rp - ring_wall);
      }
    }
    translate([0, 0, -1]) cylinder(h = cap_plate + 2, d = 3.2);            // push-out hole
    translate([rp - ring_wall - 1, -(cable_width + 2)/2, cap_plate + 0.2])  // notch in the ring
      cube([ring_wall + 2, cable_width + 2, ring]);
  }
}

module test() {
  difference() {
    cylinder(h = plate, d = 44);
    translate([0, 0, -1]) cylinder(h = plate + 2, d = hole);
  }
}

if (part == "shell") shell();
else if (part == "cap") cap();
else test();
