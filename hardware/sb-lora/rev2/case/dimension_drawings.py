# Draws a dimensioned sheet for each of the case's parts and one for the assembled case.
#   uv run --with numpy --with matplotlib dimension_drawings.py
# The numbers come from sb_lora_case.scad, and each one is checked against the STLs: it stops if a part has no
# edge there. So rebuild the STLs first.
import functools
import os
import re
import subprocess
import tempfile
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from label_drawings import load, raster, S, WIO

OPENSCAD = os.environ.get("OPENSCAD", "/Applications/OpenSCAD.app/Contents/MacOS/OpenSCAD")
INK, DIM = "#222", "#1a4f9c"
COL = {"base": "#f3dc94", "lid": "#ebe5bd", "cover": "#e0c8ad"}
ZX = 2                                      # sections along the case are drawn with heights at twice the scale


def model():
    """Every top-level variable of the model, by name."""
    here = os.path.abspath("sb_lora_case.scad")
    names = re.findall(r"^(\w+) = ", open(here).read(), re.M)
    with tempfile.TemporaryDirectory() as d:
        open(f"{d}/v.scad", "w").write(f"include <{here}>\n" + "".join(f'echo("V", "{n}", {n});\n' for n in names))
        subprocess.run([OPENSCAD, "-o", f"{d}/v.echo", f"{d}/v.scad"], check=True, capture_output=True)
        out = open(f"{d}/v.echo").read()
    return {n: eval(v, {"true": True, "false": False}) for n, v in re.findall(r'ECHO: "V", "(\w+)", (.*)', out)}


M = type("M", (), model())
T = M.pcb_top
checked = 0


@functools.cache
def mesh(part):
    return load(part)


def check(parts, axis, *values):
    global checked
    for v in values:
        near = min(abs(mesh(p)[:, :, axis] - v).min() for p in parts)
        assert near < 0.03, f"{'/'.join(parts)}: no edge at {'xyz'[axis]} = {v:.2f} (nearest is {near:.2f} away)"
        checked += 1


def num(v):
    return f"{v:.2f}".rstrip("0").rstrip(".")


# ---- pictures ----
def view(ax, parts, axes, sign, size, step=.12):
    """The parts seen square on, along the third axis; sign +1 looks at the side with the higher coordinate."""
    (u0, u1), (v0, v1) = size
    shape = (int(round((v1 - v0) * S)), int(round((u1 - u0) * S)))
    h, rgb = np.full(shape, -np.inf), np.ones(shape + (3,))
    for p in parts:
        before = h.copy()
        raster(mesh(p), *axes, size, lambda r, c, w: np.maximum.at(h, (r, c), sign * w))
        rgb[h > before] = matplotlib.colors.to_rgb(COL[p])
    solid = np.isfinite(h)
    g = np.where(solid, h, h[solid].min() - 1)
    k = (g - g[solid].min()) / np.ptp(g[solid])
    rgb[solid] *= (.80 + .2 * k[solid])[:, None]
    e = np.zeros_like(solid)
    e[1:] |= abs(np.diff(g, axis=0)) > step
    e[:, 1:] |= abs(np.diff(g, axis=1)) > step
    rgb[e] = .2
    ax.imshow(rgb, origin="lower", extent=(u0, u1, v0, v1), aspect="auto")


def cut(ax, parts, axes, at, size):
    """A cut square to the third axis."""
    (u0, u1), (v0, v1) = size
    for p in parts:
        n = np.zeros((int(round((v1 - v0) * S)), int(round((u1 - u0) * S))), int)
        raster(mesh(p), *axes, size, lambda r, c, w: np.add.at(n, (r[w > at], c[w > at]), 1))
        inside = n % 2 == 1
        img = np.zeros(n.shape + (4,))
        img[inside] = matplotlib.colors.to_rgba(COL[p])
        e = np.zeros_like(inside)
        e[1:] |= inside[1:] != inside[:-1]
        e[:, 1:] |= inside[:, 1:] != inside[:, :-1]
        img[e] = (.2, .2, .2, 1)
        ax.imshow(img, origin="lower", extent=(u0, u1, v0, v1), aspect="auto", zorder=2)


# ---- dimensions ----
def spread(at, gap):
    """Moves positions apart until none are closer than gap, keeping their order."""
    order = np.argsort(at, kind="stable")
    y = np.array(at, float)[order]
    for _ in range(4000):
        d = np.diff(y)
        bad = d < gap - 1e-3
        if not bad.any():
            break
        push = np.where(bad, (gap - d) / 2, 0)
        y[:-1] -= push
        y[1:] += push
    out = np.empty_like(y)
    out[order] = y
    return out


