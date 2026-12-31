# SB-LoRa rev 2 (v0.2, v0.2.1), current

The Springboard module for VisorMesh: a carrier board for a Seeed XIAO nRF52840 and a Wio-SX1262 running MeshCore, with flash for the app and a UART on the Visor's bus. **This is the current board.** The old one is in [rev1/](../rev1/README.md).

The first rev 2 board works in the Visor: it loads VisorMesh from its flash and reaches the radio over the slot. Boards marked v0.2 need U2 pins 21 and 22 bridged (see [BRINGUP.md](BRINGUP.md)); the design here has that corrected. The case is a draft.

| Path | What |
|---|---|
| [BRINGUP.md](BRINGUP.md) | Assembling and testing a board, step by step |
| [case/](case/README.md) | The 3D-printed case, for v0.2 and v0.2.1 boards alike: OpenSCAD model, STLs and drawings |
| `kicad/` | The board, at v0.2.1 (KiCad 10) |
| `renders/` | Pictures of the board |
| `netlist.py`, `make.sh`, `make_fab.py` and the other scripts | They generate the board and the fab files; `netlist.py` has the parts and connections |
| `fab/` | v0.2.1: gerbers, BOMs and placement files, made by `make_fab.py`. Not in git |
| `fab-v0.2/` | v0.2: the fab files of the boards as ordered, made with the `hw-v0.2` tag. For reference, not for a new order: they have the U2 fault |

The rest of this page is rev 2's design notes, and how to order it from [JLCPCB](#ordering-jlcpcb) or [PCBWay](#ordering-pcbway).

## Decided

### Radio: XIAO and Wio side by side, no stack

The XIAO nRF52840 and the Wio-SX1262 board keep their roles but sit flat on the carrier next to each other, instead of stacked on 2.54 mm headers. The stack is the tallest thing on rev 1. Side by side, the height is set by the XIAO's USB-C socket (about 3.2 mm) and the Wio's u.FL.

