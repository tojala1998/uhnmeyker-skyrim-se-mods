# Builds the Smallclothes mod on your own computer, from the mods you downloaded yourself. Nothing you downloaded or installed is changed:
# everything is made inside the "work" folder.
#   python build.py              all steps
#   python build.py plugin       from that step on (steps: unpack, convert, fit, bodyslide, collect, pictures, plugin, check, pack)
# Copy settings.example.json to settings.json and put your own folders in it first. Needs Windows, Python 3.10 or newer, and numpy.
import concurrent.futures as cf,glob,json,os,re,shutil,struct,subprocess,sys,xml.etree.ElementTree as ET,zipfile
HERE=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,HERE)
STEPS=['unpack','convert','fit','bodyslide','collect','pictures','plugin','check','pack']

def stop(t): sys.exit('\nStopped: '+t)
try: import numpy as np
except ImportError: stop('numpy is missing. Run:  python -m pip install numpy')
if not os.path.exists(HERE+'/settings.json'): stop('copy settings.example.json to settings.json and put your own folders in it.')
try: C=json.load(open(HERE+'/settings.json',encoding='utf-8-sig'))
except ValueError as e: stop(f'settings.json has a typing mistake: {e}. Write folders with / instead of \\.')
W=C['work'].replace('\\','/').rstrip('/')+'/'; SRC=W+'unpacked/'; BS=W+'bodyslide/CalienteTools/BodySlide/'; BUILT=W+'built/'; OUT=W+'Smallclothes/'

# name: (Nexus number, a file that only this download has, what it is, needed?)
MODS={
 'underwear':(99021,r'/male_underwear_1\.nif$','Underwear.dll',True),
 'men':(80618,r'ElMensUnderwear/Underwear_1\.nif$',"El Men's Underwear, the Equip Ver file",True),
 'vintage':(95907,r'VintagePanties\.bsa$','Vintage Underwear, main file',True),
 'vintage_bodyslide':(95907,r'ShapeData/VintageBra1_3BA/.*\.nif$','Vintage Underwear, Bodyslide Files',True),
 'caliente':(2666,r'04 Underwear Slim/01 Caliente Underwear 2/.*femalebody_1\.nif$',"Caliente's Beautiful Bodies Edition v3.4f",False),
 'months':(2666,r'01 January/.*BBEBra_c\.dds$','CBBE CalUndies Monthly Retextures',False),
 'tank':(118173,r'ShapeData/Tank Top CBBE 3BA/.*\.nif$','Tank Top and Shorts',False),
 'linen':(170572,r'03 3BA/.*DS3Basic_3BA\.osp$','Basic Linen Underwear',False),
 'lingerie':(35815,r'(^|/)Data/Lingerie Set\.esp$','Lingerie Set CBBE, main file',False)}
LEAVE=set(C.get('leave_out',[])); bad=LEAVE-{'caliente','tank','linen','vintage','lingerie'}
if bad: stop(f'leave_out can only name caliente, tank, linen, vintage and lingerie, not {", ".join(sorted(bad))}.')
HAVE={'caliente','tank','linen','vintage','lingerie'}-LEAVE; TAR=os.path.join(os.environ.get('SystemRoot','C:/Windows'),'System32','tar.exe')
if not HAVE: stop('leave_out leaves nothing for women. Keep at least one.')
wanted=[k for k,m in MODS.items() if m[3] or (k in HAVE or (k=='months' and 'caliente' in HAVE))]

def folder(key,marker):            # where a file sits inside an unpacked download
    for r,_,q in os.walk(SRC+key):
        for x in q:
            p=os.path.join(r,x).replace('\\','/')
            if re.search(marker,p,re.I): return p
    stop(f'{MODS[key][2]}: the expected files were not in the download.')
def copy(a,b): os.makedirs(os.path.dirname(b),exist_ok=True); shutil.copy2(a,b)

