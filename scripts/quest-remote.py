"""Web remote for 2D (TV) apps on the Quest: sends D-pad/media keys over ADB to the app's panel.
Usage: python scripts/quest-remote.py [adb-serial]   then open the printed URL on the phone (same Wi-Fi).
"""
import http.server, os, re, secrets, socket, subprocess, sys

ADB = os.path.join(os.path.dirname(__file__), '..', 'tools', 'android', 'platform-tools', 'adb.exe')
if not os.path.exists(ADB):
    ADB = os.path.expandvars(r'%LOCALAPPDATA%\Android\Sdk\platform-tools\adb.exe')
SERIAL = sys.argv[1] if len(sys.argv) > 1 else '1WMHH833061076'
TOKEN = secrets.token_hex(3)  # keeps casual LAN visitors from sending keys
KEYS = {'up': 'DPAD_UP', 'down': 'DPAD_DOWN', 'left': 'DPAD_LEFT', 'right': 'DPAD_RIGHT', 'ok': 'DPAD_CENTER',
        'back': 'BACK', 'play': 'MEDIA_PLAY_PAUSE', 'ff': 'MEDIA_FAST_FORWARD', 'rw': 'MEDIA_REWIND', 'menu': 'MENU'}

def adb(*args):
    return subprocess.run([ADB, '-s', SERIAL, *args], capture_output=True, text=True, timeout=10).stdout

def panel_display():
    """Display id of the newest 2D app panel (ids grow with every launch, and change on each start)."""
    found, display = [], None
    for line in adb('shell', 'dumpsys', 'activity', 'activities').splitlines():
        m = re.match(r'Display #(\d+)', line)
        if m:
            display = int(m.group(1))
            continue
        m = re.search(r'ActivityRecord\{\S+ u0 ([\w.]+)/', line)
        if m and display and not m.group(1).startswith(('com.oculus', 'com.android.settings', 'com.android.systemui')):
            found.append(display)
    return str(max(found)) if found else None

PAGE = """<!doctype html><meta name=viewport content="width=device-width,initial-scale=1"><style>
body{background:#111;color:#eee;font:20px sans-serif;text-align:center;margin:0;padding:12px}
button{width:28vw;height:28vw;max-height:110px;margin:4px;border:0;border-radius:16px;background:#2b3a55;color:#fff;font-size:28px}
#s{height:24px;color:#8c8}</style><div id=s>&nbsp;</div>
<div><button onclick=k('up')>▲</button></div>
<div><button onclick=k('left')>◀</button><button onclick=k('ok')>OK</button><button onclick=k('right')>▶</button></div>
<div><button onclick=k('down')>▼</button></div>
<div><button onclick=k('back')>⮌</button><button onclick=k('play')>⏯</button><button onclick=k('menu')>☰</button></div>
<div><button onclick=k('rw')>⏪</button><button onclick=k('ff')>⏩</button></div>
<script>function k(n){fetch('/%s/'+n,{method:'POST'}).then(r=>r.text()).then(t=>s.textContent=t)}</script>"""

class H(http.server.BaseHTTPRequestHandler):
    def reply(self, body, code=200):
        self.send_response(code); self.send_header('Content-Type', 'text/html; charset=utf-8'); self.end_headers(); self.wfile.write(body.encode())
    def do_GET(self):
        self.reply(PAGE % TOKEN) if self.path == '/' + TOKEN else self.reply('no', 404)
    def do_POST(self):
        m = re.fullmatch(r'/%s/(\w+)' % TOKEN, self.path)
        if not m or m.group(1) not in KEYS:
            return self.reply('no', 404)
        d = panel_display()
        if d is None:
            return self.reply('No hay app 2D abierta')
        adb('shell', 'input', '-d', d, 'keyevent', 'KEYCODE_' + KEYS[m.group(1)])
        self.reply('%s → pantalla %s' % (m.group(1), d))
    def log_message(self, *a): pass

if __name__ == '__main__':
    ip = socket.gethostbyname(socket.gethostname())
    for addr in socket.getaddrinfo(socket.gethostname(), None, socket.AF_INET):
        if addr[4][0].startswith('192.168.1.'):
            ip = addr[4][0]
    print('Mando listo: http://%s:8080/%s  (Ctrl+C para salir)' % (ip, TOKEN), flush=True)
    http.server.ThreadingHTTPServer(('0.0.0.0', 8080), H).serve_forever()
