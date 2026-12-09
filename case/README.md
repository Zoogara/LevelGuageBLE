# Case

A two-part 3D-printed case for the SparkFun ESP32 Thing, the MPU6050 and an 18650 cell in its holder, and a
mount that holds it in the van. Printed in PETG (use ASA if it sits in direct sun: PETG softens at about
75 to 80 °C).

| File | What |
|---|---|
| `case_base.stl` | Base: board rails and catches, MPU6050 pins, USB opening, switch slot |
| `case_lid.stl` | Lid with an engraved FRONT arrow and four countersunk screw holes. Exported in print orientation |
| `mount_plate.stl`, `mount_bar.stl` | Van mount: a plate (114 x 91.6 x 35.8 mm) and a hinged bar (10 x 80 x 4.5 mm). See [The mount](#the-mount) |
| `case.py` | The parametric model ([CadQuery](https://github.com/CadQuery/cadquery)) of the **earlier** design. The current `case_base.stl` and `case_lid.stl` were revised by hand and are not rebuilt by it |
| `preview_top.png`, `preview_iso.png` | The earlier design's base with stand-in blocks for the parts (red board, black battery holder, blue MPU6050, white switch) |

Outside size 96.8 x 59 mm with rounded corners. The base is 24 mm tall and the lid 5.4 mm (a 2.4 mm plate with a
3 mm lip that locates it in the base). Floor and side walls are 2.4 mm thick; the end walls are about 6.4 mm.
Print both parts flat, no supports: the base open side up, the lid as exported, with its outer face (the one with
the FRONT arrow) on the bed.

## Layout
Seen from above with the lid off and the FRONT side (the arrow) towards you:

- **ESP32 Thing:** front row. It sits between two low rails 25 mm apart, held by small catches. The USB socket
  faces the end wall on the **left**, through a 12.5 x 7.4 mm opening that starts 3.2 mm above the floor.
- **18650 holder:** back row, in an open pocket 21 mm wide (78.3 x 21 x 21 mm holder), located by three small stops
  at the pocket's front edge. There is no separate cradle.
- **Rocker switch** (SK0975 style, 19.3 x 6.8 mm hole): in the end wall on the **right**, above the MPU6050, as in
  the original design. The top edge of the hole is 3 mm below the rim. Behind the hole the wall is recessed from
  the inside (about 22.5 mm wide, open to the rim) to give the switch body room. The switch goes in the battery +
  lead: holder +, switch, VBAT pad. With the switch off the battery does not charge from USB.
- **MPU6050:** in the right-hand end, on two 2.8 mm plastic pins through its 3 mm holes (16 mm apart), held by a
  dab of hot glue, plus two low supports at the header edge. The header edge points to the front.
- **Lid:** four countersunk screws, one in each corner of the end walls (pilot holes about 2 mm; M2.5 self-tapping
  screws as before).

## Orientation in the van
The side of the MPU6050 with the mounting holes is the **back** of the van, so the header side and the lid's FRONT arrow point to the front. Mount the case square to the van's axes and level, then use *Zero angles now* in the app. The case can also stand on its edge with the FRONT arrow pointing up (choose *Upright* under *Mounting* in the app, and which way the lid faces). In the default flat mounting the firmware needs the MPU6050's X axis along the van's front-to-back axis. The X arrow direction on the board was not confirmed, and the app's reverse switches fix a wrong sign but not swapped axes.

## Assembly order
1. Glue the MPU6050 onto its pins.
2. Clip the ESP32 Thing between its rails and drop in the battery holder.
3. Put the switch in its slot from above, then solder its terminals.
4. Screw on the lid.
5. Slide the case into the mount and close the bar.

## The mount
A flat plate that the case slides into, with a hinged bar at one end that closes behind it. The case is held on
all sides, with no clips or springs in the plate itself. The stop wall is at the switch end of the case, and the
bar closes over the **USB end**.

**The plate**
- Screws to the van with four countersunk screws, or sticks down with tape on the flat back. It sits flat whether
  the case is mounted horizontally or on its edge, as the mount works the same in any orientation.
- A **stop wall** at one end, 4 mm thick and 12 mm high, is what the case pushes against.
- Two **side walls** run along the long edges. Each has a small lip at the top that overhangs the case by 1.8 mm, so
  it cannot lift off, with a 45° lead-in so the case slides under it easily.
- The case fits between the walls with about 0.3 mm of side clearance and 0.4 mm of height clearance: no rattle,
  and it still slides freely.

**The foam.** A 3 mm foam strip sits in a shallow recess in the stop wall, below where the case's switch sits. With
the case in and the bar closed, the case squeezes the foam by about 1 mm. The foam pushes the case back towards the
bar, which keeps the bar pressed shut and takes up any slack along the case. The foam is only compressed end-on and
is not rubbed during sliding, so it should wear slowly.

**The bar.** A full-width bar hinged on an M3 pin along the open end of the plate, with a nylon-lock nut so the pin
cannot back out from vibration.
- *Open:* it swings up and out of the way, standing about 90 mm clear, so the case slides in and out freely.
- *Closed:* it swings down across the USB end of the case and its tip drops into a slot in a pillar on the plate. The
  slot has a shelf that stops it, and the slot walls stop it moving sideways. The case's push on the bar goes along
  the pin and into the ears and slot walls, not as a twisting force on the hinge, so it should survive repeated
  opening and closing.

**The detent.** The bar has a 0.5 mm domed bump, 6.2 mm across, on the face that meets the slot wall. As the bar
closes, the bump clicks into a matching pocket in the wall. It is light on purpose: the foam pressure keeps the bar
shut, and the bump stops it falling open when the case is not in.

**Charging.** With the bar closed the case's USB opening stays clear, so the case can stay mounted while charging.
To remove it, lift the bar, slide the case out, then slide it back and drop the bar.

## Not yet checked on a printer
Only the bar's printed fit and the detent have been checked on a real print. The foam force, the detent strength
and the case-in-mount fit are estimates. For the case itself, the fit of the switch cutout, the USB opening, the rails
and catches and the pins is unchecked; the MPU6050 hole edge distance (2.3 mm) and the USB socket width (7.7 mm) are
estimates. Print the base first.

## Rebuilding the earlier STLs
```
python3 -m venv .venv && .venv/bin/pip install cadquery
.venv/bin/python case.py .
```
