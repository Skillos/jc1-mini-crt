# JC-1 Mini CRT: stand-in server to test the web page of the board on the PC.
#   python webmock.py <johnny.cfg> [port]     then http://localhost:8765/
# api/status is a fixed example state.
# Licence: GNU GPL v3 or later.
import json, os, subprocess, sys
from http.server import BaseHTTPRequestHandler, HTTPServer

HERE = os.path.dirname(os.path.abspath(__file__))
PAGE = os.path.join(HERE, '..', '..', 'platform', 'esp32', 'web_page.html')
CFG = sys.argv[1]
PORT = int(sys.argv[2]) if len(sys.argv) > 2 else 8765
TOOL = os.environ.get('WEBTEST', os.path.join(HERE, 'webtest'))

status = {
    'program': 'johnny',
    'programs': [{'key': k, 'name': n} for k, n in
                 [('johnny', 'Johnny'), ('rotate', 'Rotate'), ('aquarium', 'Aquarium'), ('rain', 'Rain')]],
    'brightness': 100, 'volume': 60, 'day_cycle': 'original', 'crt': 'on',
    'timezone': 'Europe/Berlin', 'timezones': ['UTC', 'Europe/Berlin', 'America/New_York'],
    'audio': 'ready', 'memory': 57000, 'psram': 3000000, 'psramblock': 2000000,
    'night': 0, 'time': 0, 'wifi': 'mock server', 'story_day': 3,
    'speed': 968, 'frames': 370, 'late': 4, 'work': 31, 'compose': 12, 'display': 15,
}


class Handler(BaseHTTPRequestHandler):
    def reply(self, code, body, ctype):
        self.send_response(code)
        self.send_header('Content-Type', ctype)
        self.send_header('Cache-Control', 'no-store')
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path in ('/', '/index.html'):
            self.reply(200, open(PAGE, 'rb').read(), 'text/html; charset=utf-8')
        elif self.path.startswith('/api/status'):
            import time
            status['time'] = int(time.time())
            self.reply(200, json.dumps(status).encode(), 'application/json')
        else:
            self.reply(404, b'not found', 'text/plain')

    def do_POST(self):
        body = self.rfile.read(int(self.headers.get('Content-Length', 0))).decode()
        for part in body.split('&'):
            k, _, v = part.partition('=')
            if k in ('program', 'day_cycle', 'crt'):
                status[k] = v
            elif k == 'timezone':
                status[k] = v.replace('%2F', '/')
            elif k in ('brightness', 'volume'):
                status[k] = int(v)
            elif k == 'story_reset':
                status['story_day'] = 1
        print('api/set', body, flush=True)
        self.reply(200, b'ok', 'text/plain')

    def log_message(self, *a):
        pass


HTTPServer(('127.0.0.1', PORT), Handler).serve_forever()
