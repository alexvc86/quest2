"""Exercise a truncated HTTP video stream on Quest, then restore the real PS5.
Requires an authorized USB Quest and an installed debug APK. Does not stop PS5.
"""
import http.server
import json
import re
from pathlib import Path
import subprocess
import threading
import time
import urllib.request

ROOT = Path(__file__).resolve().parents[1]
ADB = ROOT / 'tools/android/platform-tools/adb.exe'
DEVICE = '1WMHH833061076'
OUT = ROOT / 'host/diagnostics/2026-12-08/optimization'
OUT.mkdir(parents=True, exist_ok=True)

def adb(*args):
    return subprocess.check_output([str(ADB), '-s', DEVICE, *args], timeout=30)

config = urllib.request.urlopen('http://192.168.1.137:7520/config.json', timeout=5).read()

class Handler(http.server.BaseHTTPRequestHandler):
    failures = 0
    def log_message(self, *_):
        pass

    def do_GET(self):
        if self.path == '/config.json':
            self.send_response(200)
            self.send_header('Content-Length', str(len(config)))
            self.end_headers()
            # Deliberately split config across writes.
            self.wfile.write(config[:9]); self.wfile.flush()
            time.sleep(.05)
            self.wfile.write(config[9:])
        elif self.path == '/frames' and Handler.failures < 2:
            Handler.failures += 1
            self.send_response(200)
            self.send_header('Connection', 'close')
            self.end_headers()
            self.wfile.write(b'\x00')  # Truncated length: deterministic EOF.
            self.close_connection = True
        elif self.path in ('/frames', '/audio'):
            self.send_response(200)
            self.send_header('Connection', 'close')
            self.end_headers()
            try:
                with urllib.request.urlopen('http://192.168.1.137:7520'+self.path, timeout=6) as upstream:
                    while True:
                        data = upstream.read(4096)
                        if not data:
                            break
                        self.wfile.write(data)
                        self.wfile.flush()
            except (OSError, ValueError):
                pass
            self.close_connection = True
        else:
            self.send_error(503)

server = http.server.ThreadingHTTPServer(('127.0.0.1', 17520), Handler)
threading.Thread(target=server.serve_forever, daemon=True).start()
started = int(adb('shell', 'date', '+%s').strip()) * 1000
try:
    adb('reverse', 'tcp:17520', 'tcp:17520')
    adb('shell', 'am', 'start', '-S', '-n', 'com.questdirect.app/.MainActivity',
        '--es', 'server', '127.0.0.1:17520')
    pid = adb('shell', 'pidof', 'com.questdirect.app').decode().strip()
    time.sleep(12)
    history = adb('exec-out', 'run-as', 'com.questdirect.app', 'cat', 'files/stream-errors.log')
    (OUT / 'injected-errors.log').write_bytes(history)
    entries = re.split(r'(?m)^time=', history.decode(errors='replace'))[1:]
    assert any(int(x.split()[0]) >= started and 'app=0.4.2 channel=video' in x
               and 'java.io.EOFException' in x for x in entries), 'EOF was not recorded'
    recovery = adb('logcat', '-d', '-t', '1500', '-s', 'QuestDirect')
    (OUT / 'automatic-recovery.log').write_bytes(recovery)
    assert any(pid in line.split() and float(line.split('video fps=')[1].split()[0]) > 30
               for line in recovery.decode(errors='replace').splitlines() if 'video fps=' in line), 'No automatic video recovery'
    assert Handler.failures == 2
    print('PASS: fragmented config, two EOFs recorded, automatic video recovery in same process', flush=True)
finally:
    try:
        adb('shell', 'am', 'start', '-S', '-n', 'com.questdirect.app/.MainActivity')
    finally:
        adb('reverse', '--remove', 'tcp:17520')
        server.shutdown()

time.sleep(15)
log = adb('logcat', '-d', '-t', '1500', '-s', 'QuestDirect')
(OUT / 'restored-quest.log').write_bytes(log)
lines = log.decode(errors='replace').splitlines()
print('\n'.join(x for x in lines if 'video fps=' in x)[-1500:], flush=True)
status = urllib.request.urlopen('http://192.168.1.137:7520/status.json', timeout=5).read()
(OUT / 'restored-ps5.json').write_bytes(status)
print(status.decode(), flush=True)
