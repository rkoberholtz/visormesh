# SB-LoRa rev 2 case

A three-part 3D-printed Springboard module shell for the rev 2 board, for FDM printing (PLA or PETG, 0.4 mm nozzle). **Draft:** the lid has been printed (in PETG, see [Print settings](#print-settings)), its fit isn't confirmed, and the values marked MEASURE in `sb_lora_case.scad` are guesses.

![Exploded view from the back: battery cover, lid, base](case-exploded.png)

## Parts

- `sb_lora_case.scad`: the parametric model (OpenSCAD).
- `sb-lora-case-base.stl`: holds the board.
- `sb-lora-case-lid.stl`: covers the parts and the radio boards, with a pocket for a flexible antenna, and has the LiPo tray on the back.
- `sb-lora-case-cover.stl`: the battery cover, which also forms the bump's outer face.
- `label_drawings.py`: draws the labelled views below from the STLs (`uv run --with numpy --with matplotlib label_drawings.py`).
- `dimension_drawings.py`: draws the dimensioned sheets, with the numbers from the model, and stops if one doesn't match an edge in the STLs (run the same way, after rebuilding them).

Rebuild the STLs after changing a parameter:

```sh
openscad -D 'part="base"' -o sb-lora-case-base.stl sb_lora_case.scad
openscad -D 'part="lid"' -o sb-lora-case-lid.stl sb_lora_case.scad
openscad -D 'part="cover"' -o sb-lora-case-cover.stl sb_lora_case.scad
```

## Names of the features

![Each part, labelled](case-labels-parts.png)

![Cross-sections through the Wio, the XIAO, the keying and the battery tray, labelled](case-labels-sections.png)

## Dimensions

One sheet per part and one for the assembled case, in millimetres: [base](case-dimensions-base.png), [lid](case-dimensions-lid.png), [battery cover](case-dimensions-cover.png), [assembled](case-dimensions-assembled.png).

![Assembled case, dimensioned](case-dimensions-assembled.png)

## Shape

- **In the slot:** the outside follows Handspring's *Springboard Standard Module Inspection Document* 80-0075-00 Rev B (`docs/reference/handspring_80-0075-00_RevB_standard_module_inspection.pdf`), which agrees with a Memplug module. It is 56.83 mm long, 53.83 mm wide at the connector end and 54.60 mm at the outer end, and 5.96 mm thick. For its last 12.1 mm the connector end is 4.98 mm thick, recessed 0.98 mm on the label face. There it has R2.75 corners and the keying, 2.18 deep and 7.75 long with a 1 mm lead-in, which **differs from side to side** (the drawing's details D to G, and Figure 7-1 of the *Springboard Development Guide*). On J1's pin 1 side (the Wio's) it's a notch from 2.55 below the recessed label face, open to the inner face. On the other side it's a closed slot, 1.51 high, 1.54 below that face. Both go 3.63 deep over the first 1.75 mm (scaled from the drawing, which doesn't give the sizes). They're cut 0.07 to 0.2 mm roomier, inside the drawing's tolerances. The label face narrows (49.35 to 51.51 mm) for the slot's lips. J1's face is flush with the end, with its contacts 2.80 mm from the inner face (3.16 mm below the Visor's back), on the board's mid-plane.
- **The bump:** past the slot opening, a box, flat against the Visor and rounded beyond, holds the XIAO and the Wio above the board. It allows for a XIAO left on its pin header, 2 to 2.5 mm off the board, as on the first one (`xiao_lift`). Past the module's inner face it stands 2.2 mm, for 3 mm of space under the board (`under_h`) for the pin stubs and the battery wires.
- **The LiPo:** a flat cell (`cell`: a Jauch LP503040JH with protection board, 600 mAh, 5 x 30 x 40 mm, given 42 mm for its leads) lies across the back of the in-slot part, in a tray sunk into the lid as far as the radio boards allow: the cover slides in over them, so their height sets how far the back stands out. It runs from just past the recessed connector end, which goes under the Visor's housing, to the antenna bay. The tray is 47.6 mm wide, inside the slot's lips. Its leads go through the cross wall, at either end, into the antenna bay, then down past the board's edge to the BT1 pads underneath.
- **Size:** the back is flat from the tray to the bump's end and stands 7.2 mm proud of the Visor's back. Assembled, the case is 54.6 x 86.2 x 15.4 mm at the bump and 13.2 mm over the slot. With the XIAO flat on the board (`xiao_lift = 0`, `screw_l = 10`) it's 1.65 mm thinner.
- **Split:** the case splits at the board's top face, and the battery cover is a third part. The base and lid print leaning at 45 degrees, with supports, and the cover flat on its outer face without (see [Print settings](#print-settings)). The lid bears on the board's long edges. The cover slides in from the bump's far end, its two rails running in grooves along the tray's walls, and two M2 x 12 self-tapping screws at the far corners hold all three parts together. The XIAO's USB-C is reached through the far end, by an opening that the cover closes on one side. Seen from the back with the connector end down, it's on the left, over the XIAO.
- **Battery switch:** a C&K PCM12SMTR slide switch in the cell's + lead, in the end wall between the Wio and the XIAO, where it can be reached with the module in the Visor. It sits on the base's end wall with its two pegs in holes, and the lid closes over it (`sw_*`). The knob stands about 0.6 mm out of a slot beside the USB-C opening, for a fingernail, and a dot in the lid marks its on side, towards the Wio. See [Fitting the switch](#fitting-the-switch).
- **Antenna:** a pocket for a 42 x 10 mm 915 MHz FPC antenna on the lid's ceiling, over the radio boards, fed from the Wio's u.FL. The plug reaches about 3 mm past the board's slot opening line, so the radio cavity goes on to the battery tray, 10.7 mm past the line, 44.4 mm wide and down to the board: the antenna bay (`bay_x`, `bay_y0`), which also holds the antenna's 50 mm of wire.

## Before printing the real case

1. **Check against a Memplug** the parts the drawing leaves open: how deep the narrower label face is (`lip_h`, 1.6 mm from nkorth's cover), and the outer-end latch features: which face the 3.58 mm grooves 4.70 mm from each side and the 0.90 mm corner recesses are on, and how deep and long they are (`latch_*`, now 1.0 mm deep into the inner face).
2. **Thin walls:** at the connector end the lid's wall over J1 is about 0.7 mm, the base's tab over the open keying notch 0.6 mm, and between J1 and the keying on each side about 0.65 mm. Print the two test pieces (step 6), the first 15 mm, to check they come out and that J1 fits.
3. **Measure the radio boards and the LiPo:** the gap under the XIAO (`xiao_lift`, 2.5 for its header strip), the XIAO from its underside to the top of its USB-C (`xiao_h`, 4.4), the Wio with its u.FL plug above the carrier (`wio_h`, 5.0), and the cell when it arrives (`cell`). A cell up to 42 mm across the slot, with its leads, and 30 mm along it fits; its thickness sets how far the back stands out, and its leads have to reach BT1, about 60 mm if they leave from the middle of the cell's end (the Jauch's are 50 mm). The + lead goes by way of the switch, so it needs more wire (see [Fitting the switch](#fitting-the-switch)).
4. **Rails:** print the cover and lid and check the cover slides in. The rails stand 0.8 mm out from the cover's tongue and are 0.5 mm thick, each on a 1.6 mm foot under the tongue, with 0.15 mm clearance.
5. **Check the Visor's top end:** the bump sits against it, so make sure it clears the IR window and the stylus.

6. **Check the keying in the slot** with `sb-lora-case-test-base.stl` and `sb-lora-case-test-lid.stl`, the first 15 mm of each: hold them together and try them in the Visor.

## Fitting the switch

Optional: without a switch, solder both leads straight to BT1. The slot is then just a 3.2 x 1.4 mm hole.

The switch is in the cell's + lead only. Off disconnects the cell completely. **The cell only charges with the switch on**; with USB plugged in, the XIAO runs either way.

1. Insulate the cell's + lead until it's soldered: the cell is always live.
2. Use terminals 1 and 2, the pair 3 mm apart. Leave terminal 3 empty: it's the one 1.5 mm from its neighbour. With the pegs down and the knob pointing away from you, terminal 1 is on the right (the Wio's side, once it's in).
3. Check with a meter, before wiring: 1 and 2 should beep with the knob at terminal 1's end, and not at the other.
4. Solder the cell's + lead (extended to about 70 mm) to one, and about 95 mm of insulated wire to the other. Sleeve both joints: the board's edge is about 0.4 mm behind them. The switch is small, so be quick with the iron.
5. Set the switch on the base's end wall, pegs in the holes. Run both wires down the gap between the Wio and the XIAO, flat on the board, and keep bare wire off test points TP1 to TP4 there.
6. The second wire goes round through the battery wire channel, with the cell's - lead, to BT1's **+** under the board.
7. Close the lid over it. The knob should slide freely both ways.

If you already have a printed base, only the lid has to be printed again: trim the switch's pegs flush and the lid's pocket holds it. The cover hasn't changed.

The wire lengths are estimates from the model, and none of this has been printed or fitted yet.

## Print settings

0.2 mm layers, 4 perimeters (the bump walls are 1.6 mm), 20% infill.

**Base and lid: on a long side, leaning at 45 degrees, with supports.** The lid printed successfully this way in PETG on a Bambu Lab X1 Carbon. The base hasn't been confirmed.

1. Stand the part on one of its 86 mm long sides, then tilt it 45 degrees about that side. In Bambu Studio: Lay on Face, then Rotate. It should be about 46 mm tall (lid) or 42 mm (base), with its full length along the bed.
2. Turn on supports, and use an outer brim of about 6 mm.
3. In PETG, use dry filament and a clean textured plate at 75-80 °C.
4. Afterwards, clear any support from the rail grooves, the J1 pocket and the keying, and go gently around the 0.7 mm wall over J1.

Either way up works out in the slicer. These use the least support (X1C 0.20 mm Standard profile in OrcaSlicer, PLA, tree supports), but which way up the successful lid was isn't recorded:

| Part | Split face | Tree supports | The other way up |
|---|---|---|---|
| Base | up | 0.3 g | 0.5 g |
| Lid | down | 0.4 g | 0.7 g |

**What didn't work:** the lid standing on its outer end, 86 mm tall. It failed repeatedly about a third of the way up, when the tall, thin tree supports came off the bed. Don't print the base or lid flat on the split face without supports either: the board pocket and radio cavity are then ceilings about 47 mm wide.

**Cover:** flat, outer face down, no supports.
