"""Simulator checks for CarLink. Never touches the game. Usage: python check.py BUILD_FOLDER"""
import os, re, shutil, struct, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

build = Path(sys.argv[1]).resolve()
here = Path(__file__).parent
header = (here / '../../shared/protocol.h').read_text(encoding='utf-8')
ops = re.search(r'enum Op : uint32_t \{(.*?)\};', header, re.S).group(1)
OP = {n: i for i, n in enumerate(re.findall(r'\bOP_[A-Z_]+\b', re.sub(r'//.*', '', ops)))}
CAR = ['PLAYER_PED_ID=7', 'IS_PED_IN_ANY_VEHICLE=1', 'GET_VEHICLE_PED_IS_USING=42', 'DOES_ENTITY_EXIST=1', 'GET_NUM_UNLOCKED_RADIO_STATIONS=3',
       'GET_RADIO_STATION_NAME=555', 'GET_VEHICLE_DOOR_LOCK_STATUS=1', 'GET_VEHICLE_ENGINE_HEALTH=1.0', 'GET_VEHICLE_BODY_HEALTH=1.0', '0xB0FD0B996326BA85=2']

def sim(script='', steps='', results=(), settings='', asi='CarLinkTest', look='', fake='', body=''):
    """steps: letters press a key (2 ticks), a number waits that many ticks."""
    with tempfile.TemporaryDirectory(prefix='cl_') as d:
        shutil.copy(build / f'Release/{asi}.asi', Path(d) / f'{asi}.asi')
        ini = Path(d) / 'AgiisBrowserMenu/settings.ini'
        if settings:
            ini.parent.mkdir()
            ini.write_text('[CarLink]\n' + settings)
        args = []
        given = {r.split('=')[0]: r for r in [*CAR, *results]}
        for r in given.values(): args += ['--result', r]
        args += ['--ticks', '5']
        for s in re.findall(r'\d+|[A-Z]', steps): args += ['--ticks', s] if s.isdigit() else ['--key', s, '--ticks', '2']
        env = {**os.environ, 'CARLINK_SCRIPT': ''.join(f'{OP.get(o, o)} {i} {v};' for o, i, v in script), 'CARLINK_LOOK': look, 'CARLINK_FAKE': fake, 'CARLINK_BODY': body}
        r = subprocess.run([str(build / 'vhsim/vhsim.exe'), str(Path(d) / f'{asi}.asi'), *args], capture_output=True, text=True, errors='replace', timeout=100, env=env)
        assert r.returncode == 0, r.stdout[-500:] + r.stderr
        return r.stdout, ini.read_text() if ini.exists() else ''

def result(out, n): return re.search(rf'result {n} (\w+)', out).group(1)
def after(out, text): return out[out.index(text):]
def last_state(out): return re.findall(r'state seq.*', out)[-1]
def one(op, i=0, v=1, **kw): return sim([('OP_CHEATS', 0, 1), (op, i, v)], 'NNS', **kw)[0]
ON = ('OP_CHEATS', 0, 1)

def every_command_calls():
    f = lambda x: str(struct.unpack('<I', struct.pack('<f', x))[0])
    want = {
        ('OP_DOOR', 4, 1): 'SET_VEHICLE_DOOR_OPEN(42, 0, 4, 0, 0)', ('OP_DOOR', 1, 0): 'SET_VEHICLE_DOOR_SHUT(42, 0, 2, 0)', ('OP_DOOR', 2, 1): 'SET_VEHICLE_DOOR_OPEN(42, 0, 1, 0, 0)',
        ('OP_DOOR', 3, 1): 'SET_VEHICLE_DOOR_OPEN(42, 0, 3, 0, 0)',
        ('OP_WINDOW', 2, 1): 'ROLL_DOWN_WINDOW(42, 0, 2)', ('OP_WINDOW', 3, 0): 'ROLL_UP_WINDOW(42, 0, 3)',
        ('OP_LOCK', 0, 1): 'SET_VEHICLE_DOORS_LOCKED(42, 0, 2)', ('OP_LOCK', 0, 0): 'SET_VEHICLE_DOORS_LOCKED(42, 0, 1)',
        ('OP_ENGINE', 0, 0): 'SET_VEHICLE_ENGINE_ON(42, 0, 0, 1, 0)', ('OP_ENGINE', 0, 1): 'SET_VEHICLE_ENGINE_ON(42, 0, 1, 1, 0)',
        ('OP_SIGNAL', 0, 1): 'SET_VEHICLE_INDICATOR_LIGHTS(42, 0, 1, 1)', ('OP_SIGNAL', 0, 2): 'SET_VEHICLE_INDICATOR_LIGHTS(42, 0, 0, 1)',
        ('OP_SIGNAL', 0, 3): '88638E3B8C6873BA(42, 0, 1)', ('OP_LIGHTS', 0, 1): 'SET_VEHICLE_LIGHTS(42, 0, 2)', ('OP_LIGHTS', 0, 0): 'SET_VEHICLE_LIGHTS(42, 0, 1)',
        ('OP_HIGHBEAM', 0, 1): 'SET_VEHICLE_FULLBEAM(42, 0, 1)', ('OP_INTERIOR', 0, 1): 'SET_VEHICLE_INTERIORLIGHT(42, 0, 1)',
        ('OP_KEEP_ENGINE', 0, 1): 'KEEP_ENGINE_ON_WHEN_ABANDONED(42, 0, 1)', ('OP_RADIO', 2, 0): 'fake tune(555)', ('OP_LIMIT', 0, 90): 'fake cap(42, 25.00)',
        ('OP_REPAIR', 0, 0): 'SET_VEHICLE_FIXED(42, 0)', ('OP_CLEAN', 0, 0): 'SET_VEHICLE_DIRT_LEVEL(42, 0, 0)', ('OP_GOD', 0, 1): 'SET_ENTITY_INVINCIBLE(42, 0, 1)',
        ('OP_INVISIBLE', 0, 1): 'SET_ENTITY_VISIBLE(42, 0, 0)', ('OP_NO_POLICE', 0, 1): 'SET_POLICE_IGNORE_PLAYER(7, 0, 1)',
        ('OP_POWER', 0, 5): f'SET_VEHICLE_CHEAT_POWER_INCREASE(42, 0, {f(4)})', ('OP_GRIP', 0, 150): 'fake grip(42, 1.50)', ('OP_BOOST', 0, 0): f'SET_VEHICLE_FORWARD_SPEED(42, 0, {f(12)}',
        ('OP_STOP', 0, 0): 'SET_VEHICLE_FORWARD_SPEED(42, 0, 0,', ('OP_JUMP', 0, 0): 'SET_ENTITY_VELOCITY(42', ('OP_FLIP', 0, 0): 'SET_ENTITY_ROTATION(42',
        ('OP_EXPLODE', 0, 0): 'EXPLODE_VEHICLE(42', ('OP_CLEAR_WANTED', 0, 0): 'CLEAR_PLAYER_WANTED_LEVEL(7', ('OP_AUTODRIVE', 0, 1): 'TASK_VEHICLE_DRIVE_TO_COORD(7, 0, 42, 0,',
    }
    bad = []
    for (op, i, v), text in want.items():
        out = one(op, i, v, results=['IS_WAYPOINT_ACTIVE=1'])
        if result(out, 2) != 'done' or text not in after(out, 'send 2'): bad.append((op, i, v, result(out, 2)))
    covered = {k[0] for k in want} | {'OP_STAT', 'OP_STAT_BACK', 'OP_BOND', 'OP_MONEY', 'OP_GIVE', 'OP_STORY', 'OP_MISSION', 'OP_ARM_CLEAR', 'OP_SAVE_COPY', 'OP_SAVE_RESTORE', 'OP_SAVE_CANCEL', 'OP_CHEATS', 'OP_SHOW', 'OP_FIND', 'OP_AUTO_LOCK', 'OP_AUTO_LIGHTS', 'OP_AUTO_REPAIR', 'OP_BRING', 'OP_PAINT', 'OP_CHEATS_RESET', 'OP_DO', 'OP_PARTS', 'OP_PART', 'OP_PART_STOCK', 'OP_LOOK', 'OP_SPAWN', 'OP_TAKE', 'OP_PARTS_STOCK', 'OP_ROOF', 'OP_GEAR', 'OP_ANCHOR', 'OP_SIREN'}
    left = set(OP) - covered - {'OP_NONE', 'OP_COUNT'}
    if bad or left: print('   ', bad, 'not covered:', left)
    return not bad and not left

