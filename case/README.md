# Case: JC-1 Mini CRT

A mini CRT monitor case in the style of an 80s office terminal for the
Waveshare ESP32-S3-Touch-LCD-2.8B. Own design, not a copy of any real
device. The name "JC-1" on the front is made up. Light grey body, logo and
trim line in a second colour.

![Model](images/model.png)

<img src="../docs/images/parts-printed.jpg" alt="Printed parts" width="600">

## Contents

```
stl/            print files (model v5)
fusion/jc1_case.py   Fusion 360 script, builds the whole model with parameters
fusion/check.py      check script: timeline, sketches, bodies, collisions
images/         renders from Fusion
LICENSE         CC BY-NC-SA 4.0 (case only, the firmware is GPLv3)
```

## Parts

Eleven parts, one STL each.

| File | What | Print orientation |
|---|---|---|
| `front.stl` | 98 x 84 x 38 mm, window with 45° chamfer, glass pocket, display and screw bosses, speaker grille on the left, two ribs for the stand, inlay pocket for the logo, blind holes for button and knobs, LED hole | face down, together with `logo.stl` |
| `logo.stl` | "JC-1" and trim line, 0.6 mm, sits flush in the front | second colour, same print as the front |
| `back.stl` | straight 6 mm collar, then tapered to 66 x 58, four screw sleeves, nine vents, USB holder block, rails for the amplifier | back wall down |
| `display_bracket_top.stl`, `display_bracket_bottom.stl` | hold the display by the four standoffs of the board | back side down |
| `speaker_bracket.stl` | presses the speaker against the side wall, cable cut-out | back side down |
| `usb_clamp.stl` | plate with a slot for the ribbon cable, presses the USB socket in place | front side down |
| `stand.stl` | neck Ø 34 with a 5° backward tilt and foot Ø 64 x 7 in one piece | bottom down (the STL is tilted as in the model: lay it flat on its bottom face in the slicer) |
| `button.stl` | 8 x 5 mm, decorative | front side down |
| `knob_1.stl`, `knob_2.stl` | Ø 7 mm with pointer line, decorative | front side down |

### Print settings

- Printed on a Bambu Lab printer, 0.2 mm layer height, PLA.
- Grey PLA for everything, black PLA for the logo inlay (`logo.stl`).
  Load `front.stl` and `logo.stl` together as one multi-part object and
  give the logo the second colour.
- No supports needed.
- Put the seam (Z-seam) on the back or another hidden spot. On a test print
  it ended up in the window chamfer, where you see it.

## Purchased parts

| Part | Qty | Used for |
|---|---|---|
| M3 heat-set insert (hole Ø 4.0 x 8 mm) | 14 | 4 front/back, 4 display brackets, 2 speaker bracket, 2 USB clamp, 2 stand |
| M3 x 10 screw (hex socket) | 14 | every screw position (one length for all) |
| 5 mm LED | 1 | decoration, inserted from inside (not connected) |
| USB-C ribbon extension, 15 cm | 1 | socket in the back, angled plug into the board |

Plus the board, a MAX98357A amplifier, an 8 Ω speaker (27 x 30 x 15 mm,
mounting tabs 44 mm) and Dupont wires. See the main [README](../README.md).

## Assembly

1. Set the heat inserts with a soldering iron: front (display bosses,
   case bosses, speaker posts, from outside into the two bottom ribs) and
   back (USB block, from the front).
   <img src="../docs/images/inserts.jpg" alt="Inserts in front and back" width="480">
2. Lay the display glass first into the glass pocket. Put the brackets with
   their centring pins onto the standoffs of the board, 2x M3 x 10 each.
   The bosses are 0.1 mm shorter, so the bracket presses the glass gently.
   No glue.
   <img src="../docs/images/board-brackets.jpg" alt="Brackets on the board" width="380">
   <img src="../docs/images/board-in-front.jpg" alt="Display screwed into the front" width="380">
3. Speaker on the left side wall (sound towards the grille), bracket with
   2x M3 x 10.
   <img src="../docs/images/speaker-bracket.jpg" alt="Speaker bracket in place" width="480">
4. Back: push the USB socket from the front into the holder block, put the
   clamp over the ribbon cable, 2x M3 x 10. Slide the amplifier from the top
   into the rails, it stands on the USB block.
   <img src="../docs/images/usb-clamp.jpg" alt="USB socket in the holder block" width="280">
   <img src="../docs/images/back-amplifier.jpg" alt="Clamp and amplifier in the back part" width="280">
5. Plug in all wires (see [wiring](../docs/wiring.png)), put the back on,
   4x M3 x 10 from behind.
6. The logo is already in the front from the print. Glue button and knobs
   into their holes, push the LED in from inside (its collar rests inside).
7. Screw the stand to the bottom with 2x M3 x 10 from below. The screw heads
   sit deep in the shaft, 4 mm below the case bottom: use a hex key with a
   long shaft.

![Back](images/back.png)
![USB holder](images/usb-holder.png)
![Stand from below](images/stand-bottom.png)

<img src="../docs/images/finished-off.jpg" alt="Finished, front" width="300">
<img src="../docs/images/finished-back.jpg" alt="Finished, back" width="300">

## Design notes

- **Window** is centred on the visible image, not on the glass (the image
  sits 2 mm off centre in the glass). 0.5 mm clearance per side, chamfer
  3 mm at 45° (more is not possible when printing face down).
- **Display mount** without M2 screws: the brackets have recesses over the
  standoffs of the board and Ø 1.5 mm centring pins. No cover in front of
  the display, the touch screen must stay free (a long press opens the
  settings).
- **Image corners:** the window has a 3 mm corner radius. The firmware
  rounds the image corners with its CRT effect at 2.5 mm (28 pixels,
  `CRT_RADIUS` in `ui/crt.h`), so there is 0.5 mm to the frame all around.
  If you change `fenster_r` or `fenster_luft` in the script, change
  `CRT_RADIUS` too (radius = fenster_r minus fenster_luft, 11 pixels per mm).
- **Speaker** on the left, because the USB port of the board is on the right.
- **USB-C socket** (11 x 5.5 x 24 mm) bottom centre in the back wall, in a
  closed pocket with a 9.2 x 3.6 mm opening that keeps it from being pulled
  out.
- **Amplifier** in two rails in the back part. It only slides in part of the
  way, because the Dupont plugs touch one rail, but it holds firmly.
- **Stand** in one piece with a fixed 5° tilt. It does not rotate: the foot
  is round, just turn the whole device.
- **Control strip** is decoration only: the button, knobs and LED have no
  function.

## Fusion 360 script

1. In Fusion 360 open Utilities, Scripts and Add-Ins and run
   `fusion/jc1_case.py`. It creates a new document.
2. All dimensions are user parameters (with comments). Change them under
   Modify, Change Parameters. The logo text only follows `logo_x` and
   `bed_z` when the model is rebuilt.
3. `fusion/check.py` expects: no failed features, all bodies closed, no
   collisions. The text sketches are not fully constrained (unavoidable).

The component, sketch and parameter names in the script are German.

Coordinates: centre of the display image at the origin, X to the right,
Y to the back (front face at y = 0), Z up. Display in landscape, USB-C of
the board on the right.

## Licence

The case (STL files, Fusion scripts, images in this folder) is licensed
under [CC BY-NC-SA 4.0](LICENSE). You may print it for yourself, remix it
and share it, not sell it. The firmware in the rest of this repository is
GPLv3.
