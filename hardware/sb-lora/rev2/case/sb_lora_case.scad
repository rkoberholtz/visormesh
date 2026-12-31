// SB-LoRa rev 2 case: a three-part 3D-printed Springboard module shell (base, lid, battery cover) for FDM
// (PLA/PETG, 0.4 mm nozzle). Draft: the values marked MEASURE are guesses until checked against a Visor and the parts.
//
// The in-slot part follows Handspring's Springboard Standard Module Inspection Document 80-0075-00 Rev B
// (docs/reference), checked against a Memplug module: 56.83 long, 53.83 wide at the connector end and
// 54.60 at the outer end, 5.96 thick, with the connector end 0.98 thinner on the label face for 12.1 mm,
// a keying slot in each side there, and the connector flush with the end. Numbers in brackets below
// are the drawing's balloon numbers.
//
// Frame: x across the slot, y along it with y = 0 at the connector face and the slot opening at y = slot_l,
// z into the Visor with z = 0 at the label face (flush with the Visor's back) and the inner face at mod_t.
// Seen from the back (the board's component side) with the connector down, x runs from right to left: a part
// at X in KiCad is at x = pcb_x + (122.765 - X), 122.765 being the board's right edge there.
//
// The board's top (component) side faces out (towards z = 0). The case splits at the board's top face:
// the base holds the board; the lid covers the parts and the radio boards, carries the antenna pocket, and
// has a tray on the back, over the slot, for a flat LiPo. The battery cover closes the tray: it slides in
// from the outer end on two rails and forms the bump's outer face, where the two screws hold it. The base
// and lid print leaning at 45 degrees on a long side, with supports, the cover flat on its outer face (README.md).
//
// Render one part with: openscad -D 'part="base"' -o base.stl sb_lora_case.scad  (part = base|lid|cover|both,
// or test-base|test-lid for the first 15 mm of each, to try J1 and the keying)

part = "both";
$fs = 0.2; $fa = 2;
e = 0.01;

// ---- module envelope (80-0075-00) ----
slot_l = 56.83;     // [31] length; the outer end is flush with the slot opening
mod_w0 = 53.83;     // [32] width at the connector end (plus draft)
mod_w1 = 54.60;     // [26] width at the outer end (minus draft)
slot_w = mod_w1;    // overall width, for the bump and x positions
mod_t = 5.96;       // [25] thickness (6.20 max with the optional fit pad)
end_t = 4.98;       // [14] thickness at the connector end, recessed on the label face
end_l = 12.1;       // [15] length of the thinner connector end
end_step = mod_t - end_t;
corner_r = 2.75;    // [5] plan radius of the connector-end corners
// Keying: the two sides differ (details D to G, and Figure 7-1 of the Springboard Development Guide). J1's pin 1
// side, x = 0, is notched right through to the inner face; the other side has a closed slot. Both are 0.07 to
// 0.2 roomier than nominal, inside the drawing's tolerances, for the printer.
key_d = 2.18 + 0.07;   // [7][8] depth into each side
key_l = 7.75 + 0.2;    // [6][9] length from the connector face
key_h = 1.51 + 0.14;   // [12] closed slot's height
key_z = end_step + 1.54 - 0.07;   // [11] closed slot from the recessed label face (the 1.93 [13] wall is on the inner face)
key_open_z = end_step + 2.55 - 0.16;  // [16] open notch from the recessed label face; the base keeps a tab above it, from the split
key_ch = 1.0;          // [4][10] 45-degree chamfer at the inner end
key_foot = [3.63 + 0.1, 1.75 + 0.15];  // both go deeper over the first 1.75 mm (scaled from details F and G)
lip_w0 = 49.35;     // [17] label face width at the connector end, inside the slot's lips
lip_w1 = 51.51;     // [20] label face width at the outer end
lip_h = 1.6;        // MEASURE: depth of the narrower label face (not on the drawing; nkorth's cover uses 1.6)
// Outer-end latch features [27]-[30]: a recess at each corner and a groove for the Visor's latch spring.
// The drawing doesn't say which face or how deep; MEASURE on a Memplug.
latch_x = 4.70;     // [28] groove centre from each side
latch_w = 3.58;     // [30] groove width (+4.00 allowed)
latch_l = 19;       // MEASURE: groove length from the outer end (about 19 mm on the drawing)
latch_r = [12.5, 0.90];  // corner recess width (MEASURE) and depth [29]
latch_d = 1.0;      // MEASURE: depth of the groove and recess into the inner face

