# Phase 1 findings: can the a6300 take a position?

Basis: Sony's official updaters for the ILCE-6300 (2.01) and, as a camera with built-in GPS, the DSC-HX400V (2.10).
Most of this comes from reading firmware files. Results from the real camera are marked **Camera**.

- **Verified**: read directly in code or data, or checked by running something.
- **Inferred**: a conclusion from that evidence which could still be wrong.
- **Camera**: observed on a real a6300 (firmware 2.01).
- **Published**: reported by others and not checked here.

## Gate 1 decision

1. **Route A (plug in a GPS accessory) is dropped.** The a6300 contains Sony's GPS driver, but it is switched off, its pins are not assigned, and no GPS accessory ID was found.
2. **The Wi-Fi command (route W) was tested on the camera and is dropped.** The server that knows `setLocationInfo` was not running in either mode tested.
3. **Route B (supply the position inside the camera) is next.** The photo recorder still has its GPS code and asks an internal service for the position. That service can be given one from RAM, **without patching or flashing**. **Confirmed on the camera: photos carry the position.** See [position-test.md](position-test.md).
4. **Route C (tag photos after shooting) stays the fallback.**

### Wi-Fi test results

| Camera mode | Port 10000 (built-in server) | Port 8080 (Smart Remote) | Status |
|---|---|---|---|
| Send to Smartphone | Refused | Refused | Camera |
| Smart Remote | Refused | Answers; `setLocationInfo` not in its method list; no `system` service (404) | Camera |

Other wireless modes were not tested, and no other ports were tried. A hidden way to start the built-in server may exist, but even then no receiver for the position was found.

## GPS driver

| Finding | Status |
|---|---|
| `libgps_rsrc.so` is present on both cameras. It uses `/dev/ttyAM1` at 115200 baud, 8N1, and expects a MediaTek receiver (NMEA plus PMTK commands; the first is `$PMTK180*3B`) | Verified |
| It starts only if setting `0x01080019` is not 0, or setting `0x0051000f` is 5 | Verified |
| `0x01080019` defaults to 0 on the a6300 and 1 on the HX400V. `0x0051000f` defaults to 1 on both | Verified |
| The three GPS pin pairs (`0x00f9039f`/`a0`, `0x00f90156`/`4e`, `0x00f90089`/`45`) are unassigned (`0xffffffff`) on the a6300 and assigned on the HX400V | Verified |
| `0x01080019` also controls the Android property `device.gps.supported` | Verified |
| Switching on `0x01080019` alone is not enough, because the driver would have no pins to power or reset a receiver | Inferred |

## Hot shoe

| Finding | Status |
|---|---|
| The shoe library has the same code and data on both cameras | Verified |
| The a6300 reacts to these IDs (ID3, ID1, ID2): 050405, 050505, 050404, 010505 (flash), 050201, 050402, 050403, 050501, 050301 | Verified |
| None of them leads to GPS code | Inferred; not every path was followed |
| The shoe's port table (`0x01120005`) is empty | Verified |
| Of the seven shared-line pin pairs (`0x00f904a6`–`b1`, `0x00f90365`/`66`), six are unassigned. The seventh is assigned to the reset line of the internal Wi-Fi chip on the a6300 | Verified |

### Wiring

From Sony's service manual for the a6300 (level 3, "ILCE-6300/6300L/6300M_L3"), sheets SY-1066 (11/31), SY-1066 (23/31) and ST-1035 (3/3). Everything in this table is **Published** and not yet measured.

| Shoe pin | Wired to | Use for us |
|---|---|---|
| 11 (TXD, camera out) | Main processor, `UART2_TXD` | Camera to module |
| 12 (RXD, camera in) | Main processor, `UART2_RXD` | Module to camera |
| 9 (CTS, camera out), 10 (RTS, camera in) | Main processor, `UART2_CTS`/`UART2_RTS` | Not needed |
| 8 (GPS power control) | **Nothing** | None |
| 13 (logic supply) | **Nothing** | **No 3.15 V supply from the shoe** |
| 14, 16 | Audio line out, left and right. Not a GPS reset on this camera | Leave open |
| 17 (battery voltage) | Transistor switch, controlled by the processor | Possible supply |
| 1, 2, 3 | Accessory ID 3, 2, 1 | Selects the accessory type |

