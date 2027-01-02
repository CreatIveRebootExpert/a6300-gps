# Printed test plug for pins 11 and 12

Carries only the two serial contacts for the [serial link test](../../docs/shoe-test.md). A first version with a 1.6 mm tongue fitted into the shoe of an a6300, but nothing came back in the link test. The contacts turned out to be about 3 mm in, measured with a needle, so that tongue was too short. **With a longer tongue the strands reach both contacts, and the link test passed.** The contact is not reliable yet: the plug had to be held in the right position.

The foot follows ISO 518, the standard for accessory shoes. Sony's contact area is not published. Its dimensions come from photos of one a6300 and are estimates:

| Dimension | Value | Uncertainty |
|---|---|---|
| Contact spacing | 0.49 mm (0.5 used) | about 0.01 mm |
| Pin 11 from the middle of the shoe | 0.2 mm towards pin 1 (0 used) | about 0.2 mm |
| Height of the contact ends above the shoe floor | 1.0 mm | about 0.3 mm |
| Distance from the front edge of the foot to the contacts | 3.0 to 3.5 mm, measured with a needle | about 0.5 mm |

There are three versions. The notches on top tell them apart:

| File | Tongue length | Underside of the tongue | Mark | Use |
|---|---|---|---|---|
| `shoe-plug-2.stl` | 4.0 mm | 1.0 mm | two notches | start here |
| `shoe-plug-1.stl` | 3.5 mm | 1.0 mm | one notch | if version 2 doesn't go in all the way |
| `shoe-plug-0.stl` | 3.5 mm | 0.8 mm | none | presses harder; use it if the others make no contact |

The last 0.4 mm of the tongue is a bevel, so the strands can only touch up to 3.6 mm (version 2) or 3.1 mm (versions 0 and 1). An old plug with a 1.6 mm tongue can also have one notch, so measure the tongue if in doubt.

## Print

- **Keep the orientation of the file** (lying on its side), with no supports.
- **Layer height 0.1 mm**, first layer 0.1 or 0.2 mm, no adaptive layers. A 0.4 mm nozzle is fine. The only free span is the slot for the camera's rails, a bridge of about 2 mm.
- Turn on thin walls or the Arachne wall generator, 100 % infill, PETG or PLA.
- After printing, clean the 0.8 mm groove under the tongue with a needle.

## Check the fit without wires

Camera off and battery out. Slide the plug in from the back. **Never force it**: the tongue now reaches the camera's contact springs. The front edge of the foot must end up as far forward as with the old plug. If the tongue stops it earlier, use version 1.

## Fit the strands

A whole 1.5 mm² copper wire is about 1.4 mm thick and would cover three contacts. Use **single strands of about 0.25 mm** from a flexible cable, and **fishing line (nylon) of 0.25 mm** as a spacer. Measure all three together side by side: 0.7 to 0.8 mm is right.

The groove is 0.15 mm deep, so thinner strands disappear in it and may not reach the contacts. If yours are only about 0.13 mm, twist two together and measure again.

No fishing line? Warm a piece of filament and pull it into a thread, then use a part that measures 0.25 mm. Don't use anything that conducts.

1. Straighten two bare strands, each about 5 cm, and cut 2 cm of fishing line.
2. Turn the plug upside down. In the trench behind the tongue there are two holes, 1.2 mm wide. The one nearer the tongue is for pin 12, the other for pin 11. Push one strand through each until it comes out on top.
3. Lay strand 11, the fishing line and strand 12 side by side into the groove, without crossing. With the plug upside down and the tongue pointing towards you, pin 11 is on the left. The fishing line must run from the tip to the pin 12 hole, so that the strands can't touch anywhere.
4. Press the ends down onto the bevel at the tip and cut them flush. Nothing may stick out.
5. Pull the strands tight from above. Fix them with a little superglue in the trench, at the tip and on top. Keep the middle of the groove under the tongue free of glue, and make sure nothing hangs down out of the trench, because the shoe floor is metal.
6. Solder 1 kΩ between the two strands at least 1 cm above the plastic, then insulate everything.

Check with a magnifier that the strands don't touch, then with the multimeter: **about 1 kΩ** between them. Near 0 Ω means they touch, so don't insert the plug. Repeat this after every insertion, and check that no strand is loose.

If the plug sits slightly to one side, a strand may touch pin 10 (a camera input) or 13 (not connected). Pin 17, which can carry battery voltage, is 2.5 mm away from pin 12. To move the strands sideways, change `SHIFT` in `build.py` in steps of 0.1 mm.

Rebuild the files with `python3 hardware/shoe-plug/build.py` (needs `solidcraft-cli`). The STEP files open in any CAD program.