class Sheet:
    def __init__(self, ax, parts, u, v, xlim, ylim, title):
        self.ax, self.parts, self.u, self.v = ax, parts, u, v
        ax.set_xlim(*xlim)
        ax.set_ylim(*ylim)
        ax.axis("off")
        ax.set_title(title, fontsize=13, weight="bold", color=INK)
        self.right = 1 if xlim[1] > xlim[0] else -1
        self.up = 1 if ylim[1] > ylim[0] else -1

    def line(self, x0, y0, x1, y1, **k):
        self.ax.plot([x0, x1], [y0, y1], **{"color": DIM, "lw": .6, "zorder": 5, "solid_capstyle": "butt", **k})

    def arrow(self, tail, tip):
        self.ax.annotate("", tip, tail, zorder=6, annotation_clip=False,
                         arrowprops=dict(arrowstyle="-|>", color=DIM, lw=.8, shrinkA=0, shrinkB=0, mutation_scale=8))

    def text(self, x, y, s, **k):
        self.ax.text(x, y, s, **{"ha": "center", "va": "center", "fontsize": 11, "color": DIM, "zorder": 7,
                                 "bbox": dict(fc="white", ec="none", pad=1.2, alpha=.92), **k})

    def across(self, a, b, at, name="", frm=None, small=False, tx=None):
        """A width: between a and b, drawn at height `at`, with extension lines from `frm`."""
        check(self.parts, self.u, a, b)
        if frm is not None:
            for x in (a, b):
                self.line(x, frm, x, at + self.up * (1 if (at - frm) * self.up > 0 else -1) * .6)
        s = f"{name} {num(abs(b - a))}".strip()
        if small:                           # arrows from outside, text beside
            d = 3 if b > a else -3
            self.arrow((a - d, at), (a, at)); self.arrow((b + d, at), (b, at))
            self.text(tx, at, s, ha="left" if (tx - b) * self.right > 0 else "right")
        else:
            self.arrow(((a + b) / 2, at), (a, at)); self.arrow(((a + b) / 2, at), (b, at))
            self.text((a + b) / 2 if tx is None else tx, at, s)

    def ordinates(self, side, x, items, gap=3.1, edge=None):
        """Distances from the connector end, listed down one side. items: (value, what is there)."""
        items = sorted(items)
        check(self.parts, self.v, *[i[0] for i in items if i[0] > 0])
        out = self.right if side == "R" else -self.right
        for (v, what), y in zip(items, spread([i[0] for i in items], gap)):
            self.line(edge, v, edge + out * 3, v)
            self.line(edge + out * 3, v, x - out * .8, y)
            self.text(x, y, f"{num(v)}  {what}", ha="left" if side == "R" else "right")

    def heights(self, row, items, gap):
        """Heights and depths in a cut: (station, z0, z1, what), named in a row above or below it."""
        items = sorted(items)
        at = spread([i[0] for i in items], gap)
        for (x, z0, z1, what), tx in zip(items, at):
            check(self.parts, self.v, z0, z1)
            if (z0 - row) ** 2 < (z1 - row) ** 2:
                z0, z1 = z1, z0             # z1 is the end nearer the text
            d = np.sign(row - z1)
            if abs(z1 - z0) > 1.6:
                self.arrow(((x), (z0 + z1) / 2), (x, z0)); self.arrow((x, (z0 + z1) / 2), (x, z1))
            else:
                self.arrow((x, z0 - d * 1.3), (x, z0)); self.arrow((x, z1 + d * 1.3), (x, z1))
            self.line(x, z1, x, z1 + d * .9)
            self.line(x, z1 + d * .9, tx, row - d * 1.0)
            self.text(tx, row, f"{what}\n{num(abs(z1 - z0))}", va="top" if d * self.up < 0 else "bottom")

    def note(self, xy, at, s, ha="center"):
        self.ax.annotate(s, xy, at, ha=ha, va="center", fontsize=11, color=DIM, zorder=7, annotation_clip=False,
                         bbox=dict(fc="white", ec="none", pad=1.2, alpha=.92),
                         arrowprops=dict(arrowstyle="-|>", color=DIM, lw=.7, shrinkB=0, mutation_scale=8))

    def ref(self, z, x0, x1, s, x, side="right"):
        self.line(x0, z, x1, z, ls=(0, (6, 3)), color="#b3201a", lw=.8)
        self.text(x, z, s, color="#b3201a", ha=side)