The sheets show no parts between the processor and pins 9–12, so there is probably little protection. The internal Wi-Fi chip has its own lines and does not share the shoe's.

### Serial port in the firmware

| Finding | Status |
|---|---|
| The kernel enables hardware serial ports 0 and 2 (`cfg.uart=5`, also in the camera's own backup). Port 2 becomes `/dev/ttyAM1` | Verified |
| `/dev/ttyAM1` is the port Sony's GPS driver uses | Verified |
| On the camera, `/dev/ttyAM1` is `uart2` at address `0xf2002000`, interrupt 152 | Verified on the camera |
| It ends at shoe pins 11 (camera out) and 12 (camera in), which the manual calls `UART2` | Verified on the camera |
| `/dev/ttyAM1` can't be used as it is: every access fails with error 5. The recorder program already holds interrupt 152 (`liro-152`), and Linux can't start the port without it | Error and interrupt owner verified on the camera; the link between them follows from the driver's code |
| The recorder has its own driver for three serial ports, this one included | Verified in its code |
| Something had set this port up for 9600 baud with even parity and interrupts on, then switched its clock off. That matches the recorder's driver, which two nearly identical parts of the recorder use at 9600 baud for short text messages (`#…*`). Their purpose is unknown | Port state verified on the camera; who set it up is inferred |
| After a fresh start the port's clock is on (seen about 2 and 3 minutes after the start, with and without the plug). In an earlier session it was off. What switches it off is unknown | Verified on the camera |
| The recorder had received no interrupt from the port in any of these sessions, so it sets the port up but does not seem to use it. It could still start to, so our program has to notice that | Count verified on the camera / inferred |
| A program can reach the port's registers through `/dev/mem`, which this kernel does not restrict | Verified on the camera |
| The port works under our control: 20 of 20 lines came back intact when joined inside the chip. It then sent 1500 bytes with the shoe empty and received none, and the camera kept working normally | Verified on the camera |
| The port's input clock is 48 MHz, or 12 MHz if the low byte of `0xf2a31170` is `0x3f` | Verified in the recorder's code |
| The processor pins are switched to serial use without any change by us. With 1 kΩ between pins 11 and 12, 186 of 600 lines sent at 115200 baud came back intact, in unbroken stretches of up to 17 seconds while the hand-held plug made contact. With an empty shoe, none came back | Verified on the camera ([test](shoe-test.md)) |
| The signal level is about 3.15 V | Inferred from the processor's supply; measure it |
| The recorder program answers a factory command named `MI_UART_LOOPBACK`, so Sony probably tests a serial link here in the factory | Inferred |

**Decision:** the shoe is the link to the module. The module's program in the camera has to work the port directly, as `shoetest` does, or take interrupt 152 from the recorder. Neither needs a flash. The [link test](shoe-test.md) has passed.

### Power from the shoe

| Finding | Status |
|---|---|
| Setting `0x007c0015` lists the accessories that get battery voltage on pin 17. Only one ID the camera knows is on it: 050405 (ID1 22 kΩ, ID2 and ID3 to ground) | Verified |
| A module with that ID would be powered by the camera | Inferred |
| What else the camera does with that ID (audio input, flash display, power saving) | Open |

## How a position gets into a photo

| Finding | Status |
|---|---|
| The recorder (`av-cam.bin`, function `0x40af88`) requests the position from queue `0x00a00214`. If the reply is valid it fills the EXIF GPS fields, including the datum "WGS-84" | Verified |
| `PsmGps` in `libObj.so` answers that queue | Verified |
| `PsmGps` can also read a stored last position (setting `0x00a10003`) | Verified; its effect is unknown |

## The Wi-Fi command

| Finding | Status |
|---|---|
| The camera's web server (`orb-server`) implements `setLocationInfo` 1.0 in the `system` service | Verified |
| `orb-server` listens on port 10000 and is a different server from the one in the Smart Remote app (port 8080). Smart Remote's server does not contain the command | Verified |
| `orb-server` is started by a built-in remote-control object (`ObjRemote` in `libObj.so`). Neither mode tested started it | Verified / Camera |
| It is listed only if the camera's capability list contains `0x23`. What sets that on an a6300 is unknown | Verified / open |
| An accepted position is sent as command `0x3000` to queue `0x010804f4`. If delivery fails, the handler returns −9 | Verified |
| No receiver for that queue (`0x010804f4`) was found in the a6300 firmware. Searched: libraries, kernel, recorder and the memory snapshot. A few dozen queue registrations could not be resolved, so one may still exist | Open |
| The HX400V has no such command in the libraries checked | Verified |

### Message format

Verified in the parser unless marked:

- `gpsReceiveStatus`: `gps`, `dgps`, or an **empty string, which sends a blank record**. We use that for "no fix" (that meaning is inferred).
- `gpsMeasureMode`: `2D` or `3D`.
- `latitude`, `longitude`: `reference` (`north`/`south`, `east`/`west`), `degrees`, `minutes`, `secondsNumer`, `secondsDenom`.
- `utc`: exactly 22 characters, `YYYY-MM-DDTHH:MM:` then **five digits of milliseconds**, for example `2027-01-01T09:05:59999`. There is no `Z`.
- `altitudeMsl`, `altitudeGeoid`: `valNumer`, `valDenom`, `sign` (`+`/`-`).
- `speed`: `valNumer`, `valDenom`, `unit` (`kph`, `mi`, `kn`).
- `vdop`, `hdop`, `pdop`, `trueBearing`, `magneticBearing`: `valNumer`, `valDenom`. Which fields belong to which type is inferred.
- `wgs`: a string. Its accepted values are unknown.

## Repacking and flashing

| Finding | Status |
|---|---|
| The unmodified a6300 update unpacks and repacks to an identical file (SHA-256 `5098d80c…c1ca`) | Verified |
| The camera accepts a modified image, because images carry checksums and not signatures | Published for the a6000 |
| Partition `nflasha5` is a warm-boot snapshot of memory (about 199 MB unpacked) and includes loaded `libObj.so` code | Verified |
| A patched library may therefore have no effect, or clash with the snapshot, unless the snapshot is rebuilt or bypassed | Inferred; **must be solved before any route B flash** |

## Supplying a position from RAM

Basis: `libObj.so` and the memory snapshot from the camera's own backup. Addresses are for build `36134_07.2018061901`.

| Finding | Status |
|---|---|
| `PsmGps` in `libObj.so` contains a GPS emulator with its own queue, `0x00a10322`. An emulated fix goes through the same code as a real one | Verified |
| It works with the GPS driver switched off (`0x01080019` = 0), so that setting stays untouched | Verified offline |
| The power state must be 0 for a fix to be accepted. Normally it is 3 | Verified offline |
| The position is withheld if setting `0x00a10019` is 2. On this camera it is 0 | Verified |
| All these queues accept **synchronous** messages only. Sony's `ulogio uipc` command sends asynchronously, so it cannot be used | Verified in the kernel module |
| A synchronous message to a queue without a receiver returns `0xfffffc04` and does not hang | Verified in the kernel module |
| A fix can make the camera **change its time zone** (Area Setting). See below | Verified offline |
| No settings are written during set or clear | Verified offline |

### Messages

Little-endian. Offsets are from the start of the message.

| Queue | Purpose | Layout |
|---|---|---|
| `0x00a00212` | Power | 16 bytes. Result at 0 (32 bits), state at 8: 0 on, 3 off |
| `0x00a10322` | Emulator | Command at 0 (16 bits), argument at 2. Commands: 0 disable, 1 enable, 2 position, `0x5a` clear (send it with arguments 0 and 1). No result is returned |
| `0x00a10322`, command 2 | Position | 24 bytes. Satellites at 2 (more than 3 gives a 3D fix), latitude at 4 and longitude at 8 (signed, 10⁻⁷ degrees), altitude at 12 (metres), 1 at 16 |
| `0x00a00214` | The recorder's query | `0x5b0` bytes. Result at 0, `0x1001` at 4, record from `0x1c` |
| `0x0090013d` | Read clock and zone | `0x28` bytes, sent with `osal_snd_sync_direct`. Size at 0, 2 at `0x10`, result at `0x12`, clock at `0x14` (status at `0x1c`), zone in minutes at `0x1e`, daylight saving at `0x20`, zone status at `0x22` |

Record fields, from the start of the record: valid `0x00`; south `0x0c`; latitude degrees, minutes and seconds (numerator, denominator) at `0x0e`, `0x10`, `0x14`, `0x16`; east `0x24`; longitude at `0x26`, `0x28`, `0x2c`, `0x2e`; below sea level `0x39`; altitude at `0x3c`, `0x3e`; GPS time valid `0x2bc`.

### Time zone side effect

After a fix, `GpsAutoZoneAdjust` looks up the zone at the position and at four points around it. If none equals the camera's zone, it sets the zone found at the position. It does this only while setting `0x01070140` is 0 (as on this camera) and the clock status is 0 or 1.

- German coordinates with the zone at UTC+1 cause no change (8 places tested; daylight saving tested for Berlin).
- `gpstest` refuses coordinates more than 40 minutes of solar time away from the camera's zone. That is an approximation, so it also compares the zone afterwards and reports a change.
- **For the finished product this is open**: a traveller's camera would change zone by itself, which may or may not be wanted.

### Offline test

`camera/gpstest` ran in a CPU emulator against the camera's own GPS code, with the camera's memory snapshot and settings.

- Set, read back through the recorder's query, and clear all work, for north/south and east/west.
- With the power message dropped on purpose, it reports that the position was not accepted and clears.
- **Not covered**: writing EXIF, the real clock service, thread timing, and whether the program survives leaving the app. Semaphores and other services were replaced by stand-ins.

### Camera tests (2027-01-01): passed

| Finding | Status |
|---|---|
| With a position set by `gpstest run`, the camera writes it into its own photos in normal shooting (P mode): ARW and JPEG, single shots and continuous shooting. 5 of 5 shots carried the exact test coordinate and altitude | Camera |
| This needs no patch, no flashing and no changed GPS setting | Camera |
| A photo taken about three minutes earlier has no GPS data | Camera |
| The position survives closing the app, which stops Wi-Fi and Telnet | Camera |
| Two earlier runs gave no GPS data. In the second, the log began after the photos were taken. Why the first failed is unknown | Camera / open |
| GPS date and time are missing, because the emulator supplies none | Camera |
| Speed, track and DOP are written as 0, although they are unknown | Camera; to be fixed or left out |
| Behaviour after sleep, power off and a battery change | Open |

Alternatives that are no longer needed: to answer the recorder's queue ourselves, or to enable the GPS driver and replace `/dev/ttyAM1` with a source of NMEA data.

## Reproducing

`tools/bootstrap.sh --sibling` fetches and unpacks both updates. `tools/settings_dump.py` reads the default settings and `tools/shoe_table.py` the shoe IDs. Sony's files stay out of git.

## Camera build (from the backup, 2027-01-01)

The test camera runs build `36134_07.2018061901` (June 2018). Sony's 2.01 updater contains the older build `36134_06.2017112401` (November 2017). We found no newer a6300 updater than 2.01.

| Compared with the 2.01 updater | Result | Status |
|---|---|---|
| `av-cam.bin` (still recorder) and `vmlinux.bin` | Identical | Verified |
| `libObj.so` (holds `PsmGps`) | Rebuilt and 8 bytes shorter. Same GPS strings, but addresses must be found again | Verified |
| `nflasha15`, `nflasha16` | Same file lists; 16 and 113 files changed | Verified |
| `nflasha5` (memory snapshot) | Different: 1554 chunks instead of 1635 | Verified |

- The bootloader backup is incomplete: `boot2`–`boot4` are empty in both copies. The tool ignores read errors, so the cause is unknown. We never write the bootloader.
- Build camera patches from the camera's own backup, not from the 2.01 updater.
- Reinstalling 2.01 would install an older build, and Sony's updater may refuse it. Restoring from the backup is untested.