// ---- board (from ../kicad/visormesh.kicad_pcb) ----
pcb_w = 46.8;                   // J1's ear width less the tab clearances, centred on J1
pcb_t = 0.8;                    // = BOARD_T in build_board.py (the MCS-068SMA1 gap)
pcb_in = 51.6;                  // in-slot section: J1's face 56.8 mm in from the opening, as on a Memplug
pcb_ext = 24.6;                 // extension past the slot opening
pcb_x = (slot_w - pcb_w) / 2;
pcb_y0 = slot_l - pcb_in;       // connector edge; J1's face is j1_d in front of it, flush with the end
pcb_y1 = slot_l + pcb_ext;      // far end, where the XIAO's USB-C is
clr = 0.25;                     // fit clearance around the board

// ---- heights ----
conn_z = mod_t - 2.80;          // [3] contact centre line, 2.80 from the inner face (detail C), so 2.18 from the label face's recess
                                // The straddle J1 centres its contacts on the board's mid-plane.
part_h = 1.25;      // tallest in-slot part (README: all 1.25 mm or less)
parts_y = 14;       // in-slot parts start this far from the connector face (C1 at about 15 mm)
xiao_lift = 2.5;    // MEASURE: gap under the XIAO: 0 flat on the board, 2.5 on its pin header (the first board)
xiao_h = 4.4;       // MEASURE: the XIAO itself, from its underside to the top of its USB-C
wio_h = 5.0;        // MEASURE: the Wio with its u.FL plug, above the board
radio_h = max(xiao_lift + xiao_h, wio_h);
under_h = 3.0;      // space below the board's radio end: pin stubs and the battery wires to BT1 (1.5 was too little)
wall = 1.6;         // bump walls and floors (4 perimeters at 0.4 mm)

pcb_top = conn_z - pcb_t / 2;   // split plane
pcb_bot = conn_z + pcb_t / 2;
parts_z = pcb_top - part_h - 0.2;   // ceiling over the in-slot parts

