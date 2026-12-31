"""Builds the 15 games from your own JAR files.

    python build.py --jars FOLDER [--only tennis,kart] [--out build/games]

FOLDER holds unleashed.jar, jump.jar, ... (ids in games.json; any file name works, files are
matched by their SHA-256 in import-catalog.json). Needs g++ (MinGW-w64, C++20), zlib, and SDL3's MinGW
package: pass --sdl and --zlib, or set SDL3_DIR and ZLIB_DIR.
"""
import argparse, concurrent.futures as cf, hashlib, json, os, shutil, subprocess, sys, zipfile
from pathlib import Path

os.chdir(Path(__file__).resolve().parent)  # relative paths keep the builder's folders out of the exes
sys.path.insert(0, 'tools')
import native_dispatch, post_patches

GAMES = json.loads(Path('games.json').read_text())
CATALOG = json.loads(Path('import-catalog.json').read_text(encoding='utf8'))
WRAP = ['_Z20j2me_get_string_utf8Pv', '_Z26j2me_image_create_from_pngPKhi',
        '_Z24j2me_current_time_millisv', '_Z20j2me_gfx_draw_regionPvS_iiiiiiii']
IMAGE = '_Z19j2me_gfx_draw_imagePvS_iii'
RECTS = ['_Z18j2me_gfx_fill_rectPviiii', '_Z18j2me_gfx_draw_rectPviiii']


def run(cmd, log):
    with open(log, 'w') as f:
        if subprocess.run([str(c) for c in cmd], stdout=f, stderr=subprocess.STDOUT).returncode:
            raise SystemExit(f'FAILED, see {log}\n' + Path(log).read_text(errors='replace')[-2000:])


def compile_unit(cmd, unit, headers):
    """Compiles one file, or keeps the object if nothing that goes into it changed."""
    obj, key = Path(cmd[-1]), hashlib.sha256(' '.join(map(str, cmd)).encode() + unit.read_bytes() + headers).hexdigest()
    stamp = obj.with_suffix('.key')
    if obj.exists() and stamp.exists() and stamp.read_text() == key:
        return
    stamp.unlink(missing_ok=True)
    run(cmd, obj.with_suffix('.log'))
    stamp.write_text(key)


