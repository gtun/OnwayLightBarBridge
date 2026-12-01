// Light bar bridge case: ESP32 DevKit + nRF24L01+ on its adapter board.
// Two parts: an open box (flat back for double-sided tape) and a press-fit lid.
//
// v4: the radio must live OUTSIDE the box. Inside a closed case the ESP32's
// heat warms the radio, its frequency drifts, and the light bar stops
// listening. So v4 adds:
//   part = "lid_wires"  a lid with a notch so the jumper wires can leave the
//                       box and the lid still closes (fits the v3 box)
//   part = "radio"      an open cradle for the radio + adapter, taped down
//                       about 1.5" (40 mm) away from the box, in open air
// The box itself is unchanged; its adapter pocket is simply left empty.
// All sizes in mm. Change the numbers below and re-export if anything is off.
//
// part = "case", "lid", "lid_wires", "radio", or "both" (case + lid side by side)
part = "both";

// ---- Your measurements ----
esp_l = 51.75;   // ESP32 board length (USB end to far end)
esp_w = 28.5;    // ESP32 board width
esp_h = 21.5;    // desk to top of the jumper plugs
ad_l  = 26;      // adapter board length
ad_w  = 18.5;    // adapter board width
radio_out = 20.5;// radio sticking out past the adapter
ad_h  = 21.5;    // desk to top of the adapter's jumper plugs

// ---- Design settings ----
wall  = 2;       // wall thickness
floor_t = 2;     // back plate thickness (taped side)
lid_t = 2;       // lid plate thickness
clear = 0.6;     // spacing used to lay out the pockets
fit   = 0.25;    // wiggle room per side inside each pocket's corner guides
// Keep the v1 box size so a lid printed for v1 still fits (set to 0 to auto-size).
keep_in_x = 55.2;
keep_in_y = 54.8;
gap   = 4;       // space between the two pockets
wire_room = 9;   // headroom above the plugs for the wires to bend over
slack = 3;       // extra length at the far end for wire slack
guide_h = 4;     // height of the corner guides that hold the boards
lid_lip = 4;     // depth of the lid's inner lip
lid_fit = 0.2;   // gap per side between lip and walls (raise if too tight)
radius = 3;      // outer corner rounding
usb_w = 14;      // USB opening width
usb_h = 11;      // USB opening height (tall, so it works whichever way up the board sits)

// ---- Derived sizes ----
auto_in_x = max(esp_l, ad_l + radio_out) + 2 * fit + 2 * clear + slack;
auto_in_y = (esp_w + 2 * fit + 2 * clear) + gap + (ad_w + 2 * fit + 2 * clear) + 2;
in_x = keep_in_x > 0 ? keep_in_x : auto_in_x;
in_y = keep_in_y > 0 ? keep_in_y : auto_in_y;
in_z = max(esp_h, ad_h) + wire_room;
out_x = in_x + 2 * wall;
out_y = in_y + 2 * wall;
out_z = in_z + floor_t;

esp_y0 = 0;                                  // ESP32 pocket starts at the inner wall
ad_y0  = esp_w + 2 * fit + 2 * clear + gap - 1;  // adapter pocket next to it
esp_cy = wall + esp_y0 + clear + (esp_w + 2 * fit) / 2;

// Everything must fit inside the box (guides are 1.2 mm thick).
esp_end_x = clear + esp_l + 2 * fit + 1.2;
ad_end_y  = ad_y0 + clear + ad_w + 2 * fit + 1.2;
radio_end_x = clear + ad_l + 2 * fit + radio_out;
assert(esp_end_x <= in_x, str("ESP32 pocket too long for box: ", esp_end_x, " > ", in_x));
assert(ad_end_y <= in_y, str("Adapter pocket too wide for box: ", ad_end_y, " > ", in_y));
assert(radio_end_x <= in_x, str("Radio too long for box: ", radio_end_x, " > ", in_x));

// ---- v4: wire notch and radio cradle ----
notch_w = 24;        // width of the wire notch in the lid (7 jumper wires side by side)
notch_d = 9;         // how far the notch reaches in from the lid's edge
cradle_fit = 0.15;   // wiggle room per side for the adapter in the cradle
cradle_guide_h = 5;  // height of the cradle's corner guides
cradle_t = 1.6;      // guide thickness
cradle_floor = 2;    // cradle base thickness (taped side)
cradle_margin = 2;   // base plate border around the guides

$fn = 48;

