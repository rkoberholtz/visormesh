# SB-LoRa

The Springboard module for VisorMesh. Each revision has its own folder, and nothing is shared between them except rev 1's KiCad settings, which rev 2's `set_project.py` starts from.

**Building one? Use [rev2/](rev2/README.md).**

| Marked on the board | Folder | Git tag | Fab files | VisorMesh | Case |
|---|---|---|---|---|---|
| **v0.2.1** (current design) | [rev2/](rev2/README.md) | none until it's ordered | made by `make_fab.py`, not in git | after v0.2 | [rev2/case/](rev2/case/README.md) |
| **v0.2** | [rev2/](rev2/README.md) | `hw-v0.2` | `rev2/fab-v0.2/`, for reference only | after v0.2 | [rev2/case/](rev2/case/README.md) |
| **v0.1** (archive) | [rev1/](rev1/README.md) | `hw-v0.1` | `rev1/fab/` | v0.2 only | none |

- **v0.2 to v0.2.1** is one wiring fix. A v0.2 board works once U2 pins 21 and 22 are bridged: see [BRINGUP.md](rev2/BRINGUP.md).
- **Rev 1 and rev 2** are different boards. Their parts, gerbers and bring-up steps don't mix.
