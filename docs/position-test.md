# Position test in RAM

**Result (2027-01-01): passed in the third run.** ARW and JPEG files carry the test coordinate. Details are in [findings.md](findings.md).

Goal: find out whether a photo taken in normal shooting mode gets GPS data when the camera's own position service is given a position. **Nothing is flashed.**

| Part | What stays on the camera |
|---|---|
| `gpstest` and the test position | Nothing. Both live in RAM and are gone once the battery has been out |
| The app *OpenMemories: Tweak*, which gives us a command line | Installed until you uninstall it |

`gpstest` passed offline against the GPS code from this camera's backup. It has since run on the test camera without freezing it. If yours does freeze, take the battery out and put it back.

The command line has full access to the camera and **no password**. Use it only on your home network and switch it off afterwards. Type only the commands below.

## Prepare

1. Full battery and a **spare SD card**. Image quality **RAW & JPEG**.
2. In the camera menu:
   - Note the **Area Setting**. It must match where you are (Germany: Berlin/Paris), because the camera can change it when it gets a position elsewhere.
   - Set **Power Save Start Time** to 30 minutes.
   - Connect to your home Wi-Fi once with **Access Point Settings**.
3. Take **photo 1** in normal mode. It is the comparison photo without a position.
4. Copy `camera/gpstest/build/gpstest` to the top folder of the SD card and name the copy **`GPSTEST.BIN`**. On the test camera, names with lowercase letters were listed but could not be opened.

   If it is missing, build it on the Mac. This puts the compiler in the project's `.venv`:

   ```
   python3 -m venv .venv
   .venv/bin/pip install ziglang==0.17.1
   ZIG="$PWD/.venv/bin/python -m ziglang" sh camera/gpstest/build.sh
   ```

## Install the app (Windows)

The PC needs internet. Set USB Connection to **Mass Storage**, connect the camera, then:

```
cd C:\a6300-backup
.\pmca-console.exe install -i
```

Choose **OpenMemories: Tweak** from the list. Unplug the camera when the tool has finished.

This is the only exception to the "don't use `install`" rule in the backup guide. That rule is about the updater shell.

## Open the command line

1. On the camera, open the application list and start **OpenMemories: Tweak**.
2. Go to the **Developer** tab. Switch on **Wifi**, wait for the IP address, then switch on **Telnet**. **Leave every other tab and switch alone.**
3. On the Mac, with the address shown by the camera:

   ```
   nc <address> 23
   ```

   A few odd characters at the start are normal. If typing gives no answer, use a telnet program such as PuTTY on the PC (connection type Telnet, port 23).

## Look first

```
ls -l /dev/uipc /usr/lib/libosal_uipc.so
ls -l /android/storage/sdcard0/GPSTEST.BIN
```

The file should have 7748 bytes. Copy it and run the first check, pressing Enter after the last line:

```
cp /android/storage/sdcard0/GPSTEST.BIN /tmp/gpstest
chmod 755 /tmp/gpstest
export LD_LIBRARY_PATH=/usr/lib
/tmp/gpstest status
```

Expected:

```
camera reports: no position
camera time zone: 60 minutes from UTC, ...
```

**Stop here if you see anything else**, and send me the output.

## Test

The coordinate is the Brandenburg Gate. The position clears itself after 10 minutes.

1. Start the test in the background, then read its log:

   ```
   /tmp/gpstest set 52.5163 13.3777 34 600 > /tmp/gps.log 2>&1 &
   sleep 3; cat /tmp/gps.log
   ```

   Continue only if the log says `position set for 600 seconds`.
2. Leave the app, switch to **P** mode and take **photo 2**. Don't switch the camera off.
3. Start the app again, reconnect if needed, and clear the position:

   ```
   export LD_LIBRARY_PATH=/usr/lib
   /tmp/gpstest clear
   /tmp/gpstest status
   cat /tmp/gps.log
   ```

   Expected: `cleared`, then `no position` and the same time zone as before. If `/tmp/gpstest` is gone or the output differs, note that and continue.
4. Leave the app and take **photo 3**.

## Third run: detached from the app

In the first two runs (2027-01-01) the position was set and cleared correctly, but no photo contained GPS data. Neither log covers the moment of the photos: in the second run the photos were taken about two minutes before the log began.

Turning the mode dial closes the app and with it Wi-Fi and Telnet. `gpstest run` therefore works on its own in the background, keeps going without the app, and logs to `/tmp/gps.log`.

1. Copy the **new** `gpstest` to the card as `GPSTEST.BIN` (7748 bytes). Set **RAW & JPEG** and **Single Shooting**.
2. Repeat "Look first" up to `status`.
3. Start the test, wait 5 seconds and read the log:

   ```
   /tmp/gpstest run 52.5163 13.3777 34 600
   cat /tmp/gps.log
   ```

   Continue only if the log says `position set for 600 seconds`.
4. Turn the mode dial to **P**. The connection closing is expected. **Wait one minute**, then take two single photos and a short burst in **Continuous Shooting**. Don't switch the camera off.
5. Start the app again and reconnect. Read the log **before anything else**, and don't start another test:

   ```
   cat /tmp/gps.log
   export LD_LIBRARY_PATH=/usr/lib
   /tmp/gpstest status
   /tmp/gpstest clear
   ```

The log uses UTC. Photo times use the camera's local time, which is 2 hours ahead while daylight saving is on.

| Log at the time of the photos | Meaning |
|---|---|
| `position present`, no GPS data in the photo | The recorder ignores the position |
| `position GONE` | Leaving the app, or switching Wi-Fi off, removes it |
| Entries stop early | The camera stops our program when the app closes |

## Finish

1. In the app's Developer tab, switch **Telnet** and **Wifi** off.
2. Switch the camera off and take the battery out for a minute. **Do this even if something went wrong**: it removes the position and the program.
3. Check that the Area Setting is unchanged and set Power Save Start Time back.
4. Put the card in the Mac and read the original files:

   ```
   exiftool -a -G1 -s -gps:all -DateTimeOriginal /Volumes/<card>/DCIM/*/DSC*
   ```

Keep the app if we continue testing. To remove it, use **Application Management** in the camera's application menu.

## Result

| Photos with the coordinate | Meaning |
|---|---|
| Only photo 2, JPEG and ARW | Works. Next: the module and how it delivers live positions |
| Only photo 2, one file type | Works partly. I look at the other file type |
| None, but the log said `position set` | The recorder ignores the position, or it was lost when leaving the app |
| Photo 3 as well | Clearing doesn't work. Must be solved before real use |

Send me the output of every command and of `exiftool`. Remove Wi-Fi names and serial numbers first.