def page(w, h, title):
    fig = plt.figure(figsize=(w, h))
    fig.text(.5, 1 - .25 / h, title, ha="center", va="top", fontsize=17, weight="bold", color=INK)
    fig.text(.5, .2 / h, "Millimetres. Lengths listed down the sides are from the connector end. Sizes as modelled in sb_lora_case.scad.", ha="center",
             fontsize=10, color="#555")

    def at(x, y, iw, ih):                   # an axes placed in inches from the top left
        return fig.add_axes((x / w, 1 - (y + ih) / h, iw / w, ih / h))
    return fig, at


def save(fig, name):
    fig.savefig(name, dpi=100, facecolor="white")
    plt.close(fig)


K = .1                                      # inches per mm in the plans
PLAN = ((-1, 56), (-1, 88))
W, END = M.slot_w, M.bump_y1
XR = (W + 46, -46)                          # seen from the back: x runs right to left
XF = (-46, W + 46)
YL = (-15, 101)
PW, PH = abs(XR[1] - XR[0]) * K, (YL[1] - YL[0]) * K
in0, in1 = (W - M.mod_w0) / 2, (W + M.mod_w0) / 2
pocket = (M.pcb_x - M.clr, M.pcb_x + M.pcb_w + M.clr)
inner = (M.pcb_x + .8, M.pcb_x + M.pcb_w - .8)
j1 = ((W - M.j1_w) / 2, (W + M.j1_w) / 2)
j1_y = M.pcb_y0 + M.j1_tail + M.clr
j1_z = (M.conn_z - M.j1_h / 2, M.conn_z + M.j1_h / 2)
sx, sy = [p[0] for p in M.screw_xy], M.screw_xy[0][1]
wire = (M.radio_y0, M.radio_y0 + 3)
tray = (M.cell_x0, M.cell_x0 + M.cell[0] + .6)
back = ((W - M.back_w) / 2, (W + M.back_w) / 2)
usb = (M.usb_x - M.usb_open[0] / 2, M.usb_x + M.usb_open[0] / 2)
ay = (M.ant_xy[1], M.ant_xy[1] + M.ant[1])
ax0 = M.ant_xy[0]
board_end = M.pcb_y1 + M.clr
peg_y = M.sw_y1 - M.sw_clr / 2 - M.sw_peg[3]


def lengthwise(ax, parts, x, title, zlim):
    s = Sheet(ax, parts, 1, 2, (-24, 110), zlim, title)
    cut(ax, parts, (1, 2, 0), x, ((-1, 88), (-9, 10)))
    return s


