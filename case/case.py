"""Parametric case for ESP32 Thing + MPU6050 + 18650 holder. Units mm.
Plan view: +x to the right. USB end at x<0, switch end at x>Lint.
-y long wall = FRONT of van (MPU header side), +y = BACK (MPU hole side).
z=0 is the top of the base floor."""
import cadquery as cq

# ---- measured inputs
BOARD = (59.0, 26.0, 8.5)          # L, W, tallest (USB/JST). PCB assumed 1.6
USB_FROM_CORNER = 4.0              # socket edge to board corner
USB_W, PLUG = 7.7, (12.5, 7.5)     # socket width (est.), opening w x h
HOLDER = (78.3, 21.0, 21.0)
MPU = (20.0, 15.6); MPU_HOLE_D = 3.0; MPU_HOLE_SPACING = 16.0; MPU_HOLE_EDGE = 2.3  # edge distance est.
SW_CUT = (19.5, 6.9); SW_RECESS = (22.5, 10.5); SW_SKIN = 2.0; SW_Z = 15.4

# ---- design
wall, floor, lidt, endb = 2.4, 2.4, 2.4, 6.4
PCB_T, STAND = 1.6, 1.5
ch_out, ch_bat = 3.5, 2.5          # wire channels: outer side / battery side
clr = 0.2
Lint = 84.0
brd_y0 = ch_out + clr; brd_y1 = brd_y0 + BOARD[1]            # 3.7 .. 29.7
hold_y0 = brd_y1 + clr + ch_bat; hold_y1 = hold_y0 + HOLDER[1] + 0.8   # 32.4 .. 54.2
Wint = hold_y1
Hint = HOLDER[2] + 0.6
bx0 = 0.3; bx1 = bx0 + BOARD[0]
x0, x1, y0, y1 = -endb, Lint + endb, -wall, Wint + wall
ZTOP = Hint

def box(a, b, c, d, e, f):
    return cq.Workplane("XY").box(b - a, d - c, f - e, centered=False).translate((a, c, e))

def prism_yz(pts, xs, w):
    return cq.Workplane("YZ", origin=(xs, 0, 0)).polyline(pts).close().extrude(w)

SCREWS = [(-endb / 2, 1.0), (-endb / 2, Wint - 1.0), (Lint + endb / 2, 1.0), (Lint + endb / 2, Wint - 1.0)]
mpu_cx = 72.0
mpu_y0 = (brd_y0 + brd_y1) / 2 - MPU[1] / 2      # header edge (front)
mpu_y1 = mpu_y0 + MPU[1]
mpu_holes = [(mpu_cx - MPU_HOLE_SPACING / 2, mpu_y1 - MPU_HOLE_EDGE), (mpu_cx + MPU_HOLE_SPACING / 2, mpu_y1 - MPU_HOLE_EDGE)]
cy_board = (brd_y0 + brd_y1) / 2