def bad_commands_do_nothing():
    script = [('OP_DOOR', 6, 1), ('OP_DOOR', 0, 2), ('OP_WINDOW', 4, 1), ('OP_LIMIT', 0, 201), ('OP_LIMIT', 0, -1), ('OP_POWER', 0, 11), ('OP_SIGNAL', 0, 4),
              ('OP_LIMIT', 0, 'nan'), ('OP_LIMIT', 0, 'inf'), ('OP_LOCK', 0, 0.5), (0, 0, 1), (OP['OP_COUNT'], 0, 1), (4000000000, 0, 1), ('OP_PAINT', 0, 16777216), ('OP_PAINT', 2, 0), ('OP_RADIO', 0, 40)]
    out, _ = sim(script, 'N' * len(script))
    tail = after(out, 'send 1')
    return all(result(out, n + 1) == 'invalid' for n in range(len(script))) and not re.search(r'native VEHICLE::(SET|ROLL)', tail) and 'fake' not in tail
def cheats_refused_while_off():
    names = [n for n, i in OP.items() if OP['OP_GOD'] <= i <= OP['OP_CHEATS_RESET']]
    script = [(n, 0, {'OP_POWER': 5, 'OP_GRIP': 150}.get(n, 1)) for n in names]
    out, _ = sim(script, 'N' * len(script), results=['IS_WAYPOINT_ACTIVE=1'])
    tail = after(out, 'send 1')
    return len(names) == 15 and all(result(out, n + 1) == 'refused' for n in range(len(names))) and not re.search(r'native \w+::(SET|CLEAR|TASK|EXPLODE)', tail)
def cheats_off_undoes_all():
    out, ini = sim([ON, ('OP_GOD', 0, 1), ('OP_INVISIBLE', 0, 1), ('OP_POWER', 0, 5), ('OP_GRIP', 0, 150), ('OP_NO_POLICE', 0, 1), ('OP_CHEATS', 0, 0)], 'NNNNNN20NS')
    t = after(out, 'send 7')
    return all(x in t for x in ('INVINCIBLE(42, 0, 0)', 'TYRES_CAN_BURST(42, 0, 1)', 'ENTITY_VISIBLE(42, 0, 1)', 'POWER_INCREASE(42, 0, 0)', 'fake grip(42, 1.00)', 'IGNORE_PLAYER(7, 0, 0)')) \
        and 'cheats0' in last_state(out) and 'god0 inv0 power1 grip100' in last_state(out) and 'cheats=0' in ini
def no_car_refuses():
    out, _ = sim([ON, ('OP_DOOR', 0, 1), ('OP_REPAIR', 0, 0), ('OP_PAINT', 0, 255), ('OP_AUTO_LOCK', 0, 1), ('OP_CLEAR_WANTED', 0, 0)], 'NNNNNNS', results=['IS_PED_IN_ANY_VEHICLE=0'])
    return [result(out, n) for n in range(1, 7)] == ['done', 'refused', 'refused', 'refused', 'done', 'done'] and 'car0 in0' in last_state(out)
def car_disappears():
    out, _ = sim([ON, ('OP_GOD', 0, 1), ('OP_SHOW', 0, 1), ('OP_DOOR', 0, 1)], 'NNN30G5N30S')
    t = after(out, 'key 71')
    return result(out, 4) == 'refused' and 'VEHICLE::SET' not in t and 'ENTITY::SET' not in t and 'car0 in0' in last_state(out)
def other_car():
    out, _ = sim([ON, ('OP_GOD', 0, 1), ('OP_LIMIT', 0, 90), ('OP_SIGNAL', 0, 1), ('OP_INVISIBLE', 0, 1)], 'NNNNN5C10S')
    t = after(out, 'key 67')
    return all(x in t for x in ('fake cap(42, 150.00)', 'INVINCIBLE(42, 0, 0)', 'ENTITY_VISIBLE(42, 0, 1)', 'INDICATOR_LIGHTS(42, 0, 1, 0)', 'fake cap(43, 25.00)', 'INVINCIBLE(43, 0, 1)')) \
        and 'signal0' in last_state(out) and 'limit90 god1 inv0' in last_state(out)
def keeps_last_car_outside():
    out, _ = sim([('OP_DOOR', 5, 1), ('OP_RADIO', 0, 0)], 'O5NNS')
    return result(out, 1) == 'done' and result(out, 2) == 'done' and 'ENGINE_ON(42, 0, 1,' in after(out, 'send 2') and 'car1 in0' in last_state(out) and 'doors32' in last_state(out)
def leaving_the_car():
    out, _ = sim([('OP_AUTO_LOCK', 0, 1), ('OP_AUTO_LIGHTS', 0, 1), ('OP_LIGHTS', 0, 1)], 'NNN5O20O5', settings='keepEngine=1\n')
    t = after(out, 'key 79')
    early = 'DOORS_LOCKED' not in t
    out2, _ = sim([('OP_AUTO_LOCK', 0, 1), ('OP_AUTO_LIGHTS', 0, 1), ('OP_LIGHTS', 0, 1)], 'NNN5O80SO5', settings='keepEngine=1\n')
    t2 = after(out2, 'key 79')
    return early and 'SET_VEHICLE_LIGHTS(42, 0, 1)' in t and t2.index('DOORS_LOCKED(42, 0, 2)') < t2.index('DOORS_LOCKED(42, 0, 1)') and 'engine1' in last_state(out2)
def engine_held_only_with_phone():
    out, _ = sim([('OP_ENGINE', 0, 0)], 'P2N30SP200S')
    with_phone = after(out, 'send 1').split('key 80')[0].count('ENGINE_ON(42, 0, 0,')
    states = re.findall(r'state seq.*', out)
    return with_phone > 20 and 'engine0' in states[0] and 'engine1' in states[1] and 'ENGINE_ON(42, 0, 1,' in out
def bring_lands():
    out, _ = sim([ON, ('OP_BRING', 0, 0), ('OP_BRING', 0, 0)], 'NNO5N80', results=['IS_ENTITY_STATIC=1'])
    t = after(out, 'send 3')
    return result(out, 2) == 'refused' and result(out, 3) == 'done' and t.count('ACTIVATE_PHYSICS(42') == 3 and t.count('ON_GROUND_PROPERLY(42') == 1
def limit_and_grip_restore():
    out, _ = sim([ON, ('OP_LIMIT', 0, 90), ('OP_LIMIT', 0, 50), ('OP_LIMIT', 0, 0), ('OP_GRIP', 0, 200), ('OP_GRIP', 0, 50), ('OP_GRIP', 0, 100)], 'N' * 7)
    return re.findall(r'fake (?:cap|grip)\(42, ([\d.]+)\)', out) == ['25.00', '13.89', '150.00', '2.00', '0.50', '1.00'] and 'HandlingReset' not in out
def manual_lamps_and_hazards():
    out,_=sim([('OP_SIGNAL',0,3),('OP_LIGHTS',0,1),('OP_SIGNAL',0,0),('OP_LIGHTS',0,0)],'PNN60SNN5SP60S')
    first=after(out,'send 1').split('send 3')[0]
    off=after(out,'send 4')
    return all('INDICATOR_LIGHTS(42, 0, %d, 1)'%side in first and 'INDICATOR_LIGHTS(42, 0, %d, 0)'%side not in first for side in (0,1)) \
        and '88638E3B8C6873BA(42, 0, 1)' in first and 'signal3 lights1 high0' in first and first.count('SET_VEHICLE_LIGHTS(42, 0, 2)')>30 \
        and 'signal0 lights0 high0' in off and 'SET_VEHICLE_LIGHTS(42, 0, 1)' in off and 'SET_VEHICLE_LIGHTS(42, 0, 0)' in off