# ---- base ----
def base():
    fig, at = page(30.2, 20.4, "SB-LoRa rev 2 case: BASE")
    s = Sheet(at(.2, .9, PW, PH), ["base"], 0, 1, XR, YL, "Inside (the board sits here), seen from the back")
    view(s.ax, ["base"], (0, 1, 2), -1, PLAN)
    s.across(*j1, -4, "J1 pocket", 0)
    s.across(in0, in1, -8.5, "Connector end", 3)
    s.across(*pocket, 32, "Board pocket")
    s.across(*inner, 68, "Wire space")
    s.across(0, W, 95, "Bump", 84)
    s.ordinates("L", W + 8, [(M.key_foot[1], "keying, deep part ends"), (j1_y, "J1 pocket ends"), (M.key_l, "keying slot ends"),
                             (M.slot_l, "slot opening (bump starts)"), (M.slot_l + .5, "wire space starts"),
                             (M.pcb_y1 - .8, "wire space ends"), (board_end, "board pocket ends"), (END, "outer end")], edge=W)
    s.ordinates("R", -8, [(wire[0], "battery wire notch starts"), (wire[1], "battery wire notch ends")], edge=0)
    s.note((sx[0], sy), (-8, 83.2), f"Screw post hole (2), Ø1.7\n{num(sx[0])} from the side,\n{num(sy)} from the connector end,\n{num(sx[1] - sx[0])} apart", "left")
    check(["base"], 0, sx[0] - .85, sx[1] + .85)
    hole = M.sw_peg[1] + .3
    s.note((M.sw_x - M.sw_peg[0] / 2, peg_y), (-8, 92), f"Switch peg hole (2), Ø{num(hole)}, {num(M.sw_peg[2] + .3)} deep,\n{num(M.sw_peg[0])} apart, {num(peg_y)} from the connector end", "left")
    check(["base"], 0, M.sw_x - M.sw_peg[0] / 2 - hole / 2, M.sw_x + M.sw_peg[0] / 2 + hole / 2)
    check(["base"], 2, T + M.sw_peg[2] + .3)
    s.across(0, 1.8, 52, "Wall beside the wire notch", wire[0], True, -8)
    s.note((in1 - .8, .8), (W + 8, -3.5), f"Corner R{num(M.corner_r)} (2)", "right")

    s = Sheet(at(PW + .4, .9, PW, PH), ["base"], 0, 1, XF, YL, "Outside (the inner face), seen from the Visor's side")
    view(s.ax, ["base"], (0, 1, 2), 1, PLAN)
    lx = (M.latch_x - M.latch_w / 2, M.latch_x + M.latch_w / 2)
    s.across(*lx, 33, "Latch groove (2)", M.slot_l - M.latch_l, True, 13)
    s.note((M.latch_x, 45), (14, 45), f"centre {num(M.latch_x)} from the side", "left")
    s.note((M.latch_r[0], M.slot_l - .45), (17, 52), f"Corner recess (2):\n{num(M.latch_r[0])} wide, {num(M.latch_r[1])} long", "left")
    check(["base"], 0, M.latch_r[0], *lx)
    s.across(in0, in0 + M.key_d, 12.5, "Keying notch, deep", M.key_l, True, 10)
    s.across(in0, in0 + M.key_foot[0], -4, "Keying notch, first part, deep", 0, True, 10)
    s.ordinates("L", -8, [(M.key_foot[1], "notch, deep part ends"), (M.key_l, "notch ends (1 x 45° lead-in)"),
                          (M.slot_l - M.latch_l, "latch grooves start"), (M.slot_l - M.latch_r[1], "corner recesses start"),
                          (M.slot_l, "slot opening (bump starts)"), (END, "outer end")], edge=0)
    s.note((W - 1, END - 1), (W + 6, 90), "Bump's outer edges R2", "left")

    y = PH + 1.3
    s = lengthwise(at(1, y, 13.4 * 2, 6.6), ["base"], WIO, "Cut along the case, through the Wio's side (heights drawn at twice the scale)", (17.5, -5.5))
    s.ref(T, -6, 92, "split face", -7)
    s.heights(-1.2, [(3, T, j1_z[1], "J1 pocket, deep"), (22, T, M.pcb_bot + M.clr, "Board pocket, deep"), (68, T, M.pcb_bot + M.under_h, "Wire space, deep")], 14)
    s.heights(12, [(3.5, j1_z[1], M.mod_t, "Floor under J1"), (22, M.pcb_bot + M.clr, M.mod_t, "Floor under the board"), (34, T, M.mod_t, "In-slot part, thick"),
                   (52, M.mod_t - M.latch_d, M.mod_t, "Latch groove and\ncorner recess, deep"), (68, M.pcb_bot + M.under_h, M.bump_bot, "Bump floor"),
                   (M.bump_y1 - 2.2, T, M.bump_bot, "Bump, thick")], 12)
    s.heights(12, [(97, M.mod_t, M.bump_bot, "Bump past the\ninner face")], 12)
    s.line(56, M.mod_t, 98, M.mod_t); s.line(84, M.bump_bot, 98, M.bump_bot)
    s.note((sy, T + .3), (100, -1.2), f"Screw post holes go {num(M.screw_pilot - T)} deep", "center")
    check(["base"], 2, M.screw_pilot)
    save(fig, "case-dimensions-base.png")


