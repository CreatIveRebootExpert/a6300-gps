# Phase 2: steps at the camera

Parts 1 and 2 are **done** (2027-01-01): the camera does not offer the position command, and the backup is complete except for three empty bootloader files. Continue with the [position test](position-test.md).
You can now buy the shoe connector. See [shoe-test.md](shoe-test.md) for what it must have.

## 1. Wi-Fi test (done, kept for reference)

1. Install the EXIF reader: `brew install exiftool`.
2. Use a spare SD card. Set image quality to **RAW & JPEG**.
3. On the camera, start the smartphone-control app (Smart Remote). It shows a Wi-Fi name and password, and then "connecting", which is normal.
4. Join that Wi-Fi from the Mac. The Mac has no internet meanwhile and may switch back to your home network by itself, so check the Wi-Fi name just before step 5.
5. In the repository, run the read-only query and save the output:

   ```
   python3 tools/wifi_probe.py --camera | tee probe.txt
   ```

   Smart Remote's own server doesn't know the position command, so **NOT offered** is expected here. Then repeat steps 3–5 with the other Wi-Fi functions in the camera's wireless menu, above all **Send to Smartphone**, and save each output under its own name (`probe-send.txt` and so on). One of them may start the built-in server that does know it.

6. If the result is **OFFERED**, send the test coordinate (the Eiffel Tower):

   ```
   python3 tools/wifi_probe.py --send-test | tee -a probe.txt
   ```

7. If the record is accepted, take a photo within a few seconds with the shutter button, still in this mode if it allows shooting.
8. Exit the app and take a second photo in normal mode.
9. Clear the position: start the app again, rejoin the Wi-Fi, and run `python3 tools/wifi_probe.py --no-fix`. Take a third photo in the app.
10. Read the **original files from the card**, not copies sent to a phone:

    ```
    exiftool -a -G1 -s -gps:all /Volumes/<card>/DCIM/*/DSC*
    ```

| Result | Next |
|---|---|
| Test coordinate in photos 1 and 2, none in 3 | Route W works in normal shooting too. Build the module |
| Coordinate in photo 1 only | Route W works in app mode only. Decide whether that is enough |
| Accepted, but no coordinate in any photo | Route B |
| Rejected, or not offered | Route B |
| Coordinate still in photo 3 | Route W keeps old positions. Needs solving before use |

Send back `probe.txt` and the `exiftool` output. `probe.txt` can contain the camera's Wi-Fi name, so don't post it publicly.

## 2. Backup (required before any firmware change)

The updater shell restarts the camera in update mode and runs from there. According to its authors, it leaves the installed firmware untouched. It lists the ILCE-6300 as supported.

**Use a Windows PC, not macOS.** On macOS the tool needs Sony kernel extensions to reach the camera in update mode, and without them it stops with "Access denied". On Windows it uses the built-in USB drivers. These steps worked on the test camera.

### Set up the PC (once)

1. Download `pmca-console-v0.18-win.exe` from the [official release page](https://github.com/ma1co/Sony-PMCA-RE/releases/tag/v0.18).
2. Create the folder `C:\a6300-backup`, put the file there and rename it to `pmca-console.exe`.
3. Don't install the Zadig/libusb drivers that the tool's documentation mentions. They are only for service mode, which we don't use.

### Connect

Use a full battery. **Don't unplug the camera while it is in update mode.**

1. On the camera, set USB Connection to **Mass Storage** (not Auto, MTP or PC Remote), then connect it directly to the PC, without a hub.
2. Close Sony software, photo import windows and Explorer windows that show the card. If Windows offers to **format or repair** a drive, always cancel.
3. Open PowerShell **as administrator** and check the connection. This only reads, and should name an ILCE-6300. The output includes the serial number, so remove that before sharing it:

   ```
   cd C:\a6300-backup
   .\pmca-console.exe info
   ```

4. Start the shell, and confirm on the camera if it asks:

   ```
   mkdir first
   cd first
   ..\pmca-console.exe updatershell
   ```

   If it times out while the camera is in update mode, repeat the last command.

### First visit: look only

1. At the prompt, run `info`.
2. Run `shell`, then `cat /proc/partitions`, then `exit`.
3. Leave with `exit` and let the camera restart. Check the partition list before continuing.

### Second visit: copy

1. Start the shell again in the `first` folder and run `bootloader`.
2. For **every** `nflasha` partition in the list, run `pull /dev/nflashaN`. Skip plain `nflasha`, which is the whole device.
3. Leave with `exit` and let the camera restart.
4. Repeat in a new folder `C:\a6300-backup\second`, then compare. This lists every file whose two copies differ:

   ```
   cd C:\a6300-backup
   Get-ChildItem first -File | ForEach-Object {
     $other = Join-Path second $_.Name
     if (-not (Test-Path $other)) { "$($_.Name): missing in second" }
     elseif ((Get-FileHash $_.FullName).Hash -ne (Get-FileHash $other).Hash) { "$($_.Name): differs" }
   }
   ```

   Partitions that hold settings or logs may differ between runs. Bootloader, `nflasha3`, `nflasha5`, `nflasha15` and `nflasha16` must match.
5. Copy the folder to the Mac **outside the repository**, and keep a copy on another disk. The dump contains serial numbers and possibly Wi-Fi passwords, so keep it private.

In this shell, **don't use** `push`, `tweak`, `install` or any `bk` command. Most of them write to the camera.

Leaving with `exit` also makes the camera save its own settings store. We don't change any settings, but this means the visit is not strictly read-only.

Keep Sony's 2.01 updater as well. Whether it will reinstall 2.01 over 2.01 is unconfirmed. Check that before the first flash.

## 3. Shoe breakout

The shoe is the planned link to the module: pins 11 and 12 are a serial port of the main processor. Wiring details are in [findings.md](findings.md), and the first test is in [shoe-test.md](shoe-test.md). Nothing here has been measured yet.

| Pin | Published function | Breakout connection |
|---|---|---|
| 1, 2, 3 | Accessory ID 3, 2, 1 | Leave open |
| 7, 15 | Signal ground | Ground |
| 8 | Not connected on the a6300 | Leave open |
| 9 | GPS CTS, camera output | 1 kΩ to test point |
| 10 | GPS RTS, camera input | 1 kΩ to test point |
| 11 | GPS TXD, camera output | 1 kΩ to test point |
| 12 | GPS RXD, camera input | 1 kΩ to test point |
| 13 | Not connected on the a6300 | Leave open |
| 14, 16 | Audio line out on the a6300 | Leave open |
| 17 | Battery, 6.1–8.4 V, 1.6 A fuse | 10 kΩ to test point |
| 21 | Power ground | Power ground |
| 23, 24 | Frame ground | Leave open |

On the a6300 these pins are not shared with the internal Wi-Fi chip.

Before connecting it:

1. Without the camera, check that no neighbouring pins are shorted, and that pin 17 is isolated from everything else.
2. Insulate pin 17 first. It carries battery voltage.
3. Attach and remove the plug only with the camera off and the battery out.

Then **measure only; drive nothing**:

1. Connect scope ground to pin 7, using a 10× probe.
2. Record pin 17 with the camera off, starting, on, asleep and turning off.
3. Record the idle level of pins 9–12 in the same states.

The series resistors allow voltage readings only, not powering a module. How much current pin 17 may supply is a separate question for after these measurements.
