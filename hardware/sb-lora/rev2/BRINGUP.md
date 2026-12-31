# SB-LoRa rev 2 bring-up

A step-by-step plan for the first rev 2 board, in the order to prove it. Each step only needs the ones before it to have passed, so stop at the first failure and use the "If not" column. The design is in [README.md](README.md); rev 1 has its own [plan](../rev1/BRINGUP.md).

Steps 1 to 5 are bench work and can be done now. Step 6, in the Visor, waits for a printed case and for software that isn't written yet.

What you need: a multimeter, a 3.3 V bench supply with a current limit, four 10 k resistors, solder braid, and a scope or frequency counter if you have one.

**Directions** here are with the chip side up and the J1 edge toward you. Pin 1 of U1, U3, U4, U5 and U6 is then top left, and pins count down the left side and up the right.

| Name | What it is | Where to probe it |
|---|---|---|
| GND | Ground | TP4 (marked G) |
| VSB | 3.3 V from the Visor's slot | C1, left pad (C1 is the lone capacitor below the board's name) |
| 3V3X | 3.3 V from the XIAO, always on | XIAO 3V3: right column, 3rd from the outer edge |

## 1. Radio boards

| Check | Expect | If not |
|---|---|---|
| XIAO 3V3 to GND, and XIAO 5V to GND, no power | No beep | A solder bridge at the XIAO's or the Wio's pins |
| XIAO to Wio, pins 2 to 6 of both columns | Each beeps to the pin in the same position | A bad joint on that pin |
| USB-C plugged in, antenna on: 3V3 at the Wio | About 3.3 V | Unplug it. A short, or a bad 3V3 or GND joint |
| `firmware/tools/companion_query.py /dev/cu.usbmodemXXXX` | A DEVICE_INFO reply. The firmware stops before this if the Wio doesn't start, so a reply covers both boards | Port missing: a charge-only cable, or the XIAO held in reset (TP3, marked RS, should read about 3.3 V). Port there but no reply: the Wio's joints |
| `... 38 02` (packet counts), twice, a minute apart | The received count, the first number after `18 02`, goes up | Antenna, or a quiet mesh |

**Passed 2026-12-23** on the first board: v1.17.1, radio settings kept, packets received at -43 dBm with no errors, and one zero-hop advert counted as sent. Nobody has checked that another node heard it.

Ask before sending anything on PhillyMesh.

## 2. Slot side, no power

Unplug USB. No LiPo and no J1 yet: J1 is hard to replace, so the board has to prove itself first.

| Check | Expect | If not |
|---|---|---|
| Pin 1 of U1-U6 and Y1, and D1's bar, against `fab/assembly_top.pdf` | All match | Don't power it: that part has to be turned |
| VSB to GND | No beep; the reading climbs as the capacitors charge | A bridge at a chip or capacitor on the slot side |
| VSB to 3V3X | No beep | A bridge at U5 or U6, the only parts on both supplies |
| J1 pads 17 (top) and 51 (bottom) to VSB | Beep | A broken trace |
| J1 pads 1, 34 (top) and 35, 36, 67, 68 (bottom) to GND | Beep. 36 and 67 are the card-detect pins | A broken trace. Without 36 and 67 the Visor won't see the module |
| J1 pads 18 and 52 (VDOCK) to GND, VSB and XIAO 5V | No beep | JP1 must be open |
| JP2, pad to pad | Beep | JP2 is cut, so the flash can't be written |

## 3. Slot side, bench power

**First hold the bus idle.** With no Visor attached, the chips' control inputs float, and the flash and the UART could both drive the data bus at once. Tack a 10 k resistor from VSB to each of these J1 pads: **7** (CS0\*) and **9** (OE\*) on top, **42** (CS1\*) and **58** (RESET\*) on the bottom. WE\* already has a pull-up, R4.

Set the supply to 3.3 V with a 50 mA limit, and connect it to C1: + to the left pad, - to the right. Leave the XIAO unpowered.