# ---- lid ----
def lid():
    fig, at = page(30.2, 20.8, "SB-LoRa rev 2 case: LID")
    s = Sheet(at(.2, .9, PW, PH), ["lid"], 0, 1, XF, YL, "Inside (faces the board), seen from the Visor's side")
    view(s.ax, ["lid"], (0, 1, 2), 1, PLAN)
    s.across(*j1, -4, "J1 pocket", 0)
    s.across(in0, in1, -8.5, "Connector end", 3)
    s.across(*inner, 30, "Parts recess")
    s.across(*M.bay_x, 51, "Antenna bay")
    s.across(*inner, 64.5, "Radio cavity")
    s.across(ax0, ax0 + M.ant[0], 74.5, "Antenna pocket")
    s.across(*usb, 91, "USB opening", 82, tx=None)
    s.across(0, W, 96, "Bump", 84)
    s.across(0, 1.8, 40, "Wall beside the wire channel", wire[0], True, -8)
    s.ordinates("L", -8, [(M.key_foot[1], "keying, deep part ends"), (j1_y, "J1 pocket ends"), (M.key_l, "keying slot ends"),
                          (M.parts_y, "parts recess starts"), (M.bay_y0, "antenna bay starts"), (M.slot_l, "slot opening (bump starts)"),
                          (wire[0], "wire channel, radio cavity start"), (wire[1], "wire channel ends"),
                          (ay[0], "antenna pocket starts"), (ay[1], "antenna pocket ends"), (board_end, "radio cavity ends"), (END, "outer end")], edge=0)
    s.note((sx[1], sy), (W + 8, 82), f"Screw hole (2), Ø2.3\n{num(sx[0])} from the side,\n{num(sy)} from the connector end,\n{num(sx[1] - sx[0])} apart", "left")
    check(["lid"], 0, sx[0] - 1.15, sx[1] + 1.15)
    s.note((M.sw_x - 2, (M.sw_y0 + M.sw_y1) / 2), (-8, 98.5), f"Switch pocket: {num(2 * M.sw_half)} wide, {num(M.sw_y1 - M.sw_y0)} long,\n{num(M.sw[2] + M.sw_clr)} deep, behind a {num(M.sw_wall)} wall", "right")
    check(["lid"], 0, M.sw_x - M.sw_half, M.sw_x + M.sw_half)
    check(["lid"], 1, M.sw_y0, M.sw_y1)
    check(["lid"], 2, T - M.sw[2] - M.sw_clr)
    s.note((usb[1], 84), (W + 8, 91), f"USB opening's centre is\n{num(W - M.usb_x)} from this side", "left")
    s.note((inner[1] + .1, 38), (W + 8, 38), f"Board ledge (both sides):\noverlaps the board pocket\nby {num(pocket[1] - inner[1])}", "left")
    s.note((in1 - M.key_d + .3, 5), (W + 8, 5), f"Keying slot, {num(M.key_d)} deep\n({num(M.key_foot[0])} in the first {num(M.key_foot[1])})", "left")
    check(["lid"], 0, in1 - M.key_d, in1 - M.key_foot[0])

    s = Sheet(at(PW + .4, .9, PW, PH), ["lid"], 0, 1, XR, YL, "Outside (the back)")
    view(s.ax, ["lid"], (0, 1, 2), -1, PLAN)
    s.across((W - M.lip_w0) / 2, (W + M.lip_w0) / 2, -4, "Label face at the connector end", 0)
    s.across((W - M.lip_w1) / 2, (W + M.lip_w1) / 2, 61, "Label face at the slot opening", M.slot_l)
    s.across(*tray, 32, "Battery tray, inside")
    s.across(*back, 9, "Battery tray, outside", 15)
    s.across(tray[0] - M.rail[0] - M.rail_gap, tray[1] + M.rail[0] + M.rail_gap, 71, "Across the rail grooves")
    s.across(*usb, 90, "USB opening", 84)
    s.note((tray[0] + 2, M.cell_y1 + .3), (-8, 50), "Battery wire exit (2), 4 wide,\nthrough the cross wall", "left")
    check(["lid"], 0, tray[0] + 4, tray[1] - 4)
    s.note((sx[0] - 1.6, sy), (-8, 83), f"Screw head recess (2), Ø4,\n{num(M.bump_top + M.screw_head - M.cell_z0)} deep", "left")
    check(["lid"], 0, sx[0] - 2, sx[1] + 2)
    s.note((tray[0] - .4, 66), (-8, 66), f"Rail groove (2), {num(M.rail[0] + M.rail_foot + 2 * M.rail_gap)} wide,\n{num(M.rail[1] + M.rail_gap)} deep", "left")
    check(["lid"], 0, tray[0] + M.rail_foot + M.rail_gap)
    s.note((tray[0] - 1.6, 36), (-8, 36), f"Tray wall (2), {num(tray[0] - back[0])} thick", "left")
    s.note((back[0] + .5, M.back_y0 + .5), (-8, 14), "Tray's corners R1.5", "left")
    s.ordinates("L", W + 8, [(M.end_l, "connector lip ends"), (M.back_y0, "tray's outside starts"), (M.cell_y0, "battery tray starts"),
                             (M.cell_y0 + .5 - M.rail_gap, "rail grooves start"), (M.cell_y1, "battery tray ends"), (M.bay_y0, "cross wall ends"),
                             (M.slot_l, "slot opening (bump starts)"), (M.pcb_y1, "USB opening starts"), (END, "outer end")], edge=W)

    y = PH + 1.3
    s = lengthwise(at(1, y, 26.8, 7.0), ["lid"], WIO, "Cut along the case, through the Wio's side (heights drawn at twice the scale)", (10, -14.5))
    s.ref(T, -6, 92, "split face", -7)
    s.ref(0, -6, 100, "level with the Visor's back", -7)
    s.heights(5.5, [(3, T, j1_z[0], "J1 pocket, deep"), (10.5, T, M.end_step, "Connector lip, thick"), (22, T, M.parts_z, "Parts recess, deep"),
                    (52, T, M.radio_z0, "Radio cavity and\nantenna bay, deep"), (74, T, M.radio_z0 - M.ant[2], "Antenna pocket's\nceiling")], 14)
    s.heights(-9.3, [(4.8, j1_z[0], M.end_step, "Wall over J1"), (13.7, 0, M.back_z, "Tray stands out"), (28, M.cell_z0, M.cell_floor, "Battery tray, deep"),
                     (39, M.cell_floor, M.parts_z, "Floor under\nthe battery"), (62, M.cell_z0, M.radio_z0, "Radio roof, thick"),
                     (76, M.cell_z0, M.radio_z0 - M.ant[2], "Roof over\nthe antenna"), (84, M.cell_z0, T, "Bump, thick")], 12)
    s.across(M.cell_y1, M.bay_y0, -7.6, "Cross wall", M.cell_z0 - .1, True, 51)
    save(fig, "case-dimensions-lid.png")


