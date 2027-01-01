# Radio firmware

The radio runs MeshCore's companion firmware with a small patch. Normally the companion talks over USB or Bluetooth, and the Visor can't use either. The patch makes it talk on the XIAO's serial pins as well: D6 (TX) and D7 (RX), at 115200 8N1.

USB still works, so you can set the radio up with meshcore-cli or the MeshCore app.

## Build and flash it

You need PlatformIO. Plug the XIAO into USB, then:

```sh
cd firmware
make                 # clone MeshCore @ MESHCORE_REF into meshcore/, apply the patch, build
make upload          # flash the XIAO over USB
make MESHCORE_URL=~/Code_Repo/MeshCore-Stock   # clone from a local checkout instead of GitHub
make upload UPLOAD_PORT=/dev/cu.usbmodemXXXX   # pick the port explicitly
```

To check that it worked, ask the radio for its details. It should answer with a DEVICE_INFO frame:

```sh
tools/companion_query.py /dev/cu.usbmodemXXXX
```

This has been tested on the SB-LoRa board's XIAO, over USB and over D6/D7, with MeshCore v1.17.1.

## About the patch

`meshcore-xiao-nrf52-uart-companion.patch` adds a PlatformIO environment called `Xiao_nrf52_companion_radio_uart`. It's made for MeshCore `a366955c` (2026-09-30), which the `Makefile` pins as `MESHCORE_REF`. The build uses its own copy of MeshCore in `meshcore/`, which git ignores.

D6 and D7 are P1.11 and P1.12. MeshCore normally uses them for I2C, so the patch moves I2C to the unused internal pins 16 and 17. USB stays on through `ENABLE_USB_INTERFACE`.

I2C is moved off D6/D7 with `build_unflags`. A `-U` flag in `build_flags` doesn't work under PlatformIO: it collects `-D` defines together and emits `-U` after them, which erases the new value too.

On Apple Silicon without Rosetta, the nRF52 platform's default GCC 7.2.1 (x86_64-only) won't run. The Makefile pins PlatformIO's native GCC 14.2.1 for the build checkout instead (`TOOLCHAIN_PIN`). Stock MeshCore nRF52 releases use GCC 7, but the GCC 14 build is the one running on the SB-LoRa board.

## tools/companion_query.py

Sends a companion frame and prints the reply frames. Uses only the Python standard library.

```sh
tools/companion_query.py /dev/cu.usbmodemXXXX            # CMD_DEVICE_QUERY over the XIAO's USB
tools/companion_query.py /dev/cu.usbserial-XXXX 16 03    # over a USB-TTL adapter on D6/D7
```

## tools/fake_radio.py

A fake companion radio on a pseudo-terminal, for testing clients without transmitting. It answers the protocol with:
- device and self info, and the clock
- channels (Public, `#test`; unused slots carry stale bytes like the real firmware)
- one contact of each type, plus one with a UTF-8 name
- queued messages announced with `PUSH_MSG_WAITING`
- DM sends: `SENT`, then `PUSH_SEND_CONFIRMED` after about 2 s (never if the text contains "noack"), then an echo reply
- a channel message from "Bob" every `--chat` seconds

```sh
tools/fake_radio.py                                  # prints its pty, e.g. /dev/ttys004
../palm-client/tools/visor_bridge.py /dev/ttys004    # bridge the Visor to it
```

Type `c <text>` or `d <text>` at its prompt to inject a channel message or a DM. Note that the Visor stores what it receives from the fake radio in its real message database.