module rounded_box(x, y, z, r) {
  hull() for (px = [r, x - r], py = [r, y - r]) translate([px, py, 0]) cylinder(r = r, h = z);
}

// L-shaped guides at the four corners of a board footprint.
module corner_guides(x0, y0, l, w) {
  t = 1.2; arm = 6;
  for (cx = [0, 1], cy = [0, 1]) {
    px = x0 + cx * (l + t) - t;
    py = y0 + cy * (w + t) - t;
    translate([px + (cx ? -arm + t : 0), py, 0]) cube([arm, t, guide_h]);
    translate([px, py + (cy ? -arm + t : 0), 0]) cube([t, arm, guide_h]);
  }
}

module case_body() {
  difference() {
    rounded_box(out_x, out_y, out_z, radius);
    // hollow
    translate([wall, wall, floor_t]) cube([in_x, in_y, in_z + 1]);
    // USB opening, centered on the ESP32, at the near end. It runs down through
    // the back plate (open at the bottom), because the board sits on the floor
    // and a plug's plastic body is taller than the port is high.
    translate([-1, esp_cy - usb_w / 2, -1]) cube([wall + 2, usb_w, floor_t + usb_h + 1]);
    // finger notch at the far end, for lifting the lid
    translate([out_x, out_y / 2, out_z]) rotate([0, -90, 0]) cylinder(r = 4, h = wall * 3, center = true);
  }
  // board guides on the floor
  translate([wall, wall, floor_t]) {
    corner_guides(clear, esp_y0 + clear, esp_l + 2 * fit, esp_w + 2 * fit);
    corner_guides(clear, ad_y0 + clear, ad_l + 2 * fit, ad_w + 2 * fit);
  }
}

module lid() {
  lip_x = in_x - 2 * lid_fit;
  lip_y = in_y - 2 * lid_fit;
  difference() {
    union() {
      rounded_box(out_x, out_y, lid_t, radius);
      // inner lip that presses into the walls
      translate([wall + lid_fit, wall + lid_fit, lid_t])
        difference() {
          cube([lip_x, lip_y, lid_lip]);
          translate([1.6, 1.6, -1]) cube([lip_x - 3.2, lip_y - 3.2, lid_lip + 2]);
        }
    }
    // vent slots (also let the board's LEDs show through)
    for (i = [0 : 4])
      translate([wall + 8 + i * 9, out_y / 2 - 15, -1]) cube([2.4, 30, lid_t + 2]);
  }
}

// Lid with a notch on the long side next to the (now empty) adapter pocket,
// so the jumper wires can lie over the wall and out while the lid is closed.
module lid_wires() {
  difference() {
    lid();
    translate([out_x / 2 - notch_w / 2, out_y - notch_d, -1]) cube([notch_w, notch_d + 1, lid_t + lid_lip + 2]);
  }
}

// Open cradle: a base plate with corner guides around the adapter board.
// The radio sits in the adapter's socket and hangs out past the end, in open air.
module radio_cradle() {
  gl = ad_l + 2 * cradle_fit;   // inside length between guides
  gw = ad_w + 2 * cradle_fit;   // inside width between guides
  x0 = cradle_margin + cradle_t;
  y0 = cradle_margin + cradle_t;
  plate_x = x0 + gl + cradle_t + radio_out;          // plate runs under the radio too
  plate_y = 2 * (cradle_margin + cradle_t) + gw;
  rounded_box(plate_x, plate_y, cradle_floor, 2);
  translate([0, 0, cradle_floor]) {
    arm = 7;
    t = cradle_t;
    for (cx = [0, 1], cy = [0, 1]) {
      px = x0 + cx * (gl + t) - t;
      py = y0 + cy * (gw + t) - t;
      translate([px + (cx ? -arm + t : 0), py, 0]) cube([arm, t, cradle_guide_h]);
      translate([px, py + (cy ? -arm + t : 0), 0]) cube([t, arm, cradle_guide_h]);
    }
  }
  echo(str("Radio cradle: ", plate_x, " x ", plate_y, " mm base"));
}

if (part == "case") case_body();
if (part == "lid_wires") lid_wires();
if (part == "radio") radio_cradle();
if (part == "lid") lid();
if (part == "both") {
  case_body();
  translate([0, out_y + 8, 0]) lid();
}

echo(str("Outer size: ", out_x, " x ", out_y, " x ", out_z + lid_t, " mm (with lid)"));