# ---- cover ----
def cover():
    fig, at = page(30.2, 18.2, "SB-LoRa rev 2 case: BATTERY COVER")
    edge = mesh("cover")[:, :, 1].max()
    s = Sheet(at(.2, .9, PW, PH), ["cover"], 0, 1, XF, YL, "Inside, seen from the Visor's side")
    view(s.ax, ["cover"], (0, 1, 2), 1, PLAN)
    s.across(*tray, 9.5, "Tongue", M.cell_y0)
    s.across(tray[0] - M.rail[0], tray[1] + M.rail[0], 4.5, "Across the rails", M.cell_y0 + .5)
    s.across(0, W, 92, "Wide end", 80)
    s.ordinates("L", -8, [(M.cell_y0, "tongue starts"), (M.cell_y0 + .5, "rails start"), (M.slot_l, "wide end starts"),
                          (M.slot_l + 1, "rails end"), (edge, "outer edge, at the inner face")], edge=0)
    s.note((sx[1], sy), (W + 8, 82), f"Screw hole (2), Ø4\n{num(sx[0])} from the side,\n{num(sy)} from the connector end,\n{num(sx[1] - sx[0])} apart", "left")
    check(["cover"], 0, sx[0] - 2, sx[1] + 2)
    s.note((tray[1] + .4, 35), (W + 8, 35), f"Rail (2): {num(M.rail[0])} past the tongue,\non a {num(M.rail_foot)} foot under it", "left")
    check(["cover"], 0, tray[1] + M.rail[0], tray[1] - M.rail_foot)

    s = Sheet(at(PW + .4, .9, PW, PH), ["cover"], 0, 1, XR, YL, "Outside (the back of the module)")
    view(s.ax, ["cover"], (0, 1, 2), -1, PLAN)
    y0, y1 = M.cell_y0, edge
    s.ax.annotate("", (W + 9, y0), (W + 9, y1), arrowprops=dict(arrowstyle="<|-|>", color=DIM, lw=.8, shrinkA=0, shrinkB=0))
    s.line(tray[1], y0, W + 10, y0); s.line(W - 2, y1, W + 10, y1)
    s.text(W + 9, (y0 + y1) / 2, f"Overall {num(y1 - y0)}", rotation=90)
    s.ax.annotate("", (-9, y0), (-9, M.slot_l), arrowprops=dict(arrowstyle="<|-|>", color=DIM, lw=.8, shrinkA=0, shrinkB=0))
    s.line(tray[0], y0, -10, y0); s.line(0, M.slot_l, -10, M.slot_l)
    s.text(-9, (y0 + M.slot_l) / 2, f"Tongue {num(M.slot_l - y0)}", rotation=90)
    s.note((1, edge - 1.2), (-6, 91), "Outer edges R2", "left")

    # across the tongue, at twice the plans' scale or so
    s = Sheet(at(1.6, PH + 1.3, 27, 4.6), ["cover"], 0, 2, (-14, 69), (-1.4, -11.2), "Cut across the tongue and rails, 35 mm from the connector end (enlarged)")
    s.ax.set_aspect("equal")
    cut(s.ax, ["cover"], (0, 2, 1), 35, ((-1, 56), (-8, -4)))
    s.across(*tray, -9, "Tongue", M.back_z)
    s.across(tray[0] - M.rail[0], tray[0] + M.rail_foot, -4.2, "Rail and its foot (2), wide", M.cell_z0 + M.rail[1], True, 13)
    s.across(tray[0] - M.rail[0], tray[0], -2.4, "Rail past the tongue (2)", M.cell_z0 + M.rail[1], True, 13)
    for x, z0, z1, what, side in ((34, M.back_z, M.cell_z0, "Tongue and wide end, thick", 1), (tray[1] + M.rail[0] - .1, M.cell_z0, M.cell_z0 + M.rail[1], "Rail (2), high", 1)):
        check(["cover"], 2, z0, z1)
        s.arrow((x, z0 - 1.1), (x, z0)); s.arrow((x, z1 + 1.1), (x, z1))
        s.text(x + side * .8, z1 + 1.1, f"{what} {num(z1 - z0)}", ha="left")
    save(fig, "case-dimensions-cover.png")


