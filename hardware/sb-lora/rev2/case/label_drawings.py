# Draws the case's parts and two cross-sections from the STLs, with every feature labelled.
#   uv run --with numpy --with matplotlib label_drawings.py
# Positions are the case's own (see the frame in sb_lora_case.scad); update them here if the model's change.
import re
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

S = 12                                      # pixels per mm
XIAO, WIO = 39.265, 14.165                  # centre lines, from the board file
UFL = 10.4                                  # the Wio's u.FL
FAR = 81.43                                 # board's outer end


def load(part):
    t = open(f"sb-lora-case-{part}.stl").read()
    return np.array(re.findall(r"vertex (\S+) (\S+) (\S+)", t), float).reshape(-1, 3, 3)


def raster(tri, u, v, w, size, visit):
    """Calls visit(rows, cols, w) for the pixels each triangle covers, projected along axis w."""
    (u0, u1), (v0, v1) = size
    for t in tri:
        a, b, c = t[:, [u, v]]
        d = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
        if abs(d) < 1e-9:
            continue
        lo, hi = t[:, [u, v]].min(0), t[:, [u, v]].max(0)
        i = np.arange(max(0, int((lo[0] - u0) * S) - 1), min(int((u1 - u0) * S), int((hi[0] - u0) * S) + 2))
        j = np.arange(max(0, int((lo[1] - v0) * S) - 1), min(int((v1 - v0) * S), int((hi[1] - v0) * S) + 2))
        if not len(i) or not len(j):
            continue
        x, y = np.meshgrid(u0 + (i + 0.5013) / S, v0 + (j + 0.5017) / S)
        l = ((b[1] - c[1]) * (x - c[0]) + (c[0] - b[0]) * (y - c[1])) / d
        m = ((c[1] - a[1]) * (x - c[0]) + (a[0] - c[0]) * (y - c[1])) / d
        ok = (l >= 0) & (m >= 0) & (l + m <= 1)
        r, k = np.nonzero(ok)
        visit(j[r], i[k], (l * t[0, w] + m * t[1, w] + (1 - l - m) * t[2, w])[ok])


def labels(ax, items, xl, xr, top, bottom):
    """items: (side, text, (x, y)); each side's labels are spread down the margin in the order given."""
    for side in "LR":
        mine = [i for i in items if i[0] == side]
        ys = np.linspace(top, bottom, len(mine)) if len(mine) > 1 else [(top + bottom) / 2]
        for (_, text, xy), y in zip(mine, ys):
            ax.annotate(text, xy, (xl if side == "L" else xr, y), ha="right" if side == "L" else "left", va="center",
                        fontsize=10, annotation_clip=False,
                        arrowprops=dict(arrowstyle="-|>", color="#b3201a", lw=1.1, shrinkA=2, shrinkB=0))


def plan(ax, part, front, title, items, outlines=False):
    """A part seen square on: front = from the Visor's side (+z), else from the back (-z). Darker is deeper."""
    size = ((-1, 55.6), (-1, 87.2))
    h = np.full((int(88.2 * S), int(56.6 * S)), -np.inf)
    sign = 1 if front else -1

    def visit(r, c, z):
        np.maximum.at(h, (r, c), sign * z)
    raster(load(part), 0, 1, 2, size, visit)
    solid = np.isfinite(h)
    g = np.where(solid, h, h[solid].min() - 1)
    edge = np.zeros_like(solid)
    edge[1:] |= abs(np.diff(g, axis=0)) > 0.12
    edge[:, 1:] |= abs(np.diff(g, axis=1)) > 0.12
    k = (g - g[solid].min()) / np.ptp(g[solid])
    rgb = np.ones(h.shape + (3,))
    rgb[solid] = (np.array([.45, .55, .68]) + k[..., None] * np.array([.50, .40, .24]))[solid]
    rgb[edge] = .15
    ax.imshow(rgb, origin="lower", extent=(*size[0], *size[1]))
    if outlines:
        for cx, name in ((XIAO, "XIAO"), (WIO, "Wio")):
            ax.add_patch(plt.Rectangle((cx - 8.9, FAR - 21), 17.8, 21, fill=False, ls="--", lw=1.2, ec="#1a5fb4"))
            ax.text(cx, FAR - 17.5, name, ha="center", color="#1a5fb4", fontsize=10)
    ax.set_xlim(*(size[0] if front else size[0][::-1]))
    ax.set_title(title, fontsize=12, pad=20)
    ax.text(27.3, 87.6, "outer end", ha="center", fontsize=9, color="#555")
    ax.text(27.3, -3.6, "connector end", ha="center", fontsize=9, color="#555")
    ax.axis("off")
    labels(ax, items, -3 if front else 57.6, 57.6 if front else -3, 82, 6)