// ---- LiPo on the back, over the slot ----
// The cell lies on the back of the in-slot section, sunk into the lid as far as the parts allow, between
// the recessed connector end (which goes under the Visor's housing) and the radio boards.
cell = [42, 30, 5];   // Jauch LP503040JH+PCM, 600 mAh: 5 x 30 x 40, lying across the slot, plus 2 mm for the PCM and leads (MEASURE)
back_w = 47.6;          // tray width, inside the label face's lips (49.35 at the connector end)
back_y0 = end_l + 1.0;                          // tray's connector end, clear of the Visor's housing
cell_y0 = back_y0 + 1.2;
cell_y1 = cell_y0 + cell[1] + 0.6;
cell_x0 = (slot_w - cell[0]) / 2 - 0.3;
ant = [42, 10, 0.5];                            // flex 915 MHz FPC antenna, in the lid's ceiling (MEASURE the one bought)
rail = [0.8, 0.5];                              // the cover's rails: into the tray walls, and thickness
rail_foot = 1.6;                                // and under the tongue, which is what holds them on
rail_gap = 0.15;                                // clearance around them in the lid's grooves
radio_z0 = pcb_top - radio_h - 0.6;             // radio cavity's ceiling
// Cell's outer face; the cover sits on it, and slides in over the radio boards. So it's set by whichever
// stands out further: the cell on 0.8 of floor over the parts, or the lid over the antenna, with 0.4 left
// where the rail grooves cross it.
cell_z0 = min(parts_z - 0.8 - cell[2] - 0.3 - rail[1], radio_z0 - ant[2] - (rail[1] + 2 * rail_gap) - 0.4);
cell_floor = cell_z0 + rail[1] + cell[2] + 0.3;   // the cell clears the rails' feet
back_z = cell_z0 - 0.8;                         // cover's outer face: the module's back
radio_y0 = slot_l + 1.0;                        // radio cavity start, before the boards
// Antenna bay: the radio cavity goes on to the battery tray, the tray's full width and down to the board, for the
// Wio's u.FL plug, which reaches 3 mm past the slot opening (measured), and the antenna's 50 mm of wire.
bay_x = [(slot_w - back_w) / 2 + wall, (slot_w + back_w) / 2 - wall];
bay_y0 = cell_y1 + 1.2;
assert(parts_z - cell_floor >= 0.8 - e, "less than 0.8 mm of floor between the in-slot parts and the cell");
assert(parts_y >= back_y0, "in-slot parts start under the tray's connector end");
assert(cell_y1 + 0.8 <= radio_y0, "the cell reaches the radio boards");
assert(cell[0] + 0.6 + 2 * (rail[0] + 1.6) <= back_w, "tray walls too thin for the rails");
assert(key_open_z <= pcb_top || key_open_z - pcb_top >= 0.6, "the base's tab over the open keying notch is too thin to print");
assert(pcb_bot + clr <= mod_t - 0.8, "less than 0.8 mm of floor under the board");
assert(parts_y >= end_l, "in-slot parts reach the thinner connector end");

// ---- J1 body (measured MCS-068SMA1: 47.5 mm with ears, 44.5 without, 5.2 deep, 2.8 thick) ----
j1_w = 47.5 + 2 * clr; // body width with the mounting ears
j1_d = 5.2;         // body depth, all of it in front of the board edge (the board butts against its back face)
j1_tail = 2.0;      // tails reaching back over the board (rev 1's 1.83 mm pads)
j1_h = 2.8 + 0.2;   // body thickness, centred on the contacts (0.1 clearance: the lid's wall over it is about 0.7 mm)

