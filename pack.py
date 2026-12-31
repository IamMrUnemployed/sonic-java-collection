"""Puts the finished editions together (after build.py and build-launcher.ps1).

    python pack.py                      Import edition: players add their own game files
    python pack.py --complete FOLDER    Complete edition, for your own use: FOLDER is an Import edition in
                                        which you imported all 15 games and have not played yet
"""
import json, struct, sys, zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent
COMPLETE = Path(sys.argv[2]) if sys.argv[1:2] == ['--complete'] else None
OUT = ROOT/f"build/Sonic-Java-Collection-{'Complete' if COMPLETE else 'Import'}-Windows-x64.zip"
games = json.loads((ROOT/'games.json').read_text())

files = {n: ROOT/n for n in ('recomplauncher.json', 'catalog.json', 'README.txt', 'licenses/SDL3.txt')}
files['settings.default.ini'] = ROOT/'settings.ini'  # copied on first start, so an update keeps the player's settings
files['src/Launcher.xaml'] = ROOT/'Launcher.xaml'
files['Sonic Java Collection.exe'] = ROOT/'build/Sonic Java Collection.exe'
for p in (ROOT/'assets').iterdir():
    if p.suffix != '.ico' or p.name == 'collection.ico':
        files['assets/' + p.name] = p
if COMPLETE:
    for ident, game in games.items():
        folder = COMPLETE/'games'/ident
        assert (folder/'.imported').exists(), f'{ident} is not imported in {COMPLETE}'
        for p in folder.rglob('*'):
            if p.is_file() and p.name != '.imported':
                files[f'games/{ident}/{p.relative_to(folder).as_posix()}'] = p
else:
    files['import-catalog.json'] = ROOT/'import-catalog.json'
    for ident, game in games.items():
        for name in (game['exe'], 'SDL3.dll'):
            files[f'installers/{ident}/{name}'] = ROOT/'build/games'/ident/name
        for p in (ROOT/'mods'/ident).glob('english.*'):
            files[f'installers/{ident}/mods/{p.name}'] = p
    # Sonic Jump 2 was only released in Portuguese and Spanish; lang.json is this project's own English text.
    lines = [s.encode() for s in json.loads((ROOT/'mods/jump2/lang.json').read_text())]
    assert len(lines) == 206, 'Sonic Jump 2 has 206 lines'
    for name in ('lang.dat', 'pt.dat', 'es.dat'):
        files[f'installers/jump2/mods/{name}'] = struct.pack('>I', 206) + b''.join(struct.pack('>H', len(s)) + s for s in lines)
    files['installers/olympic/stadium-sides.png'] = ROOT/'art/stadium-sides.png'

home = str(Path.home().name).lower().encode()
with zipfile.ZipFile(OUT, 'w', zipfile.ZIP_DEFLATED) as z:
    for name, path in files.items():
        data = path if isinstance(path, bytes) else path.read_bytes()
        assert home not in data.lower() and home.decode().encode('utf-16le') not in data.lower(), f'{name} contains the user name'
        z.writestr(name, data)
print(OUT, len(files), 'files', OUT.stat().st_size, 'bytes')
