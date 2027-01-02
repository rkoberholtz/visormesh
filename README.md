# VisorMesh

VisorMesh turns a Handspring Visor, a Palm OS handheld from back in the year 2001, into a full [MeshCore](https://github.com/meshcore-dev/MeshCore) companion. The UI takes inspiration from the [MeshTerm](https://meshterm.net) project, and lets you use the Visor's stylus to interact. The SB-LoRa module, also part of this project, connects the Visor directly to the Mesh, eliminating the need for it to docked to the HotSync cradle.

**[Try it in your browser](https://rkoberholtz.github.io/visormesh-web/)**, no Visor needed.

<img src="docs/images/visor-module.jpg" width="420" alt="VisorMesh running on a Visor Neo, online through the radio module in its Springboard slot">

| Home | Channel | Direct messages | World map |
|---|---|---|---|
| ![Home: pinned, channels and direct conversations](docs/images/screen-home.png) | ![The Public channel](docs/images/screen-public.png) | ![Direct messages, with delivery marks](docs/images/screen-dm.png) | ![The world map, with nodes around Philadelphia](docs/images/screen-map-world.png) |

**[Why a Visor?](#why-a-visor)** | **[What it does](#what-it-does)** | **[Where it stands](#where-it-stands)** | **[What you need](#what-you-need)** | **[Installing the app](#getting-it-onto-the-visor)** | **[Maps](#map-picker)** | **[The hardware](#the-hardware)** | **[More to read](#more-to-read)**

## Why a Visor?

I wanted a MeshCore companion I could carry every day, and the ones I tried didn't quite cut it. The LilyGo T-LoRa Pager was great, but its battery life was terrible. The Wio Tracker L1 has great battery life, but using its keyboard with a joystick wasn't enjoyable.

Then I remembered I had a Handspring Visor in a tub of old electronics somewhere. I dug it out and wondered whether a LoRa Springboard module could make it everything I wanted in a companion.

I couldn't have built this without the help of AI. The client app, the sb-lora board, the 3D printed case, and the user documentation were all made with a lot of help from Claude.

## What it does

VisorMesh covers what you'd expect from a companion app:

- Channels, direct messages and rooms, with reactions, mentions and emoji
- Messages written offline, which go out when the radio is next connected
- Contacts, repeater logins and an admin console
- A map of the nodes that share their position, which needs no connection
- Trace, packet and radio statistics screens
- Repeater administration & CLI
- Radio settings, so you don't need a phone to set it up

It also draws the MCOimg pictures sent by MeshCore Open and MCO Advanced, and you can sketch one with the stylus and send it. Songs made with [meshseq](https://github.com/gurton-thego/meshseq) play as beeps on the Visor's speaker.

| A picture in a channel | Your own sketch | A song |
|---|---|---|
| ![An MCOimg v4 picture of a bird, drawn in a channel conversation](docs/images/screen-mcoimg.png) | ![A rabbit drawn with the pen, 137 of 141 bytes](docs/images/screen-sketch-drawn.png) | ![A song in a channel, with a strip of its notes](docs/images/screen-song.png) |

The [user guide](docs/guide.md) goes through every screen. Some of its pictures come from my Visor Neo on PhillyMesh. The rest come from an emulated Visor with made-up people and messages.

## Where it stands

The app works, and I use it on a Visor Neo with the first finished module. The module loads the app onto the Visor by itself, connects to the radio, and sends and receives messages.

The sb-lora case is still a draft. I've printed a version of it, but there are some tweaks in the works. I also don't yet have the final battery in place and am using a temporary pack until one that fits my case design arrives.

The [progress log](docs/progress.md) has the full history.

## What you need

- **A Handspring Visor.** I've only tested a Visor Neo with Palm OS 3.5.2H3.
- **A radio:** a Seeed XIAO nRF52840 with a Wio-SX1262, running MeshCore with a [small patch](firmware/README.md) that adds a serial port for the Visor.
- **The SB-LoRa module**, which holds the radio in the Springboard slot. You will need to order the board from PCBWay or JLCPCB. Then, solder the radio, connector and battery yourself. Start with the [board's README](hardware/sb-lora/rev2/README.md).

You can try the app before building a module. Put the Visor in its USB cradle, and a [small bridge program](palm-client/README.md) connects it to the radio. (Currently only tested to be working from MacOS)

The radio has its own battery and does all the LoRa work. It will stay connected to the mesh while the Visor sleeps and hold the messages for the Visor to pull when it's woken up.

## Getting it onto the Visor

Download `visormesh-<version>.prc` from the [latest release](https://github.com/rkoberholtz/visormesh/releases/latest) and install it over HotSync, like any Palm app.

If you've built the module, install `VMUpdater-<version>.prc` too. Run it once with the module in the slot and it will write the app to the module's memory. From then on, plugging the module into a Visor installs VisorMesh and opens it.

To build the app yourself, see the [app's README](palm-client/README.md#build).

## Map Picker

The module comes with a basic world map: coasts, borders and cities, plus main roads and rivers in the lower 48 states and southern Canada.

For streets, you will need to make a map of your own area with the Map Picker. It runs on macOS, Windows and Linux, and only needs Python 3:

```sh
cd palm-client
python3 tools/map_picker.py
```

![The Map Picker: a blue box for the map's area and an orange one for street level, with each zoom's size](docs/images/map-picker.png)

It opens a page in your browser.

1. Drag the blue box over the whole area you want. It gets main roads, water and parks.
2. Drag the orange box over the part where you want every street. Streets take up most of the file, and the page shows the estimated size as you go.
3. Click **Build Map**. The first build of an area takes a few minutes, because it has to download the map data.
4. Install `VisorMeshMap.pdb` over HotSync. It replaces any local map already on the Visor.

The [app's README](palm-client/README.md#a-map-of-your-own-area) has more detail. Here's how the default Philadelphia map looks at each zoom:

| Zoom 10 | Zoom 11 | Zoom 12 | Zoom 13, street level |
|---|---|---|---|
| ![Zoom 10: main roads and rivers](docs/images/map-zoom-10.png) | ![Zoom 11](docs/images/map-zoom-11.png) | ![Zoom 12](docs/images/map-zoom-12.png) | ![Zoom 13: every street](docs/images/map-zoom-13.png) |

## The hardware

### The board

| Top | Bottom |
|---|---|
| ![SB-LoRa rev 2, top](hardware/sb-lora/rev2/renders/sb-lora-rev2-top.png) | ![SB-LoRa rev 2, bottom](hardware/sb-lora/rev2/renders/sb-lora-rev2-bottom.png) |

SB-LoRa is the Springboard module's board. The XIAO and the Wio sit side by side on the end that sticks out of the Visor, with the battery soldered to pads underneath. The part inside the slot has the flash memory that holds the app, and the chip that passes data between the Visor and the radio.

Rev 2 is the one to build. The [board's README](hardware/sb-lora/rev2/README.md) covers ordering it from JLCPCB or PCBWay, and [BRINGUP.md](hardware/sb-lora/rev2/BRINGUP.md) takes you through assembling and testing it.

**If your board is marked v0.2,** join pins 21 and 22 of U2 with solder, or its interrupt won't work. Newer files have this fixed.

### The case

![Case, exploded](hardware/sb-lora/rev2/case/case-exploded.png)

The case is 3D printed in three parts: a base that holds the board, a lid with room for the battery and antenna, and a sliding battery cover. A switch on the end can disconnect the battery.

It's a draft, and I'm working on adding a battery disconnect switch and improving the overall fitment of the case parts. The STL files, print settings and dimensions are in the [case's README](hardware/sb-lora/rev2/case/README.md).

## More to read

- [User guide](docs/guide.md): how to use the app
- [Changelog](CHANGELOG.md): what's new in each release
- [App README](palm-client/README.md): building, installing and testing the app
- [Design notes](docs/design.md): how it works and why
- [What's in this repo](docs/repo-layout.md)
- [Credits](docs/credits.md): the projects and data VisorMesh builds on

Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), ODbL. The world map is from [Natural Earth](https://www.naturalearthdata.com). The picture and song decoders are based on [meshcore-open](https://github.com/HDDen/meshcore-open) and [meshseq](https://github.com/gurton-thego/meshseq), both MIT licensed.