def unpack():
    d=C['downloads']; files=[x for x in os.listdir(d) if x.lower().endswith(('.7z','.zip','.rar'))] if os.path.isdir(d) else stop(f'the downloads folder {d} does not exist.')
    def listing(x): return subprocess.run([TAR,'-tf',os.path.join(d,x)],capture_output=True,text=True,errors='replace').stdout.replace('\\','/').splitlines()
    mine=[x for x in files if any(re.search(r'(?<!\d)%d(?!\d)'%MODS[k][0],x) for k in wanted)]; found={}; missing=[]
    with cf.ThreadPoolExecutor(4) as p: inside=dict(zip(mine,p.map(listing,mine)))
    for k in wanted:
        n,mark,name,_=MODS[k]; c=[x for x in mine if re.search(r'(?<!\d)%d(?!\d)'%n,x) and any(re.search(mark,l,re.I) for l in inside[x])]
        if c: found[k]=max(c,key=lambda x:os.path.getmtime(os.path.join(d,x)))
        else: missing.append(f'  {name}: https://www.nexusmods.com/{"skyrim" if k in("men","caliente","months") else "skyrimspecialedition"}/mods/{n}'+('' if MODS[k][3] else f'   (or put "{"caliente" if k=="months" else k}" in leave_out)'))
    if missing: stop('these downloads are missing. Keep the Nexus number in the file names, that is how they are found.\n'+'\n'.join(missing))
    def one(k):
        t=SRC+k; shutil.rmtree(t,ignore_errors=True); os.makedirs(t); r=subprocess.run([TAR,'-xf',os.path.join(d,found[k]),'-C',t],capture_output=True,text=True,errors='replace'); return k,r.returncode,r.stderr
    with cf.ThreadPoolExecutor(4) as p:
        for k,rc,e in p.map(one,wanted):
            if rc: stop(f'could not unpack {found[k]}: {e[-300:]}')
            print('  ',found[k])

def convert():                     # a private copy of BodySlide with only the projects needed here
    shutil.rmtree(W+'bodyslide',ignore_errors=True); skip={'shapedata','slidersets','slidergroups','posedata','automations','conversionsets'}
    for m in C['bodyslide']:
        b=m.replace('\\','/').rstrip('/')+'/CalienteTools/BodySlide/'
        if not os.path.isdir(b): stop(f'no CalienteTools/BodySlide in {m}.')
        for x in os.listdir(b):
            if os.path.isdir(b+x):
                if x.lower() not in skip: shutil.copytree(b+x,BS+x,dirs_exist_ok=True)
            else: copy(b+x,BS+x)
        if os.path.isdir(b+'ShapeData/SE 3BBB Amazing'): shutil.copytree(b+'ShapeData/SE 3BBB Amazing',BS+'ShapeData/SE 3BBB Amazing',dirs_exist_ok=True); copy(b+'SliderSets/SE 3BBB Amazing.osp',BS+'SliderSets/SE 3BBB Amazing.osp')
    if not os.path.exists(BS+'BodySlide.exe'): stop('BodySlide.exe is in none of the "bodyslide" folders.')
    if not os.path.isdir(BS+'ShapeData/SE 3BBB Amazing'): stop('the 3BA body is in none of the "bodyslide" folders.')
    for x in C.get('body_presets',[]):
        for q in [x] if x.lower().endswith('.xml') else glob.glob(glob.escape(x)+'/**/*.xml',recursive=True): copy(q,BS+'SliderPresets/'+os.path.basename(q))
    os.makedirs(BS+'SliderGroups',exist_ok=True); names=[]; r=ET.Element('SliderSetInfo',version='1'); BODY={'3BA':18436,'3BA_Anus':201,'3BA_Vagina':1905}
    from nif import wosd
    use=[]
    if 'linen' in HAVE: use.append(('linen','03 3BA/CalienteTools/BodySlide/',{'DS3Basic_3BA.osp':['DS3 Basic Top 3BA','DS3 Basic Pants 3BA']}))
    if 'tank' in HAVE: use.append(('tank','CalienteTools/BodySlide/',{n+'.osp':[n] for n in('Tank Top CBBE 3BA','Tank Top Slutty CBBE 3BA','Shorts CBBE 3BA')}))
    use.append(('vintage_bodyslide','CalienteTools/BodySlide/',{'vintageunderwear.osp':['VintageBra1_3BA','VintageBrief_3BA','VintageHighcutBrief_3BA']}))
    for key,sub,sets in use:       # these come with a body in the project; the body is cut out of the finished file, the clothing stays
        b=SRC+key+'/'+sub; shutil.copytree(b+'ShapeData',BS+'ShapeData',dirs_exist_ok=True)
        for osp,keep in sets.items():
            for e in ET.parse(b+'SliderSets/'+osp).getroot().iter('SliderSet'):
                if e.get('name') not in keep: continue
                for x in list(e):
                    if x.tag=='Slider':
                        for d in list(x):
                            if d.get('target') in BODY: x.remove(d)
                        if not len(x): e.remove(x)
                bod=[x.get('target') for x in e.findall('Shape') if x.get('target') in BODY]
                for x in e.findall('Shape'):
                    if x.get('target') in BODY and 'DataFolder' in x.attrib: del x.attrib['DataFolder']
                if bod:
                    wosd(f"{BS}ShapeData/{e.findtext('DataFolder')}/uwzap.osd",{'Zap'+k:(np.arange(BODY[k]),np.ones((BODY[k],3))) for k in bod}); z=ET.SubElement(e,'Slider',name='ZapBody',invert='false',zap='true',small='100',big='100')
                    for k in bod: ET.SubElement(z,'Data',name='Zap'+k,target=k,local='true').text='uwzap.osd\\Zap'+k
                e.set('name','UW '+e.get('name')); names.append(e.get('name')); r.append(e)
    ET.ElementTree(r).write(BS+'SliderSets/smallclothes.osp',encoding='utf-8',xml_declaration=True)
    if 'caliente' in HAVE:
        from body import Body; from caliente import make
        make(folder('caliente',r'04 Underwear Slim/01 Caliente Underwear 2/').split('04 Underwear Slim')[0],BS,Body(BS)); names+=['Caliente '+x for x in('braleaf','braheart','brief','highleg')]
    open(BS+'SliderGroups/smallclothes.xml','w',encoding='utf8').write('<?xml version="1.0" encoding="UTF-8"?><SliderGroups><Group name="Smallclothes">'+''.join(f'<Member name="{m}"/>' for m in names)+'</Group></SliderGroups>')
    json.dump(names,open(W+'projects.json','w')); data=C['game_data'].replace('/','\\').rstrip('\\')+'\\'
    c=open(BS+'Config.xml',encoding='utf8').read(); c=re.sub(r'<TargetGame>-?\d+<','<TargetGame>4<',c)
    for t in('SkyrimSpecialEdition','GameDataPath'): c=re.sub(rf'<{t}>[^<]*</{t}>|<{t} ?/>',lambda m:f'<{t}>{data}</{t}>',c)
    open(BS+'Config.xml','w',encoding='utf8').write(c); print('  ',len(names),'projects ready')