def section(ax, x0, title, stand_ins, above, below):
    size = ((-1, 88), (-8, 10))
    for part, col in (("base", "#e8b820"), ("lid", "#d9cf86"), ("cover", "#c9a27a")):
        n = np.zeros((18 * S, 89 * S), int)

        def visit(r, c, x):
            np.add.at(n, (r[x > x0], c[x > x0]), 1)
        raster(load(part), 1, 2, 0, size, visit)
        img = np.zeros(n.shape + (4,))
        img[n % 2 == 1] = matplotlib.colors.to_rgba(col)
        ax.imshow(img, origin="lower", extent=(*size[0], *size[1]), zorder=2)
    for name, y0, y1, z0, z1, col in stand_ins:
        ax.add_patch(plt.Rectangle((y0, z0), y1 - y0, z1 - z0, fc=col, ec="#333", lw=.6, zorder=3))
        ax.text((y0 + y1) / 2, (z0 + z1) / 2, name, ha="center", va="center", fontsize=9, zorder=4)
    ax.set_xlim(-1, 88); ax.set_ylim(17, -15)       # the back of the Visor at the top
    ax.set_title(title, fontsize=12); ax.axis("off")
    ax.text(-1.5, 2.5, "connector\nend", ha="right", va="center", fontsize=9, color="#555")
    ax.text(88.5, 2.5, "outer\nend", ha="left", va="center", fontsize=9, color="#555")
    for rows, y in ((above, -12), (below, 14)):
        for text, xt, xy in rows:
            ax.annotate(text, xy, (xt, y), ha="center", va="center", fontsize=10, zorder=5,
                        arrowprops=dict(arrowstyle="-|>", color="#b3201a", lw=1.1, shrinkB=0))


def end_cut(ax, y0, title, items, j1):
    """A cut across the case, seen from the connector: the label face (back) at the top, as Handspring draws it."""
    size = ((-1, 56), (-8, 8))
    for part, col in (("base", "#e8b820"), ("lid", "#d9cf86"), ("cover", "#c9a27a")):
        n = np.zeros((16 * S, 57 * S), int)

        def visit(r, c, y):
            np.add.at(n, (r[y > y0], c[y > y0]), 1)
        raster(load(part), 0, 2, 1, size, visit)
        img = np.zeros(n.shape + (4,))
        img[n % 2 == 1] = matplotlib.colors.to_rgba(col)
        ax.imshow(img, origin="lower", extent=(*size[0], *size[1]))
    if j1:
        ax.add_patch(plt.Rectangle((27.3 - 23.75, 1.76), 47.5, 2.8, fc="#999", ec="#333", lw=.6))
        ax.text(27.3, 3.16, "J1", ha="center", va="center", fontsize=9)
    ax.set_xlim(60, -5); ax.set_ylim(11, -4 if j1 else -11); ax.axis("off"); ax.set_title(title, fontsize=12)
    for text, at, xy in items:
        ax.annotate(text, xy, at, ha="center", va="center", fontsize=10,
                    arrowprops=dict(arrowstyle="-|>", color="#b3201a", lw=1.1, shrinkB=0))


