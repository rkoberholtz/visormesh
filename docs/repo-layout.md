# What's in this repo

| Path | What |
|---|---|
| `hardware/sb-lora/rev2/` | SB-LoRa Springboard carrier board, rev 2 (current): KiCad, fab outputs (JLCPCB and PCBWay), generator scripts. See its [README](../hardware/sb-lora/rev2/README.md) |
| `hardware/sb-lora/rev1/` | Archive: the first board, no longer used. See its [README](../hardware/sb-lora/rev1/README.md) |
| `hardware/sb-lora/rev2/case/` | The module's 3D-printed case: OpenSCAD model, STLs and drawings. See its [README](../hardware/sb-lora/rev2/case/README.md) |
| [hardware/sb-lora/rev2/design-notes.md](../hardware/sb-lora/rev2/design-notes.md) | Why the rev 2 board is the way it is |
| [firmware/](../firmware/README.md) | MeshCore companion firmware patch for the XIAO (UART on D6/D7 plus USB), build Makefile, bench query tool and a fake radio |
| `palm-client/` | VisorMesh, the Palm OS client: MeshTerm-style conversations, channels, contacts, node settings. Talks to the radio through the Springboard slot, or over the Visor's USB cradle through a bridge on a Mac. See its [README](../palm-client/README.md) |
| [docs/guide.md](guide.md) | The user guide |
| [docs/design.md](design.md) | Architecture, protocol notes and decisions |
| [docs/progress.md](progress.md) | Status, milestones and a dated log |
| [docs/upstream-issues.md](upstream-issues.md) | Problems found in pilot-link, PilRC/prc-tools and MeshCore, with evidence and workarounds, ready to report |
| `docs/reference/` | Third-party reference: Handspring Springboard dev guide and mechanical spec, the Handspring SDK (`HsExt.h`, Springboard docs and tools), springSD v1.1 hardware |

## Versions

The app and the hardware have separate version numbers.

App releases are tagged `v*`, and [CHANGELOG.md](../CHANGELOG.md) lists what changed in each one.

Hardware revisions are tagged `hw-v0.1`, `hw-v0.2` and so on, so you can always get back to the exact files that were sent to the board maker for an order. Each board's README says which revision it covers and what state it's in.
