# Builds every mod that can be offered ready to install, from the sources here, and zips it the way Mod Organizer 2 and Vortex expect.
#   python Tools/release.py            all of them into Release/        python Tools/release.py SmoothMoves     only that one
# Paths on this computer go in Tools/local.json (not in the repo): {"gcc": "<w64devkit>/bin", "papyrus": "<PapyrusCompiler.exe>", "flags": "<TESV_Papyrus_Flags.flg>", "imports": ["<script sources>", ...], "headers": ["<folder with igcl_api.h>"]}
import concurrent.futures as cf, json, os, re, shutil, struct, subprocess, sys, tempfile, zipfile
sys.path.insert(0, os.path.dirname(__file__)); from make_plugin import plugin
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); L = json.load(open(os.path.join(ROOT, 'Tools', 'local.json'), encoding='utf-8')); P = 'SKSE/Plugins/'
# folder: files besides what the README's build commands make: (plugin file, kind, name in the game, main script, quest id), scripts, settings files
MODS = {
    'SmoothMoves': (('SmoothMoves.esp', 'menu', 'SmoothMoves', 'SmoothMovesMenuScript', None), ['SmoothMovesMenuScript', 'x65_sprintfix'], ['SmoothMoves.txt']),
    'EdgeBinder': (('EdgeBinder.esp', 'menu', 'EdgeBinder', 'EdgeBinderMenuScript', 'zzzEdgeBinderQuest'), ['EdgeBinderMenuScript'], ['EdgeBinder.txt']),
    'TouchpadSensitivity': (('TouchpadSensitivity.esp', 'menu', 'Touchpad Sensitivity', 'TouchpadSensitivityMenuScript', 'zzzTouchpadSensitivityQuest'), ['TouchpadSensitivityMenuScript'], ['TouchpadSensitivity.txt']),
    'DisplaySettings': (('DisplaySettings.esp', 'menu', 'Display Settings', 'DisplaySettingsMenuScript', 'zzzDisplaySettingsQuest'), ['DisplaySettingsMenuScript'], ['DisplaySettings.txt']),
    'VolumeMixer': (('VolumeMixer.esp', 'menu', 'Volume Mixer', 'VolumeMixerMenuScript', 'zzzVolumeMixerQuest'), ['VolumeMixerMenuScript'], ['VolumeMixer.txt']),
    'NPCHeights': (('NPC Heights.esp', 'menu', 'NPC Heights', 'NPCHeightsMenuScript', None), ['NPCHeightsMenuScript'], ['NPCHeights.txt']),
    'ShieldComesOffWithWeapon': (('Shield Comes Off With Weapon.esp', 'alias', 'Shield Comes Off With Weapon', 'ShieldComesOffWithWeapon', None), ['ShieldComesOffWithWeapon'], []),
    'Smallclothes': (('Smallclothes Settings.esp', 'menu', 'Smallclothes', 'UWHiderMenuScript', 'zzzUWHiderMenuQuest'), ['UWHiderMenuScript'], ['UnderwearUnderClothes.txt']),
    'DLSSSteps': (None, [], ['DLSSSteps.txt']), 'QuicksaveHistory': (None, [], ['QuicksaveHistory.ini']), 'SaveOnAltF4': (None, [], []), 'PlantsStayVisible': (None, [], []), 'SmoothLensFlare': (None, [], []), 'PlaySkyrim': (None, [], []) }

def run(cmd, cwd, env=None):
    r = subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True, errors='replace')
    if r.returncode: raise RuntimeError(f'{cmd if isinstance(cmd, str) else cmd[0]}\n{r.stdout[-1500:]}{r.stderr[-1500:]}')

def clean(b):          # a compiled script names the Windows user and computer that made it: take both out, and the folder and time as well
    p = 16; names = []
    for _ in range(3): n, = struct.unpack_from('>H', b, p); names.append(b[p + 2:p + 2 + n]); p += 2 + n
    s = re.split(rb'[\\/]', names[0])[-1]; return b[:8] + bytes(8) + struct.pack('>H', len(s)) + s + bytes(4) + b[p:]

def build(mod):
    esp, scripts, settings = MODS[mod]; src = os.path.join(ROOT, mod, 'Source'); page = open(os.path.join(ROOT, mod, 'README.md'), encoding='utf-8').read(); files = {}
    version = re.search(r'\(%s\) \|.*?\| ([\d.]+) \|' % mod, open(os.path.join(ROOT, 'README.md'), encoding='utf-8').read()).group(1)
    with tempfile.TemporaryDirectory() as t:
        w = os.path.join(t, 'w'); shutil.copytree(src, w)
        for h in L.get('headers', []):
            for f in os.listdir(h): 
                if f == 'igcl_api.h': shutil.copy(os.path.join(h, f), w)
        env = {**os.environ, 'PATH': L['gcc'] + os.pathsep + os.environ['PATH']}
        for c in re.findall(r'^g\+\+ .*', page, re.M):
            run(c.replace('g++', '"' + os.path.join(L['gcc'], 'g++.exe') + '"', 1), w, env); out = re.search(r'-o (?:"([^"]+)"|(\S+))', c); out = out.group(1) or out.group(2); files[(P if mod != 'PlaySkyrim' else '') + out] = open(os.path.join(w, out), 'rb').read()
        for s in scripts:
            run([L['papyrus'], os.path.join(w, s + '.psc'), '-f=' + L['flags'], '-i=' + ';'.join([w] + L['imports']), '-o=' + t], t); files[f'Scripts/{s}.pex'] = clean(open(os.path.join(t, s + '.pex'), 'rb').read()); files[f'Source/Scripts/{s}.psc'] = open(os.path.join(w, s + '.psc'), 'rb').read()
        for s in settings: files[P + s] = open(os.path.join(w, s), 'rb').read()
        if esp: files[esp[0]] = plugin(*esp[1:])
    if mod == 'Smallclothes':       # not a mod to install, but the kit that makes one: our own files go in Mod/, the script in Build/
        files = {'Mod/' + f: d for f, d in files.items()}; b = os.path.join(ROOT, mod, 'Build')
        files.update({'Build/' + f: open(os.path.join(b, f), 'rb').read() for f in os.listdir(b) if f.endswith('.py') or f == 'settings.example.json'}); files['README.md'] = page.encode(); files['LICENSE.txt'] = open(os.path.join(ROOT, mod, 'LICENSE'), 'rb').read()
    else: files[f'Docs/{mod}/LICENSE.txt'] = open(os.path.join(ROOT, mod, 'LICENSE'), 'rb').read(); files[f'Docs/{mod}/README.md'] = page.encode()
    os.makedirs(os.path.join(ROOT, 'Release'), exist_ok=True); name = f'{mod}-{version}.zip'
    with zipfile.ZipFile(os.path.join(ROOT, 'Release', name), 'w', zipfile.ZIP_DEFLATED) as z:
        for f in sorted(files): z.writestr(zipfile.ZipInfo(f, (2026, 1, 1, 0, 0, 0)), files[f], zipfile.ZIP_DEFLATED)
    return name, sorted(files)

if __name__ == '__main__':
    todo = sys.argv[1:] or list(MODS); bad = 0
    with cf.ThreadPoolExecutor(4) as pool:
        for mod, job in [(m, pool.submit(build, m)) for m in todo]:
            try: name, files = job.result(); print(name, '\n    ' + '\n    '.join(files))
            except Exception as e: bad += 1; print('FAILED', mod, e)
    sys.exit(bad)