def main():
    fig, axs = plt.subplots(2, 3, figsize=(23, 17))
    plan(axs[0, 0], "lid", True, "LID, inside (the side facing the board)", [
        ("L", "Screw hole (2)", (3.6, 83.2)),
        ("L", "Antenna pocket\n42 x 10, 0.5 deep", (9, 74)),
        ("L", "Battery wire channel", (3, 59.5)),
        ("L", "Antenna bay\n(for the u.FL plug and wire)", (9, 50)),
        ("L", "Board ledge\n(both sides)", (4.2, 40)),
        ("L", "Connector block\n(solid, over J1's pads)", (9, 11)),
        ("L", "J1 pocket", (8, 5)),
        ("R", "USB opening", (XIAO, 84)),
        ("R", "Switch pocket", (28, 84)),
        ("R", "End wall", (18, 83.5)),
        ("R", "Radio cavity\n(over XIAO and Wio)", (27.3, 65)),
        ("R", "Cross wall\n(battery tray / bay)", (30, 45.5)),
        ("R", "Parts recess\n(over the chips)", (42, 35)),
        ("R", "Lid rim", (53, 24)),
        ("R", "Keying slot\n(closed)", (52.6, 5)),
    ], True)
    plan(axs[0, 1], "lid", False, "LID, outside (the back)", [
        ("L", "USB opening", (XIAO, 84)),
        ("L", "Rail groove (2)", (49.1, 66)),
        ("L", "Tray wall (2)", (49.8, 38)),
        ("L", "Label face\n(beside the tray)", (51.8, 28)),
        ("L", "Slot shoulder (2)", (53.6, 22)),
        ("L", "Connector lip", (44, 6)),
        ("R", "Screw hole, with a recess\nfor the head (2)", (3.6, 83.2)),
        ("R", "Radio roof", (20, 60)),
        ("R", "Battery wire exit (2)", (8, 45.5)),
        ("R", "Battery tray", (22, 35)),
        ("R", "Connector step", (20, 12.1)),
    ])
    plan(axs[0, 2], "cover", True, "COVER, inside", [
        ("L", "Screw hole (2)", (3.6, 83.2)),
        ("L", "Rail (2)", (5.6, 40)),
        ("R", "Wide end\n(over the radio roof)", (40, 70)),
        ("R", "Tongue\n(over the battery tray)", (34, 30)),
    ])
    plan(axs[1, 0], "base", False, "BASE, inside (the board sits here)", [
        ("L", "Wire space\n(3 mm, under the radios)", (36, 70)),
        ("L", "Board pocket", (40, 35)),
        ("L", "Keying slot\n(closed)", (52.3, 5)),
        ("R", "Screw post hole (2)", (3.6, 83.2)),
        ("R", "Switch peg holes (2)", (25.25, 84)),
        ("R", "End wall", (15, 84)),
        ("R", "Board shelf\n(round the wire space)", (4.3, 72)),
        ("R", "Battery wire notch", (2.8, 59.5)),
        ("R", "Base rim", (2, 40)),
        ("R", "Keying tab (over the open\nnotch, pin 1 side)", (1.4, 5)),
        ("R", "J1 pocket", (10, 3.5)),
    ], True)
    plan(axs[1, 1], "base", True, "BASE, outside (the inner face, towards the Visor)", [
        ("L", "Bump\n(past the slot opening)", (12, 72)),
        ("L", "Corner recess (2)", (9.5, 56.4)),
        ("L", "Latch groove (2)", (4.7, 46)),
        ("L", "Keying notch\n(open, pin 1 side)", (1.6, 5)),
        ("L", "Notch's deep part", (3.3, 1)),
        ("R", "Rounded edge", (53.6, 85.2)),
        ("R", "Slot opening line", (30, 56.83)),
        ("R", "In-slot part\n(inner face)", (38, 30)),
        ("R", "Rounded corner (2)", (53.4, .9)),
    ])
    plan(axs[1, 2], "cover", False, "COVER, outside (the back)", [
        ("L", "Closes the USB opening\n(on the inside)", (XIAO, 83)),
        ("L", "Back", (34, 35)),
        ("R", "Rounded edge", (1.6, 85)),
        ("R", "Screw hole (2)", (3.6, 82)),
        ("R", "Rail (2)", (5.6, 25)),
    ])
    fig.text(.5, -.03, "Darker = deeper. Blue dashes = where the XIAO and Wio sit. In every view the connector end is at the bottom.\n"
                   "Seen from the back, the XIAO is on the left; seen from the Visor's side, it's on the right.", fontsize=13, ha="center", va="top")
    fig.subplots_adjust(left=.09, right=.93, top=.95, bottom=.03, wspace=.95, hspace=.08)
    fig.savefig("case-labels-parts.png", dpi=90, bbox_inches="tight")

    fig, axs = plt.subplots(4, 1, figsize=(17, 27), height_ratios=[1, 1, .8, 1.1])
    end_cut(axs[2], 4.01, "CUT THROUGH THE KEYING, seen from the connector end (back of the Visor at the top)", [
        ("Keying slot (closed)", (50, -2.2), (53.2, 3.2)), ("Keying notch (open to the inner face), J1 pin 1 side", (9, 9.5), (1.6, 4.8)),
        ("Lid", (30, -2.2), (30, 1.6)), ("Base", (30, 9.5), (30, 5.6)),
        ("Connector lip (over J1)", (17, -2.2), (17, 1.3)), ("Keying tab", (-1.5, -2.2), (1.4, 3.1))], True)
    end_cut(axs[3], 30, "CUT THROUGH THE BATTERY TRAY, seen from the connector end (back of the Visor at the top)", [
        ("Rail (2), in its groove", (52, -9.8), (48.6, -6.2)), ("Cover", (38, -9.8), (38, -6.9)), ("Battery tray", (27, -9.8), (27, -4)),
        ("Rail's foot (2)", (16, -9.8), (7, -6.2)), ("Tray wall (2)", (2, -9.8), (4.5, -4)),
        ("Label face (2)", (-2, -5), (2.6, 0)), ("Slot shoulder (2)", (-2.5, -1.2), (.9, 1.6)),
        ("Base rim (2)", (50, 9.7), (52, 4.8)), ("Board pocket", (40, 9.7), (40, 3.3)), ("Parts recess", (29, 9.7), (29, 2)),
        ("Tray floor", (18, 9.7), (18, .3)), ("Board ledge (2)", (5, 9.7), (4.2, 2.76))], False)
    board = ("board", 5.23, FAR, 2.76, 3.56, "#5fa777")
    cell = ("battery", 14.6, 44.6, -5.72, -.72, "#a9c7e8")
    section(axs[0], UFL, "CUT THROUGH THE WIO'S ANTENNA PLUG (parts together, back of the Visor at the top)",
            [board, cell, ("Wio (height is a guess)", FAR - 21.9, FAR - .5, .38, 2.76, "#b9b3dd"), ("plug", 53.8, 60, -2.22, .38, "#e0a070")],
            [("Connector lip", 0, (3, 1.3)), ("Connector step", 12, (12.1, .5)), ("Radio roof", 63, (62, -5.6)), ("Cover", 73, (70, -6.9)), ("Battery tray", 30, (30, -5.75)), ("Antenna bay", 51, (50, -3)), ("Antenna pocket", 84, (77, -4.4)), ],
            [("J1 pocket", 1, (2.5, 4.5)), ("Connector block", 14, (10, 2)), ("Parts recess", 30, (30, 2.6)), ("Board pocket", 48, (48, 4.32)),
             ("Wire space", 68, (68, 6)), ("Bump floor", 76, (74, 7.4)), ("Bump", 85, (84, 7.6))])
    section(axs[1], XIAO, "CUT THROUGH THE XIAO",
            [board, cell, ("XIAO", FAR - 21, FAR, -.94, .26, "#b9b3dd"), ("USB-C", FAR - 7.3, FAR + 1.2, -4.14, -.94, "#cccccc")],
            [("Battery tray", 30, (30, -5.75)), ("Cross wall", 45, (45.5, -2)), ("Antenna bay", 56, (52, -2)), ("Radio cavity", 69, (66, -2.5)), ("USB opening", 84, (84, -1))],
            [("In-slot part", 30, (30, 5.4)), ("Board shelf", 82, (81, 3.8)), ("Slot opening line", 50, (56.83, 5.96)), ("Header gap\n(under the XIAO)", 66, (68, 2.2))])
    fig.savefig("case-labels-sections.png", dpi=90, bbox_inches="tight")


if __name__ == "__main__":
    main()