# ---- assembled ----
def assembly():
    every = ["base", "lid", "cover"]
    fig, at = page(30.2, 32.6, "SB-LoRa rev 2 case: ASSEMBLED")
    s = lengthwise(at(1, 1, 27.6, 8.6), every, WIO, "Cut along the case, through the Wio's side (heights drawn at twice the scale)", (19.5, -13.5))
    s.ref(0, -6, 103, "Visor's back", -7); s.ref(M.conn_z, -6, 60, "J1's contacts", -7)
    s.across(0, M.slot_l, 13.0, "In the slot", M.mod_t); s.across(M.slot_l, END, 13.0, "Bump", M.bump_bot)
    s.across(0, END, 15.8, "Overall", 13)
    s.across(0, M.end_l, -3.6, "Connector lip", M.end_step)
    s.across(M.back_y0, END, -11.6, "Back", M.back_z)
    s.heights(9.6, [(2, M.end_step, M.mod_t, "Connector end, thick"), (27, M.back_z, M.mod_t, "Over the slot, thick"), (50, 0, M.mod_t, "In-slot part, thick")], 18)
    s.heights(9.6, [(M.slot_l + 12, M.bump_top, M.bump_bot, "Bump, thick")], 9)
    s.heights(9.6, [(93, M.mod_t, M.bump_bot, "Past the inner face")], 9)
    s.line(56, M.mod_t, 94, M.mod_t); s.line(84, M.bump_bot, 94, M.bump_bot)
    s.heights(-9.6, [(98, M.back_z, 0, "Stands out from\nthe Visor's back")], 9)
    s.line(84, M.back_z, 99, M.back_z)
    s.heights(-6.2, [(7, 0, M.end_step, "Step")], 9)

    G = 27.6 / 84                           # inches per mm in the enlarged views
    XC = (W + 14.7, -14.7)
    def big(y, zlim, title, xlim=XC, parts=("base", "lid", "cover")):
        a = at(1, y, 27.6, abs(zlim[1] - zlim[0]) * G)
        return Sheet(a, list(parts), 0, 2, xlim, zlim, title)

    size = ((-1, 56), (-8, 9))
    s = big(10.4, (11.5, -4.5), "Cut across J1 and the keying, 4 mm from the connector end, seen from that end (enlarged)")
    cut(s.ax, ["base", "lid"], (0, 2, 1), 4.01, size)
    s.ref(M.conn_z, 52, 2, "J1's contacts", 40, "center"); s.ref(T, 58, -4, "split face", -4.5, "left")
    s.across(*j1, 8.8, "J1 pocket", j1_z[1])
    s.across(in1, in1 - M.key_d, 7.6, "Keying slot, deep", M.key_z + M.key_h, True, 47)
    s.across(in0 + M.key_d, in0, 7.6, "Notch, deep", M.key_open_z, True, -4)
    s.heights(-2.0, [(j1[1] - 8, M.end_step, j1_z[0], "Lid over J1"), (53, M.end_step, M.key_z, "Lip's face to\nthe keying slot"), (1.4, M.end_step, M.key_open_z, "Lip's face to\nthe notch")], 6)
    s.heights(10, [(20, *j1_z, "J1 pocket, high"), (12, j1_z[1], M.mod_t, "Base under J1")], 9)
    s.ax.annotate("", (33, M.conn_z), (33, M.mod_t), arrowprops=dict(arrowstyle="<|-|>", color=DIM, lw=.8, shrinkA=0, shrinkB=0), zorder=6)
    s.note((33, 5.4), (33, 10), f"Contacts to the inner face {num(M.mod_t - M.conn_z)}")
    for x, z0, z1, t in ((W + 2.0, M.key_z, M.key_z + M.key_h, "Keying slot, high"), (-2.0, M.key_open_z, M.mod_t, "Notch, high")):
        check(["base", "lid"], 2, z0, z1)
        s.ax.annotate("", (x, z0), (x, z1), arrowprops=dict(arrowstyle="<|-|>", color=DIM, lw=.8, shrinkA=0, shrinkB=0))
        e = W - .5 if x > 0 else .5
        s.line(e, z0, x + (.4 if x > 0 else -.4), z0); s.line(e, z1, x + (.4 if x > 0 else -.4), z1)
        s.text(x + (.7 if x > 0 else -.7), (z0 + z1) / 2 + .25, f"{t}\n{num(z1 - z0)}", ha="right" if x > 0 else "left")

    s = big(16.4, (10, -11.5), "Cut across the battery tray, 30 mm from the connector end (enlarged)")
    cut(s.ax, every, (0, 2, 1), 30, size)
    s.across(*tray, -4, "Battery tray"); s.across(*back, -9.2, "Tray, outside", M.back_z)
    s.across(*inner, 1.9, "Parts recess"); s.across(*pocket, 3.35, "Board pocket")
    s.heights(8.2, [(14, M.pcb_bot + M.clr, M.mod_t, "Floor under the board"), (40, M.back_z, M.mod_t, "Overall")], 9)
    s.note((tray[0] - .4, M.cell_z0 + .25), (-1, -6.3), f"Rail in its groove,\n{num(M.rail_gap)} clear all round", "left")
    s.note((back[0] + .6, -2.5), (-1, -3), f"Tray wall {num(tray[0] - back[0])}", "left")
    z = M.lip_h
    s.ax.annotate("", (W + 1.8, 0), (W + 1.8, z), arrowprops=dict(arrowstyle="<|-|>", color=DIM, lw=.8, shrinkA=0, shrinkB=0))
    s.line(52, 0, W + 2.2, 0); s.line(W - .3, z, W + 2.2, z)
    s.text(W + 2.6, z / 2, f"Label face's\nlip, deep {num(z)}", ha="right")

    s = big(24.2, (11.5, -11.5), "Outer end, square on (enlarged)", (-14.7, W + 14.7))
    view(s.ax, every, (0, 2, 1), 1, size, .9)
    s.across(*usb, -9.2, "USB opening", M.cell_z0)
    s.across(0, W, 10, "Bump", 7)
    for x, z0, z1, t in ((M.usb_x, M.cell_z0, M.usb_z1, "USB opening, high"), (20, M.bump_top, M.bump_bot, "Bump, high"),
                         (M.usb_x, M.usb_z1, T, "Lid below it")):
        check(every, 2, z0, z1)
        if z1 - z0 > 2:
            s.ax.annotate("", (x, z0), (x, z1), arrowprops=dict(arrowstyle="<|-|>", color=DIM, lw=.8, shrinkA=0, shrinkB=0), zorder=6)
            s.text(x, (z0 + z1) / 2, f"{t} {num(z1 - z0)}")
        else:
            s.arrow((x, z0 - 1), (x, z0)); s.arrow((x, z1 + 1), (x, z1)); s.text(x + .8, z1 + 1, f"{t} {num(z1 - z0)}", ha="left")
    s.ax.annotate("", (M.usb_x, 5.6), (W, 5.6), arrowprops=dict(arrowstyle="<|-|>", color=DIM, lw=.8, shrinkA=0, shrinkB=0), zorder=6)
    s.line(M.usb_x, 4.9, M.usb_x, 6.2)
    s.note((M.sw_x - M.sw_slot, T - .6), (-1.5, 2.2), f"Switch knob's slot, {num(2 * M.sw_slot)} x {num(M.sw_knob[2] + M.sw_clr)},\ncentre {num(M.sw_x)} from this side", "right")
    s.ax.add_patch(plt.Circle((M.sw_x - M.sw_travel / 2, T - 3.2), .7, fc="#bbb58f", ec=INK, lw=1, zorder=6))
    s.note((M.sw_x - M.sw_travel / 2 - .7, T - 3.2), (-1.5, -2.5), "Dot: the switch's\non side", "right")
    check(["lid"], 0, M.sw_x - M.sw_slot, M.sw_x + M.sw_slot)
    check(["lid"], 2, T - M.sw_knob[2] - M.sw_clr)
    s.text((M.usb_x + W) / 2, 5.6, f"USB centre to the side {num(W - M.usb_x)}")
    save(fig, "case-dimensions-assembled.png")


if __name__ == "__main__":
    for f in (base, lid, cover, assembly):
        f()
    print(f"{checked} edges checked against the STLs")