- Both are 14-pin boards the size of the XIAO. In the kit the XIAO has a male pin header that plugs into the Wio, so they separate by unplugging. The rev 1 extension is 50.4 mm wide and 24.6 mm deep, which holds two of them (about 18 x 21 mm each) with the XIAO's USB-C at the outer edge.
- The XIAO is soldered by its castellated edge pads, after its pin header is removed (or, keeping the header, through carrier holes with the plastic spacer slid off and the pins cut flush underneath). Flat on the carrier, its bottom pads are covered, so the carrier brings them out:
  - **BAT+ / BAT-** to pads for a flat pouch LiPo (the XIAO's charger still does the charging over USB-C).
  - **SWDIO / SWCLK / RST** to test pads, so the radio can be reflashed with a probe if the bootloader is lost.
  - The edge pins have no battery connection (5V is the USB input to the charger; feeding the LiPo there would put USB's 5 V on it), so BAT+/BAT- must come from the bottom pads. Under each bottom pad the carrier has a large plated hole, filled with solder from the back so it wicks up to the XIAO's pad. That joins them with no gap under the XIAO. The hole positions come from Seeed's XIAO nRF52840 v1.3 board file: BAT+/BAT- are 1.9 mm apart near the middle, the SWD pads a 2.54 mm square of four (SWDIO, SWCLK, RST, GND) toward the USB end. The fallback is a cut-out in the carrier under the pads, so wires can be soldered on from below.
- The Wio's D0 has a button to ground and a pull-up on the Wio, so its D0 pin stays unconnected (D0 is Visor-present on the XIAO).
- The Wio has a female socket on top (where the XIAO plugs in) and male pins underneath. On rev 2 its male pins go through plated holes in the carrier, with the plastic spacer slid off so the board sits flush (its underside is bare), and are cut flush underneath. Its top socket is about 8 mm tall, against about 3.2 mm for the XIAO's USB-C, and nothing plugs into it once the XIAO sits alongside, so it comes off. The easiest way is to cut the plastic body away with flush cutters, then pull each pin out with the iron and clear the holes with braid.
- The carrier wires the radio nets pin to pin, from the MeshCore `xiao_nrf52` variant:

  | XIAO pin | Net | Goes to |
  |---|---|---|
  | D1 | LORA_DIO1 | Wio |
  | D2 | LORA_RESET | Wio |
  | D3 | LORA_BUSY | Wio |
  | D4 | LORA_NSS | Wio |
  | D5 | SX126X_RXEN | Wio |
  | D8 / D9 / D10 | SCK / MISO / MOSI | Wio |
  | D6 / D7 | UART TX / RX | Visor bridge (as rev 1), not the Wio |
  | 3V3, GND | power | Wio and the XIAO-side level translators |
  | D0 | VISOR_PRESENT | slot power sensed through a translator, as rev 1 |

- The antenna is the Wio's existing flexible stick-on antenna on its u.FL. It goes inside the module case.

### Memory chip so the app loads itself

A 16-bit-wide 3.3 V NOR flash at the start of csSlot0 (CS0*), as the Springboard Development Guide requires for the module to be recognised (§2.1). With a Palm-MakeROM header and the app on it, the Visor mounts the module on insertion and switches to the app (§3.3; on Palm OS 3.5 and later the Welcome app is chosen by a ROM token, so the database can stay "VisorMesh").

- Part: Infineon S29AL008J70TFI010 (1 MB, x16, 70 ns, TSOP-48, 1.2 mm, top boot; LCSC C2759923). It replaced the S29AL016J70TFI020 (2 MB) on 2026-11-26, when that was out of stock at JLC: same family and pinout, with pin 9 (A19 on the 2 MB part, slot A20 on the board) unused. Its IDs (01h, 22DAh) and top-boot sector layout are the Am29LV800BT's. 1 MB holds the installer and the app (143 KB) with room to spare, but not the 2 MB Map basemap. The 2 MB part still fits the footprint. The pin table in `netlist.py` is checked against the datasheet.
- WE* is wired so the app can rewrite the flash itself: HotSync a new .prc to RAM, then update the module from the app.
- A write-protect jumper: JP2 in the WE# line, bridged by default, cut to protect.
- Software: only the app's own code and resources are read-only when it runs from the module. Checked: all of its data (channels, contacts, messages, beam inbox, screenshots, map) is in RAM databases on card 0, and it never writes to its own database, so nothing changes. The basic world map is in the flash too (`VisorMeshWorld`), and `map_form.c` reads it there: its database is open only while it draws, as closing it after the module is pulled would be a bus error. The alarms (`bgcheck.c`, `sb_spi.c`) point at the app's database, and they go away with the module, which is fine because the radio does too.
- Getting the app onto the flash, all from the Visor, with no chip programmer (works on the first board, 2026-12-27):
  1. `make rom` in `palm-client/` builds the image (`tools/make_rom.py`) with the installer and VisorMesh in it. The layout is Handspring MakeROM's: images made from the same files by that tool, compiled from its source, came out byte for byte the same. The header is at 0x08000000 from the card's logical base, as in MakeROM's own Springboard example.
  2. The image goes into an updater, `build/VMUpdater.prc`, installed with HotSync like any app (`make install-rom`).
  3. VM Updater checks the image, the flash's IDs, the slot's base address and the batteries, then writes and compares, and resets the Visor. It cancels the old header's signature before erasing and writes the new one last, so a write cut short leaves a module the Visor ignores, and it can be written again. The first programming works the same way.
  - The image is limited to the lower 896 KB. With the app and the basic world map it's about 550 KB. The SB-LoRa Test uses the sector above that, or on a module with no image the one at 512 KB.
- **Decided: the flash holds a small installer, and VisorMesh runs from RAM.** The Dev Guide (§1.5) says a module whose code installs interrupt handlers needs a Setup app, or the Visor soft-resets when the module is pulled, because the handler's code goes with it. VisorMesh's SB-LoRa transport installs one. So the flash's Welcome app copies VisorMesh into RAM when it's missing or older, and launches it; the app then runs exactly as it does now. The module's copy has the type `VMap` instead of `appl`, so the launcher and the alarms can't pick it over the one in RAM. "Older" goes by the database version, which the Makefile takes from the release number (0.2 is 200; releases up to 0.2 had 1), so a HotSynced development build of the same release is left alone. This also settles the RAM-and-module question above.

This takes CS0*, so the radio link moves to csSlot1 (CS1*). The flash needs about 20 address lines and all 16 data lines, so rev 2 is expected to be a 4-layer board.

### Radio link: a bus UART on CS1*

A 16550-style UART on csSlot1 replaces rev 1's SC16IS740 SPI bridge and its latch logic (U1-U3). The flash already needs the full address and data bus, so the UART costs little routing, and each register access is one bus cycle instead of several per SPI bit.

- Part: TI TL16C2550RHBR (dual UART, channel A used, 16-byte FIFOs, VQFN-32 RHB, LCSC C2653222; TI lists it as last-time-buy). It replaced the NXP SC16C650BIBS (32-byte FIFOs) on 2026-11-26, when that and the pin-compatible SC16C750B were out of stock at JLC; the TI part has a different pinout, so the board was rerouted. Channel B is idle: CSB tied inactive, RXB idle-high, CTSA/CTSB asserted. INTA is high-impedance until MCR bit 3 is set, so R5 pulls UART_INT low. **Erratum:** boards marked v0.2 take INTA from pin 21, as the datasheet's pin table says, but it's on 22, as its package drawing shows, so they need the two bridged (BRINGUP.md). v0.2.1 fixes that and changes nothing else. At 115200 baud a 16-byte FIFO fills in 1.4 ms, half the SC16C650B's margin: the rev 2 driver should set a low RX trigger level. Unlike the 16C650 it has no EFR and **no sleep mode** (IER bits 4-7 are always 0), and TI lists its supply current as up to 4 mA (at 3.6 V and 20 MHz). The slot allows 100 µA while the Visor sleeps (Dev Guide, Is1), so rev 2 is over that limit whenever it's in the slot, and software can't fix it. Measure it at bring-up; a later revision needs a UART that sleeps, or a switch on its supply.
- Wiring:
  - Strobes: the slot may assert OE*/WE* at the same moment as CS1* (Dev Guide table 6-2), but the UART wants IOR/IOW 10 ns after its CS. So the UART's CS is tied active and a SN74LVC2G32 makes IOR = OE* OR CS1* and IOW = WE* OR CS1*. Nothing else on the bus is affected: the UART only drives the data bus while IOR is low.
  - Register select A0-A2 of the UART from A1-A3 of the slot, so the registers sit at word addresses.
  - UART D0-D7 on slot D0-D7. The driver uses 16-bit reads and writes and keeps the low byte (a 68k byte access at an even address uses D8-D15).
  - The UART's INT and RESET are active high and the slot's IRQ* and RESET* are active low, so an SN74LVC2G04 inverts both.
- Clock: keep rev 1's 14.7456 MHz crystal (divisor 8 for 115200).
- Wait states: csSlot0 and csSlot1 share one setting, so it's set for the slower of the flash and the UART.
- Powered from the slot (VSB), with the level translators to the XIAO's always-on side as on rev 1.
- Software: `sb_uart.c` drives the UART and replaces rev 1's `sb_spi.c`, with `transport_sb.c` and the simulation test changed to match (2026-12-25, verified on the first board). The app no longer supports rev 1: its last version that does is v0.2. The RX trigger is 4 bytes, which leaves about 1 ms for the handler to run. The interrupt handler keeps the rules in AGENTS.md (segment 1, no globals).


## Open

- **Connector: the Hirose IC1HA order was cancelled (2026-11-17).** Candidate: 3M MCS-068SMA1-TR30, a 68-contact female PCMCIA receptacle for memory cards ("MEMPAK"), straddle mount, sold on eBay as surplus. It's a Robinson Nugent part (later 3M). The only document found is a catalogue overview page (Robinson Nugent PC Card Products p. 330, "MEMPAK Receptacles"), which gives "PCMCIA Spec, .050\" straddle mount, SMT solder tails, Standard mounting ears" with no offset on the tails; its drawing is on catalogue p. 333, which hasn't turned up. So each row is 34 tails at 1.27 mm, and the listing photos show the two rows directly above each other, with no stagger. The gap between the rows (the board thickness) isn't given, so it and the rest of the land pattern have to be measured from a sample. The same page lists MCS-068SSA1-TR30: one row of 68 SMT tails at .025\" (0.635 mm) on one side of the board, top or bottom mounting. That would suit a single-sided board of any thickness, but no stock turned up (only a broker listing for MCS-068SSA1-TR30TP with no quantity). The MCS-068SMA1 parts from eBay were ordered on 2026-11-19, and J1 is designed around them. Buy enough for every board in one order. Ruled out: a generic AliExpress 68-pin female part (single-sided, but $39 shipping and over 2 weeks, and its photos show an AMP-marked part while it's sold as "Jiansu BST"), TE 5535657 (the host-side header), Hirose IC1K-68RD-1.27SF(71) (LCSC lists it as "Connector and Ejector", which reads as the host-side socket), Hirose IC1F-68RD-1.27SF and IC9 (obsolete), Amphenol 10014744-007T and 71299-050CALF (out of production), and Amphenol 7111S1615A01LF (a SIM card tray). The Springboard uses the same 68-pin PCMCIA contacts (Dev Guide §5, §7.1), and the keying is in the module's plastic case, not the connector. The parts arrived on 2026-11-26. Checked against a rev 1 board, rev 1's pad pattern fits them (pitch, pad size and the pin split), but rev 1's 1.6 mm board is too thick: the tails measure 1.0 mm across their outer faces, so the gap between them is a little less. Still to measure: the body size, mounting ears and any pegs.
- **Case.** The keying is in the module case, so rev 2 needs a case whose key and latch match the slot, with the board held at the connector's height. A draft 3D-printed case is in [case/](case/README.md). Its in-slot part follows Handspring's Standard Module Inspection Document 80-0075-00 (outline, thinner connector end, keying slots, connector height), checked against a Memplug module; past the slot opening a bump holds the radio boards and an internal antenna. The LiPo lies flat on the back of the in-slot part, in a tray under a sliding cover, level with the bump, so the module stays slim (the back stands about 5 mm proud of the Visor's). It hasn't been printed; the label-face lip depth, the outer-end latch features, the radio heights and the cell still need measuring.
- **Board thickness: 0.8 mm.** A straddle connector sets it: the board is whatever fits between the two rows. The MCS-068SMA1's tails measure 1.0 mm across their outer faces, so the gap is a little under that. Too thick would force the tails open, so the board errs thin: 0.8 mm, about 0.85-0.9 mm over the pads with copper and finish, and solder fills the rest. Choose 0.8 mm in the JLCPCB order form (it isn't in the gerbers).
- **LiPo size.** The aim is at least a few days per charge. Estimate, to be replaced by a measurement:
  - The XIAO and SX1262 listen all the time (MeshCore companion doesn't sleep the radio): roughly 5-6 mA for the SX1262 in receive with boosted gain, plus 1-3 mA for the nRF52840 with the UART open. Transmits at 22 dBm draw about 120 mA but are short at SF10/BW500 and rare for a companion. Call it 7-10 mA on average.
  - 3 days at 10 mA is 720 mAh; with margin for usable capacity and ageing, about 1000 mAh. 500 mAh gives about 2 days.
  - Where it goes: on the back of the module, over the slot, between the recessed connector end and the radio boards. The cell lies across it, 40 mm wide and 30 mm along the slot, which leaves room for the antenna's plug and wire beside the radio boards. Chosen: Jauch LP503040JH with protection board and 50 mm leads, 5 x 30 x 40 mm, 600 mAh (Digi-Key), about 2 days at 10 mA once usable capacity is allowed for. A 603040 (6 mm, 650-700 mAh) fits too, with the back 1 mm further out. A cell under the radios (the earlier layout) would have held about 500 mAh; one over the whole back, radios included, about 1000 mAh but with the back 7.3 mm proud.
  - To measure: current into BAT+ with a meter in series, USB unplugged, over a few minutes of idle listening and one message sent.

## Netlist and layout

`netlist.py` has the parts and connections, in the same shape as rev 1's `../rev1/source/netlist.py` (rev 1 stays as built under `hw-v0.1`). The board is laid out and routed with J1 as a straddle. J1's pads and the board thickness are now set from the MCS-068SMA1. **Before ordering, check the connector body's size, ears and pegs** against the board and case (below).

- **Board:** 46.8 x 77.5 mm, centred on J1 and no wider than its ears (rev 1's springSD outline is 50.43 mm and sits 2.1 mm past the ears on the pin 1 side, which leaves no room for a case wall there). Its connector edge is 1.15 mm further in than springSD's, so that J1's face is 56.8 mm in from the slot opening, where a Memplug module's connector face is when it's seated flush with the opening. A 1.3 x 0.8 mm tab at each end of the connector edge goes into the hole in J1's ear (1.0 wide, 1.8 high, 1.5 deep, centred in the ear) to locate the connector, with a 1.0 x 0.6 mm relief cut beside each tab so the router's corner radius clears the ear. 4 layers, 0.8 mm: In1.Cu is a solid GND plane, F.Cu, In2.Cu and B.Cu carry signals, with GND pours on In2 and B. Every part is on the top except the LiPo pads (BT1), which are on the bottom under the radio boards, and J1's pins 35-68, which are on the bottom edge opposite pins 1-34. Tracks are 0.15 mm with 0.15 mm gaps, and vias are 0.5/0.25 mm, all within JLCPCB's standard 4-layer rules.
- **Build:** `make.sh` runs the whole pipeline: `set_project.py`, then `build_board.py` (placement and GND vias), then Freerouting 1.9.0, then `finish_board.py` (pours), DRC and `verify.py`. It needs KiCad 10 (the Homebrew cask), Java 21 (`openjdk@21`) and `FREEROUTING=/path/to/freerouting-1.9.0.jar`; Freerouting 2.x ignores the pass limit and never finishes. `make_fab.py fab` writes the JLCPCB gerbers zip, BOM, CPL and the hand-fit list.
- **Checks:** DRC reports 0 unconnected pads and no clearance errors. What's left is the XIAO footprint's outline silk being clipped at its pads, and warnings about the missing footprint-library table. `verify.py` checks every pad's net against the netlist, J1 against Table 5-1, J1's straddle (pins 1-34 on F.Cu, 35-68 on B.Cu, each directly opposite its partner), the flash's word mode, the UART strobes and register select, the inverters, and that only U5 and U6 cross the two power domains.
- **Renders:** `renders/`, below, made with `kicad-cli pcb render --side top|bottom -w 784 -h 1096 --background opaque`. J1's pads are rev 1's pattern.

| Top | Bottom |
|---|---|
| ![SB-LoRa rev 2, top](renders/sb-lora-rev2-top.png) | ![SB-LoRa rev 2, bottom](renders/sb-lora-rev2-bottom.png) |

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

## Bring-up

[BRINGUP.md](BRINGUP.md) has the checks for the first board, in order: radio boards, slot side on a bench supply, LiPo, J1, then the Visor (which waits for the case and the rev 2 software).

## Carried over from rev 1

- VDOCK charging option (D1, JP1).
- Level translators between the Visor's slot power and the XIAO's always-on 3V3, so neither side back-powers the other. Merge the three SN74LVC1T45 into a 74LVC2T45 plus one.
- Add test pads on the bus signals and the UART.

## What rev 1 can still tell us

Even without a connector, a bare rev 1 board can be dry-fitted in the slot to check the outline and the assumption that the top of the 50.47 mm section lines up with the slot opening. If the Hirose part does arrive, rev 1 also proves the slot bus timing and the interrupt path, though its SC16IS740 driver doesn't carry over.