// ---- extension bump ----
bump_y1 = pcb_y1 + clr + 4.5;                       // room for the screw bosses past the board end
bump_top = min(back_z, radio_z0 - wall);            // outermost z (negative: stands proud of the Visor)
bump_bot = pcb_bot + under_h + wall;
// USB-C on the XIAO, in the board end wall (z from the XIAO's height)
usb_x = pcb_x + 122.765 - 87.4;                     // X1 is at X 87.4 in KiCad: on the left, seen from the back
usb_z = pcb_top - xiao_lift - (xiao_h - 1.6);
usb_open = [12.6, 6.8];                             // plug overmould clearance
usb_z1 = usb_z + usb_open[1] / 2 + (xiao_lift > 0 ? 0.5 : 0);   // a header strip can be 0.5 thinner
usb_top = usb_z - usb_open[1] / 2;
usb_z0 = usb_top - cell_z0 < 0.8 ? cell_z0 - e : usb_top;       // no sliver of lid over it: the cover closes it
assert(usb_top >= cell_z0, "the USB-C opening runs into the cover");
assert(pcb_top - usb_z1 >= 0.8 || xiao_lift == 0, "too little lid under the USB-C opening");
// M2 x 12 screws (x 10 with the XIAO flat) through the cover and the lid into the base, at the bump's far corners
screw_xy = [[3.6, bump_y1 - 3.0], [slot_w - 3.6, bump_y1 - 3.0]];
screw_l = 12;
screw_head = 1.2;                                   // counterbore
screw_pilot = bump_bot - 0.5;                       // the pilot hole's end
assert(bump_top + screw_head + screw_l <= screw_pilot, "the screws are too long");
assert(bump_top + screw_head + screw_l >= pcb_top + 2.5, "the screws are too short");
// ---- battery switch (C&K PCM12SMTR, in the cell's + lead), in the end wall between the Wio and the XIAO ----
// It sits on the base's end wall as on a board, its two pegs in holes there, and the lid closes over it. The knob
// comes out through a slot at the split. Sizes are the datasheet's (16 Mar 22). Its terminals 1 and 2 are used:
// they join with the knob towards the Wio (x = 0), which a dot in the lid marks as on.
sw = [6.7, 2.6, 1.4];                               // body
sw_feet = 7.7;                                      // length over the soldering feet
sw_knob = [1.3, 1.5, 1.2];                          // knob: width, how far it stands out, its top above the seat
sw_travel = 1.5;                                    // the knob moves 0.75 each way from the middle
sw_peg = [3.0, 0.8, 0.5, 1.27];                     // pegs: spacing, diameter, length, distance behind the front
sw_pins = 5.0;                                      // width over the terminals, at the back
sw_clr = 0.2;                                       // clearance round it (half of it in front)
sw_x = 26.75;                                       // middle of the gap between the radio boards
sw_wall = 0.8;                                      // wall in front of it
sw_y1 = bump_y1 - sw_wall;                          // pocket's front
sw_y0 = sw_y1 - sw[1] - sw_clr;                     // pocket's back; behind it a rib at each end holds the body
sw_half = sw_feet / 2 + sw_clr;
sw_slot = (sw_travel + sw_knob[0]) / 2 + sw_clr;    // half the knob slot's width
assert(sw_y0 - (pcb_y1 + clr) >= 0.8, "the ribs behind the switch are too thin");
assert(usb_x - usb_open[0] / 2 - (sw_x + sw_half) >= 1.6, "the switch is too near the USB-C opening");
// the antenna, over the radio boards
ant_xy = [(slot_w - 42) / 2, pcb_y1 - 12];

module taper(w0, w1, z0, z1) {   // a slab across the slot, w0 wide at y = 0 and w1 at slot_l, centred
	hull() {
		translate([(slot_w - w0) / 2, 0, z0]) cube([w0, e, z1 - z0]);
		translate([(slot_w - w1) / 2, slot_l - e, z0]) cube([w1, e, z1 - z0]);
	}
}

module envelope() {
	difference() {
		union() {
			taper(mod_w0, mod_w1, lip_h, mod_t);
			taper(lip_w0, lip_w1, 0, lip_h + e);
		}
		// thinner connector end, on the label face
		translate([-1, -e, -1]) cube([slot_w + 2, end_l + e, end_step + 1]);
		for (s = [0, 1]) {
			xo = s == 0 ? (slot_w - mod_w0) / 2 : (slot_w + mod_w0) / 2;   // outer side at the connector end
			dx = s == 0 ? 1 : -1;
			// rounded connector-end corner
			translate([xo, 0, -1]) mirror([s, 0, 0]) difference() {
				translate([-1, -1, 0]) cube([corner_r + 1, corner_r + 1, mod_t + 2]);
				translate([corner_r, corner_r, -1]) cylinder(r = corner_r, h = mod_t + 4);
			}
			// keying: open to the inner face on J1's pin 1 side, closed on the other
			translate([xo, 0, s == 0 ? key_open_z : key_z]) mirror([s, 0, 0]) linear_extrude(height = s == 0 ? mod_t : key_h) {
				translate([-1, -1]) square([key_d + 1, key_l + 1]);
				translate([-1, -1]) square([key_foot[0] + 1, key_foot[1] + 1]);
				polygon([[-1, key_l - key_ch - 1], [-1, key_l + key_ch + 1], [key_ch, key_l]]);
			}
		}
		// outer-end latch groove and corner recess, on the inner face (MEASURE)
		for (s = [0, 1]) {
			xs = s == 0 ? 0 : slot_w;
			translate([xs, 0, 0]) mirror([s, 0, 0]) {
				translate([latch_x - latch_w / 2, slot_l - latch_l, mod_t - latch_d]) cube([latch_w, latch_l + 1, latch_d + 1]);
				translate([-1, slot_l - latch_r[1], mod_t - latch_d]) cube([latch_r[0] + 1, latch_r[1] + 1, latch_d + 1]);
			}
		}
	}
}