def make_base(ears=False):
    b = box(x0, x1, y0, y1, -floor, ZTOP).edges("|Z").fillet(2.0)
    b = b.cut(box(0, Lint, 0, Wint, 0, ZTOP + 1))
    # lid screw pilots
    for (sx, sy) in SCREWS:
        b = b.cut(cq.Workplane("XY").circle(1.05).extrude(12).translate((sx, sy, ZTOP - 12)))
    # USB opening through the end block
    uy = brd_y1 - USB_FROM_CORNER - USB_W / 2
    uz = STAND + PCB_T + 1.25
    b = b.cut(box(x0 - 1, 0.01, uy - PLUG[0] / 2, uy + PLUG[0] / 2, uz - PLUG[1] / 2, uz + PLUG[1] / 2))
    # rocker switch: skin cutout + recess from inside
    sc = cy_board
    b = b.cut(box(x1 - SW_SKIN - 0.01, x1 + 1, sc - SW_CUT[0] / 2, sc + SW_CUT[0] / 2, SW_Z - SW_CUT[1] / 2, SW_Z + SW_CUT[1] / 2))
    b = b.cut(box(Lint - 0.01, x1 - SW_SKIN, sc - SW_RECESS[0] / 2, sc + SW_RECESS[0] / 2, SW_Z - SW_RECESS[1] / 2, SW_Z + SW_RECESS[1] / 2))
    # board ledges (board sits at z=STAND)
    for cx in (6.0, 53.0):
        b = b.union(box(cx - 3.5, cx + 3.5, 2.0, brd_y0 + 1.2, 0, STAND))
        b = b.union(box(cx - 3.5, cx + 3.5, brd_y1 - 1.2, brd_y1 + 1.0, 0, STAND))
    cxm = bx0 + BOARD[0] / 2
    # rigid hook (front/outer side) + foot
    b = b.union(box(cxm - 3.5, cxm + 3.5, 1.5, brd_y0 + 1.2, 0, STAND))
    b = b.union(box(cxm - 3.5, cxm + 3.5, 1.5, ch_out, 0, 4.3))
    b = b.union(prism_yz([(ch_out, 3.3), (brd_y0 + 0.8, 3.3), (brd_y0 + 0.8, 3.6), (ch_out, 4.3)], cxm - 3.5, 7))
    # flexible clip (back/battery side): arm runs along x, hook head at centre
    ay0, ay1 = brd_y1 + clr, brd_y1 + clr + 1.0
    b = b.union(box(cxm - 3.5, cxm + 3.5, brd_y1 - 1.2, ay0, 0, STAND))
    b = b.union(box(cxm + 15, cxm + 18, ay0, ay1 + 0.6, 0, 4.3))                       # root
    b = b.union(box(cxm - 3.5, cxm + 15, ay0, ay1, 1.8, 4.3))                          # arm + head
    b = b.union(prism_yz([(ay0, 3.3), (ay0 - 0.8, 3.3), (ay0 - 0.8, 3.6), (ay0, 4.3)], cxm - 3.5, 7))
    # holder cradle: ribs on board side, end stops
    hx0 = 2.65; hx1 = hx0 + HOLDER[0] + 0.4
    for (a, c) in ((hx0, hx0 + 10), (hx1 - 10, hx1)):
        b = b.union(box(a, c, hold_y0 - 1.2, hold_y0, 0, 8))
    b = b.union(box(hx0 - 1.2, hx0, hold_y0 + 3, hold_y1 - 3, 0, 8))
    b = b.union(box(hx1, hx1 + 1.2, hold_y0 + 3, hold_y1 - 3, 0, 8))
    # MPU: two pin posts (hot glued), two plain supports
    for (px, py) in mpu_holes:
        b = b.union(cq.Workplane("XY").circle(2.8).extrude(2.5).translate((px, py, 0)))
        # plastic locating pin (2.8 mm in the 3 mm hole), tip stands ~0.9 mm proud of the PCB for a hot-glue blob
        b = b.union(cq.Workplane("XY").circle(1.4).extrude(2.5).translate((px, py, 2.5)))
        b = b.union(cq.Workplane("XY").circle(2.0).extrude(2.5).translate((px, mpu_y0 + 3.0, 0)))
    if ears:
        for ex in (-3.0, Lint + 3.0):
            for (ya, yb, hy) in ((y0 - 9, y0 + 1.0, y0 - 4.5), (y1 - 1.0, y1 + 9, y1 + 4.5)):
                e = box(ex - 5, ex + 5, ya, yb, -floor, 0.6).edges("|Z").fillet(2.0)
                e = e.cut(cq.Workplane("XY").circle(2.25).extrude(5).translate((ex, hy, -floor - 1)))
                b = b.union(e)
    return b