def lights_stay_while_phone_sleeps():
    lamp = lambda keys: re.findall(r'lights(\d) high(\d)', sim([('OP_LIGHTS', 0, 1), ('OP_HIGHBEAM', 0, 1)], keys)[0])[-1]
    return lamp('PNN10P100S') == ('1', '1') and lamp('PNN10P260S') == ('0', '0')  # phone asleep; ViceLink closed
def seasonal_weather_and_rain():
    def sample(name,rain,weather,detail):
        code=0
        for v in name.encode():
            code=(code+v)*1025 & 0xffffffff
            code^=code>>6
        code=code*9 & 0xffffffff
        code=(code^(code>>11))*32769 & 0xffffffff
        out,_=sim([],'P30S',results=[f'GET_PREV_WEATHER_TYPE_HASH_NAME=0x{code:08X}',f'GET_RAIN_LEVEL={rain:.2f}'])
        return f'weather {weather} detail {detail}' in out
    return all(sample(*c) for c in [('am_clear_au',0,2,0),('am_mixed_heavy_su',0,4,2),('am_thunder_storm_su',.6,8,0),('am_haze_cool',0,5,4),('unknown',.3,7,0),('unknown',0,0,13)])
def async_training_and_restore():
    out,_=sim([ON,('OP_STAT',0,3),('OP_STAT',17,0),('OP_STAT_BACK',0,0)],'PN15N20SN20SN30S',fake='lazyGym')
    return all(result(out,i)=='done' for i in (2,3,4)) and 'person0 3 1 1 ' in out and person(out,0)[0].startswith('1 1 1 ') and person(out,0)[1]=='0' and person(out,1)[0].startswith('1 0 1 ')
def async_training_not_confirmed():
    out,_=sim([ON,('OP_STAT',0,3)],'PN15N65S',fake='lazyGym stuck')
    return result(out,2)=='refused' and person(out,0)[0].startswith('1 1 1 ')
def lights_logic():
    out, _ = sim([('OP_HIGHBEAM', 0, 1), ('OP_LIGHTS', 0, 0), ('OP_SIGNAL', 0, 1), ('OP_FIND', 0, 0)], 'NSNSN5N120S')
    s = re.findall(r'lights(\d) high(\d)', out)
    t = after(out, 'send 4')
    end = t.rindex('INDICATOR_LIGHTS(42, 0, 1, 1)')
    return s[:2] == [('1', '1'), ('0', '0')] and t.count('88638E3B8C6873BA(42, 0, 1)') >= 5 and end > t.rindex('88638E3B8C6873BA(42, 0, 1)') and 'signal1' in last_state(out)
def show_stops_clean():
    out, _ = sim([('OP_SHOW', 0, 1), ('OP_SHOW', 0, 0)], 'N60N60S')
    t = after(out, 'send 2')
    return after(out, 'send 1').split('send 2')[0].count('SET_VEHICLE_LIGHTS(42') > 5 and t.count('SET_VEHICLE_LIGHTS(42') == 1 and 'show0' in last_state(out)
def auto_repair():
    out, _ = sim([ON, ('OP_AUTO_REPAIR', 0, 1)], 'NN60', results=['GET_VEHICLE_ENGINE_HEALTH=0.5'])
    fine, _ = sim([ON, ('OP_AUTO_REPAIR', 0, 1)], 'NN60')
    wreck, _ = sim([ON, ('OP_AUTO_REPAIR', 0, 1)], 'NN60', results=['GET_VEHICLE_ENGINE_HEALTH=0.0', 'IS_ENTITY_DEAD=1'])
    return out.count('SET_VEHICLE_FIXED(42') > 3 and wreck.count('SET_VEHICLE_FIXED(42') == 1 and fine.count('SET_VEHICLE_FIXED(42') == 1
def paint_unavailable_is_refused():
    out, _ = sim([('OP_PAINT', 0, 255)], 'N10S')
    return result(out, 1) == 'refused' and 'paint-1' in last_state(out)
SPOILERS, HOOD = (0x0174842D, 0x146A4E31, 0x4B401EC4), 0x012ECD9E
def slots(out): return {int(a, 16): (int(b, 16), int(c)) for a, b, c in re.findall(r'slot (\w+) now (\w+) count (\d+)', out[out.rindex('state seq'):])}
def reads_the_parts():
    out, _ = sim([('OP_PARTS', 0, 0)], 'N200S')
    s = slots(out)
    return result(out, 1) == 'done' and s[0x8CB81681] == (SPOILERS[0], 3) and s[0x76694229] == (0, 4) and 400 < s[0x5FBD8E4D][1] < 475 and not s.keys() & {0x975AC445, 0xFDB508CB, 0x90C4FF07} and 'fake add' not in out
def fits_and_restores():
    out, _ = sim([('OP_PARTS', 0, 0), ('OP_PART', SPOILERS[1], 0), ('OP_PART', HOOD, 0), ('OP_PARTS_STOCK', 0, 0)], 'N200N40SN40SN40S')
    a, b, c = (slots(x) for x in (out[:out.index('send 3')], out[:out.index('send 4')], out))
    t = after(out, 'send 4')
    return [result(out, n) for n in range(1, 5)] == ['done'] * 4 and a[0x8CB81681][0] == SPOILERS[1] and b[0x659DA09B][0] == HOOD and c[0x8CB81681][0] == SPOILERS[0] and c[0x659DA09B][0] == 0 \
        and sorted(re.findall(r'fake (\w+\(\w+)', t)) == sorted([f'remove({SPOILERS[1]:08X}', f'remove({HOOD:08X}', f'add({SPOILERS[0]:08X}'])
def one_slot_back():
    out, _ = sim([('OP_PARTS', 0, 0), ('OP_PART_STOCK', 0x8CB81681, 0), ('OP_PART', SPOILERS[1], 0), ('OP_PART', HOOD, 0), ('OP_PART_STOCK', 0x8CB81681, 0), ('OP_PART_STOCK', 0x659DA09B, 0)], 'N200NN40N40N40N40S')
    s = slots(out)
    return [result(out, n) for n in range(1, 7)] == ['done', 'refused', 'done', 'done', 'done', 'done'] and s[0x8CB81681][0] == SPOILERS[0] and s[0x659DA09B][0] == 0
def refuses_other_parts():
    out, _ = sim([('OP_PART', SPOILERS[1], 0), ('OP_PARTS', 0, 0), ('OP_PART', 0x12345678, 0), ('OP_PART', 0x60606060, 0), ('OP_PART', 0, 0), ('OP_PART_STOCK', 0x975AC445, 0), ('OP_PARTS_STOCK', 0, 0)], 'NN200NNNNN40')
    return [result(out, n) for n in range(1, 8)] == ['refused', 'done'] + ['refused'] * 4 + ['done'] and not re.search('fake (add|remove)', out)
def says_when_a_part_does_not_stay():
    out, _ = sim([('OP_PARTS', 0, 0), ('OP_PART', SPOILERS[2], 0), ('OP_PART', HOOD, 0), ('OP_DOOR', 0, 1)], 'N200NNN90')
    return [result(out, n) for n in (2, 3, 4)] == ['refused', 'done', 'done'] and out.index('result 4') < out.index('result 2') < out.index('result 3')