def presets():
    have={p.get('name') for f in glob.glob(BS+'SliderPresets/*.xml') for p in ET.parse(f).getroot().iter('Preset')}; mine=[]
    for x in C.get('body_presets',[]):
        for q in [x] if x.lower().endswith('.xml') else glob.glob(glob.escape(x)+'/**/*.xml',recursive=True): mine+=[p.get('name') for p in ET.parse(q).getroot().iter('Preset')]
    return [p for p in (sorted(set(mine)) or ['CBBE Slim','CBBE Curvy','CBBE Vanilla'])+['- Zeroed Sliders -'] if p in have]

def fit():                         # one process for each project, a few at a time
    names=json.load(open(W+'projects.json')); ps='|'.join(presets()); print('   body presets:',ps.replace('|',', '))
    env={**os.environ,'OPENBLAS_NUM_THREADS':'2','PYTHONIOENCODING':'utf-8','PYTHONUTF8':'1'}
    run=lambda n:(n,subprocess.run([sys.executable,HERE+'/fit.py',BS,n,ps],capture_output=True,text=True,encoding='utf-8',errors='replace',env=env))
    with cf.ThreadPoolExecutor(max(2,min(6,(os.cpu_count() or 4)//3))) as p:
        for n,r in p.map(run,names):
            if r.returncode: stop(f'fitting {n} failed:\n{r.stderr[-1200:]}')
            print('\n'.join('   '+l for l in r.stdout.splitlines()))

def bodyslide():
    shutil.rmtree(BUILT,ignore_errors=True); os.makedirs(BUILT); si=subprocess.STARTUPINFO(); si.dwFlags=1; si.wShowWindow=7
    subprocess.run([BS.replace('/','\\')+'BodySlide.exe','-gbuild','Smallclothes','-t',BUILT.replace('/','\\').rstrip('\\'),'-p',C.get('build_preset','- Zeroed Sliders -'),'-tri','-q'],cwd=BS,startupinfo=si,timeout=600)
    n=len(glob.glob(BUILT+'**/*_1.nif',recursive=True)); want=len(json.load(open(W+'projects.json')))
    if n<want: stop(f'BodySlide made {n} of {want} models. Its log is {BS}Log_BS.txt.')
    print('  ',n,'models')

def slots(path,mp):                # moves a worn model to the equipment slots used here; mp: {old: new}, or one slot for everything
    from nif import info
    b,_,B,S=info(path); b=bytearray(b)
    for t,o,sz in B:
        if t=='BSDismemberSkinInstance':
            nb,=struct.unpack_from('<I',b,o+12); q=o+16+4*nb; n,=struct.unpack_from('<I',b,q)
            for i in range(n):
                fl,pt=struct.unpack_from('<HH',b,q+4+4*i)
                if isinstance(mp,int) or pt in mp: struct.pack_into('<H',b,q+6+4*i,mp if isinstance(mp,int) else mp[pt])
    return bytes(b)
def collect():
    import bsa,men
    shutil.rmtree(OUT,ignore_errors=True); os.makedirs(OUT)
    for p in glob.glob(BUILT+'**/*.*',recursive=True):
        rel=os.path.relpath(p,BUILT).replace('\\','/'); os.makedirs(os.path.dirname(OUT+rel),exist_ok=True)
        if p.endswith('.nif') and any(k in rel for k in('TankTop','Shorts','ds3basicF_top','ds3basicF_pants')): open(OUT+rel,'wb').write(slots(p,{32:56,49:52}))
        else: shutil.copy2(p,OUT+rel)
    def tree(a,b,ext='.*'):
        for p in glob.glob(glob.escape(a)+'/**/*'+ext,recursive=True):
            if os.path.isfile(p): copy(p,b+'/'+os.path.relpath(p,a).replace('\\','/'))
    if 'caliente' in HAVE:
        tree(folder('caliente',r'04 Underwear Slim/01 Caliente Underwear 2/').split('04 Underwear Slim')[0]+'03 Underwear Textures/textures',OUT+'textures','.dds')
        for d in sorted(glob.glob(glob.escape(folder('months',r'01 January/').split('01 January')[0])+'[01]*')):
            for n in('BBEBra_c','BBEBraStraps_c','BBEUndies_c'): copy(f'{d}/textures/clothes/CBBEUnderwear/female/{n}.dds',f'{OUT}textures/clothes/CalienteUndies/{os.path.basename(d)[3:]}/{n}.dds')
    if 'linen' in HAVE:
        b=SRC+'linen/00 base/'; tree(b+'Textures/ds3base',OUT+'textures/ds3base','.dds')
        for p in glob.glob(b+'Meshes/clothes/ds3/ds3basicF[tp]*_GND.nif'): copy(p,OUT+'meshes/clothes/ds3/'+os.path.basename(p))
    if 'tank' in HAVE:
        tree(SRC+'tank/Textures/clothes/tanktopshorts',OUT+'textures/clothes/tanktopshorts','.dds')
        for p in glob.glob(SRC+'tank/meshes/clothes/tanktopshorts/*_GND.nif'): copy(p,OUT+'meshes/clothes/tanktopshorts/'+os.path.basename(p))
    v=os.path.dirname(folder('vintage',r'VintagePanties\.bsa$'))+'/'
    for bf in('VintagePanties - Textures.bsa','VintagePanties.bsa'):
        for b,fl,nm,s,o in bsa.entries(v+bf):
            if nm.lower().endswith(('.dds','_gnd.nif')): p=OUT+nm.replace('\\','/'); os.makedirs(os.path.dirname(p),exist_ok=True); open(p,'wb').write(bsa.read(b,fl,s,o))
    e=folder('men',r'ElMensUnderwear/Underwear_1\.nif$'); body=folder('underwear',r'/male_underwear_1\.nif$')
    os.makedirs(OUT+'meshes/clothes/ElMensUnderwear',exist_ok=True)
    for w in '01': open(OUT+f'meshes/clothes/ElMensUnderwear/Underwear_{w}.nif','wb').write(men.convert(e[:-5]+w+'.nif',body[:-5]+w+'.nif')[0])
    tree(e.split('/meshes/')[0]+'/textures/clothes/ElMensUnderwear',OUT+'textures/clothes/ElMensUnderwear','.dds')
    own=os.path.join(HERE,'..','Mod')
    if os.path.isdir(own): shutil.copytree(own,OUT,dirs_exist_ok=True)
    else: print('   note: no "Mod" folder next to "Build", so the two SKSE plugins and the settings page are not included. Use the release download, or compile them (see the README).')

def extras():                      # your own sets: (name, the two worn models, the two picture models), as the plugin names them
    r=[]
    for k,e in enumerate(C.get('extra_sets',[])):
        for x in('name','folders','top','bottom'):
            if not e.get(x): stop(f'extra_sets number {k+1}: "{x}" is missing.')
        def find(p):
            p=p.replace('\\','/'); p=p if p.lower().startswith('meshes/') else 'meshes/'+p; f=next((d.rstrip('/\\')+'/'+p for d in e['folders'] if os.path.exists(d.rstrip('/\\')+'/'+p)),None)
            return f or stop(f'{e["name"]}: {p} is in none of its folders.')
        r.append((e['name'],find(e['top']),find(e['bottom']),find(e['top_picture']) if e.get('top_picture') else None,find(e['bottom_picture']) if e.get('bottom_picture') else None))
    return r
def extra_paths(k): return [f'clothes\\smallclothes\\set{k+1}\\{x}{k+1}_{y}.nif' for x,y in(('top','1'),('bottom','1'),('top','gnd'),('bottom','gnd'))]

def pictures():
    from pictures import build,LAY
    V=OUT+'meshes/VintageUndies/'; K=OUT+'meshes/clothes/calienteundies/'
    if 'caliente' in HAVE:
        for t,names in(('vintagebra1',('braleaf','braheart')),('vintagepanty1',('brief','highleg'))):
            for n in names: build(K+n+'_1.nif',V+t+'_gnd.nif',LAY,K+n+'_gnd.nif')
    E=OUT+'meshes/clothes/ElMensUnderwear/'; build(E+'Underwear_1.nif',V+'vintagepanty1_gnd.nif',LAY,E+'boxers_gnd.nif','Trousers')
    for k,(n,top,bot,tp,bp) in enumerate(extras()):
        P=[OUT+'meshes/'+x.replace('\\','/') for x in extra_paths(k)]; os.makedirs(os.path.dirname(P[0]),exist_ok=True)
        for src,dst,slot in((top,P[0],56),(bot,P[1],52)):
            if not src.lower().endswith('_1.nif'): stop(f'{n}: use the models that end in _1.nif.')
            for w in '01':
                if not os.path.exists(src[:-5]+w+'.nif'): stop(f'{n}: {src[:-5]}{w}.nif is missing.')
                open(dst[:-5]+w+'.nif','wb').write(slots(src[:-5]+w+'.nif',slot))
        for pic,dst,worn,t in((tp,P[2],P[0],'vintagebra1'),(bp,P[3],P[1],'vintagepanty1')):
            if pic: copy(pic,dst); continue
            try: build(worn,V+t+'_gnd.nif',LAY,dst)
            except AssertionError: stop(f'{n}: no picture could be made from {os.path.basename(worn)}. Name the mod\'s own ground model in top_picture or bottom_picture.')
def lingerie(): return os.path.dirname(folder('lingerie',MODS['lingerie'][1]))+'/' if 'lingerie' in HAVE else None
def plugin():
    from plugin import make
    n=int(C.get('goes_without_one_in',10)); r=make(OUT,HAVE,lingerie(),n,folder('underwear',r'Underwear\.ini$'),[(e[0],*extra_paths(k)) for k,e in enumerate(extras())])
    print('  ',len(r['sets']),"women's sets,",len(r['singles']),'single pieces,',len(r['men']),"men's boxers")
def check():
    from check import check as c
    n=c(OUT,[lingerie(),folder('underwear',r'/male_underwear_1\.nif$').rsplit('meshes/',1)[0]]); print('   problems:',n)
    if n: stop('something is missing, see the lines above.')
def pack():
    z=W+'Smallclothes.zip'
    with zipfile.ZipFile(z,'w',zipfile.ZIP_DEFLATED,compresslevel=1) as q:
        for r,_,fs in os.walk(OUT):
            for x in fs: p=os.path.join(r,x); q.write(p,os.path.relpath(p,OUT))
    print('\nDone. Install',z,"with Mod Organizer 2 or Vortex.\nIt contains other people's models and textures, so it is for your own game only: please don't upload it.")

if __name__=='__main__':
    a=sys.argv[1] if len(sys.argv)>1 else STEPS[0]
    if a not in STEPS: stop(f'steps are: {", ".join(STEPS)}')
    os.makedirs(W,exist_ok=True)
    for s in STEPS[STEPS.index(a):]: print(s,flush=True); globals()[s]()
