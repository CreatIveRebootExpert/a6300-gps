#!/usr/bin/env python3
"""Checks wifi_probe.py against a stand-in camera. Run: python3 tools/test_wifi_probe.py"""
import contextlib
import datetime
import http.server
import io
import json
import re
import socket
import threading
import unittest

import wifi_probe as w


def free_port():
    with socket.socket() as s:
        s.bind(('127.0.0.1', 0))
        return s.getsockname()[1]


class FakeCamera(http.server.BaseHTTPRequestHandler):
    offered = True
    seen = []

    def do_POST(self):
        req = json.loads(self.rfile.read(int(self.headers['Content-Length'])))
        type(self).seen.append((self.path, req))
        if req['method'] == 'getMethodTypes':
            out = {'results': [['getVersions', [], ['string*'], '1.0']] +
                   ([['setLocationInfo', ['{}'], [], '1.0']] if self.offered else [])}
        elif req['method'] == 'setLocationInfo' and not self.offered:
            out = {'error': [12, 'No Such Method']}
        else:
            out = {'result': []}
        body = json.dumps(dict(out, id=req['id'])).encode()
        self.send_response(200)
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *a):
        pass


class Probe(unittest.TestCase):
    def setUp(self):
        FakeCamera.offered, FakeCamera.seen = True, []
        self.srv = http.server.HTTPServer(('127.0.0.1', 0), FakeCamera)
        threading.Thread(target=self.srv.serve_forever, daemon=True).start()
        self.base = 'http://127.0.0.1:%d/sony' % self.srv.server_port

    def tearDown(self):
        self.srv.shutdown()
        self.srv.server_close()

    def run_probe(self, *args):
        with contextlib.redirect_stdout(io.StringIO()) as out:
            return w.main(['--base', self.base, *args]), out.getvalue()

    def sent(self):
        return [r for _, r in FakeCamera.seen if r['method'] == 'setLocationInfo']

    def test_default_only_reads(self):
        code, _ = self.run_probe('--camera')
        self.assertEqual(code, 0)
        self.assertTrue(all(r['method'].startswith('get') for _, r in FakeCamera.seen))

    def test_not_offered(self):
        FakeCamera.offered = False
        self.assertEqual(self.run_probe()[0], 1)
        self.assertEqual(self.run_probe('--send-test')[0], 1)
        self.assertEqual(self.sent(), [])

    def test_second_server_is_used(self):
        closed = 'http://127.0.0.1:%d/sony' % free_port()
        self.assertEqual(self.run_probe('--base', closed)[0], 0)

    def test_refused_is_explained(self):
        with contextlib.redirect_stdout(io.StringIO()) as out:
            code = w.main(['--base', 'http://127.0.0.1:%d/sony' % free_port(), '--wait', '0'])
        self.assertEqual(code, 2)
        self.assertIn('no server is running', out.getvalue())

    def test_waits_for_server(self):
        port = free_port()
        def later():
            self.late = http.server.HTTPServer(('127.0.0.1', port), FakeCamera)
            self.late.serve_forever()
        threading.Timer(1, later).start()
        found, _ = w.find_servers(['http://127.0.0.1:%d/sony' % port], 10)
        self.assertEqual(len(found), 1)
        self.late.shutdown()
        self.late.server_close()

    def test_send_and_no_fix(self):
        self.assertEqual(self.run_probe('--send-test')[0], 0)
        self.assertEqual(self.run_probe('--no-fix')[0], 0)
        self.assertEqual([r['params'][0]['gpsReceiveStatus'] for r in self.sent()], ['gps', ''])

    def test_utc(self):
        t = datetime.datetime(2027, 1, 1, 9, 5, 59, 999999, datetime.timezone.utc)
        self.assertEqual(w.utc_text(t), '2027-01-01T09:05:59999')
        self.assertRegex(w.utc_text(t), re.compile(r'^\d{4}-\d\d-\d\dT\d\d:\d\d:\d{5}$'))

    def test_coordinates(self):
        for v in (48.858333, -33.9999999999, 0.0, -0.0083333333, 179.99999999):
            c = w.lat_long(v, 'north', 'south')
            self.assertLess(c['minutes'], 60)
            self.assertLess(c['secondsNumer'], 60 * c['secondsDenom'])
            back = c['degrees'] + c['minutes'] / 60 + c['secondsNumer'] / c['secondsDenom'] / 3600
            self.assertAlmostEqual(back, abs(v), places=7)
            self.assertEqual(c['reference'], 'north' if v >= 0 else 'south')

    def test_altitude_sign(self):
        self.assertEqual(w.altitude(-12.3), {'valNumer': 123, 'valDenom': 10, 'sign': '-'})


if __name__ == '__main__':
    unittest.main()