MODEL, HERE = 0x3B0670BEA7102573, [f'GET_ENTITY_MODEL={0x3B0670BEA7102573}']
def look(*ids, model=MODEL): return ' '.join(map(str, (model & 0xFFFFFFFF, model >> 32, *ids)))
def ids(out, what): return [int(x, 16) for x in re.findall(rf'fake {what}\((\w+)\)', out)]
def saved_look_goes_on():
    out, _ = sim([('OP_LOOK', 0, 0), ('OP_PARTS_STOCK', 0, 0)], 'KN60SN60S', results=HERE, look=look(SPOILERS[1], HOOD))
    first, back = out[:out.index('send 2')], after(out, 'send 2')
    return result(out, 1) == result(out, 2) == 'done' and sorted(ids(first, 'add')) == sorted([SPOILERS[1], HOOD]) and set(ids(first, 'remove')) == {SPOILERS[0], 0x70707070} \
        and sorted(ids(back, 'add')) == sorted([SPOILERS[0], 0x70707070]) and sorted(ids(back, 'remove')) == sorted([SPOILERS[1], HOOD])
def look_for_another_model():
    out, _ = sim([('OP_LOOK', 0, 0)], 'KN60', results=HERE, look=look(SPOILERS[1], 0x12345678, model=5))
    return result(out, 1) == 'done' and ids(out, 'add') == [SPOILERS[1]] and ids(out, 'remove') == [SPOILERS[0]]
def forged_looks_do_nothing():
    for l in ('', look(), look(0), look(0x12345678, 0x60606060, 0xFFFFFFFF), look(0x11111111)):
        out, _ = sim([('OP_LOOK', 0, 0)], 'KN60', results=HERE, look=l)
        if result(out, 1) != 'refused' or ids(out, r'\w+'): return print('   ', l)
    return True
def spawns_a_saved_car():
    r = [*HERE, 'HAS_MODEL_LOADED=1']
    out, _ = sim([('OP_SPAWN', 0, 0), ON, ('OP_SPAWN', 0, 0), ('OP_SPAWN', 0, 0)], 'KO5NNN90SO3N', results=r, look=look(HOOD))
    never, _ = sim([ON, ('OP_SPAWN', 0, 0)], 'KO5NN300', results=HERE, look=look(HOOD))
    t = after(out, 'send 3')
    return [result(out, n) for n in range(1, 5)] == ['refused', 'done', 'done', 'refused'] and t.count('fake spawn(3B0670BEA7102573)') == 1 and 'ENTITY_VISIBLE(77, 0, 1)' in t \
        and HOOD in ids(t, 'add') and 'car1 in0' in out and 'near2' in out and result(never, 2) == 'refused' and 'fake spawn' not in never
def controls_an_earlier_car():
    out, _ = sim([('OP_TAKE', 1, 0), ('OP_TAKE', 1, 0), ('OP_DOOR', 0, 1), ('OP_TAKE', 9, 0)], '5C5SNO5NNNS')
    s = re.findall(r'state seq.*', out)
    return [result(out, n) for n in range(1, 5)] == ['refused', 'done', 'done', 'refused'] and 'number2 near2' in s[0] and 'number1 near2' in s[1] and 'DOOR_OPEN(42, 0, 0' in after(out, 'send 3')
def every_car_is_seen_at_once():
    out, _ = sim([], '3S', results=[*HERE, '_GET_PERSCHAR_PED_INDEX=7', 'VI_GET_PERSISTENT_CHARACTER=9'])
    late, _ = sim([], '40S', results=['_GET_PERSCHAR_PED_INDEX=7', 'VI_GET_PERSISTENT_CHARACTER=9'])
    return 'fitted3' in last_state(out) and not slots(out) and 'lead1' in last_state(late) and 'lead0' in last_state(sim([], '40S')[0])
def reads_the_list_by_itself():
    out, _ = sim([], 'P300S')
    alone, _ = sim([], '300S')
    return len(slots(out)) > 5 and 'result' not in out and not slots(alone)
def parts_end_with_the_car():
    out, _ = sim([('OP_PARTS', 0, 0), ('OP_PART', SPOILERS[1], 0), ('OP_PART', HOOD, 0)], 'N200NCS5N')
    gone, _ = sim([('OP_PARTS', 0, 0), ('OP_PART', SPOILERS[1], 0)], 'N200NG20S')
    return result(out, 2) == 'refused' and result(out, 3) == 'refused' and not slots(out) and result(gone, 2) == 'refused' and not slots(gone)
def unload_undoes():
    out, _ = sim([ON, ('OP_GOD', 0, 1), ('OP_LIMIT', 0, 90), ('OP_RADIO', 0, 1), ('OP_RADIO', 0, 0), ('OP_ENGINE', 0, 0), ('OP_LOCK', 0, 1), ('OP_NO_POLICE', 0, 1)], 'P2NNNNNNNNX')
    t = after(out, 'log: unload').split('called ')[0]
    return all(x in t for x in ('fake tune(0)', 'fake cap(42, 150.00)', 'INVINCIBLE(42, 0, 0)', 'ENGINE_ON(42, 0, 1,', 'DOORS_LOCKED(42, 0, 1)', 'IGNORE_PLAYER(7, 0, 0)'))
def lost_writer():
    out, _ = sim([('OP_DOOR', 0, 1), ('OP_DOOR', 1, 1)], 'L2NNS')
    return result(out, 1) == 'done' and result(out, 2) == 'done' and 'result 3' not in out
def settings_survive():
    _, ini = sim([ON, ('OP_AUTO_LOCK', 0, 1)], 'NN')
    out, _ = sim([], '5S', settings='cheats=1\n')
    bad, _ = sim([], '5S', settings='cheats=banana\n')
    return 'cheats=1' in ini and 'autoLock=1' in ini and 'cheats1' in last_state(out) and 'cheats0' in last_state(bad)
def knows_two_doors():
    at = lambda n: int(re.search(r'doors(\d+)', last_state(sim([], '20S', results=[f'GET_NUMBER_OF_VEHICLE_DOORS={n}'])[0]))[1])
    return at(4) == 256 and at(3) == 256 and at(6) == at(5) == at(0) == 0
def tells_reversing():
    at = lambda *r: re.search(r'speed(-?\d+)', last_state(sim([], '20S', results=['GET_ENTITY_SPEED=10.0', 'GET_ENTITY_FORWARD_VECTOR=1.0', *r])[0]))[1]
    return at('GET_ENTITY_SPEED_VECTOR=-10.0') == '-36' and at('GET_ENTITY_SPEED_VECTOR=10.0') == '36' and at('GET_ENTITY_SPEED_VECTOR=-0.1') == '36' and at() == '36'