| Check | Expect | If not |
|---|---|---|
| Supply current | Steady, well under the limit. Probably a few mA, up to about 20: that's an estimate, so write down the figure | Off at once if it hits the limit. Look for a warm part, then check rotations and bridges |
| U1 pin 37 and U4 pin 5 | 3.3 V | An open VSB joint |
| U4 pin 1 (UART INT) | About 0 V, held by R5 | R5, or a bridge at U4 |
| U4 pin 6 (IRQ\*) | About 3.3 V, so the module isn't asking for an interrupt | U4 |
| U4 pin 4 (UART reset) | About 0 V. Short J1 pad 58 to GND and it goes to about 3.3 V | U4, or the resistor on pad 58 |
| U3 pins 3 and 7 (the UART's write and read strobes) | About 3.3 V, both idle | U3, or the resistors on pads 9 and 42 |
| Y1 with a 10x probe, at C7's lower pad | 14.7456 MHz | Y1, C6, C7 or U2. A 1x probe can stop the crystal by itself |

**Then both supplies together**, to check that neither side feeds the other. Plug USB into the XIAO, antenna on.

| Check | Bench supply on | Bench supply off and disconnected | If not |
|---|---|---|---|
| VSB | 3.3 V | Close to 0 V (under about 0.3 V) | The XIAO is feeding the slot side: U5, U6 or a bridge |
| XIAO D0 (left column, 1st): "Visor present" | About 3.3 V | About 2.9 V | See below |
| XIAO D7 (right column, 7th) | About 3.3 V | About 3.3 V, held by R1 | R1, or U5 |
| U6 pin 3 (radio's data to the UART) | About 3.3 V | Close to 0 V | U6, or the XIAO's D6 joint |

D0 doesn't drop to 0 V because the firmware treats it as a button and turns on the XIAO's own pull-up (about 13 k), which wins over R3 (100 k). So today's firmware can't tell whether the Visor is there. Nothing depends on that yet; it would take a firmware change. If D0 reads near 0 V, the firmware sees its button held down: look for a short on that pin.

Finally, unplug everything, take the four resistors off, and clean J1's pads with braid until they're flat. J1's two rows have to slide over the board.

## 4. J1

Do this before the LiPo goes on, so nothing on the board is live. Unplug USB and the bench supply.

Push J1 on with the board's two tabs in its ear holes, check it's straight and fully home, tack one tail at each end of each row, check again, then solder both rows.

**Neighbours:** test each tail against the next, along both rows. None should beep except **35-36** and **67-68**, which are both GND pairs. Take most care at 16-17-18 (IRQ\*, VSB, VDOCK).

**Joints:** touch one probe to J1's tail and the other to the chip's leg, so the test covers both solder joints. The flash reads as junk if even one address or data line is open, so do them all.

Top row, pins 1 to 34, pin 1 on the **right**:

| J1 pin | Signal | Should beep to |
|---|---|---|
| 2 | D3 | U1 pin 35 |
| 3 | D4 | U1 pin 38 |
| 4 | D5 | U1 pin 40 |
| 5 | D6 | U1 pin 42 |
| 6 | D7 | U1 pin 44 |
| 7 | CS0\* | U1 pin 26 |
| 8 | A10 | U1 pin 7 |
| 9 | OE\* | U1 pin 28, U3 pin 1 |
| 10 | A11 | U1 pin 6 |
| 11 | A9 | U1 pin 8 |
| 12 | A8 | U1 pin 18 |
| 13 | A13 | U1 pin 4 |
| 14 | A14 | U1 pin 3 |
| 15 | WE\* | U3 pin 5 |
| 16 | IRQ\* | U4 pin 6 |
| 19 | A16 | U1 pin 1 |
| 20 | A15 | U1 pin 2 |
| 21 | A12 | U1 pin 5 |
| 22 | A7 | U1 pin 19 |
| 23 | A6 | U1 pin 20 |
| 24 | A5 | U1 pin 21 |
| 25 | A4 | U1 pin 22 |
| 26 | A3 | U1 pin 23 |
| 27 | A2 | U1 pin 24 |
| 28 | A1 | U1 pin 25 |
| 30 | D0 | U1 pin 29 |
| 31 | D1 | U1 pin 31 |
| 32 | D2 | U1 pin 33 |

Bottom row, pins 35 to 68, directly under 1 to 34:

| J1 pin | Signal | Should beep to |
|---|---|---|
| 37 | D11 | U1 pin 36 |
| 38 | D12 | U1 pin 39 |
| 39 | D13 | U1 pin 41 |
| 40 | D14 | U1 pin 43 |
| 41 | D15 | U1 pin 45 |
| 42 | CS1\* | U3 pin 2, U3 pin 6 |
| 46 | A17 | U1 pin 48 |
| 47 | A18 | U1 pin 17 |
| 48 | A19 | U1 pin 16 |
| 49 | A20 | U1 pin 9 |
| 58 | RESET\* | U1 pin 12, U4 pin 3 |
| 64 | D8 | U1 pin 30 |
| 65 | D9 | U1 pin 32 |
| 66 | D10 | U1 pin 34 |

Pins 29, 33, 43-45, 50, 53-57 and 59-63 aren't used. U2's pads are under its body and too fine to probe safely; its data and address lines are shared with U1, and step 6 tests its joints.

Then repeat step 2's checks that VSB, GND and 3V3X don't beep to each other.

## 5. LiPo

1. Unplug USB.
2. Trim the Wio's pins flush underneath, so nothing can pierce or short the cell.
3. Join the XIAO's BAT+ contact to the board. It's on the XIAO's underside, over the oval hole farther from the USB end, and that hole is its only connection. BAT- needs nothing: it's ground, which the XIAO's GND pin already joins.
   - **XIAO flat on the board:** fill the BAT+ hole with solder **from the back**. Flux, a fine tip held in the hole for a few seconds, and enough solder to wick up to the XIAO's pad.
   - **XIAO on its pin header** (the plastic strip leaves a gap of about 2 mm, which solder won't cross): use a wire thinner than 0.8 mm, such as a resistor leg. Tin one end, put it through the hole on to the XIAO's gold pad with flux, and heat the wire until it takes. Then solder it to the hole's rim on the back and trim it flush. Done this way on the first board.

   The BAT- hole is 1.9 mm away, so keep solder and wire off it. The four round holes by the USB end are for reflashing with a probe and can stay empty.
4. Check that **+** to **-** on the back doesn't beep. (A beep from a hole to its pad only tests the board's own track, not the joint to the XIAO.)
5. With no cell fitted, plug USB in and measure from **+** to **-**: the XIAO's charger should give about 4 V, perhaps jumping about. 0 V means the BAT+ joint hasn't reached the XIAO. Unplug USB again.
6. Check the cell's polarity with a meter. Don't trust the lead colours.
7. Solder one lead at a time to the **+** and **-** pads on the back, with the other lead's end covered. If you're fitting the case's battery switch, the + lead goes by way of it: see [Fitting the switch](case/README.md#fitting-the-switch).

| Check | Expect | If not |
|---|---|---|
| 3V3X with USB unplugged | About 3.3 V | The BAT+ joint hasn't reached the XIAO's pad, or the cell is flat or its protection has tripped (plug USB in for a minute) |
| `companion_query.py ... 38 00` with USB plugged in | Bytes 3 and 4 of the reply (after `18 00`), low byte first, are the cell's voltage in mV: within about 0.1 V of the meter | With no cell the reading is meaningless, so check the joints |

Optional: average current with a meter in series with the cell's + lead, USB unplugged. README.md estimates 7 to 10 mA, about two days from 600 mAh.

## 6. In the Visor: not yet

Two things have to exist first:

- **The case.** The shape that stops a module going in upside down or off to one side is in the case, not on J1. A bare board can put the slot's supply on the wrong pins, so don't plug one into a Visor.
- **The rev 2 software.** The Slot link and Options > SB-LoRa Test are written for the rev 2 UART in versions after 0.2, and verified on the first board (2026-12-25). Version 0.2 and earlier are for rev 1's SC16IS740: on a rev 2 board their results mean nothing.

The rev 2 test checks these in order. A flash failure doesn't stop the UART checks; any other failure ends the test:

| Test | Good | What a failure would point to |
|---|---|---|
| Slot | The OS reports a module and gives two chip-select windows | CD1\*/CD2\* (36, 67), or J1 not seated |
| Flash ID | 000122DA (01h and 22DAh), 1 MB | CS0\*, OE\*, WE\*, JP2, or an address or data line |
| Flash data and address lines | "ok". It writes to one 64 KB sector at 80000h (E0000h once VM Updater has written the module), only if that's blank, and leaves it blank | The lines it names. Of two shorted together it may name only one |
| UART scratch register | 55h and AAh read back | CS1\*, U3, U2's joints, A1-A3 or D0-D7 |
| UART loopback at 115200 | Every byte back | No clock: Y1, C6, C7 |
| Interrupt | "ok": the UART raises one and the Visor's handler runs. If not, the Radio step polls instead | "didn't arrive": the path U2 pin 21 to U4 pin 1, U4 pin 6 to J1 pin 16, or a bridge from J1 pin 16 to 15 or 17. "Didn't raise it": U2 |
| Radio | DEVICE_INFO from the XIAO | U5, U6, or the XIAO's D6 and D7 joints |

**Known fault on boards marked v0.2: bridge U2 pins 21 and 22.** (v0.2.1 has it fixed.) TI's datasheet gives INTA as pin 21 in its table but pin 22 in the RHB package drawing, and the board used 21. On the first board the UART raised its interrupt and it never left U2; with the bridge it reaches the Visor (2026-12-25). Every v0.2 board needs it, best done before J1 goes on. Pins 21 and 22 are neighbours on U2's right side, 4th and 3rd of 8 from the top, so a solder bridge joins them. It's safe: the other pin is INTB, which floats because channel B is never set up. Don't bridge on to 23 (RTSA, an output) or 20 (A1).

## 7. VisorMesh on the module

Works on the first board (2026-12-27). `make rom` in `palm-client/` builds `build/VMUpdater.prc`; `make install-rom` HotSyncs it. Releases after 0.3 include it ready built.

1. Quit VisorMesh, put the module in, and open VM Updater. It should say "On the module: nothing".
2. Tap Write Module. It takes well under a minute, and the Visor resets.
3. Take the module out and put it back. VisorMesh should open by itself.

If the module ever makes the Visor misbehave when it goes in, hold the Up button while inserting it, which the Dev Guide (§3.3) says skips the module's software, then open VM Updater and write it again. VM Updater can be deleted afterwards.

Two things only a real board can show: that a message wakes a sleeping Visor (the driver holds IRQ\* with the UART's THR empty interrupt), and what the module draws while the Visor sleeps. The UART has no sleep mode, so expect a few mA against the slot's 100 µA limit, and take the module out when it isn't in use.

A blank flash is expected at first: with no valid header on it, the Visor shouldn't find an app on the module (untested).

Always disconnect or close VisorMesh before pulling a module out.

## What to write down

Step 3's supply current and crystal frequency, step 5's cell voltage and average current, and anything that didn't match these tables.
