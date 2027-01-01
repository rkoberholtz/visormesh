# The VisorMesh app

This is the Palm OS side of VisorMesh. It covers installing the app, building it, making maps, and testing with a radio over USB. To learn how to use the app, see the [user guide](../docs/guide.md).

**[Install](#install-on-the-visor)** | **[Build](#build)** | **[World map](#the-world-map)** | **[Your own map](#a-map-of-your-own-area)** | **[Radio over USB](#use-a-radio-over-usb)** | **[No hardware](#test-without-hardware)** | **[Code layout](#code-layout)** | **[Troubleshooting](#troubleshooting)**

## Install on the Visor

If you just want to use the app, download `visormesh-<version>.prc` from the [latest release](https://github.com/rkoberholtz/visormesh/releases/latest) and install it with your usual HotSync software.

If you've built the SB-LoRa module, install `VMUpdater-<version>.prc` as well, then run VM Updater with the module in the slot. It writes the app and the world map to the module. [Step 7 of the bring-up guide](../hardware/sb-lora/rev2/BRINGUP.md#7-visormesh-on-the-module) has the details.

### From a Mac

On macOS you need pilot-link to talk to the Visor's USB cradle. Homebrew no longer has it, so build it from [the original author's repo](https://github.com/desrod/pilot-link). You don't need a driver.

```sh
brew install autoconf automake libtool pkg-config libpng readline popt
git clone https://github.com/desrod/pilot-link.git ~/src/pilot-link
cd ~/src/pilot-link
git checkout 6d696653   # the commit the patch below was made against
git apply /path/to/visormesh/palm-client/tools/pilot-link-darwin-usb-open-retry.patch
./autogen.sh --prefix=$HOME/.local --enable-conduits && make -j"$(sysctl -n hw.ncpu)" && make install
```

**Don't skip the patch.** macOS holds on to the Visor for a moment when it appears on USB. Without the patch, pilot-link gives up straight away and the Visor says it couldn't connect to the desktop.

Then, in `palm-client/`, run one of these and press the HotSync button on the cradle when it asks:

```sh
make install         # build the app and install it
make install-rom     # build VM Updater and install it
make install-world   # the app and the world map, for a Visor without the module
```

The Makefile uses `~/.local/bin/pilot-xfer` if it's there.

### From Linux

Use the kernel's `visor` driver, and pass the port: `make install PORT=/dev/ttyUSB1`.

## Build

```sh
make          # the app: build/visormesh.prc
make test     # the tests that run on your computer
make rom      # VM Updater, with the module's contents inside: build/VMUpdater.prc
```

You only need Docker. If the Palm compiler (`m68k-palmos-gcc`) isn't installed, `make` builds a Docker image that has it and does the work in there. The first run takes a minute or two. The image is for Intel processors, so Apple Silicon Macs run it under emulation, which is fine for something this small.

The app is written in C with prc-tools-remix (GCC 2.95 for m68k) and PilRC, against the Palm OS 3.5 SDK. `tools/install_toolchain.sh` pins the versions, and the `Dockerfile` and the release builds both use it.

Your editor will complain that it can't find `PalmOS.h`, because the SDK only exists inside the image. Run `make editor` to copy the headers to `.sdk/`.

## The world map

The module comes with a basic world map, `resources/VisorMeshWorld.pdb`. If you don't have the module, `make install-world` installs it along with the app. It takes 324 KB of the Visor's memory.

To make it again from Natural Earth's data, run `make world-map`. That needs [uv](https://docs.astral.sh/uv/). `tools/make_world_map.py` describes the file format.

## A map of your own area

The Map Picker makes a street map of any area from OpenStreetMap data. It runs on macOS, Windows and Linux, and only needs Python 3.

```sh
python3 tools/map_picker.py
```

It opens a page in your browser.

1. Drag the blue box over the area to cover. It gets main roads, water and parks at every zoom. You can also move the map to a place and click **Fit to view**.
2. Drag the orange box over the part that should have every street at the closest zoom.
3. Check the estimated size. Streets take up most of it, and a Visor Neo has 8 MB for everything.
4. Click **Build Map**. The picker downloads the map data and draws the tiles. The public server it uses is sometimes busy, in which case it waits and tries again.
5. Install the finished map, `VisorMeshMap.pdb`. It's saved in `~/VisorMeshMap`, and the page offers it as a download. Use `pilot-xfer -p usb: -i VisorMeshMap.pdb`, or Palm Desktop's Install Tool on Windows. It replaces the local map on the Visor.

Downloaded data is kept in `~/.visormesh/map-cache`, so each place is only fetched once.

To get the Philadelphia map without the picker, run `make map` and then `make install-map`.

## Use a radio over USB

You don't need the module to run VisorMesh with a real radio. A program on your Mac, `tools/visor_bridge.py`, can pass data between the Visor in its USB cradle and a MeshCore companion radio.

1. Connect the radio to the Mac. Use either the XIAO's own USB port, or a 3.3 V USB serial adapter on its D6 and D7 pins.
2. Start the bridge with the radio's port:

   ```sh
   tools/visor_bridge.py /dev/cu.usbmodemXXXX      # the XIAO's own USB port
   tools/visor_bridge.py /dev/cu.usbserial-XXXX    # an adapter on D6/D7
   ```

3. In VisorMesh, open Node, set Link to USB and tap **Connect**.

The bridge prints every message that goes either way, which makes it the first place to look when something goes wrong. To run it in the background, use `tools/bridge.sh start`, and `stop`, `status` or `log` after that.

The bridge and HotSync can't use the cradle at the same time. The `make install` commands stop the bridge for you.

## Test without hardware

For the radio, `firmware/tools/fake_radio.py` pretends to be a companion radio, so you can send messages without transmitting anything. See the [firmware README](../firmware/README.md#toolsfake_radiopy).

For the Visor, you can use [CloudpilotEmu](https://cloudpilot-emu.github.io/app) with a Palm OS 3.5 ROM, such as one from a Palm IIIx or m100. It doesn't support Handspring devices as it comes. With no radio attached, Connect should say "No reply from radio" or give a port error.

## Code layout

| Path | What's there |
|---|---|
| `src/main.c` | Startup and the event loop |
| `src/*_form.c` | The screens, one file each |
| `src/session.c` | The conversation with the radio |
| `src/protocol.c`, `src/protocol2.c` | MeshCore's companion messages |
| `src/transport_srm.c`, `src/transport_sb.c` | The links to the radio: serial or USB, and the module |
| `src/messages.c`, `src/contacts.c`, `src/channels.c` | What's stored on the Visor |
| `src/ui/` | Drawing, text, emoji and lists |
| `resources/visormesh.rcp` | Forms, menus and alerts |
| `module/` | The module's installer, and VM Updater |
| `tests/` | The tests that run on your computer |
| `tools/` | The bridge, the map makers and the build checks |

The app is bigger than one 32 KB Palm code segment, so read `src/sections.h` before adding code. [AGENTS.md](../AGENTS.md) lists the other Palm OS traps we've run into.

The app's creator ID is `VMsh`. HotSync keeps a backup of it on your computer.

## Troubleshooting

### HotSync fails on a Mac

If the Visor says "The connection between your handheld computer and the desktop could not be established", check that pilot-link was built with the patch. The error underneath is `kIOReturnExclusiveAccess` (`0xe00002c5`), and the patch keeps trying for up to 2 seconds.

To see what pilot-link is doing, rebuild it with `make CPPFLAGS="-DPI_DEBUG=1"`, then run it with `PILOT_DEBUG="DEV SLP" PILOT_DEBUG_LEVEL=DEBUG`. Without that flag its macOS USB code logs nothing.

A USB hub between the Visor and the Mac is fine.

### How the USB link behaves

These are useful to know if you're working on the bridge:

- The app opens the Neo's `HsUd` serial driver, and the Visor only appears on USB after that. The app waits a second, then retries sends that time out (`serErrTimeOut`, 0x0305) while the bridge attaches.
- `HsUd` sends on the Visor's HOTSYNC USB port (2), not GENERIC (1). The bridge reads the port list (vendor request `0x03`), listens on every port and replies on the one the Visor used.
- The USB endpoints stall briefly when the link opens or closes. The bridge clears them (`libusb_clear_halt`) and carries on.

The Ports screen lists the Visor's serial drivers. On a Neo they include `A8xZ` Serial, `HaSA` USB/Serial, `HsUc` USB Console, `HsUd` USB and `HsUr` USB RemoteFS.