module bump() {               // the part past the slot opening: flat against the Visor, rounded beyond
	r = 2;
	hull() {
		translate([0, slot_l, bump_top]) cube([slot_w, r, bump_bot - bump_top]);
		for (x = [r, slot_w - r], z = [bump_top + r, bump_bot - r]) translate([x, bump_y1 - r, z]) sphere(r = r);
	}
}

module back() {               // the tray over the slot, flush with the bump
	r = 1.5;
	hull() for (x = [(slot_w - back_w) / 2 + r, (slot_w + back_w) / 2 - r], y = [back_y0 + r, slot_l + r])
		translate([x, y, back_z]) cylinder(r = r, h = -back_z + e);
}

module outer() {
	union() {
		envelope();
		bump();
		back();
	}
}

module cavities() {
	// board, with clearance
	translate([pcb_x - clr, pcb_y0 - clr, pcb_top - e]) cube([pcb_w + 2 * clr, pcb_y1 - pcb_y0 + 2 * clr, pcb_t + clr + e]);
	// in-slot parts under the lid; the lid bears on the board's long edges (0.8 mm). None sit in the
	// thinner connector end, which keeps its full lid there.
	translate([pcb_x + 0.8, parts_y, parts_z]) cube([pcb_w - 1.6, slot_l - parts_y + e, pcb_top - parts_z + e]);
	// radio boards (they start about 2.4 mm past the slot opening)
	translate([pcb_x + 0.8, radio_y0, radio_z0]) cube([pcb_w - 1.6, pcb_y1 - radio_y0 + clr, pcb_top - radio_z0 + e]);
	// antenna bay
	translate([bay_x[0], bay_y0, radio_z0]) cube([bay_x[1] - bay_x[0], radio_y0 - bay_y0 + e, pcb_top - radio_z0 + e]);
	// pins under the board
	translate([pcb_x + 0.8, slot_l + 0.5, pcb_bot - e]) cube([pcb_w - 1.6, pcb_y1 - slot_l - 0.5 - 0.8, under_h + e]);
	// the LiPo, open to the cover
	translate([cell_x0, cell_y0, cell_z0 - e]) cube([cell[0] + 0.6, cell_y1 - cell_y0, cell_floor - cell_z0 + e]);
	// its leads: through the cross wall at either end into the antenna bay, then down beside the board to BT1
	for (x = [cell_x0, cell_x0 + cell[0] + 0.6 - 4])
		translate([x, cell_y1 - e, radio_z0]) cube([4, bay_y0 - cell_y1 + 2 * e, cell_floor - radio_z0]);
	translate([1.8, radio_y0, radio_z0]) cube([pcb_x + 1.0 - 1.8, 3, pcb_bot + under_h - radio_z0]);
	// J1 body and tails at the connector end, open to the Visor's connector
	translate([(slot_w - j1_w) / 2, -1, conn_z - j1_h / 2]) cube([j1_w, pcb_y0 + j1_tail + clr + 1, j1_h]);
	// USB-C opening in the far wall
	translate([usb_x - usb_open[0] / 2, pcb_y1, usb_z0]) cube([usb_open[0], bump_y1 - pcb_y1 + 1, usb_z1 - usb_z0]);
	// battery switch: its pocket, the way through for its terminals and wires, the knob's slot, the peg holes
	translate([sw_x - sw_half, sw_y0, pcb_top - sw[2] - sw_clr]) cube([2 * sw_half, sw_y1 - sw_y0, sw[2] + sw_clr + e]);
	translate([sw_x - sw_pins / 2 - 0.4, pcb_y1, pcb_top - sw[2] - sw_clr]) cube([sw_pins + 0.8, sw_y0 - pcb_y1 + e, sw[2] + sw_clr + e]);
	translate([sw_x - sw_slot, sw_y1 - e, pcb_top - sw_knob[2] - sw_clr]) cube([2 * sw_slot, sw_wall + 1, sw_knob[2] + sw_clr + e]);
	for (s = [-1, 1])
		translate([sw_x + s * sw_peg[0] / 2, sw_y1 - sw_clr / 2 - sw_peg[3], pcb_top - e]) cylinder(d = sw_peg[1] + 0.3, h = sw_peg[2] + 0.3);
	// dot over the knob's on position
	translate([sw_x - sw_travel / 2, bump_y1 - 0.5, pcb_top - 3.2]) rotate([-90, 0, 0]) cylinder(d = 1.4, h = 1);
	// antenna pocket in the lid's ceiling
	translate([ant_xy[0], ant_xy[1], radio_z0 - ant[2]]) cube([ant[0], ant[1], ant[2] + e]);
}

