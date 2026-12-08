// Diffuser for the optional 16x16 LED ticker panel. All sizes are in mm.
// Open in OpenSCAD (free), press F6 to render, then F7 to save an STL.
// Print it as shown: face down, no supports.

test_piece = true;    // true = small 4x4 sample to check the fit, false = the full diffuser

// ---- Measure your panel and change these ----
pitch      = 10;      // center of one LED to the center of the next
panel_size = 160;     // outside width of the panel

// ---- Look ----
face  = 0.6;          // thickness of the front: thinner = brighter, thicker = smoother
depth = 8;            // distance from LEDs to front: more = smoother squares
wall  = 1.2;          // walls between pixels

// ---- Fit ----
gap   = 0.5;          // loose space on each side of the panel
rim   = 3;            // edge that holds the panel (the panel drops in from the back)
notch_width  = 6;     // cutouts in the walls, so they clear the small parts between the LEDs
notch_height = 1.5;

count  = test_piece ? 4 : 16;
grid   = count * pitch;
pocket = test_piece ? grid : panel_size + 2 * gap;
outer  = pocket + 4;
height = face + depth + (test_piece ? 0 : rim);
start  = (outer - grid) / 2;      // centers the pixel grid

difference() {
  cube([outer, outer, height]);

  // One square light well per LED
  for (x = [0 : count - 1], y = [0 : count - 1])
    translate([start + x * pitch + wall / 2, start + y * pitch + wall / 2, face])
      cube([pitch - wall, pitch - wall, height]);

  // Pocket for the panel
  if (!test_piece)
    translate([2, 2, face + depth]) cube([pocket, pocket, height]);

  // Cutouts, on the side that touches the panel
  for (i = [0 : count - 1]) {
    along = start + (i + 0.5) * pitch - notch_width / 2;
    from  = test_piece ? -1 : start;
    len   = test_piece ? outer + 2 : grid;
    translate([from, along, face + depth - notch_height]) cube([len, notch_width, height]);
    translate([along, from, face + depth - notch_height]) cube([notch_width, len, height]);
  }
}