# ---- shared/features.h: the player, the world and trolling ----
FEATURES = [(k, kind, int(lo), int(hi), int(n), int(t)) for k, kind, lo, hi, n, t in re.findall(r'X\(\w+, "(\w+)", (SET|ACT), (\d+), (\d+), (\d+), (\d)\)', (here / '../../shared/features.h').read_text(encoding='utf-8'))]
F = {f[0]: i for i, f in enumerate(FEATURES)}
def do(key, v=0): return ('OP_DO', F[key], v)
FOOT = ['IS_PED_IN_ANY_VEHICLE=0', 'GET_ENTITY_MAX_HEALTH=200', 'IS_WAYPOINT_ACTIVE=1', '_GET_WAYPOINT_COORDS=900.0', 'VI_GET_SECONDARY_PLAYER_PED=8', 'HAS_COLLISION_LOADED_AROUND_ENTITY=1', 'HAS_MODEL_LOADED=1']
CHANGES = r'native \w+::(SET|CLEAR|TASK|FREEZE|PAUSE|VI_RAISE|VI_CHARGE|VI_SET|_SET|_RESTORE|SHAKE|START|STOP|ADD|FORCE|APPLY|WATER_OVERRIDE|ACTIVATE)\w*\([^\n]*'
def player_settings_go_on_and_off():
    bad = []
    def one_setting(f):
        key, kind, lo, hi, normal, _ = f
        v = hi if hi != normal else lo
        out, _ = sim([ON, do(key, v), do(key, normal)], 'NN20N20')
        t = after(out, 'send 2'); on, off = t.split('send 3')
        tail = off.split('result 3')[1]
        quiet = tail[len(tail) // 2:]
        if result(out, 2) != 'done' or result(out, 3) != 'done' or re.search(CHANGES, quiet): return key
        if key not in ('pJump', 'fClumsy', 'fField', 'fPull', 'guests', 'guestsRough', 'pFly', 'pWater', 'pGun', 'pKeepStars', 'cFly', 'wThermal', 'wRiot', 'cFuel', 'cTop') and not re.search(CHANGES, on): return key + ' did nothing'
    with ThreadPoolExecutor(3) as p: bad = [x for x in p.map(one_setting, [f for f in FEATURES if f[1] == 'SET']) if x]
    if bad: print('   ', bad)
    return not bad
def player_undo_calls():
    out, _ = sim([ON, *[do(k, v) for k, v in (('pGod', 1), ('pStand', 1), ('pUnseen', 1), ('pNeverWanted', 1), ('pIgnored', 1), ('pAmmo', 1), ('pRegen', 5), ('wSpeed', 40), ('wGravity', 2), ('wWeather', 8), ('wClock', 1), ('wNoCops', 1), ('wNight', 1))], ('OP_CHEATS', 0, 0)], 'N' * 14 + '20N10')
    t = after(out, 'send 15')
    want = ('ENTITY_INVINCIBLE(7, 0, 0)', 'CAN_BE_DAMAGED(7, 0, 1)', 'CAN_RAGDOLL(7, 0, 1)', 'CLEAR_RAGDOLL_BLOCKING', 'ENTITY_VISIBLE(7, 0, 1)', 'SET_MAX_WANTED_LEVEL(5)', 'EVERYONE_IGNORE_PLAYER(7, 0, 0)', 'INFINITE_AMMO_CLIP(7, 0, 0)',
            'RECHARGE_MULTIPLIER', 'TIME_SCALE(1065353216)', 'GRAVITY_LEVEL(0)', 'CLEAR_WEATHER_TYPE_PERSIST', 'PAUSE_CLOCK(0, 0)', 'RANDOM_COPS(1)', 'CLEAR_TIMECYCLE')
    bad = [w for w in want if w not in t]
    if bad: print('   ', bad, re.findall(CHANGES, t)[:2], t[:1500])
    return not bad
def player_unload_undoes():
    out, _ = sim([ON, do('pGod', 1), do('wSpeed', 40), do('tFreeze')], 'NNNN5X', results=FOOT)
    t = after(out, 'log: unload')
    return all(x in t for x in ('ENTITY_INVINCIBLE(7, 0, 0)', 'TIME_SCALE(1065353216)', 'FREEZE_ENTITY_POSITION(7, 0, 0)'))
def actions_on_foot_and_in_a_car():
    bad = []
    acts = [f for f in FEATURES if f[1] == 'ACT']
    for base, car in ((FOOT, False), (['GET_ENTITY_MAX_HEALTH=200', 'IS_WAYPOINT_ACTIVE=1', 'HAS_COLLISION_LOADED_AROUND_ENTITY=1', 'HAS_MODEL_LOADED=1'], True)):
        def act(f):
            out, _ = sim([ON, do(f[0], f[3])], 'NN40', results=base)
            m = re.search(r'result 2 (\w+)', out)
            return f[0], m[1] if m else 'silent'
        with ThreadPoolExecutor(3) as p: got = dict(p.map(act, acts))
        print('   ', 'in a car:' if car else 'on foot:', 'refused', [k for k, r in got.items() if r == 'refused'], 'no answer', [k for k, r in got.items() if r == 'silent'])
        only_car = {'aWander', 'aSeat', 'tSpin', 'tBrake', 'tBoost', 'tPull', 'tDoors', 'tRadio', 'tTyre', 'tEject'}
        bad += [k for k, r in got.items() if r == 'silent' or (not car and k in only_car and r != 'refused') or (car and k in only_car and r != 'done')]
    if bad: print('   ', bad)
    return not bad
def troll_ends_by_itself():
    out, _ = sim([ON, do('tSlow'), do('wSpeed', 60)], 'NN400')
    t = after(out, 'send 2')
    mine, _ = sim([ON, do('wSpeed', 60), do('tSlow')], 'NNN400')
    stop, _ = sim([ON, do('guests', 1), do('tSlow'), do('guests', 0)], 'NNN5N5')
    f = lambda x: str(struct.unpack('<I', struct.pack('<f', x))[0])
    return t.rindex(f'TIME_SCALE({f(.35)})') < t.rindex('TIME_SCALE(1065353216)') and re.findall(r'TIME_SCALE\((\d+)\)', after(mine, 'send 3'))[-1] == f(.6) and 'TIME_SCALE(1065353216)' in after(stop, 'send 4')
def player_needs_cheats_and_sense():
    out, _ = sim([do(k, FEATURES[i][3]) for k, i in F.items()], 'N' * len(F))
    tail = after(out, 'send 1')
    odd, _ = sim([ON, *[('OP_DO', i, FEATURES[i][3] + 1) for i in range(len(F))], ('OP_DO', len(F), 0), ('OP_DO', F['aHeal'], -1), ('OP_DO', F['pRun'], 99)], 'N' * (len(F) + 4))
    return all(result(out, n + 1) == 'refused' for n in range(len(F))) and not re.search(CHANGES, tail) and all(result(odd, n + 2) == 'invalid' for n in range(len(F) + 3))
def teleport_lands_or_goes_back():
    lost, _ = sim([ON, do('aPlace', 0)], 'NN900', results=[r for r in FOOT if 'COLLISION' not in r])
    blind, _ = sim([ON, do('aPlace', 0), do('aPlace', 1)], 'NN3N900', results=FOOT)
    for o in (lost, blind):
        t = after(o, 'send 2')
        if 'back to the start' not in t or not re.findall(r'FREEZE_ENTITY_POSITION\(7, 0, (\d)\)', t)[-1] == '0': return print('   ', re.findall(r'FREEZE_ENTITY_POSITION\([^)]*\)', t)[-2:], 'back' in t)
    return result(blind, 3) == 'refused'
def makes_and_removes():
    out, _ = sim([ON, do('aPed', 4), do('aProp', 1), do('aGuard'), do('tAttack', 1), do('aWeapons', 12), do('aCash'), do('aRemove')], 'N10N10N10N10N10NNN5', results=FOOT)
    t = after(out, 'send 8')
    return all(result(out, n) == 'done' for n in range(1, 9)) and all(x in out for x in ('fake ped(D824844D21A18524)', 'fake object(F58DA3B9F8CC282E)', 'fake ped(338C29CB996D7D58)', 'fake weapon(88, 29EB8AE0)', 'fake cash', 'TASK_COMBAT_PED(88, 0, 7, 0,')) \
        and out.count('fake weapon(7,') == 96 and t.count('DELETE_ENTITY') == 4 and 'MODEL_AS_NO_LONGER_NEEDED' in out
def guard_limit_and_unload():
    out, _ = sim([ON] + [do('aGuard')] * 8, 'N' + 'N10' * 8 + 'X', results=FOOT)
    return [result(out, n) for n in range(2, 10)] == ['done'] * 7 + ['refused'] and after(out, 'log: unload').count('DELETE_ENTITY') == 7
def force_field_spares_your_own():
    out, _ = sim([ON, do('tWave'), do('tField')], 'NNN20')
    hit = set(re.findall(r'APPLY_FORCE_TO_ENTITY\((\d+)', out))
    return hit == {'500', '501'}
def teleport_lands():
    os.environ['CARLINK_GROUND'] = '1'
    try: out, _ = sim([ON, do('aPlace', 0), do('aBack')], 'NN100N100', results=[*FOOT, 'GET_ENTITY_COORDS=5.0,6.0,7.0'])
    finally: del os.environ['CARLINK_GROUND']
    f = lambda x: str(struct.unpack('<I', struct.pack('<f', x))[0])
    return 'back to the start' not in out and result(out, 2) == result(out, 3) == 'done' and re.findall(r'FREEZE_ENTITY_POSITION\(7, 0, (\d)\)', out)[-1] == '0' and f(13.) in after(out, 'send 2')
def falling_gives_health_back():
    out, _ = sim([ON, do('tFall')], 'NN150', results=[*FOOT, 'GET_ENTITY_HEALTH=150', 'IS_PED_RAGDOLL=1'])
    t = after(out, 'send 2')
    weak, _ = sim([ON, do('tFall')], 'NN20', results=[*FOOT, 'GET_ENTITY_HEALTH=10'])
    firm, _ = sim([ON, do('pStand', 1), do('tFall')], 'NN5N20', results=[*FOOT, 'GET_ENTITY_HEALTH=150'])
    order = [t.find(x) for x in ('ENTITY_INVINCIBLE(7, 0, 1)', 'TASK_KNOCKED_OUT(7, 0, 0, 0)', 'CLEAR_PED_TASKS(7,')]
    return -1 not in order and order == sorted(order) and 'the player fell over' in t and re.findall(r'ENTITY_INVINCIBLE\(7, 0, (\d)\)', t)[-1] == '0' \
        and result(weak, 2) == 'refused' and result(firm, 3) == 'refused' and 'KNOCKED_OUT' not in weak + firm
def falls_never_cost_health():
    def fall(body, what='tFall'):
        out, _ = sim([ON, do(what)], 'NN330', results=[*FOOT, 'GET_ENTITY_HEALTH=200'], body=body)
        return re.findall(r'body health set to (\d+)', out), re.findall(r'ENTITY_INVINCIBLE\(7, 0, (\d)\)', out)[-1]
    want = {('0 100 10', 'tFall'): ['200'], ('0 1000 36', 'tFall'): ['200'], ('0 100 10 1000 36', 'tFall'): ['200', '200'], ('0 2600 36', 'tFall'): ['200'],
            ('4800 4500 36', 'tClumsy'): ['200'],  # Clumsy waits longer for someone who is still down
            ('0 300 250 1000 36', 'tFall'): ['250'],  # healed meanwhile
            ('0 5000 90', 'tFall'): []}  # hurt by something else, later
    got = {k: fall(*k) for k in want}
    wrong = {k: got[k] for k in want if got[k] != (want[k], '0')}
    if wrong: print('   ', wrong)
    return not wrong
def throws_are_held_and_safe():
    out, _ = sim([ON, do('pGod', 1), do('tThrow', 2)], 'NNN250', results=[*FOOT, 'GET_ENTITY_HEALTH=150'])
    t = after(out, 'send 3')
    car, _ = sim([ON, do('tThrow', 0)], 'NN30')
    return len(re.findall(r'SET_ENTITY_VELOCITY\(7,', t)) > 3 and re.findall(r'ENTITY_INVINCIBLE\(7, 0, (\d)\)', t)[-1] == '1' and len(re.findall(r'SET_ENTITY_VELOCITY\(42,', car)) > 3 and 'KNOCKED_OUT' not in car
def running_never_asks_too_much():
    bits = lambda x: str(struct.unpack('<I', struct.pack('<f', x))[0])
    run = [*FOOT, 'IS_PED_ON_FOOT=1', 'IS_PED_SPRINTING=1', 'GET_ENTITY_SPEED_VECTOR=7.0']
    out, _ = sim([ON, do('pRun', 300), do('pRun', 100)], 'NN60N5', results=run)
    air, _ = sim([ON, do('pRun', 300)], 'NN60', results=[*run, 'IS_ENTITY_IN_AIR=1'])
    rates = re.findall(r'MOVE_RATE_OVERRIDE\(7, 0, (\d+)\)', out)
    return set(rates) == {bits(1.15), bits(1.)} and rates[-1] == bits(1.) and 'APPLY_FORCE_TO_ENTITY(7,' in out and 'APPLY_FORCE_TO_ENTITY(7,' not in air
def jump_lifts_and_ends():
    up = [*FOOT, 'IS_PED_ON_FOOT=1', 'IS_PED_JUMPING=1', 'IS_ENTITY_IN_AIR=1']
    out, _ = sim([ON, do('pJump', 1), ('OP_CHEATS', 0, 0)], 'NN40N10', results=up)
    n = len(re.findall(r'SET_ENTITY_VELOCITY\(7,', out))
    return 3 < n < 20 and re.findall(r'ENTITY_INVINCIBLE\(7, 0, (\d)\)', out)[-1] == '0' and re.findall(r'SET_PED_CAN_RAGDOLL\(7, 0, (\d)\)', out)[-1] == '1'
def every_press_is_logged():
    out, _ = sim([ON, do('aHeal'), do('tSpin')], 'NNN', results=FOOT)
    return 'aHeal 0: done' in out and 'tSpin 0: refused' in out
MODELS = {m[1]: int(m[0], 16) for m in re.findall(r'\{(0x[0-9A-F]+)ull, KIND_\w+\},  // (\w+)', (here / '../../shared/kinds.h').read_text())}
def of(name): return f'GET_ENTITY_MODEL={MODELS[name] - (MODELS[name] >> 63 << 64)}'  # the simulator reads a signed number
def knows_what_it_is():
    kind = lambda *r: re.search(r'kind(\d)', last_state(sim([], '20S', results=r)[0]))[1]
    return [kind(of(n)) for n in ('sanchez', 'bmx', 'blazer4', 'duster', 'maverick', 'dinghy', 'seashark', 'freight')] == list('12345678') and kind() == '0' and kind('0x535078529427C5E3=1') == '4'
def roof_opens_and_closes():
    top = ['0xB0FD0B996326BA85=0', 'IS_VEHICLE_A_CONVERTIBLE=1']
    up, _ = sim([('OP_ROOF', 0, 1)], '5NS300', results=top)
    van, _ = sim([('OP_ROOF', 0, 1)], '5NS', results=top[:1])
    moved, _ = sim([('OP_ROOF', 0, 0)], '5NS300', results=[top[0], top[1]])
    down, _ = sim([('OP_ROOF', 0, 0)], '5NS', results=['IS_VEHICLE_A_CONVERTIBLE=1'])
    none, _ = sim([('OP_ROOF', 0, 1)], '5NS')
    return '2B04D92D74EB602D(42, 0, 0)' in after(up, 'send 1') and 'roof1' in last_state(up) and '7B979FB614C5499E(42, 0, 0)' in after(down, 'send 1') and 'roof2' in last_state(down) \
        and result(none, 1) == 'refused' and 'roof0' in last_state(none) and 'convertible' in up \
        and '2B04D92D74EB602D(42, 0, 1)' in after(up, 'send 1') and result(van, 1) == 'refused' and 'roof0' in last_state(van) and ', 0, 1)' not in ''.join(re.findall(r'7B979FB614C5499E.*', moved))
def planes_and_boats():
    p, _ = sim([('OP_GEAR', 0, 0), ('OP_GEAR', 0, 1), ('OP_ANCHOR', 0, 1), ('OP_ROOF', 0, 1)], '5NNNNS', results=[of('duster')])
    b, _ = sim([('OP_ANCHOR', 0, 1), ('OP_GEAR', 0, 1)], '5NNSX', results=[of('dinghy')])
    return [result(p, n) for n in (1, 2, 3, 4)] == ['done', 'done', 'refused', 'refused'] and 'EA900015AEBAFFA7(42, 0, 1)' in p and 'EA900015AEBAFFA7(42, 0, 0)' in p and 'gear2' in last_state(p) \
        and result(b, 1) == 'done' and result(b, 2) == 'refused' and 'SET_BOAT_ANCHOR(42, 0, 0)' in after(b, 'log: unload')
def siren_has_two_ways():
    out, _ = sim([('OP_SIREN', 0, 1), ('OP_SIREN', 0, 2)], '5NSN', results=['IS_VEHICLE_SIREN_ON=1'])
    none, _ = sim([('OP_SIREN', 0, 2)], '5N20S')
    return 'MUTED_SIRENS(42, 0, 1)' in out and 'MUTED_SIRENS(42, 0, 0)' in after(out, 'send 2') and 'siren1' in last_state(out) and result(none, 1) == 'refused' and 'siren0' in last_state(none)
def flying_ends_solid():
    out, _ = sim([ON, do('pFly', 2), do('pFly', 0)], 'NN10N5', results=FOOT)
    t = after(out, 'send 3')
    gone, _ = sim([ON, do('pFly', 2)], 'NN10X', results=FOOT)
    return 'SET_ENTITY_COLLISION(7, 0, 0, 0, 0)' in out and all('SET_ENTITY_COLLISION(7, 0, 1, 1, 0)' in x and 'FREEZE_ENTITY_POSITION(7, 0, 0)' in x for x in (t, after(gone, 'log: unload')))
def vehicle_cheats_leave_the_vehicle():
    out, _ = sim([ON, do('cFuel', 1), do('cTop', 50), do('cFly', 1)], 'NNNN10C10X')
    t = after(out, 'key 67'); bits = lambda x: str(struct.unpack('<I', struct.pack('<f', x))[0])
    return all(x in t for x in ('SET_VEHICLE_GRAVITY(42, 0, 1)', 'TOP_SPEED(42, 0, 0)', '6B5AE56CDDA2D72A(42, 0, 0)', f'TOP_SPEED(43, 0, {bits(50.)})', 'SET_VEHICLE_GRAVITY(43, 0, 0)')) and 'SET_VEHICLE_GRAVITY(43, 0, 1)' in after(out, 'log: unload')
def guns_spare_your_own():
    r = [*FOOT, 'IS_PED_SHOOTING=1', 'GET_ENTITY_PLAYER_IS_FREE_AIMING_AT=1']
    out, _ = sim([ON, do('pGun', 4)], 'NN20', results=r)
    ice, _ = sim([ON, do('pGun', 5), do('pGun', 0)], 'NN20N5', results=r + [f'GET_ENTITY_MODEL={0x1234}'])
    return 'DELETE_ENTITY' not in out and 'FREEZE_ENTITY_POSITION(42, 0, 1)' not in ice
def world_goes_quiet_again():
    out, _ = sim([ON, do('wStill', 1), do('wRiot', 1), do('wTornado', 1), do('wStill', 0), do('wRiot', 0), do('wTornado', 0)], 'NNNN100NNN5N60')
    t = after(out, 'result 7')
    return 'FREEZE_ENTITY_POSITION(501, 0, 0)' in after(out, 'send 5') and 'COMBAT_PED' not in after(out, 'send 6') and 'COMBAT_PED' not in t and 'VELOCITY(50' not in t and 'FREEZE_ENTITY_POSITION(42' not in out
def spots_and_neighbours():
    out, _ = sim([ON, do('aSpot'), do('aKeepSpot'), do('aSpot'), do('aNearest'), do('aDelete')], 'NNNN900NN', results=FOOT)
    car, _ = sim([ON, do('aNearest'), do('aDelete'), do('aSwitch'), do('aRotors')], 'NNNNN')
    return [result(out, n) for n in (2, 3, 4)] == ['refused', 'done', 'done'] and 'SET_PED_INTO_VEHICLE(7, 0, 42' in out and result(out, 6) == 'refused' and [result(car, n) for n in (2, 3, 4, 5)] == ['refused'] * 4
def lists_match_the_app():
    h = (here / 'src/lists.h').read_text(); a = (here / '../../app/lists.js').read_text(encoding='utf-8')
    names = lambda n: re.search(rf'window\.{n} = (\[.*?\]);', a)[1].count('", "') + 1
    count = lambda n: re.search(rf'{n}\[\] = \{{(.*?)\}};', h)[1].count('0x')
    hi = lambda k: FEATURES[F[k]][3] + 1
    return names('PEDS') == count('PEDS') == hi('aPed') and names('PROPS') == count('PROPS') == hi('aProp') and names('PLACES') == re.search(r'PLACES\[\] = .*', h)[0].count('f, ') == hi('aPlace') and names('WEAPON_GROUPS') == hi('aWeapons') and names('WEATHERS') == hi('wWeather')
def app_knows_every_feature():
    js = (here / '../../app/player.js').read_text(encoding='utf-8'); used = set(re.findall(r"'((?:p|w|f|a|t|c)[A-Z]\w+|guests|guestsRough)'", js))
    missing = [k for k in F if k not in used and k not in ('pFreeze', 'fShake', 'fPull')]
    if missing: print('   ', missing)
    return not missing and not [k for k in re.findall(r"DO\('(\w+)'", js) if k not in F]
RANKS = ['0x0CDE8ACB5D22736D=3', '0x5BEA2E0B99571F5A=100', '0xDBC5FD94E329B1B7=-45.0', '0x90E741FD01D39097=40.0']
def person(out, w): return re.findall(rf'person{w} (.*?) changed(\d) raw (.*)', out)[-1]
def life(out): return re.findall(r'life .*', out)[-1]
def stats_change_the_right_record():
    out, _ = sim([ON, ('OP_STAT', 0, 3), ('OP_STAT', 17, 0), ('OP_STAT', 16, 4), ('OP_STAT', 2, 2), ('OP_STAT', 3, 0)], 'PN60SNNNNN5S', results=RANKS)
    first = re.findall(r'person0 (.*?) changed(\d)', out)[0]
    j, l = person(out, 0), person(out, 1)
    # raw: body, weight, strength level, its points, cardio level
    return first == ('1 2 0 1 100 100 100 2 0', '0') and all(result(out, n) == 'done' for n in range(2, 7)) and j[0].startswith('3 2 2 0') and j[1] == '1' and j[2] == '12 0 3 0 2' and l[0].startswith('4 0 0 1') and l[2] == '16 1 4 0 0' \
        and 'C9441974E6FA0BD7(3, 30, 120)' in out and 'C9441974E6FA0BD7(3, 31, 80)' in out and 'C9441974E6FA0BD7(3, 14, 40)' in out
def stats_go_back():
    out, _ = sim([ON, ('OP_STAT_BACK', 0, 0), ('OP_STAT', 0, 3), ('OP_STAT', 3, 3), ('OP_STAT', 4, 500), ('OP_STAT', 7, 3), ('OP_STAT', 8, 1), ('OP_STAT_BACK', 0, 0)], 'PN60NNNNNNN5S', results=RANKS)
    t = after(out, 'send 8')
    return result(out, 2) == 'refused' and result(out, 8) == 'done' and person(out, 0)[2] == '5 1 1 40 2' and person(out, 0)[1] == '0' and 'C9441974E6FA0BD7(3, 30, 100)' in t and '4FA3A918D3A62600(' in t and 'B99BA0E3611EFFBB(' in t
def stats_unsure_means_no():
    twice, _ = sim([ON, ('OP_STAT', 0, 3), ('OP_STAT', 4, 500)], 'PN60NN5S', results=RANKS, fake='twice')
    early, _ = sim([ON, ('OP_STAT', 0, 3)], 'N5NS', results=RANKS)  # no phone: never searched
    fade, _ = sim([ON, ('OP_STAT', 0, 3)], 'PN60N5S', results=[*RANKS, 'IS_SCREEN_FADED_OUT=1'])
    return all(result(o, 2) == 'refused' and 'C9441974E6FA0BD7' not in o for o in (twice, early, fade)) and result(twice, 3) == 'refused' and person(twice, 0)[2] == '5 1 1 40 2'
def new_things_need_cheats():
    script = [('OP_STAT', 0, 3), ('OP_STAT_BACK', 0, 0), ('OP_BOND', 0, 50), ('OP_MONEY', 0, 500), ('OP_GIVE', 3, 0), ('OP_MISSION', 5, 0), ('OP_ARM_CLEAR', 0, 0)]
    out, _ = sim(script, 'P' + 'N10' * len(script) + 'S')
    return all(result(out, n + 1) == 'refused' for n in range(len(script))) and 'fake weapon' not in out and 'fake flow' not in out and 'E511D254B392363D' not in out
def new_values_are_checked():
    script = [ON, ('OP_STAT', 0, 4), ('OP_STAT', 17, 4), ('OP_STAT', 32, 1), ('OP_STAT', 9, 1), ('OP_STAT', 4, 49), ('OP_STAT', 4, 1001), ('OP_BOND', 0, 101), ('OP_MONEY', 3, 5), ('OP_MONEY', 1, -5), ('OP_MONEY', 0, 0), ('OP_MONEY', 0, 10000001), ('OP_GIVE', 116, 0), ('OP_MISSION', 266, 0), ('OP_MISSION', 0, 3), ('OP_SAVE_RESTORE', 1, 240000)]
    out, _ = sim(script, 'N' * len(script))
    return all(result(out, n + 1) == 'invalid' for n in range(1, len(script)))
def bond_and_money():
    out, _ = sim([ON, ('OP_BOND', 0, 90), ('OP_MONEY', 0, 500), ('OP_MONEY', 0, -700), ('OP_MONEY', 1, 50), ('OP_MONEY', 2, 50)], 'PNNNNNN30S', results=RANKS)
    return [result(out, n) for n in range(2, 7)] == ['done', 'done', 'refused', 'done', 'refused'] and 'E511D254B392363D(90, 0)' in out and '3F29BC097139E9E0(3)' in out and 'bond40 money 600 50 -1 7' in life(out)
def one_weapon():
    out, _ = sim([ON, ('OP_GIVE', 1, 0)], 'PN40SN2S', results=['0x770BD74372134FD0=0'])
    return result(out, 2) == 'done' and 'fake weapon(7, 29EB8AE0)' in out and 'guns00000002' in life(out)
def weapons_owned():
    out, _ = sim([ON], 'PN40S', results=['0x770BD74372134FD0=1'])
    return 'gunsFFFFFFFF' in life(out)
MISSION = [m for m in re.findall(r'\{(0x\w+), (true|false), (true|false)\}', (here / 'src/story_list.h').read_text())]
def story_is_read():
    out, _ = sim([('OP_STORY', 0, 0)], 'N40S')
    return result(out, 1) == 'done' and 'story1 offered00000021 finished00000006 armed00000400' in life(out) and 'copies2 20261228-235959' in life(out)
def skipping_needs_a_copy():
    out, _ = sim([ON, ('OP_MISSION', 5, 0), ('OP_SAVE_COPY', 0, 0), ('OP_MISSION', 5, 0), ('OP_MISSION', 8, 0), ('OP_MISSION', 10, 1), ('OP_MISSION', 5, 1), ('OP_MISSION', 8, 2), ('OP_MISSION', 3, 2), ('OP_ARM_CLEAR', 0, 0)], 'NN40N60' + 'N40' * 7 + 'S')
    return [result(out, n) for n in range(2, 11)] == ['refused', 'done', 'done', 'refused', 'done', 'refused', 'done', 'refused', 'done'] and 'copied1' in life(out) \
        and re.findall(r'fake flow\((.*?)\)', out) == ['pass 0xC52336CA', 'arm 0x0B8F732B', 'jump 0x2E52C93F flags=30 restart=1', 'arm clear']
def no_skipping_during_a_mission():
    busy, _ = sim([ON, ('OP_SAVE_COPY', 0, 0), ('OP_MISSION', 5, 0), ('OP_MISSION', 8, 2)], 'NN60N40N40S', fake='mission')
    failed, _ = sim([ON, ('OP_SAVE_COPY', 0, 0), ('OP_MISSION', 5, 0)], 'NN60N40S', fake='nosave')
    gone, _ = sim([ON, ('OP_STORY', 0, 0), ('OP_STORY', 0, 0)], 'NNN200S', fake='noflow')
    return result(busy, 3) == result(busy, 4) == result(failed, 2) == result(failed, 3) == result(gone, 2) == result(gone, 3) == 'refused' and all('fake flow' not in o for o in (busy, failed, gone)) and 'story2' in life(busy)
def saves_go_back():
    out, _ = sim([('OP_SAVE_RESTORE', 20261227, 80910), ('OP_SAVE_CANCEL', 0, 0), ('OP_SAVE_RESTORE', 20250101, 5)], 'N40SN40N40S')
    return [result(out, n) for n in (1, 2, 3)] == ['done', 'done', 'refused'] and out.count('fake restore(b6)') == 1 and 'fake cancel' in out and 'save2' in re.findall(r'life .*', out)[0] and 'save0' in life(out)
def story_lists_match_the_app():
    js = (here / '../../app/story.js').read_text(encoding='utf-8')
    missions = re.search(r'MISSIONS = \[\n(.*?)\n\];', js, re.S)[1].split('\n'); guns = re.search(r'GUN_LIST = \[\n(.*?)\n\];', js, re.S)[1].split('\n')
    h = (here / 'src/story_list.h').read_text(); n = lambda k: int(re.search(rf'\b{k} = (\d+)', header)[1])
    return len(missions) == len(MISSION) == n('MISSIONS') and all((a.startswith('  ["",')) == (m[1] == 'false') and a.endswith(', 1],') == (m[2] == 'true') for a, m in zip(missions, MISSION)) and len(guns) == n('GUNS') == h.split('GUN[]')[1].count('0x')
def app_knows_every_op():
    js = (here / '../../app/net.js').read_text(encoding='utf-8'); used = dict(re.findall(r'(\w+): (\d+)', re.search(r'OPS = \{(.*?)\}', js, re.S)[1]))
    want = {'stat': 'OP_STAT', 'statBack': 'OP_STAT_BACK', 'bond': 'OP_BOND', 'money': 'OP_MONEY', 'give': 'OP_GIVE', 'story': 'OP_STORY', 'mission': 'OP_MISSION', 'armClear': 'OP_ARM_CLEAR', 'saveCopy': 'OP_SAVE_COPY', 'saveRestore': 'OP_SAVE_RESTORE', 'saveCancel': 'OP_SAVE_CANCEL'}
    return all(int(used[k]) == OP[o] for k, o in want.items())
def idle_changes_nothing():
    out, _ = sim([], '200')
    return not re.search(r'native \w+::(SET|TASK|CLEAR|ROLL|ACTIVATE|FREEZE)', out) and 'fake' not in out
def open_version():
    """The version of the player's own CarLink if it is open now, else None. Only reads."""
    import ctypes
    k = ctypes.WinDLL('kernel32'); k.OpenFileMappingW.restype = k.MapViewOfFile.restype = ctypes.c_void_p
    k.MapViewOfFile.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_uint, ctypes.c_uint, ctypes.c_size_t]
    h = k.OpenFileMappingW(4, False, 'Local\\CarLink.v1')
    if not h: return None
    return (ctypes.c_uint * 2).from_address(k.MapViewOfFile(h, 4, 0, 0, 8))[1]