def generate(ident, jar, recompiler, src):
    """Player's JAR -> C++ for this game, plus the port's own edits."""
    shutil.rmtree(src, ignore_errors=True)
    src.mkdir(parents=True)
    main = 'x'
    with zipfile.ZipFile(jar) as z:
        if 'META-INF/MANIFEST.MF' in z.namelist():
            for line in z.read('META-INF/MANIFEST.MF').decode('latin-1').splitlines():
                if line.lower().startswith('midlet-1:'):
                    main = line.split(',')[-1].strip().replace('.', '/')
                    break
    run([recompiler.resolve(), '--jar', jar, '--main', main, '--output', src], src.parent/'generate.log')
    native_dispatch.apply(src)
    post_patches.apply(ident, src)
    edits = Path('patches', ident + '.json')
    for name, patch in (json.loads(edits.read_text(encoding='utf8')) if edits.exists() else {}).items():
        text = (src/name).read_text(encoding='utf8')
        if hashlib.sha256(text.encode()).hexdigest() != patch['sha256']:
            raise SystemExit(f'{ident}/{name} is not the file this patch was made for')
        lines = text.split('\n')
        for at, count, new in reversed(patch['edits']):
            lines[at:at + count] = new
        (src/name).write_text('\n'.join(lines), encoding='utf8')


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--jars', type=Path, required=True)
    ap.add_argument('--only', default=','.join(GAMES))
    ap.add_argument('--out', type=Path, default=Path('build/games'))
    ap.add_argument('--sdl', type=Path, default=os.environ.get('SDL3_DIR'))
    ap.add_argument('--zlib', type=Path, default=os.environ.get('ZLIB_DIR'))
    ap.add_argument('--jobs', type=int, default=max(1, (os.cpu_count() or 4) // 2))
    args = ap.parse_args()
    if not args.sdl or not (Path(args.sdl)/'include/SDL3/SDL.h').exists():
        ap.error('SDL3 not found: pass --sdl .../SDL3-3.x/x86_64-w64-mingw32')
    sdl, zl = Path(args.sdl), Path(args.zlib) if args.zlib else None
    ids = args.only.split(',')
    by_hash = {hashlib.sha256(p.read_bytes()).hexdigest(): p for p in args.jars.glob('*.jar')}
    build = Path('build')
    build.mkdir(exist_ok=True)

    base = ['g++', '-std=c++17', '-fwrapv', '-DNOMINMAX']
    inc = ['-Iruntime', '-I' + str(sdl/'include')]
    recompiler, runtime = build/'recompiler.exe', build/'universal_runtime.o'
    if not recompiler.exists():
        run(['g++', '-std=c++20', '-O2', '-static', *(['-I' + str(zl/'include')] if zl else []),
             *sorted(Path('recompiler').glob('*.cpp')), *(['-L' + str(zl/'lib')] if zl else []), '-lz', '-o', recompiler],
            build/'recompiler.log')
    run([*base, '-O2', *inc, '-c', 'runtime/universal_runtime.cpp', '-o', runtime], build/'runtime.log')

    jobs, links = [], []
    for ident in ids:
        game, out = GAMES[ident], args.out/ident
        out.mkdir(parents=True, exist_ok=True)
        shutil.copy2(sdl/'bin/SDL3.dll', out)
        work = build/'work'/ident
        exe, host = out/game['exe'], Path('games', game['host'])
        icon = Path('assets', ident + '.ico')
        if not icon.exists():
            icon = Path('assets/collection.ico')
        work.mkdir(parents=True, exist_ok=True)
        (work/'icon.rc').write_text(f'101 ICON "{icon.as_posix()}"\n')
        res = [work/'icon.o']
        run(['windres', '-i', work/'icon.rc', '-o', res[0]], work/'icon.log')
        libs = [sdl/'lib/libSDL3.dll.a', '-static', '-s', '-lwinmm', '-lgdi32', '-lole32', '-lgdiplus']
        if ident == 'golfdx':  # written for Windows from scratch; the JAR only supplies its data
            links.append(([*base, '-O2', *inc, host, *res, *libs, '-o', exe], work, exe))
            work.mkdir(parents=True, exist_ok=True)
            continue
        jar = by_hash.get(CATALOG[ident]['sha256'])
        if not jar:
            raise SystemExit(f'No supported JAR for {ident} in {args.jars}')
        src, obj = work/'src', work/'obj'
        generate(ident, jar, recompiler, src)
        obj.mkdir(exist_ok=True)
        headers = [b''.join(p.read_bytes() for d in dirs for p in sorted(d.glob('*.h')))
                   for dirs in ((src, Path('runtime')), (src, Path('runtime'), host.parent))]
        objects = []
        cc = [*base, game['opt'], '-I' + str(src), *inc]
        for unit in [*src.glob('*.cpp'), host]:
            objects.append(obj/(unit.stem + ('-host.o' if unit == host else '.o')))
            jobs.append((unit.stat().st_size, [*cc, '-c', unit, '-o', objects[-1]], unit, headers[unit == host]))
        wraps = WRAP + ([IMAGE] if game['host'].startswith('wide/') else []) + (RECTS if ident in ('allstars', 'unleashed') else [])
        if ident == 'cricket':
            wraps.append('_Z56sjc_virtual_f__c___Ljavax_microedition_lcdui_Graphics__VPvS_')
        links.append((['g++', '-O2', *objects, *res, runtime, *libs, *('-Wl,--wrap=' + w for w in wraps), '-o', exe], work, exe))
    print(f'Compiling {len(jobs)} files with {args.jobs} jobs...', flush=True)
    with cf.ThreadPoolExecutor(args.jobs) as pool:
        list(pool.map(lambda j: compile_unit(*j[1:]), sorted(jobs, key=lambda j: -j[0])))  # biggest first
    for cmd, work, exe in links:
        run(cmd, work/'link.log')
        print('built', exe, flush=True)


if __name__ == '__main__':
    main()
