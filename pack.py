"""Makes the release files in dist/. Usage: python pack.py MOD_BUILD PC_BUILD"""
import sys, zipfile
from pathlib import Path
here, (mod, pc) = Path(__file__).parent, map(Path, sys.argv[1:3])
name, version = 'AgiisBrowserMenu', '1.0'
# The Flipper app has one build for each firmware: see flipper/README.md
faps = {f'Flipper/{k}/agii_live.fap': here / f'flipper/dist/{k.lower()}/agii_live.fap' for k in ('Official', 'Momentum')}
files = {f'mods/{name}.asi': mod / 'Release/CarLink.asi', f'mods/{name}/ViceLink.exe': pc / 'Release/ViceLink.exe',
         f'mods/{name}/THIRD-PARTY.txt': here / 'mod/plugin/THIRD-PARTY.txt', **faps, 'README.txt': here / 'docs/README.txt'}
(here / 'dist').mkdir(exist_ok=True)
for out, content in {f'{name}-{version}.zip': files, f'ViceLinkPocket-{version}.zip': faps}.items():
    out = here / 'dist' / out
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
        for inside, f in content.items(): z.write(f, inside)
    with zipfile.ZipFile(out) as z:
        assert z.testzip() is None and all(z.read(i) == f.read_bytes() for i, f in content.items())
    print(out)
