# Printed test plug for pins 11 and 12

Carries only the two serial contacts for the [serial link test](../../docs/shoe-test.md). The foot of version 1 has been checked in an a6300 and fits. The wire channels were widened after that, and **the plug has not been tested with strands yet.**

The foot follows ISO 518, the standard for accessory shoes. Sony's contact area is not published. Its dimensions come from photos of one a6300 and are estimates:

| Dimension | Value | Uncertainty |
|---|---|---|
| Contact spacing | 0.49 mm (0.5 used) | about 0.01 mm |
| Pin 11 from the middle of the shoe | 0.2 mm towards pin 1 (0 used) | about 0.2 mm |
| Height of the contact ends above the shoe floor | 1.0 mm | about 0.3 mm |

Version 1 fitted, so the lowest useful tongue is somewhere at or below 1.0 mm. There are two versions, and the notch on top tells them apart:

| File | Underside of the tongue | Mark | Use |
|---|---|---|---|
| `shoe-plug-1.stl` | 1.0 mm | one notch | known to fit, start here |
| `shoe-plug-0.stl` | 0.8 mm | none | presses harder; use it if version 1 makes no contact |

## Print

- **Keep the orientation of the file** (lying on its side), with no supports.
- **Layer height 0.1 mm**, first layer 0.1 or 0.2 mm, no adaptive layers. The layers form the grooves for the two strands.
- Turn on thin walls or the Arachne wall generator, 100 % infill, PETG or PLA.
- Before printing, check the slicer preview between 9.0 and 10.0 mm height: two separate grooves in the tongue, with two layers of plastic between them.

## Check the fit without wires

Camera off and battery out. Slide the plug in from the back. **Never force it.**

## Fit the strands

A whole 1.5 mm² copper wire is about 1.4 mm thick and would cover three contacts. Use **single strands of about 0.25 mm** from a flexible cable. Measure one: above 0.3 mm is too thick.

1. Straighten two bare strands, each about 5 cm.
2. Turn the plug upside down. In the trench behind the tongue there are two holes, 1.2 mm wide. The one nearer the tongue is for pin 12, the other for pin 11. Push one strand through each until it comes out on top.
3. Lay each strand forward into its groove under the tongue, and bend the end up into the slot at the tip. Cut it flush. Nothing may stick out.
4. Pull the strands tight from above. Fix them with a little superglue in the trench and on top. Keep the glue off the part under the tongue, and make sure no strand hangs down out of the trench, because the shoe floor is metal.
5. Solder 1 kΩ between the two strands at least 1 cm above the plastic, then insulate everything.

Check with a magnifier that the strands don't touch, then with the multimeter: **about 1 kΩ** between them. Near 0 Ω means they touch, so don't insert the plug. Repeat this after every insertion, and check that no strand is loose.

If the plug sits slightly to one side, a strand may touch pin 10 (a camera input) or 13 (not connected). Pin 17, which can carry battery voltage, is 2.5 mm away from pin 12. To move the strands sideways, change `SHIFT` in `build.py` in steps of 0.1 mm.

Rebuild the files with `python3 hardware/shoe-plug/build.py` (needs `solidcraft-cli`). The STEP files open in any CAD program.
