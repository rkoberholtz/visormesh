# SB-LoRa rev 2

SB-LoRa is the Springboard module for VisorMesh. It holds a Seeed XIAO nRF52840 and a Wio-SX1262 running MeshCore, with flash memory for the app and a UART that connects the radio to the Visor.

This is the current board, and the one to build. The first one works in a Visor Neo: it loads VisorMesh from its flash and reaches the radio over the slot.

| Top | Bottom |
|---|---|
| ![SB-LoRa rev 2, top](renders/sb-lora-rev2-top.png) | ![SB-LoRa rev 2, bottom](renders/sb-lora-rev2-bottom.png) |

**If your board is marked v0.2,** you need to bridge pins 21 and 22 of U2, or its interrupt won't work. [BRINGUP.md](BRINGUP.md#the-v02-fault) shows where they are. The files here are for v0.2.1, which has this fixed.

## Building one

1. **Get the connector first.** J1 is a 3M MCS-068SMA1-TR30, a 68-pin PCMCIA socket that's sold as surplus. The first ones came from eBay. Buy enough for every board you plan to build.
2. **Order the board** from [JLCPCB](#ordering-jlcpcb) or [PCBWay](#ordering-pcbway), with the small parts assembled. PCBWay will assemble a single board, and JLCPCB wants at least two.
3. **Get the parts you fit yourself:** a XIAO nRF52840, a Wio-SX1262 and a LiPo battery. The case is drawn around a Jauch LP503040JH, 600 mAh, with its protection board.
4. **Put the firmware on the XIAO.** See the [firmware README](../../../firmware/README.md).
5. **Assemble and test it** with [BRINGUP.md](BRINGUP.md). It goes in an order that catches faults before they get hard to fix.
6. **Print the [case](case/README.md).** Don't put a bare board in a Visor: the case is what stops it going in upside down or off to one side.

You should be comfortable soldering fine pitches. J1's pins are 1.27 mm apart, on both sides of the board.

The UART has no sleep mode, so the module draws more from the Visor than the Springboard limit allows while the Visor is asleep. Take the module out when you aren't using it.

## What's in this folder

| Path | What |
|---|---|
| [BRINGUP.md](BRINGUP.md) | Assembling and testing a board, step by step |
| [case/](case/README.md) | The 3D-printed case, for v0.2 and v0.2.1 boards |
| [design-notes.md](design-notes.md) | Why the board is the way it is: parts, connector, layout and battery size |
| `kicad/` | The board at v0.2.1 (KiCad 10) |
| `renders/` | Pictures of the board |
| `netlist.py`, `make.sh`, `make_fab.py` and the other scripts | They generate the board and the fab files. `netlist.py` has the parts and connections |
| `fab/` | The v0.2.1 fab files, made by `make_fab.py`. Not in git |
| `fab-v0.2/` | The fab files of the v0.2 boards as ordered, for reference. Don't order from these: they have the U2 fault |

## Ordering (JLCPCB)

Order from a tagged commit, so the fab files can be made again.

**1. Make the files.** From `hardware/sb-lora/rev2/`:

```sh
./make.sh            # only if the board changed: place, route, DRC, verify.py (KEEP_ROUTES=1 keeps the routes)
python3 make_fab.py fab
```

`fab/` gets a gerbers zip, BOM and CPL for each of JLCPCB (`*_jlcpcb.*`) and PCBWay (`*_pcbway.*`), the hand-fit list, `check_top_copper_1to1.pdf` and `assembly_top.pdf` (pin 1 of every part with an orientation ringed, with a table saying where it is). It isn't in git. The two zips and the two CPLs are the same files under each assembler's name; the BOMs differ.

**2. Check the radio footprints.** Print `check_top_copper_1to1.pdf` at 100 % (actual size, not "fit to page"). Check the board outline measures 46.8 mm across, then lay the XIAO and the Wio on their footprints: every pad should sit under its castellation or pin.

**3. The board.** Upload `visormesh_gerbers_jlcpcb.zip` and set:

| Option | Setting |
|---|---|
| Layers | 4 |
| Size | 46.8 x 77.5 mm (read from the gerbers) |
| Quantity | 5 (the minimum) |
| **Thickness** | **0.8 mm.** Not in the gerbers, and the default is 1.6 mm. J1's rows are 1.0 mm apart across their outer faces, so 1.6 mm won't fit |
| Stack-up | the default for 0.8 mm |
| Surface finish | ENIG: flat pads for the 0.5 mm TSOP and QFN and for J1's straddle |
| Copper | 1 oz outer, 0.5 oz inner (the default) |
| Via covering | tented (the default) |
| Min via / track | 0.25 mm drill, 0.15/0.15 mm: within the standard rules, no extra options |
| Order number | "Remove" or leave it; there's no reserved spot on the silkscreen |

If JLC's review asks about copper at the board edge, or about the two small tabs on the connector edge, both are intentional: J1's pads run to the edge, and the 1.3 x 0.8 mm tabs go into J1's ear holes. Ask them not to pull the pads back or trim the tabs.

**4. Assembly.** Turn on PCB assembly, top side only, for 2 or more of the 5 boards.

- Upload `visormesh_bom_jlcpcb.csv` and `visormesh_cpl_jlcpcb.csv`. All 25 parts are on the top. Check that every line found its LCSC part and has stock, especially U1 (S29AL008J70TFI010, C2759923) and U2 (TL16C2550RHBR, C2653222), which are low-stock extended parts. Expect extended-part fees for the flash, the UART, the crystal and some of the logic.
- **Check the placement preview before paying.** The CPL has no rotation corrections yet, so look at each IC's pin 1 against the silkscreen triangle: U1 (pin 1 top left, beside the triangle), U2 (QFN, pin 1 dot), U3-U6 (SC-70 and VSSOP, which KiCad and JLC often disagree on), Y1 and D1 (cathode bar). Fix any that are off in the preview, and note the corrections here for next time.
- If JLC wants tooling holes or edge rails, take rails, but none on the J1 edge: breaking a rail off there would tear J1's edge pads and the tabs. Holes in the board itself would land on parts.

**5. After ordering.** Tag the commit (`git tag hw-v0.2.1`) and add the order to `docs/progress.md`.

**Fitted by hand** (`hand_fit_parts.csv`): J1 (pushed on with the board's tabs in its ear holes, then both rows soldered), the XIAO (flat on its castellated pads; on its pin header it sits about 2 mm up, so BAT+ needs a wire, see BRINGUP.md step 5; the draft case allows for it), the Wio (pins through, cut flush), the LiPo, and the test points. JP2 is bridged and JP1 open from the factory.

## Ordering (PCBWay)

PCBWay will assemble a single board, where JLC wants 2 or more. They buy the parts from distributors (Digi-Key, Mouser and the like) rather than LCSC, so the BOM carries manufacturer part numbers. The gerbers and CPL are the same as JLC's.

**1. Make the files** as in JLC's step 1, then check the radio footprints as in step 2.

**2. The board.** Upload `visormesh_gerbers_pcbway.zip` and set the same options as JLC's step 3: 4 layers, **0.8 mm** (not the default), ENIG, 1 oz outer copper, tented vias. Quantity 5 (you pay for the bare boards; only the assembled count can be 1). In the remarks, say that J1's pads run to the board edge and the two small tabs on the connector edge are intentional, and not to pull the pads back or trim the tabs. Set the minimum hole size to 0.25 mm: the vias are drilled 0.25 mm, below PCBWay's 0.3 mm default.

When PCBWay asks for the layer order, top to bottom:

| Layer | Gerber file | Carries |
|---|---|---|
| L1 (top) | `visormesh-F_Cu.gtl` | parts and signals |
| L2 | `visormesh-In1_Cu.g1` | solid GND plane |
| L3 | `visormesh-In2_Cu.g2` | signals, GND pour |
| L4 (bottom) | `visormesh-B_Cu.gbl` | J1 pins 35-68, LiPo pads, signals, GND pour |

The stack-up is their default for 4 layers at 0.8 mm; nothing is impedance controlled.

**3. Assembly.** Choose turnkey assembly, top side only, quantity 1, and upload `visormesh_bom_pcbway.csv` and `visormesh_cpl_pcbway.csv`.

- The BOM lists the 25 placed parts by manufacturer part number, with LCSC's number as a cross-reference, and J1, the XIAO, the Wio and the LiPo as do-not-place. The passives' descriptions give the full spec, so PCBWay may substitute an equivalent; accept that for the resistors and capacitors, but not for U1, U2 or Y1.
- **U1 and U2 are the risk.** U2 (TL16C2550RHBR) is last-time-buy at TI and U1 is low-stock. If the quote can't source them, buy them from LCSC (C2759923, C2653222) and send them to PCBWay as customer-supplied parts; their order form has an option for it.
- Upload `assembly_top.pdf` with the assembly files, as the assembly drawing.
- PCBWay's engineers check every part's orientation against the silkscreen and send a confirmation before building. Don't approve until you've checked it against `assembly_top.pdf`: U1-U6 and Y1 pin 1, and D1's cathode bar toward the J1 edge.
- No edge rail on the J1 edge, as for JLC.
- Expect a setup and stencil fee, and a longer lead time than JLC because the parts are bought for the order.

**4. After ordering:** tag the commit and add the order to `docs/progress.md`, as for JLC.
