"""Makes src/parts.txt, the names CarLink.exe shows for a car's parts, from Kerosene's data/vehicle_parts.txt (MIT).
Usage: python make_parts.py vehicle_parts.txt"""
import re, sys
from pathlib import Path
GROUPS = {'Performance': 'Performance', 'Wheels & Tires': 'Wheels', 'Body': 'Body', 'Paint & Wraps': 'Wraps', 'Lights': 'Lights', 'Windows & Interior': 'Interior', 'Police & Emergency': 'Police'}
# The wheels' position, the colours (they have their own buttons) and ready-made paints that would undo those.
SKIP = {'975AC445', 'FDB508CB', '96853611', '6111A819', '0EE0D415', 'AF7C31EC', '6B7CD98D', 'FCC27E2B', '45080836'}
def plain(s):  # the game's own markup: "10~case_lower~s~case_end~ Rims" is "10s Rims"
    s = re.sub(r'~case_lower~(.*?)~case_end~', lambda m: m[1].lower(), s)
    return re.sub(r'["\\\x00-\x1f\x7f]', '', re.sub(r'~\w+~', '', s)).strip().replace('Tyre', 'Tire').replace('Armour', 'Armor')
rows = [l.rstrip('\n').split('|') for l in open(sys.argv[1], encoding='utf-8')]
slots = [('5FBD8E4D', 'Wheels', 'Rims'), ('76694229', 'Performance', 'Armor')] + [(r[1].upper(), GROUPS[r[2]], plain(r[3])) for r in rows if r[0] == 'S' and r[2] in GROUPS and r[1].upper() not in SKIP | {'5FBD8E4D', '76694229'}]
slots.sort(key=lambda s: list(GROUPS.values()).index(s[1]))
parts = {r[1].upper(): plain(r[2]) for r in rows if r[0] == 'P'}
out = [f'S{h}{g}|{n}' for h, g, n in slots] + [f'P{h}{n}' for h, n in sorted(parts.items()) if n]
Path(__file__).with_name('src').joinpath('parts.txt').write_text('\n'.join(out) + '\n', encoding='utf-8', newline='\n')
print(len(slots), 'slots,', len(parts), 'parts')
