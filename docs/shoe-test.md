# Serial link test at the hot shoe

Goal: prove that the camera's second serial port reaches shoe pins 11 and 12. **Nothing is flashed and no setting changes.** `shoetest` runs from RAM.

The camera sends numbered lines on pin 11. A resistor carries them back into pin 12, and the program counts what returns. The camera is the only thing driving the lines.

`shoetest` works the port's registers directly. The normal way, `/dev/ttyAM1`, fails on the camera with error 5, because the recorder program holds the port's interrupt ([findings](findings.md#serial-port-in-the-firmware)). The recorder also has its own driver for the port and may have set it up. So the program borrows the port only while it is switched off or raises no interrupt for two seconds, masks its interrupts, and restores the port and its clock afterwards. If the camera takes the port back during the test, the program stops and leaves it alone.

Part A has passed on the camera, which kept working normally during the test. Part B has passed too: 186 of 600 lines came back intact through a hand-held test plug, and none with an empty shoe. Still to do: measure the signal level. If the camera freezes, take the battery out. Nothing is stored, so it then starts as before.

![Contact positions in the camera shoe and on the plug](shoe-contacts.svg)

The spacing is not published. Photos of this camera give about 0.49 mm, so most likely 0.5 mm.

## Part A: without a connector

Do this now. It shows that the port works, and gives the comparison value.

1. Copy `camera/shoetest/build/shoetest` to the top folder of the SD card as **`SHOETEST.BIN`**. To build it, use the compiler set up in [position-test.md](position-test.md):

   ```
   ZIG="$PWD/.venv/bin/python -m ziglang" sh camera/shoetest/build.sh
   ```

2. Leave the shoe empty. Open the command line as described in [position-test.md](position-test.md), and stay in the app.
3. Copy the program and run it:

   ```
   cp /android/storage/sdcard0/SHOETEST.BIN /tmp/shoetest
   chmod 755 /tmp/shoetest
   /tmp/shoetest 10
   ```

The program first joins the port's output to its input inside the chip, then sends through the shoe.

Expected: `inside the chip` with 20 lines sent and 20 returned intact, `through the shoe` with `bytes sent 1500`, and `NOTHING RECEIVED`. If the link is reported as working with an empty shoe, the test proves nothing, so stop.

## Part B: with the link

Either print the [test plug](../hardware/shoe-plug/README.md), which has only contacts 11 and 12, or use a Multi Interface Shoe plug, for example from a broken accessory. **Check that contacts 11 and 12 are really fitted**, because many accessories leave out the ones they don't use.

1. Connect **1 kΩ between contacts 11 and 12** of the plug. Don't hold a loose resistor against the contacts in the camera: they are tiny and close together, and a slip could short pin 17 (battery voltage) to a processor pin. Connect nothing else. On a ready-made plug, insulate contact 17, which can carry battery voltage.
2. Check with the multimeter: about 1 kΩ between 11 and 12, and no connection from either to any other contact.
3. Switch the camera off, take the battery out, insert the plug, and put the battery back. The program in `/tmp` is now gone, so repeat steps 2 and 3 of part A with the plug in place.

While it sends, the program shows one character per second: `+` for intact lines, `?` for damaged data, `.` for nothing. Push and tilt the plug slowly to find the position where it makes contact.

| Result | Meaning |
|---|---|
| `LINK WORKS` | The shoe is connected. Next: measure the level, then the module |
| `THE PORT ITSELF DOES NOT WORK` | The problem is inside the camera, not at the shoe. Send me the output |
| `PORT IN USE` | The camera is using the port, so nothing was sent. Send me the output |
| `THE CAMERA TOOK THE PORT BACK` | The camera started using the port during the test. Send me the output |
| `NOTHING RECEIVED` | Measure pin 11 as below. The pins may not be in serial mode, or a contact is open |
| `SOME LINES LOST` | The shoe is connected, but the plug's contact is unreliable |
| `RECEIVED SOMETHING ELSE` | Probably only contact 12 touches. Check the strand on contact 11 |

## Measure the level

Do this before any module is connected. Run `/tmp/shoetest 600` and measure pin 11 against pin 7 (ground) with a 10× probe. One bit should last about 8.7 µs. Ctrl-C ends the program early and still restores the port. Note the high and low voltage. About 3.15 V is expected, but the module's interface depends on the real value.

Afterwards, switch Telnet and Wifi off in the app, switch the camera off and take the battery out for a minute.
