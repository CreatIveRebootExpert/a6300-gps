# Phase 1 findings: can the a6300 take a position?

Basis: Sony's official updaters for the ILCE-6300 (2.01) and, as a camera with built-in GPS, the DSC-HX400V (2.10).
Everything here comes from reading firmware files. The one exception is the Wi-Fi test on 2027-01-01, marked **Camera**.

- **Verified**: read directly in code or data, or checked by running something.
- **Inferred**: a conclusion from that evidence which could still be wrong.
- **Camera**: observed on a real a6300 (firmware 2.01).
- **Published**: reported by others and not checked here.

## Gate 1 decision

1. **Route A (plug in a GPS accessory) is dropped.** The a6300 contains Sony's GPS driver, but it is switched off, its pins are not assigned, and no GPS accessory ID was found.
2. **The Wi-Fi command (route W) was tested on the camera and is dropped.** The server that knows `setLocationInfo` was not running in either mode tested.
3. **Route B (patched firmware) is next.** The photo recorder still has its GPS code and asks an internal service for the position, so that is where to supply it. Tests start in RAM, after a full backup.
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
| The shoe's port table (`0x01120005`) is empty and the shared-line pins are unassigned | Verified |
| The shoe connector has GPS serial pins (8–12 and 16) | Published; see [phase2-camera.md](phase2-camera.md) |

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
| No receiver for that queue was found in the a6300 firmware. Searched: libraries, kernel, recorder and the memory snapshot. A few dozen queue registrations could not be resolved, so one may still exist | Open |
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

## Route B candidates, if needed

Each starts as a test in RAM:

1. Inject a position into `PsmGps`, using the record format above.
2. Answer queue `0x00a00214` with our own daemon.
3. Enable the GPS driver and replace `/dev/ttyAM1` with a source of NMEA data.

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

- Build camera patches from the camera's own backup, not from the 2.01 updater.
- Reinstalling 2.01 would install an older build, and Sony's updater may refuse it. Restoring from the backup is untested.