def shipped_build_is_quiet():
    theirs = open_version()
    if theirs == int(re.search(r'VERSION = (\d+)', header)[1]): raise RuntimeError('not run: it would join the CarLink that is open now. Close that and run this again')
    if theirs:
        out, _ = sim([], '100', asi='CarLink')
        return 'version mismatch' in out and 'ready' not in out and not re.search(r'native \w+::(SET|TASK|CLEAR|ROLL)', out)
    out, _ = sim([], 'NTYUX100', asi='CarLink')
    return '[ViceLink] ready' in out and 'send' not in out and not re.search(r'native \w+::(SET|TASK|CLEAR|ROLL)', out)

checks = [v for k, v in list(globals().items()) if callable(v) and getattr(v, '__module__', '') == '__main__' and k not in ('person', 'life', 'sim', 'do', 'result', 'after', 'last_state', 'one', 'of', 'slots', 'open_version', 'look', 'ids')]
def attempt(c):
    try: return bool(c())
    except Exception as e: print('   ', c.__name__, type(e).__name__, str(e)[:300])
with ThreadPoolExecutor(4) as pool: results = list(pool.map(attempt, checks))
for c, ok in zip(checks, results): print('PASS' if ok else 'FAIL', c.__name__)
passed = sum(map(bool, results))
print(f'{passed} of {len(checks)} passed')
sys.exit(0 if passed == len(checks) else 1)
