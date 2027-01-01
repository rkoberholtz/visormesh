# VisorMesh

**[Overview and progress](#overview-and-progress)** | **[VisorMesh app](#visormesh-app)** | **[Map Picker](#map-picker)** | **[PCB](#pcb)** | **[Case](#case)**

## Overview and progress

A MeshCore client for the Handspring Visor (Palm OS 3.5.2H3.0).

The Visor works as a terminal for a MeshCore **companion radio**. The radio (a Seeed XIAO nRF52840 with a Wio-SX1262) handles LoRa, routing and crypto. The Visor only speaks the companion framing protocol over a byte stream. The radio sits on a custom Springboard module with its own LiPo, so it keeps meshing while the Visor sleeps.

See [docs/design.md](docs/design.md) for the architecture and the reasons behind each decision, and [docs/progress.md](docs/progress.md) for the current status and log.

### Progress

![SB-LoRa milestones](docs/images/progress.svg)

The Palm app works over the Visor's USB cradle, through a bridge on a Mac to the radio's UART, and now with the radio in the Springboard slot, on the first SB-LoRa rev 2 board. The module's milestones:

1. **Palm app over USB:** conversations, channels, contacts, node settings and a map, running on a Visor Neo.
2. **Radio firmware:** MeshCore's companion firmware patched to also talk on the XIAO's D6/D7 UART.
3. **Rev 1 built:** boards made by JLCPCB (`hw-v0.1`). Its connector part went obsolete and the 1.6 mm board is too thick for the replacement, so it stays a test board.
4. **Rev 2 designed:** 4 layers, 0.8 mm, around the measured MCS-068SMA1 connector, with flash so the app loads when the module goes in. DRC clean.
5. **Rev 2 ordered:** fab files for JLCPCB and PCBWay, see [ordering](hardware/sb-lora/rev2/README.md#ordering-pcbway).
6. **Rev 2 assembled:** connector, XIAO, Wio and LiPo fitted by hand.
7. **Visor sees the module:** the slot reports the card and the flash ID reads back.
8. **App loads from the module's flash** on insertion: VM Updater writes it there, and it opens when the module goes in.
9. **Radio over the slot:** it connects, loads contacts and receives messages through the Springboard UART.
10. **Case and daily use:** the 3D-printed case fitted, and the module in everyday use.

The dated log is in [docs/progress.md](docs/progress.md).

### Repo layout

| Path | What |
|---|---|
| `hardware/sb-lora/rev2/` | SB-LoRa Springboard carrier board, rev 2 (current): KiCad, fab outputs (JLCPCB and PCBWay), generator scripts. See its [README](hardware/sb-lora/rev2/README.md) |
| `hardware/sb-lora/rev1/` | Archive: the first board, no longer used. See its [README](hardware/sb-lora/rev1/README.md) |
| `hardware/sb-lora/rev2/case/` | The module's 3D-printed case: OpenSCAD model, STLs and drawings. See its [README](hardware/sb-lora/rev2/case/README.md) |
| `firmware/` | MeshCore companion firmware patch for the XIAO (UART on D6/D7 plus USB), build Makefile, bench query tool and a fake radio |
| `palm-client/` | VisorMesh, the Palm OS client: MeshTerm-style conversations, channels, contacts, node settings. Talks to the radio through the Springboard slot, or over the Visor's USB cradle through a bridge on a Mac. See its [README](palm-client/README.md) |
| `docs/guide.md` | User guide to the app |
| `docs/design.md` | Architecture, protocol notes and decisions |
| `docs/progress.md` | Status, milestones and a dated log |
| `docs/upstream-issues.md` | Problems found in pilot-link, PilRC/prc-tools and MeshCore, with evidence and workarounds, ready to report |
| `docs/reference/` | Third-party reference: Handspring Springboard dev guide and mechanical spec, the Handspring SDK (`HsExt.h`, Springboard docs and tools), springSD v1.1 hardware |

### Versioning

App releases are tagged `v*` and listed in [CHANGELOG.md](CHANGELOG.md). Hardware revisions are tagged in git (`hw-v0.1`, `hw-v0.2`, ...), so the files that went to fab for each order stay recoverable. Each board's README records its revision and status.

## VisorMesh app

The Palm OS client, in [palm-client/](palm-client/README.md): conversations, channels, contacts, node settings and a map.

### Getting it onto the Visor

- **Over HotSync:** install `visormesh.prc` like any Palm app. Each release has a built copy, and `make` in `palm-client/` builds one ([how](palm-client/README.md#build)).
- **On the module:** VM Updater writes the app to the SB-LoRa module's flash, so it installs and opens when the module goes in. `make rom` builds it, and releases from v0.3.1 on include it.
- **A map of the world** comes with the module: coasts, borders and cities, with main roads and rivers in the lower 48 states and southern Canada. The Map screen uses it when there's no map of your own area, and Map > Local/World Map switches between them.
- **A map of your own area** is a separate database, made with the [Map Picker](#map-picker).

### Screenshots

Palm OS screens are 160 x 160, shown here at 2x. Some were taken on a Visor Neo on PhillyMesh, the rest on an emulated Visor with made-up people and messages.

| Home | Channel | Direct messages | Contacts |
|---|---|---|---|
| ![Home: pinned, channels and direct conversations](docs/images/screen-home.png) | ![The Public channel](docs/images/screen-public.png) | ![Direct messages, with delivery marks](docs/images/screen-dm.png) | ![Contacts, favourites first](docs/images/screen-contacts.png) |

| Find Messages | World map | Repeater | Radio Stats |
|---|---|---|---|
| ![Messages with the text written](docs/images/screen-find.png) | ![The world map, with nodes around Philadelphia](docs/images/screen-map-world.png) | ![A repeater's page: advert, key and what was heard directly](docs/images/screen-repeater.png) | ![The radio's battery, traffic and noise floor](docs/images/screen-stats.png) |

The [user guide](docs/guide.md) goes through each screen.

MCOimg pictures from MeshCore Open and MCO Advanced are drawn in the conversation, and a tap shows one enlarged:

| Picture in a channel | Enlarged |
|---|---|
| ![An MCOimg v4 picture of a bird, drawn in a channel conversation](docs/images/screen-mcoimg.png) | ![The same picture enlarged, in greys](docs/images/screen-mcoimg-view.png) |

Pictures can be sent too: Options > Send Picture... opens a sketch screen, and what's drawn there goes out as an MCOimg v4 picture (channel data on a channel, `im4:` text in a DM). The count at the top is how much of a message it takes.

| Sketch screen | Drawn, ready to send |
|---|---|
| ![The empty sketch screen: pen, line, box and oval, fill, colour and width](docs/images/screen-sketch.png) | ![A rabbit drawn with the pen, 137 of 141 bytes](docs/images/screen-sketch-drawn.png) |

sq1 songs from [meshseq](https://github.com/gurton-thego/meshseq), as `sq1:` text or channel data, show as one line ("[song 0:12]"), and a tap plays the first voice as beeps on the Visor's speaker.

| A song | Playing |
|---|---|
| ![A song in a channel, 8 seconds long](docs/images/screen-song.png) | ![The same song while it plays](docs/images/screen-song-playing.png) |

### Credits

The MCOimg picture decoder (`palm-client/src/mcoimg.c`) follows the MCOimg v3 reference and its JavaScript codec in [HDDen/meshcore-open](https://github.com/HDDen/meshcore-open). Its palette greys (`src/mcoimg_tab.h`) and test fixtures (`tests/mcoimg_fixtures.h`) are generated from that repository's files by `palm-client/tools/mcoimg_tables.py`. The MCOimg v4 decoder and drawing (`src/mco4.c`, `src/mco4_draw.c`) are ported from the same repository's Dart codec and painter, and their test vectors (`tests/mco4_vectors.tsv`) are made by that codec (`palm-client/tools/mco4_vectors/`). The MCOtxt text decoder (`src/mcotxt.c`) is ported from its MCOtxt codec, and its language models (`src/mcotxt_tab.h`) are generated from that repository's model files by `palm-client/tools/mcotxt_tables.py`. MIT License, Copyright (c) 2025 zjs81.

The sq1 song decoder (`palm-client/src/sq1.c`) follows SPEC.md and the reference decoder in [gurton-thego/meshseq](https://github.com/gurton-thego/meshseq). Its test vectors (`tests/sq1_vectors.h`) are generated from that repository's `test-vectors.json` by `palm-client/tools/sq1_vectors.py`. MIT License, Copyright (c) 2026 gurton-thego.

## Map Picker

The app's Map screen plots contacts that share their position on a map stored on the Visor, so it works with no connection. The Map Picker makes that map for any area, from OpenStreetMap data. It runs on macOS, Windows and Linux, needs only Python 3, and opens in the browser:

```sh
cd palm-client
python3 tools/map_picker.py
```

![The Map Picker: a blue box for the map's area and an orange one for street level, with each zoom's size](docs/images/map-picker.png)

1. Drag the **blue box** over the area to cover, with main roads, water and parks.
2. Drag the **orange box** over the part that needs every street. It's most of the file's size, which the page estimates as you go.
3. **Build Map** downloads the data and draws the map. The first build of an area takes a few minutes.
4. Install `VisorMeshMap.pdb` over HotSync. It replaces the map on the Visor.

The [full steps](palm-client/README.md#a-map-of-your-own-area) are in the app's README. `make map` builds the Philadelphia map without the picker.

### How the maps look

The Map screen on a Visor Neo, with repeaters (triangles) and other contacts (dots) that share their position:

![The Map screen: roads and parks in greys, with named nodes on them](docs/images/screen-map.png)

The default map's four zooms, over central Philadelphia. These are drawn from the map file at the size of the Visor's map area (160 x 130, shown at 2x), without the contacts.

| Zoom 10 | Zoom 11 | Zoom 12 | Zoom 13, street level |
|---|---|---|---|
| ![Zoom 10: main roads and rivers](docs/images/map-zoom-10.png) | ![Zoom 11](docs/images/map-zoom-11.png) | ![Zoom 12](docs/images/map-zoom-12.png) | ![Zoom 13: every street](docs/images/map-zoom-13.png) |

Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), ODbL. The world map is made from [Natural Earth](https://www.naturalearthdata.com), which is in the public domain.

## PCB

SB-LoRa is the Springboard module's board, in [hardware/sb-lora/](hardware/sb-lora/README.md), one folder per revision. [Rev 2](hardware/sb-lora/rev2/README.md) is the current one, shown here; [rev 1](hardware/sb-lora/rev1/README.md) is an archive.

| Top | Bottom |
|---|---|
| ![SB-LoRa rev 2, top](hardware/sb-lora/rev2/renders/sb-lora-rev2-top.png) | ![SB-LoRa rev 2, bottom](hardware/sb-lora/rev2/renders/sb-lora-rev2-bottom.png) |

- **Outside the slot:** the XIAO nRF52840 and the Wio-SX1262, side by side at the outer end. The LiPo solders to pads underneath them.
- **In the slot:** the S29AL008J flash (the module's app), the TL16C2550 UART and the level translators, with the connector straddling the board's inner edge.
- **Boards marked v0.2** need U2 pins 21 and 22 bridged for the interrupt to work. The design has since been corrected.

| Document | What |
|---|---|
| [README.md](hardware/sb-lora/rev2/README.md) | Design notes, and ordering from JLCPCB or PCBWay |
| [BRINGUP.md](hardware/sb-lora/rev2/BRINGUP.md) | Assembling and testing a board, step by step |
| [firmware/](firmware/README.md) | The radio's firmware: MeshCore's companion with a UART on D6/D7 |

## Case

A three-part 3D-printed shell for the rev 2 board, in [hardware/sb-lora/rev2/case/](hardware/sb-lora/rev2/case/README.md): a base that holds the board, a lid with the battery tray and antenna pocket, and a battery cover that slides in on rails. A slide switch in the end wall can disconnect the battery. The part in the slot follows Handspring's module drawing. **It's a draft:** the fit in a Visor isn't confirmed yet. Print the two short test pieces first.

![Case, exploded](hardware/sb-lora/rev2/case/case-exploded.png)

| Size | mm |
|---|---|
| Overall | 86.2 x 54.6 x 15.4 |
| In the slot | 56.83 long, 53.83 to 54.6 wide, 5.96 thick |
| Stands out from the Visor's back | 7.2 |
| Battery tray | 42.6 x 30.6 x 5.8, for a cell up to 42 x 30 x 5 with its leads |
| Board pocket | 47.3 wide, for a 46.8 board |

### Features

![Each part, labelled](hardware/sb-lora/rev2/case/case-labels-parts.png)

![Cross-sections, labelled](hardware/sb-lora/rev2/case/case-labels-sections.png)

### Dimensions

In millimetres. Open an image to read it at full size.

| [Base](hardware/sb-lora/rev2/case/case-dimensions-base.png) | [Lid](hardware/sb-lora/rev2/case/case-dimensions-lid.png) |
|---|---|
| ![Base, dimensioned](hardware/sb-lora/rev2/case/case-dimensions-base.png) | ![Lid, dimensioned](hardware/sb-lora/rev2/case/case-dimensions-lid.png) |

| [Battery cover](hardware/sb-lora/rev2/case/case-dimensions-cover.png) | [Assembled](hardware/sb-lora/rev2/case/case-dimensions-assembled.png) |
|---|---|
| ![Battery cover, dimensioned](hardware/sb-lora/rev2/case/case-dimensions-cover.png) | ![Assembled case, dimensioned](hardware/sb-lora/rev2/case/case-dimensions-assembled.png) |

### STL files

[Base](hardware/sb-lora/rev2/case/sb-lora-case-base.stl), [lid](hardware/sb-lora/rev2/case/sb-lora-case-lid.stl) and [cover](hardware/sb-lora/rev2/case/sb-lora-case-cover.stl), and the test pieces: [base](hardware/sb-lora/rev2/case/sb-lora-case-test-base.stl) and [lid](hardware/sb-lora/rev2/case/sb-lora-case-test-lid.stl). Print settings and what to check are in the case's [README](hardware/sb-lora/rev2/case/README.md#before-printing-the-real-case).