def make_lid():
    lid = box(x0, x1, y0, y1, ZTOP, ZTOP + lidt).edges("|Z").fillet(2.0)
    rim = box(0.25, Lint - 0.25, 0.25, Wint - 0.25, ZTOP - 3, ZTOP).cut(box(1.75, Lint - 1.75, 1.75, Wint - 1.75, ZTOP - 4, ZTOP + 1))
    # no rim over the battery holder (holder top is close to the lid) or the switch body
    rim = rim.cut(box(2.0, 82.0, Wint - 3, Wint, ZTOP - 4, ZTOP + 1))
    rim = rim.cut(box(Lint - 3, Lint, cy_board - 11.5, cy_board + 11.5, ZTOP - 4, ZTOP + 1))
    lid = lid.union(rim)
    for (sx, sy) in SCREWS:
        lid = lid.cut(cq.Workplane("XY").circle(1.4).extrude(lidt + 6).translate((sx, sy, ZTOP - 5)))
        lid = lid.cut(cq.Workplane("XY").circle(2.6).extrude(1.4).translate((sx, sy, ZTOP + lidt - 1.4)))
    # FRONT arrow engraved on top, pointing -y; text if a font is available
    cx = (x0 + x1) / 2; cy = Wint / 2
    arrow = (cq.Workplane("XY", origin=(0, 0, ZTOP + lidt - 0.6))
             .polyline([(cx, cy - 14), (cx - 7, cy - 4), (cx - 2, cy - 4), (cx - 2, cy + 10), (cx + 2, cy + 10), (cx + 2, cy - 4), (cx + 7, cy - 4)]).close().extrude(1))
    lid = lid.cut(arrow)
    try:
        t = cq.Workplane("XY", origin=(cx, cy + 15, ZTOP + lidt - 0.6)).text("FRONT", 6, 1, halign="center", valign="center")
        lid = lid.cut(t)
    except Exception as ex:
        print("text skipped:", ex)
    return lid

def dummies():
    """Stand-ins for the real parts, to check interference."""
    pcb = box(bx0, bx1, brd_y0, brd_y1, STAND, STAND + PCB_T)
    comps = box(bx0, bx1, brd_y0 + 1.5, brd_y1 - 1.5, STAND + PCB_T, STAND + BOARD[2])
    holder = box(2.65 + 0.2, 2.65 + 0.2 + HOLDER[0], hold_y0 + 0.4, hold_y0 + 0.4 + HOLDER[1], 0, HOLDER[2])
    mpu = box(mpu_cx - MPU[0] / 2, mpu_cx + MPU[0] / 2, mpu_y0, mpu_y1, 2.5, 2.5 + 1.6 + 2.5)
    for (px, py) in mpu_holes:
        mpu = mpu.cut(cq.Workplane('XY').circle(MPU_HOLE_D / 2).extrude(10).translate((px, py, 0)))
    sw = box(Lint + endb - SW_SKIN - 24.7, Lint + endb - SW_SKIN, cy_board - 9.5 / 2 * 2 + 0.0 - 0.0, cy_board + 9.55, SW_Z - 3.4, SW_Z + 3.4)
    sw = box(Lint + endb - SW_SKIN - 24.7, Lint + endb - SW_SKIN, cy_board - 9.55, cy_board + 9.55, SW_Z - 3.4, SW_Z + 3.4)
    return dict(pcb=pcb, comps=comps, holder=holder, mpu=mpu, switch=sw)

if __name__ == "__main__":
    import sys
    out = sys.argv[1] if len(sys.argv) > 1 else "."
    base, lid = make_base(), make_lid()
    cq.exporters.export(base, f"{out}/case_base.stl", tolerance=0.02)
    cq.exporters.export(lid, f"{out}/case_lid.stl", tolerance=0.02)
    bb = base.val().BoundingBox()
    print("base bbox: %.1f x %.1f x %.1f  valid=%s" % (bb.xlen, bb.ylen, bb.zlen, base.val().isValid()))
    print("lid valid:", lid.val().isValid(), "outer %.1f x %.1f, total height %.1f" % (x1 - x0, y1 - y0, floor + ZTOP + lidt))
    for n, d in dummies().items():
        v = base.intersect(d).val().Volume() if base.intersect(d).vals() else 0.0
        v2 = lid.intersect(d).val().Volume() if lid.intersect(d).vals() else 0.0
        print(f"  overlap {n:7s} base {v:8.2f} mm3  lid {v2:6.2f} mm3")
