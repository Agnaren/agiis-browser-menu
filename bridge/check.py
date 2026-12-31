"""Tests CarLink.exe with the real mod in the simulator. Usage: python check.py BRIDGE_BUILD MOD_BUILD
Everything stays on this PC and in a temporary folder, with its own shared memory: it can run beside the game."""
import json, re, warnings, shutil, socket, ssl, subprocess, sys, tempfile, threading, time
from pathlib import Path
warnings.simplefilter('ignore', DeprecationWarning)
bridge, mod = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
if len(sys.argv) < 4:  # two independent parts, side by side: each has its own folder, ports and shared memory
    parts = [subprocess.Popen([sys.executable, __file__, str(bridge), str(mod), p], stdout=subprocess.PIPE, text=True, encoding='utf-8', errors='replace') for p in ('car', 'friends', 'story')]
    parts.append(subprocess.Popen([str(bridge / 'Release/pocket_test.exe')], stdout=subprocess.PIPE, text=True))
    for p in parts: print(p.communicate()[0], end='')
    sys.exit(max(p.returncode for p in parts))
import os
part = os.environ['CARLINK_PART'] = sys.argv[3]
HOME, AWAY = {'car': (18765, 18775), 'friends': (18766, 18776), 'story': (18767, 18777)}[part]
work = Path(tempfile.mkdtemp(prefix='clb_'))
insecure = ssl.create_default_context(); insecure.check_hostname = False; insecure.verify_mode = ssl.CERT_NONE

class Exe:
    def __init__(self):
        self.p = subprocess.Popen([str(work / 'CarLink.exe')], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding='utf-8', errors='replace')
        self.text = ''; threading.Thread(target=self.read, daemon=True).start()
        self.until(r'Q  quit')
    def read(self):
        for l in self.p.stdout: self.text += l
    def until(self, what, start=0, wait=8):
        end = time.time() + wait
        while time.time() < end:
            if m := re.search(what, self.text[start:]): return m
            time.sleep(.02)
        raise TimeoutError(what + '\n' + self.text[-600:])
    def key(self, k, what):
        at = len(self.text); self.p.stdin.write(k); self.p.stdin.flush(); return self.until(what, at)
    def pin(self): time.sleep(.4); return self.key('p', r'PIN:  (\d{6})').group(1)
    def stop(self): self.p.kill(); self.p.wait()

def connect(port, wait=4):
    s = socket.create_connection(('127.0.0.1', port), wait)
    return insecure.wrap_socket(s) if port == AWAY else s
def raw(port, data, wait=4):
    """Sends bytes and returns everything until the server closes or goes quiet."""
    s = connect(port, wait); out = b''
    try:
        s.sendall(data)
        while b := s.recv(65536): out += b
    except (TimeoutError, OSError): pass
    s.close(); return out
def ask(port, method, path, body='', key=None, host='127.0.0.1'):
    h = f'{method} {path} HTTP/1.1\r\nHost: {host}\r\nConnection: close\r\nContent-Length: {len(body.encode())}\r\n' + (f'Authorization: Bearer {key}\r\n' if key else '')
    out = raw(port, (h + '\r\n' + body).encode()).decode(errors='replace')
    return (int(out.split()[1]), out.split('\r\n\r\n', 1)[1]) if out else (0, '')
class Stream:
    def __init__(self, port, key):
        self.s = connect(port, 5); self.s.sendall(f'GET /api/state HTTP/1.1\r\nHost: 127.0.0.1\r\nAuthorization: Bearer {key}\r\n\r\n'.encode())
        self.f = self.s.makefile('rb'); self.closed = False; self.lines = []; threading.Thread(target=self.read, daemon=True).start()
    def read(self):
        try:
            while l := self.f.readline():
                if l.startswith(b'{'): self.lines.append(json.loads(l))
        except (OSError, ValueError): pass
        self.closed = True
    def until(self, f, wait=6):
        end = time.time() + wait
        while time.time() < end:
            if self.lines and f(self.lines[-1]): return self.lines[-1]
            time.sleep(.01)
        raise TimeoutError(str(self.lines[-1:]))
    def ended(self, wait=6):
        end = time.time() + wait
        while time.time() < end and not self.closed: time.sleep(.02)
        return self.closed

results = []
def check(name, ok): results.append(bool(ok)); print('PASS' if ok else 'FAIL', name, flush=True)

