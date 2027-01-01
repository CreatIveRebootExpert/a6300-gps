#!/usr/bin/env python3
"""Ask the camera over Wi-Fi whether it accepts a position (setLocationInfo).

Without options this only reads: it lists what the camera offers and exits.
The camera has two servers: the built-in one (port 10000), which knows the
command, and the one inside the Smart Remote app (port 8080). Both are tried.
  --send-test   also send the fixed test coordinate below
  --no-fix      send an empty ("no fix") record instead
  --camera      also ask the camera service for its state (read only)
  --wait N      keep trying for N seconds (default 30)
Join the camera's own Wi-Fi first (Smart Remote / Ctrl w/ Smartphone).
"""
import argparse
import datetime
import json
import sys
import time
import urllib.error
import urllib.request

METHOD = 'setLocationInfo'
CAMERA = '192.168.122.1'
BASES = ['http://%s:%d/sony' % (CAMERA, port) for port in (10000, 8080)]
# 48 deg 51' 29.9988" N, 2 deg 17' 40.2000" E: a landmark, easy to recognise
TEST = {'lat': 48.858333, 'lon': 2.294500, 'alt': 35.0}


def rational(value, denom):
    return {'valNumer': round(value * denom), 'valDenom': denom}


def lat_long(value, positive, negative):
    """Degrees and minutes are integers, seconds is a fraction (1/10000)."""
    units = round(abs(value) * 3600 * 10000)
    degrees, rest = divmod(units, 3600 * 10000)
    minutes, seconds = divmod(rest, 60 * 10000)
    return {'reference': positive if value >= 0 else negative,
            'degrees': degrees, 'minutes': minutes,
            'secondsNumer': seconds, 'secondsDenom': 10000}


def altitude(value):
    return dict(rational(abs(value), 10), sign='+' if value >= 0 else '-')


def utc_text(when):
    """The camera insists on 22 characters; the last five are milliseconds."""
    when = when.astimezone(datetime.timezone.utc)
    return when.strftime('%Y-%m-%dT%H:%M:') + '%05d' % (
        when.second * 1000 + when.microsecond // 1000)


def location(lat, lon, alt, when, status='gps'):
    return {
        'gpsReceiveStatus': status, 'gpsMeasureMode': '3D',
        'latitude': lat_long(lat, 'north', 'south'),
        'longitude': lat_long(lon, 'east', 'west'),
        'utc': utc_text(when),
        'altitudeMsl': altitude(alt), 'altitudeGeoid': altitude(0),
        'vdop': rational(1, 10), 'hdop': rational(1, 10), 'pdop': rational(1, 10),
        'wgs': 'WGS-84',
        'speed': dict(rational(0, 10), unit='kph'),
        'trueBearing': rational(0, 10), 'magneticBearing': rational(0, 10),
    }


def call(base, service, method, params=(), timeout=5):
    body = json.dumps({'method': method, 'params': list(params), 'id': 1,
                       'version': '1.0'}).encode()
    req = urllib.request.Request('%s/%s' % (base, service), body,
                                 {'Content-Type': 'application/json'})
    # never go through a configured proxy: the camera is on the local link
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    with opener.open(req, timeout=timeout) as reply:
        return json.loads(reply.read().decode('utf-8', 'replace'))


def find_servers(bases, wait):
    """Return the servers that answer, and the last failure of each other one."""
    end = time.monotonic() + wait
    while True:
        found, failed = [], {}
        for base in bases:
            try:
                call(base, 'camera', 'getVersions', timeout=2)
                found.append(base)
            except urllib.error.HTTPError:
                found.append(base)      # it answered, just not to this question
            except ValueError:
                found.append(base)
            except OSError as e:
                failed[base] = getattr(e, 'reason', e)
        if found or time.monotonic() >= end:
            return found, failed
        time.sleep(1)


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--base', action='append',
                   help='server address, instead of the two known ones')
    mode = p.add_mutually_exclusive_group()
    mode.add_argument('--send-test', action='store_true')
    mode.add_argument('--no-fix', action='store_true')
    p.add_argument('--camera', action='store_true')
    p.add_argument('--wait', type=float, default=30)
    args = p.parse_args(argv)

    print('Looking for the camera ...', flush=True)
    found, failed = find_servers(args.base or BASES, args.wait)
    for base, why in failed.items():
        print('%s: %s' % (base, why))
    if not found:
        if any(isinstance(w, ConnectionRefusedError) for w in failed.values()):
            print('\nSomething answers at that address, but no server is running.'
                  '\nIs the camera still showing its Wi-Fi screen?')
        else:
            print('\nThe camera is not reachable. Check that this computer is still on'
                  '\nthe camera\'s Wi-Fi: it may have switched back to another network.')
        return 2

    def ask(base, service, method, *params):
        try:
            answer = call(base, service, method, params)
        except urllib.error.HTTPError as e:
            answer = {'http': e.code}
        except (OSError, ValueError) as e:
            answer = {'failed': str(e)}
        print('%s.%s -> %s' % (service, method, json.dumps(answer)))
        return answer

    offered = None
    for base in found:
        print('\n== %s' % base)
        for service in ('system', 'camera'):
            ask(base, service, 'getVersions')
            listing = ask(base, service, 'getMethodTypes', '')
            if any(isinstance(m, list) and m and m[0] == METHOD
                   for m in listing.get('results', [])):
                offered = offered or (base, service)
        if args.camera:
            ask(base, 'camera', 'getAvailableApiList')
            ask(base, 'camera', 'getEvent', False)
    print('\n%s is %s by this camera in its current mode.' %
          (METHOD, 'OFFERED' if offered else 'NOT offered'))

    if args.send_test or args.no_fix:
        if not offered:
            print('Nothing was sent.')
            return 1
        now = datetime.datetime.now(datetime.timezone.utc)
        answer = ask(*offered, METHOD, location(
            TEST['lat'], TEST['lon'], TEST['alt'], now,
            '' if args.no_fix else 'gps'))
        ok = 'result' in answer and 'error' not in answer
        print('Record %s. Only EXIF in a new photo shows whether it was used.'
              % ('accepted' if ok else 'rejected'))
        return 0 if ok else 1
    return 0 if offered else 1


if __name__ == '__main__':
    sys.exit(main())