module screws(top) {          // M2 self-tappers: clearance in the cover and lid, pilot in the base
	for (p = screw_xy) translate([p[0], p[1], 0]) {
		if (top) {
			translate([0, 0, bump_top - e]) cylinder(d = 2.3, h = pcb_top - bump_top + 2 * e);
			translate([0, 0, bump_top - e]) cylinder(d = 4.0, h = screw_head + e);   // head counterbore
		} else
			translate([0, 0, pcb_top - e]) cylinder(d = 1.7, h = screw_pilot - pcb_top + e);
	}
}

// The cover: everything outside the cell's outer face over the bump, and over the slot only between
// the tray walls, so the tray's walls and connector end belong to the lid.
module cover_zone() {
	translate([-10, slot_l, -50]) cube([slot_w + 20, 100, 50 + cell_z0]);
	translate([cell_x0, cell_y0, -50]) cube([cell[0] + 0.6, slot_l - cell_y0 + e, 50 + cell_z0]);
}
// The rails run along the tray's long walls, just inside the cell's outer face, each on a foot under the tongue. Their grooves in the lid
// run on to the bump's far end, where the cover slides in.
module rails(grow) {
	y1 = grow > 0 ? bump_y1 + 1 : slot_l + 1;
	for (x = [cell_x0 - rail[0] - grow, cell_x0 + cell[0] + 0.6 - rail_foot - grow])
		translate([x, cell_y0 + 0.5 - grow, cell_z0 - e]) cube([rail[0] + rail_foot + 2 * grow, y1 - cell_y0 - 0.5 + grow, rail[1] + 2 * grow]);
}

module piece(n) {             // 0 base, 1 lid, 2 cover
	intersection() {
		difference() { outer(); cavities(); screws(n > 0); }
		if (n == 0) translate([-10, -20, pcb_top]) cube([slot_w + 20, 150, 50]);
		else if (n == 1) difference() { translate([-10, -20, -50]) cube([slot_w + 20, 150, 50 + pcb_top]); cover_zone(); }
		else cover_zone();
	}
	if (n == 2) rails(0);
}

module lid() { difference() { piece(1); rails(rail_gap); } }

if (part == "base") piece(0);
else if (part == "lid") lid();
else if (part == "cover") piece(2);
else if (part == "test-base") translate([0, 0, -pcb_top]) intersection() { piece(0); translate([-5, -1, 0]) cube([70, 16, 20]); }   // split face down
else if (part == "test-lid") translate([0, 15, pcb_top]) rotate([180, 0, 0]) intersection() { lid(); translate([-5, -1, -20]) cube([70, 16, 40]); }
else { color("gold") piece(0); color("khaki") translate([0, 0, -12]) lid(); color("tan") translate([0, 0, -24]) piece(2); }   // exploded view