game = exe = None
def start_game():
    r = [y for x in ('0x0CDE8ACB5D22736D=3', '0x5BEA2E0B99571F5A=100', '0xDBC5FD94E329B1B7=-45.0', '0x90E741FD01D39097=40.0', '0x770BD74372134FD0=0') for y in ('--result', x)] if part == 'story' else []
    for x in ['PLAYER_PED_ID=7', 'IS_PED_IN_ANY_VEHICLE=1', 'GET_VEHICLE_PED_IS_USING=42', 'DOES_ENTITY_EXIST=1', 'GET_VEHICLE_ENGINE_HEALTH=0.9', 'GET_ENTITY_SPEED=10.0',
              'GET_NUM_UNLOCKED_RADIO_STATIONS=3', 'GET_RADIO_STATION_NAME=220012015', f'GET_ENTITY_MODEL={0x3B0670BEA7102573}']: r += ['--result', x]
    return subprocess.Popen([str(mod / 'vhsim/vhsim.exe'), str(work / 'CarLinkSim.asi'), '--quiet', *r, '--ticks', '40000000'], stdout=subprocess.DEVNULL)
try:
    shutil.copy(bridge / 'Release/CarLink.exe', work); shutil.copy(mod / ('Release/CarLinkStory.asi' if part == 'story' else 'Release/CarLinkSim.asi'), work / 'CarLinkSim.asi')
    (work / 'data').mkdir()
    (work / 'data/settings.ini').write_text(f'[CarLink]\nthisPcOnly=1\nhomePort={HOME}\ninternetPort={AWAY}\npublicAddress=home.example\n')
    exe = Exe()
    pin = exe.until(r'PIN:  (\d{6})').group(1)
    if part == 'friends':
        key = ask(HOME, 'POST', '/api/pair', pin)[1]
        s = Stream(HOME, key); game = start_game(); s.until(lambda x: x['car'])
        do = lambda m, k=key, port=HOME: ask(port, 'POST', '/api/command', m, k)
        cars = lambda m, k=key: ask(HOME, 'POST', '/api/cars', m, k)
        exe.key('i', rf'home\.example:{AWAY}')
        # Player, world and friends with a friend link
        act = lambda m, k=key, port=HOME: ask(port, 'POST', '/api/do', m, k)
        guests = lambda m, k=key: ask(HOME, 'POST', '/api/guests', m, k)
        check('player options need cheats', act('pGod 1') == (200, 'refused') and act('tThrow 0') == (200, 'refused'))
        do('12 0 1'); s.until(lambda x: x['cheats'])
        r1 = act('pGod 1'); r2 = act('wSpeed 40'); x = s.until(lambda x: x['fx']['pGod'] == 1 and x['fx']['wSpeed'] == 40)
        check('player options work and come back', r1 == r2 == (200, 'done') and x['fx']['pRun'] == 100 and x['home'].endswith(f':{HOME}') and x['guests'] == 0)
        check('bad options are rejected', all(act(m)[0] == 400 for m in ('', 'pGod', 'pGod 2', 'pGod -1', 'pGod 1 1', 'pGod  1', 'nope 1', 'pGod x', ' 1', 'wSpeed 9', 'tThrow 99999999999')))
        models = json.loads(ask(HOME, 'GET', '/api/models', '', key)[1])
        check('any car can be asked for by name', len(models) > 200 and ['Ambulance', 'car'] in models and {k for _, k in models} >= {'car', 'bike', 'plane', 'heli', 'boat'} and all(cars(m)[0] in (400, 404) for m in ('new', 'new -1', f'new {len(models)}', 'new x')))
        code = guests('new')[1]; first_code = code; code = guests('new')[1]
        join = lambda c, port=AWAY: ask(port, 'POST', '/api/guest', c)
        check('only the newest friend link works', re.fullmatch('[0-9a-f]{32}', code) and join(first_code)[0] == join('0' * 32)[0] == join('')[0] == 403)
        st, pal = join(code); st2, pal2 = join(code, HOME)
        check('friends join from the internet and from home', st == st2 == 200 and pal != pal2 and re.fullmatch('[0-9a-f]{64}', pal))
        v = Stream(AWAY, pal); seen = v.until(lambda x: 1)
        check('a friend sees no car, address or setting', set(seen) == {'guest', 'link', 'open', 'rough', 'driving'} and seen['open'] is False and s.until(lambda x: x['guests'] == 2))
        check('nothing works until the player allows it', act('tThrow 0', pal, AWAY)[0] == 403)
        act('guests 1'); v.until(lambda x: x['open'] and not x['rough'])
        one = act('tThrow 0', pal, AWAY); two = act('tThrow 0', pal, AWAY); other = act('tShake 0', pal2)
        check('a prank works, then has to wait', one == (200, 'done') and two[0] == 429 and other[0] == 429)
        time.sleep(1.1); other = act('tShake 0', pal2); again = act('tShake 0', pal, AWAY); time.sleep(3)
        check('each friend has their own wait', other == (200, 'done') and again[0] == 429 and act('tShake 0', pal, AWAY) == (200, 'done'))
        features = [(k, int(t)) for k, t in re.findall(r'X\(\w+, "(\w+)", \w+, \d+, \d+, \d+, (\d)\)', (Path(__file__).parent / '../shared/features.h').read_text(encoding='utf-8'))]
        check('a friend reaches only the mild pranks', len(features) > 60 and all(act(f'{k} 0', pal, AWAY)[0] == 403 for k, t in features if t != 1))
        check('a friend gets nothing else', all(ask(AWAY, m, p, b, pal)[0] in (401, 403, 409) for m, p, b in (('POST', '/api/command', '1 0 1'), ('POST', '/api/guests', 'new'), ('POST', '/api/link', ''), ('POST', '/api/station', '0 x'), ('POST', '/api/cars', 'save x'), ('GET', '/api/cars', ''), ('GET', '/api/garage', ''), ('GET', '/api/models', ''))))
        act('guestsRough 1'); v.until(lambda x: x['rough']); time.sleep(3)
        check('rough pranks only when allowed', act('tFire 0', pal, AWAY) == (200, 'done') and act('aHeal 0', pal, AWAY)[0] == 403)
        act('guests 0'); v.until(lambda x: not x['open']); time.sleep(3)
        check('and off is off', act('tThrow 0', pal, AWAY)[0] == 403)
        check('a friend can leave', ask(HOME, 'POST', '/api/unpair', '', pal2)[0] == 200 and act('tThrow 0', pal2)[0] == 401)
        more = [join(code)[0] for _ in range(10)]
        check('no more than ten friends', more == [200] * 9 + [403])
        check('removing friends ends them and their link', guests('remove')[0] == 200 and v.ended(6) and act('tThrow 0', pal)[0] == 401 and join(code)[0] == 403 and do('17 0 0')[0] == 200)
        check('friends are never stored', len((work / 'data/phones.txt').read_text().split()) == 1)
        do('12 0 0'); check('cheats off ends the player options', s.until(lambda x: not x['cheats'] and x['fx']['pGod'] == 0 and x['fx']['wSpeed'] == 100))

        # Port forwarding and Tailscale next to each other
        ini = work / 'data/settings.ini'
        ini.write_text(ini.read_text() + 'testTailscale=1\n'); exe.stop(); exe = Exe()
        seen = exe.until(r'Tailscale +100\.64\.1\.2')
        check('port forwarding is the normal way', 'QR code uses port forwarding' in exe.text and f'home.example:{AWAY}' in exe.text)
        exe.key('t', 'QR code uses Tailscale'); pin = exe.pin(); key = ask(HOME, 'POST', '/api/pair', pin)[1]; s = Stream(HOME, key)
        check('T switches to Tailscale and the links follow', s.until(lambda x: x['address'] == '100.64.1.2') and 'tailscale=1' in ini.read_text())
        exe.key('t', 'QR code uses port forwarding')
        check('and back again', s.until(lambda x: x['address'] == 'home.example') and 'tailscale=0' in ini.read_text())
        exe.key('t', 'QR code uses Tailscale'); exe.key('i', 'off, home Wi-Fi only')
        exe.key('i', 'QR code uses Tailscale'); check('internet off and on keeps Tailscale', 'tailscale=1' in ini.read_text())
        exe.key('t', 'QR code uses port forwarding'); exe.key('i', 'off, home Wi-Fi only')
        exe.key('i', 'QR code uses port forwarding'); check('and keeps port forwarding', 'tailscale=0' in ini.read_text())
        ini.write_text(ini.read_text().replace('home.example', '100.83.1.1')); exe.stop(); exe = Exe()
        exe.until('QR code uses Tailscale'); after = ini.read_text()
        check('an old Tailscale address in the settings becomes the switch', 'publicAddress' not in after and 'tailscale=1' in after)
    elif part == 'story':
        key = ask(HOME, 'POST', '/api/pair', pin)[1]
        s = Stream(HOME, key); game = start_game(); s.until(lambda x: x['car'])
        do = lambda m, k=key, port=HOME: ask(port, 'POST', '/api/command', m, k)
        check('stats, money, weapons and missions need cheats', all(do(m) == (200, 'refused') for m in ('47 0 3', '48 0 0', '49 0 50', '50 0 500', '51 1 0', '53 5 0', '54 0 0')))
        do('12 0 1'); x = s.until(lambda x: x['cheats'] and x['people'][0][0] >= 0, 15)
        check('shows both characters', x['people'] == [[1, 2, 0, 1, 100, 100, 100, 2, 0, 0], [1, 2, 0, 1, 100, 100, 100, 2, 0, 0]] and x['bond'] == 40 and x['money'] == [100, 0, -1, 7] and x['guns'] == [])
        r = do('47 0 3'); x = s.until(lambda x: x['people'][0][0] == 3)
        check('one character is changed, not the other', r == (200, 'done') and x['people'][0][9] == 1 and x['people'][1][0] == 1 and x['people'][1][9] == 0)
        r = do('48 0 0'); s.until(lambda x: x['people'][0][0] == 1 and x['people'][0][9] == 0)
        check('and put back', r == (200, 'done'))
        r = do('50 0 500'); s.until(lambda x: x['money'][0] == 600)
        check('money is added, never below zero', r == (200, 'done') and do('50 0 -601') == (200, 'refused') and do('50 3 5')[0] == do('50 0 10000001')[0] == 400)
        r = do('51 1 0'); s.until(lambda x: x['guns'] == [1])
        check('one weapon is given', r == (200, 'done') and do('51 116 0')[0] == 400)
        r = do('52 0 0'); x = s.until(lambda x: x['story']['state'] == 1)['story']
        check('reads the story', r == (200, 'done') and x['now'] == [0, 5] and x['done'] == [1, 2] and x['armed'] == [10] and x['save'] == 0 and x['copied'] is False and x['copies'] == [[20261228, 235959], [20261227, 80910]])
        early = do('53 5 0'); r = do('55 0 0'); s.until(lambda x: x['story']['copied'])
        check('missions open after a save copy', early == (200, 'refused') and r == (200, 'done') and do('53 5 0') == (200, 'done') and do('53 8 0') == (200, 'refused'))
        r = do('56 20261227 80910'); s.until(lambda x: x['story']['save'] == 2)
        check('a save copy can be put back, or not', r == (200, 'done') and do('57 0 0') == (200, 'done') and s.until(lambda x: x['story']['save'] == 0) and do('56 20250101 5') == (200, 'refused'))
        exe.key('i', rf'home\.example:{AWAY}')
        pal = ask(HOME, 'POST', '/api/guests', 'new', key)[1]; pal = ask(HOME, 'POST', '/api/guest', pal)[1]
        check('friends reach none of it', len(pal) == 64 and all(do(m, pal, port)[0] in (401, 403) for port in (HOME, AWAY) for m in ('47 0 3', '48 0 0', '49 0 50', '50 0 500', '51 1 0', '52 0 0', '53 5 2', '54 0 0', '55 0 0', '56 20261227 80910', '57 0 0')))
    else:
        check('internet access is off at first', 'off, home Wi-Fi only' in exe.text and socket.socket().connect_ex(('127.0.0.1', AWAY)))
        page = ask(HOME, 'GET', '/')
        files = {f: ask(HOME, 'GET', f) for f in ('/style.css', '/pages.js', '/net.js', '/app.js', '/cars.js', '/lists.js', '/player.js', '/story.js', '/stats.js', '/icon.svg', '/manifest.webmanifest')}
        src = Path(__file__).parent / '../app'
        check('serves the app', page[0] == 200 and all(s == 200 and b.replace('\r\n', '\n') == (src / f[1:]).read_text(encoding='utf-8') for f, (s, b) in files.items()))
        trickled = []
        def trickle():  # takes 20 seconds, so it runs beside the other checks
            c = connect(HOME, 30); began = time.time()
            try:
                while time.time() - began < 28: c.sendall(b'G'); time.sleep(1)
            except OSError: trickled.append(time.time() - began)
        trickling = threading.Thread(target=trickle); trickling.start()
        check('serves nothing else', all(ask(HOME, 'GET', f)[0] == 404 for f in ('/mock.js', '/../data/phones.txt', '/data/settings.ini', '/%2e%2e/phones.txt', '//', '/C:/Windows/win.ini')))
        check('no key, no control', all(ask(HOME, m, p, '4 0 1', k)[0] == 401 for m, p in (('GET', '/api/state'), ('POST', '/api/command'), ('POST', '/api/link'), ('POST', '/api/unpair'), ('GET', '/api/garage'), ('GET', '/api/cars'), ('POST', '/api/cars'), ('GET', '/api/models'), ('POST', '/api/do'), ('POST', '/api/guests')) for k in (None, 'x', '0' * 64)))
        check('a web site can not use its own name for this PC', ask(HOME, 'POST', '/api/pair', pin, host='evil.example')[0] == 403 and ask(HOME, 'GET', '/', host='1.2.3.4.evil.example')[0] == 403)
        bad = '000000' if pin != '000000' else '111111'
        tries = [ask(HOME, 'POST', '/api/pair', bad)[0] for _ in range(5)] + [ask(HOME, 'POST', '/api/pair', pin)[0]]
        check('five wrong PINs lock pairing', tries == [403] * 5 + [429])
        new = exe.pin()
        status, key = ask(HOME, 'POST', '/api/pair', new)
        check('the right PIN pairs', status == 200 and re.fullmatch('[0-9a-f]{64}', key))
        check('a PIN works once', ask(HOME, 'POST', '/api/pair', new)[0] == 409)
        stored = (work / 'data/phones.txt').read_text()
        check('the key is not stored on the PC', key not in stored and len(stored.split()) == 1)
        s = Stream(HOME, key)
        check('says when the game is not running', s.until(lambda x: 1)['link'] == 'nogame' and ask(HOME, 'POST', '/api/command', '17 0 0', key)[0] == 503)
        game = start_game()
        c = s.until(lambda x: x['car'])['car']
        check('shows the car', c['name'] == 'Ambulance' and c['speed'] == 36 and c['health'] == 90 and c['paint'] == '' and c['doors'] == [False] * 6 and s.lines[-1]['stations'] == ['Leonida Jazz Radio'] * 3)
        do = lambda m, k=key, port=HOME: ask(port, 'POST', '/api/command', m, k)
        a = do('1 4 1'); s.until(lambda x: x['car']['doors'][4])
        b = do('13 0 3'); s.until(lambda x: x['car']['signal'] == 'hazard')
        check('a command reaches the mod and the state comes back', a == (200, 'done') and b == (200, 'done'))
        check('the mod refuses cheats while they are off', do('27 0 0') == (200, 'refused'))
        check('bad commands are rejected', all(do(m)[0] == 400 for m in ('', '1', '1 4', '1 4 2', '1 9 1', '99 0 0', '-1 0 0', '1 4 1 1', '1 4 1x', '1  4 1', '16 0 999', '99999999999 0 0', '4 0 nan', "1;4;1")))
        name = lambda m, k=key: ask(HOME, 'POST', '/api/station', m, k)[0]
        check('stations can be named', name('1 Radio Ünïcode & <b>') == 200 and s.until(lambda x: x['stations'][1] != 'Leonida Jazz Radio')['stations'][1] == 'Radio Ünïcode & <b>')
        check('bad names are refused', all(name(m) == 400 for m in ('', '1', 'x y', '3 none', '-1 a', '1 a"b', '1 a\\b', '1 a\nb', '1 a\x7fb', '1 ' + 'a' * 41)) and name('1 x', None) == 401)
        name('1 '); s.until(lambda x: x['stations'][1] == 'Leonida Jazz Radio'); name('0 Kept')
        get = lambda k=key: ask(HOME, 'GET', '/api/garage', '', k)
        before = get()[0]
        done = do('35 0 0'); g = json.loads(get()[1]); by = {x['name']: x for x in g['slots']}
        check('lists the parts of the car', before == 404 and done == (200, 'done') and g['car'] == s.lines[-1]['car']['id'] and list(by)[:2] == ['Armor', 'Engine'] and by['Engine']['parts'][0][1].startswith('Engine Upgrade Stage')
              and by['Spoiler']['now'] == [0x0174842D, 'Ducktail'] and by['Rims']['group'] == 'Wheels' and all(p[1] for x in g['slots'] for p in x['parts']) and 0x40404040 not in [x['id'] for x in g['slots']])
        fit = do(f"36 {by['Engine']['parts'][3][0]} 1"); g = json.loads(get()[1])
        check('puts a part on and shows it', fit == (200, 'done') and next(x for x in g['slots'] if x['name'] == 'Engine')['now'] == by['Engine']['parts'][3] and do('36 0x5 1')[0] == 400 and do('36 305419896 1') == (200, 'refused'))
        check('and takes everything off again', do('38 0 0') == (200, 'done') and next(x for x in json.loads(get()[1])['slots'] if x['name'] == 'Engine')['now'] is None)
        # Saved cars
        cars = lambda m, k=key: ask(HOME, 'POST', '/api/cars', m, k)
        def shelf(): return json.loads(ask(HOME, 'GET', '/api/cars', '', key)[1])
        end = time.time() + 5
        while time.time() < end and not shelf()['cars']: time.sleep(.05)
        first = shelf()['cars']
        check('every car is saved by itself, once', len(first) == 1 and first[0]['kind'] == 'a' and first[0]['name'] == first[0]['car'] == 'Ambulance' and first[0]['number'] == s.lines[-1]['car']['id'] and first[0]['parts'] == 3
              and s.lines[-1]['around'] == [first[0]['number']])
        do(f"36 {by['Engine']['parts'][3][0]} 1")
        made, sid = cars('save My <b>Ünïque</b> | car'); look = shelf()['cars']
        mine = next(x for x in look if x['id'] == int(sid))
        check('a look can be saved', made == 200 and mine['kind'] == 's' and mine['name'] == 'My <b>Ünïque</b> | car' and mine['parts'] == 4)
        do('38 0 0')
        on = lambda: next(x for x in json.loads(get()[1])['slots'] if x['name'] == 'Engine')['now']
        plain_now = on(); put = cars(f'look {sid}')
        check('and put back on', plain_now is None and put == (200, 'done') and on() == by['Engine']['parts'][3])
        code = cars(f'export {sid}')[1]; got = cars('import ' + code[:40] + '\r\n' + code[40:] + ' \n')
        theirs = next(x for x in shelf()['cars'] if x['id'] == int(got[1]))
        check('a shared car comes in as imported', got[0] == 200 and theirs['kind'] == 'i' and [theirs[k] for k in ('name', 'model', 'paint', 'parts')] == [mine[k] for k in ('name', 'model', 'paint', 'parts')] and cars(f'export {got[1]}')[1] == code)
        def forge(rest):
            h = 2166136261
            for b in rest.rstrip(' ').encode(): h = (h ^ b) * 16777619 % 2**32
            return f'import CARLINK1 {h:x} {rest}'
        evil = [forge(r) for r in ('', '0 -1 1 x', 'zz -1 1 x', '5 -2 1 x', '5 16777216 1 x', '5 -1  x', '5 -1 0 x', '5 -1 1..2 x', '5 -1 123456789 x', '5 -1 ' + '.'.join(['1'] * 257) + ' x', '5 -1')]
        count = len(shelf()['cars'])
        check('damaged and forged codes are refused', all(cars(m)[0] == 400 for m in ['import', 'import ' + code[:-1], 'import ' + code.replace('CARLINK1', 'CARLINK2'), *evil]) and len(shelf()['cars']) == count)
        odd = cars(forge('5 -1 1.2 a"},{"b\\')); odd_car = next(x for x in shelf()['cars'] if x['id'] == int(odd[1]))
        check('a bad name in a code is replaced', odd[0] == 200 and odd_car['name'] == 'Your car' and cars(f'look {odd[1]}') == (200, 'refused'))
        check('bad car commands are refused', all(cars(m)[0] in (400, 404) for m in ('', 'save ' + 'x' * 41, 'save a"b', 'rename', f'rename {sid}', f'rename {sid} a\nb', 'main 3 1', 'main 1 999', 'main 1', 'delete 999', 'delete x', 'look', 'look x', 'look 999', f'look {sid} 1', 'format 1', 'export 0')))
        steps = [cars(f'main 1 {first[0]["id"]}'), cars(f'main 2 {sid}'), cars(f'rename {sid} Lucia 1'), cars(f'update {got[1]}'), cars(f'delete {odd[1]}')]
        now = shelf(); check('main cars, rename, update and delete', all(x[0] == 200 for x in steps) and now['main'] == [first[0]['id'], int(sid)] and next(x for x in now['cars'] if x['id'] == int(sid))['name'] == 'Lucia 1'
            and next(x for x in now['cars'] if x['id'] == first[0]['id'])['kind'] == 's' and int(odd[1]) not in [x['id'] for x in now['cars']] and s.until(lambda x: x['saved'] >= 9))
        check('making a car is a cheat', cars(f'spawn {sid}') == (200, 'refused') and do('41 77 0') == (200, 'refused'))
        # The pause menu stops every mod: the simulated game stands still
        import ctypes
        freeze = lambda on: getattr(ctypes.WinDLL('ntdll'), 'NtSuspendProcess' if on else 'NtResumeProcess')(ctypes.c_void_p(int(game._handle)))
        do('1 0 0'); freeze(True)
        quick = do('1 0 1')
        p = s.until(lambda x: x['link'] == 'paused')
        q = [do('1 1 1'), do('2 2 1'), cars(f'look {sid}')]
        check('a paused game keeps the car and takes commands for later', quick == (202, 'later') and p['car']['name'] == 'Ambulance' and p['car']['speed'] == 0 and q == [(202, 'later')] * 3 and get()[0] == 200)
        check('but no boost, and one look at a time', do('27 0 0')[0] == 409 and cars(f'spawn {sid}')[0] == 409 and cars(f'look {sid}')[0] == 409)
        freeze(False)
        c = s.until(lambda x: x['link'] == 'ok' and x['car']['doors'][0] and x['car']['doors'][1] and x['car']['windows'][2])
        time.sleep(1.5)
        check('they happen when the game goes on', c and cars(f'look {sid}') == (200, 'done') and len(shelf()['cars']) == len(now['cars']))
        do('1 0 0'); do('1 1 0'); do('2 2 0')
        # Several phones at once, and speed
        slow = []; lost = []
        def many():
            c = connect(HOME)
            f = c.makefile('rb')
            for i in range(60):
                t = time.perf_counter(); m = f'2 {i % 4} {i % 2}'
                c.sendall(f'POST /api/command HTTP/1.1\r\nHost: 127.0.0.1\r\nAuthorization: Bearer {key}\r\nContent-Length: {len(m)}\r\n\r\n{m}'.encode())
                head = b''
                while not head.endswith(b'\r\n\r\n'): head += f.readline()
                body = f.read(int(re.search(rb'Content-Length: (\d+)', head)[1]))
                slow.append(time.perf_counter() - t)
                if body != b'done': lost.append(body)
        ts = [threading.Thread(target=many) for _ in range(5)]; [t.start() for t in ts]; [t.join() for t in ts]
        slow.sort(); print(f'   {len(slow)} commands from 5 phones, lost {len(lost)}, half under {slow[len(slow) // 2] * 1000:.0f} ms, slowest {slow[-1] * 1000:.0f} ms')
        check('five phones at once', len(slow) == 300 and not lost and slow[-1] < .5)

        # The internet port
        check('no link while internet is off', ask(HOME, 'POST', '/api/link', '', key)[0] == 409)
        exe.key('i', rf'home\.example:{AWAY}')
        check('the phone learns the public address', s.until(lambda x: x['away'] == AWAY and x['address'])['address'] == 'home.example')
        t = connect(AWAY); proto = t.version(); t.close()
        check('it is encrypted', proto in ('TLSv1.2', 'TLSv1.3') and ask(AWAY, 'GET', '/')[0] == 200)
        old = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT); old.check_hostname = False; old.verify_mode = ssl.CERT_NONE
        try: old.minimum_version = ssl.TLSVersion.TLSv1; old.maximum_version = ssl.TLSVersion.TLSv1_1; old.set_ciphers('ALL:@SECLEVEL=0'); old.wrap_socket(socket.create_connection(('127.0.0.1', AWAY), 4)); weak = True
        except (ssl.SSLError, OSError, ValueError): weak = False
        plain = socket.create_connection(('127.0.0.1', AWAY), 4); plain.sendall(b'GET / HTTP/1.1\r\nHost: x\r\n\r\n')
        try: answered = b'HTTP' in plain.recv(4096)
        except OSError: answered = False
        check('no old encryption and no plain http there', not weak and not answered)
        pin = exe.pin()
        check('no pairing from the internet, even with the right PIN', ask(AWAY, 'POST', '/api/pair', pin)[0] == 403 and ask(HOME, 'POST', '/api/pair', pin)[0] == 200)
        ticket = ask(HOME, 'POST', '/api/link', '', key)[1]
        check('a link only works on the internet port', ask(HOME, 'POST', '/api/ticket', ticket)[0] == 403 and ask(AWAY, 'POST', '/api/ticket', '0' * 32)[0] == 403 and ask(AWAY, 'POST', '/api/ticket', '')[0] == 403)
        status, far = ask(AWAY, 'POST', '/api/ticket', ticket)
        check('a link gives its own key, once', status == 200 and far != key and ask(AWAY, 'POST', '/api/ticket', ticket)[0] == 403)
        check('no links made from the internet', ask(AWAY, 'POST', '/api/link', '', far)[0] == 409)
        w = Stream(AWAY, far)
        r = do('6 0 1', far, AWAY); w.until(lambda x: x['car']['highbeam'])
        check('controls the car over the internet port', r == (200, 'done'))

        # Rough treatment
        junk = [b'\x00' * 3000, b'GET /' + b'a' * 20000, b'POST /api/command HTTP/1.1\r\nHost: 1.1.1.1\r\nContent-Length: 99999999999999999999\r\n\r\n', b'POST / HTTP/1.1\r\nHost: 1\r\nContent-Length: -5\r\n\r\n',
                b'POST /api/pair HTTP/1.1\r\nHost: 1\r\nContent-Length: 6\r\nContent-Length: 7\r\n\r\n1234567', b'POST /api/pair HTTP/1.1\r\nHost: 1\r\nTransfer-Encoding: chunked\r\n\r\n0\r\n\r\n',
                b'\r\n\r\n', b' \r\n\r\n', b'GET / HTTP/9\r\n\r\n', b'GET / HTTP/1.1\r\n: x\r\n\r\n', b'GET / HTTP/1.1\r\nHost : 1\r\n\r\n', b'POST /api/pair HTTP/1.1\r\nHost: 1\r\nContent-Length: 5000\r\n\r\n' + b'1' * 600]
        out = [raw(p, j, 1) for p in (HOME, AWAY) for j in junk]
        check('junk is refused', not any(b' 200 ' in o[:20] for o in out) and ask(HOME, 'GET', '/')[0] == 200 and exe.p.poll() is None)
        tls = [b'\x16\x03\x01' + n for n in (b'\xff\xff' + b'A' * 70000, b'\x00\x05hello', b'\x02\x00\x01\x00\x01\xfc\x03\x03' + b'\x00' * 500)] + [b'\x00' * 100, b'\x80\x2e\x01\x00\x02']
        for j in tls:
            q = socket.create_connection(('127.0.0.1', AWAY), 1)
            try: q.sendall(j); q.recv(100)
            except OSError: pass
            q.close()
        check('broken encryption is refused', ask(AWAY, 'GET', '/')[0] == 200 and exe.p.poll() is None)
        hold = [socket.create_connection(('127.0.0.1', AWAY), 4) for _ in range(60)]
        time.sleep(.3)
        check('a flood on the internet port does not reach home', do('17 0 0') == (200, 'done') and ask(HOME, 'GET', '/')[0] == 200)
        [q.close() for q in hold]; time.sleep(.5)
        check('and it recovers', ask(AWAY, 'GET', '/')[0] == 200)
        trickling.join(); check('a trickling connection is dropped', trickled and 15 < trickled[0] < 25)

        # Leaving
        exe.key('i', 'off, home Wi-Fi only')
        check('turning internet off cuts it at once', w.ended(3) and socket.socket().connect_ex(('127.0.0.1', AWAY)) and not s.closed)
        check('unpairing one phone', ask(HOME, 'POST', '/api/unpair', '', far)[0] == 200 and do('17 0 0', far)[0] == 401 and do('17 0 0')[0] == 200)
        game.kill(); game.wait()
        check('notices that the game closed', s.until(lambda x: x['link'] == 'nogame')['car'] is None)
        exe.stop(); exe = Exe()
        check('phones stay paired after a restart', ask(HOME, 'POST', '/api/command', '17 0 0', key)[0] == 503 and 'press P to pair' in exe.text)
        check('saved cars stay too', [(x['id'], x['name'], x['kind'], x['parts']) for x in shelf()['cars']] == [(x['id'], x['name'], x['kind'], x['parts']) for x in now['cars']] and shelf()['main'] == now['main'] and not any(x['number'] for x in shelf()['cars']))
        check('station names stay too', 'Kept' in (work / 'data/stations.txt').read_text(encoding='utf-8'))
        second = subprocess.run([str(work / 'CarLink.exe')], capture_output=True, text=True, stdin=subprocess.DEVNULL, timeout=10)
        check('a second copy does not start', second.returncode == 1 and 'already open' in second.stdout)
        exe.key('i', r'on, port'); s = Stream(HOME, key); s.until(lambda x: 1)
        exe.key('u', '0 paired')
        check('unpair all ends every connection', s.ended(4) and ask(HOME, 'POST', '/api/command', '17 0 0', key)[0] == 401)
finally:
    if game: game.kill(); game.wait()
    if exe: exe.stop()
    time.sleep(.2); shutil.rmtree(work, ignore_errors=True)
    # The encryption key this copy made in Windows' key store, by its exact name: the player's own copy may be running.
    h = 0xcbf29ce484222325
    for b in str(work / 'data').encode('utf-16-le'): h = (h ^ b) * 0x100000001b3 % 2**64  # std::hash
    gone = subprocess.run(['certutil', '-user', '-csp', 'Microsoft Software Key Storage Provider', '-delkey', f'CarLink-{h}'], capture_output=True).returncode == 0
    check('leaves no key behind', gone)
print(f'{sum(results)} of {len(results)} passed'); sys.exit(0 if results and all(results) else 1)
