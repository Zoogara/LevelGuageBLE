# Case

A two-part 3D-printed case for the SparkFun ESP32 Thing, the MPU6050 and an 18650 cell in its holder.
Printed in PETG (ASA is safer if it sits in direct sun). Stick it down with double-sided tape.

| File | What |
|---|---|
| `case_base.stl` | Base: board clips, battery cradle, MPU6050 pins, USB opening, switch cutout |
| `case_lid.stl` | Lid, with an engraved FRONT arrow |
| `mount_plate.stl`, `mount_bar.stl` | Van mount: a plate (114 x 91.6 x 35.8 mm) and a bar (10 x 80 x 4.5 mm) |
| `case.py` | The parametric model ([CadQuery](https://github.com/CadQuery/cadquery)) of the **earlier** design. The current `case_base.stl` and `case_lid.stl` were revised by hand and are not rebuilt by it |
| `preview_top.png`, `preview_iso.png` | The earlier design's base with stand-in blocks for the parts (red board, black battery holder, blue MPU6050, white switch) |

Outside size 96.8 x 59 mm; the base is 24 mm tall and the lid 5.4 mm. Print both parts flat, base open side up, lid with its smooth face on the bed, no supports.

## Layout
- **ESP32 Thing:** front row, USB socket at one end wall (12.5 x 7.5 mm opening). Held by a rigid hook on the front side and a flexible clip on the back side, each 7 mm wide at the middle. Slide the front edge under the hook, then press the back edge down until it clicks.
- **18650 holder:** back row, in a cradle (78.3 x 21 x 21 mm holder).
- **Rocker switch** (SK0975 style, 19.3 x 6.8 mm hole): in the other end wall, above the board and the MPU6050. It goes in the battery + lead: holder +, switch, VBAT pad. With the switch off the battery does not charge from USB.
- **MPU6050:** on two 2.8 mm plastic pins through its 3 mm holes (16 mm apart), held by a dab of hot glue, plus two plain supports at the header edge.
- **Lid:** four M2.5 self-tapping screws in the end walls.

## Orientation in the van
The side of the MPU6050 with the mounting holes is the **back** of the van, so the header side and the lid's FRONT arrow point to the front. Mount the case square to the van's axes and level, then use *Zero angles now* in the app. The case can also stand on its edge with the FRONT arrow pointing up (choose *Upright* under *Mounting* in the app, and which way the lid faces). In the default flat mounting the firmware needs the MPU6050's X axis along the van's front-to-back axis. The X arrow direction on the board was not confirmed, and the app's reverse switches fix a wrong sign but not swapped axes.

## Assembly order
1. Glue the MPU6050 onto its pins.
2. Clip in the ESP32 Thing and drop in the battery holder.
3. Snap the switch into the end wall from outside, then solder its terminals from above.
4. Screw on the lid.

## Not yet checked on a printer
The fit of the switch cutout, the USB opening, the clips and the pins; the MPU6050 hole edge distance (2.3 mm) and the USB socket width (7.7 mm) are estimates. Print the base first.

## Rebuilding the earlier STLs
```
python3 -m venv .venv && .venv/bin/pip install cadquery
.venv/bin/python case.py .
```
