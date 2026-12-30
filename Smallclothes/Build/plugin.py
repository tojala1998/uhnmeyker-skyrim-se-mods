# Makes the plugin (Smallclothes.esp), the item that means "no underwear", and the two lists the SKSE plugins read.
# The same downloads always give the same item numbers. Leaving a mod out changes them, so decide that before you use it in a save.
import collections,json,os,random,struct,zlib
from pictures import join

PLUG='Smallclothes.esp'; NONE='Smallclothes - None.esp'; SB,SP=1<<26,1<<22          # slot 56 (chest, under), slot 52 (hips, under)
RACES=[0x13740,0x8883a,0x13741,0x8883c,0x97a3d,0x13742,0x8883d,0x67cd8,0xa82ba,0x13743,0x88840,0x13744,0x88844,0x13745,0x88845,0x10760a,0x13746,0x88794,0x13747,0xa82b9,0x13748,0x88846,0x13749,0x88884]      # every race people have, vampires included
MENN={1: 'Black and White Stripes', 2: 'Pink Dots', 3: 'Charcoal', 4: 'Navy', 5: 'Black', 6: 'Strawberries', 7: 'Red Handprint', 8: 'Sky Blue Dots', 9: 'Blue Dots', 10: 'Black Pin Dots', 11: 'Zebra', 12: 'White Dogs', 13: 'Gray Trees', 14: 'Pink Hearts', 15: 'Brown', 16: 'Snowflakes', 17: 'Orange Suns', 18: 'Leopard', 19: 'Gray Camo', 20: 'Green Camo', 21: 'Navy Dots', 22: 'Brown Speckled', 23: 'Pink Argyle', 24: 'Houndstooth', 25: 'Riften', 26: 'Skyrim Dragon', 27: 'Morrowind', 28: 'Markarth', 29: 'Nightingale Blue', 30: 'Royal Purple', 31: 'Winter Sweater', 33: 'Red Roses', 34: 'Black with Red Branches', 35: 'Blue Ship', 36: 'Palm Beach', 37: 'Black Camo', 38: 'Black and White Plaid', 39: 'Slate Horse', 40: 'Dark Gray'}      # El Men's designs; 32 is a thong painted on bare skin, so it is left out
P=lambda *a:struct.pack('<%dI'%len(a),*a)
f=lambda t,b:t.encode()+struct.pack('<H',len(b))+b
z=lambda s:s.encode('latin1')+b'\0'
rec=lambda t,i,b,fl=0:t.encode()+struct.pack('<IIIIHH',len(b),fl,i,0,44,0)+b
grp=lambda t,rs:b'GRUP'+struct.pack('<I4sIIHH',24+len(b''.join(rs)),t.encode(),0,0,0,0)[:20]+b''.join(rs) if rs else b''
def fields(b,p=0):
    while p<len(b): l,=struct.unpack_from('<H',b,p+4); yield b[p:p+4].decode('latin1'),b[p+6:p+6+l]; p+=6+l
def armours(path):              # the ARMO records of a plugin
    b=open(path,'rb').read(); n,=struct.unpack_from('<I',b,4); i=24+n
    while i<len(b):
        n,=struct.unpack_from('<I',b,i+4); j=i+24
        while b[i+8:i+12]==b'ARMO' and j<i+n:
            l,fl=struct.unpack_from('<II',b,j+4); d=b[j+24:j+24+l]; d=zlib.decompress(d[4:]) if fl&0x40000 else d; yield dict(fields(d)); j+=24+l
        i+=n

def make(OUT,have,lingerie,none_in,ini,extra=()):
    """OUT: the mod folder being built; have: which of caliente, tank, linen, vintage, lingerie to use; lingerie: that mod's unpacked Data folder; ini: Underwear.dll's own settings file;
    extra: your own sets, as (name, worn top, worn bottom, picture of the top, picture of the bottom)"""
    MASTERS=['Skyrim.esm']+(['Lingerie Set.esp'] if 'lingerie' in have else []); ME=len(MASTERS); LING=1; random.seed(29); ONE=[]; MD=[f'{i:02d}' for i in MENN]
    T0=P(2,0,0); swap=lambda l:P(len(l))+b''.join(P(len(n))+n.encode()+P(t,i) for n,t,i in l)
    mine=lambda n:(ME<<24)|n; nid=[0x800]
    def new(): nid[0]+=1; return nid[0]-1
    RACE=[P(r) for r in RACES]; R=collections.defaultdict(list)
    def txst(ed,t0,t1):
        i=new(); R['TXST'].append(rec('TXST',mine(i),f('EDID',z(ed))+f('OBND',bytes(12))+f('TX00',z(t0))+f('TX01',z(t1))+f('DNAM',b'\0\0'))); return mine(i)
    first1=lambda:f('MOD4',z('Actors\\Character\\Character Assets\\1stPersonMaleBody_1.NIF'))+f('MO4T',T0)+f('MOD5',z('Actors\\Character\\Character Assets\\1stPersonFemaleBody_1.nif'))+f('MO5T',T0)
    COL={}     # colour swap of each piece, reused for its inventory picture
    def arma(ed,mask,fem,sw=None,male=None,msw=None,body=False):
        i=new(); COL[mine(i)]=sw; R['ARMA'].append(rec('ARMA',mine(i),f('EDID',z(ed))+f('BOD2',P(mask,2))+f('RNAM',P(0x19))+f('DNAM',bytes.fromhex('050502020000001700000000'))+((f('MOD2',z(male))+f('MO2T',T0)+(f('MO2S',msw) if msw else b'')) if male else b'')+f('MOD3',z(fem))+f('MO3T',T0)+(f('MO3S',sw) if sw else b'')+(first1() if body else b'')+b''.join(f('MODL',r) for r in RACE))); return mine(i)
    used=collections.Counter()
    def uniq(n): used[n]+=1; return n if used[n]==1 else f'{n} {used[n]}'
    SETS=[]            # (family,name,armorid)
    def armo(ed,fam,name,gnd,gsw,addons,show=None):
        i=new(); nm=uniq(name); R['ARMO'].append(rec('ARMO',mine(i),f('EDID',z(ed))+f('OBND',bytes(12))+f('FULL',z(nm))+f('MOD2',z('underwear\\male_underwear_ground.nif'))+f('MO2T',T0)+f('MOD4',z(gnd))+f('MO4T',T0)+(f('MO4S',gsw) if gsw else b'')+f('BOD2',P(4|SB|SP,2))+f('YNAM',P(0x3e879))+f('ZNAM',P(0x3e909))+f('RNAM',P(0x19))+f('KSIZ',P(3))+f('KWDA',P(0x6bbe8,0x8f95b,0xa8657))+f('DESC',b'\0')+b''.join(f('MODL',P(a)) for a in addons)+f('DATA',struct.pack('<If',1,0))+f('DNAM',P(0)))); SETS.append((fam,nm,mine(i))); return mine(i)
    random.shuffle(MD); mi=[0]
    def nextmen():
        m=MD[mi[0]%len(MD)]; mi[0]+=1; return m
    mtx={m:txst('zzzUWMen'+m,f'clothes\\ElMensUnderwear\\{m}\\underwear.dds','clothes\\ElMensUnderwear\\underwear_msn.dds') for m in MD}
    body={m:arma('zzzUWBody'+m+'AA',0x114,'actors\\character\\character assets\\femalebody_1.nif',male='clothes\\ElMensUnderwear\\Underwear_1.nif',msw=swap([('Trousers',mtx[m],1)]),body=True) for m in MD}
    PAIR={}    # set -> its top and bottom, for the picture
    def mk(fam,name,pieces,gnd,ed,show=None):
        show=show or pieces[0]
        PAIR[f'Undergarments - {name}']=(pieces[0],pieces[1])
        m=nextmen(); return armo(ed,fam,f"Undergarments - {name}",gnd,COL[show],[body[m]]+pieces)
    # ---- Caliente undies, 13 colours, two cuts, leaf or heart clasp
    if 'caliente' in have:
        MON=['January','February','March','April','May','June','July','August','September','October','November','December']
        CN=['Coral','Violet','Sky Blue','Gray','Green','Orchid','Rose','Lime','Blue','Pink','Gold','Cornflower']
        CR='clothes\\CBBEUnderwear\\female\\'; CAL='clothes\\calienteundies\\'
        cols=[('Slate',None)]+list(zip(CN,MON)); GND_P='VintageUndies\\vintagepanty1_gnd.nif'; VG='VintageUndies\\vintagebra1_gnd.nif'
        for cn,mon in cols:
            if mon:
                tb=txst(f'zzzUWCal{mon}Bra',f'clothes\\CalienteUndies\\{mon}\\BBEBra_c.dds',CR+'BBEBra_n.dds'); ts=txst(f'zzzUWCal{mon}Straps',f'clothes\\CalienteUndies\\{mon}\\BBEBraStraps_c.dds',CR+'BBEBraStraps_n.dds'); tu=txst(f'zzzUWCal{mon}Undies',f'clothes\\CalienteUndies\\{mon}\\BBEUndies_c.dds',CR+'BBEUndies_n.dds')
            e=cn.replace(' ','')
            bras={cl:arma(f'zzzUWCal{e}Bra{cl}AA',SB,CAL+f'bra{cl.lower()}_1.nif',swap([('Bra',tb,0),('Straps',ts,1)]) if mon else None) for cl in('Leaf','Heart')}
            unds={cut:arma(f'zzzUWCal{e}{cut}AA',SP,CAL+f'{cut.lower()}_1.nif',swap([('Undies',tu,0)]) if mon else None) for cut in('Brief','Highleg')}
            for cl in('Leaf','Heart'): ONE.append((f'Bra - Caliente {cn}, {cl} Clasp',SB,bras[cl],CAL+f'bra{cl.lower()}_gnd.nif'))
            for cut,cutn in(('Brief','Brief'),('Highleg','High-Leg')):
                ONE.append((f'Underwear - Caliente {cn} {cutn}',SP,unds[cut],CAL+f'{cut.lower()}_gnd.nif'))
                for cl in('Leaf','Heart'): mk('caliente',f'Caliente {cn} {cutn}, {cl} Clasp',[bras[cl],unds[cut]],CAL+f'bra{cl.lower()}_gnd.nif',f'zzzUWSetCal{e}{cut}{cl}')
    # ---- tank tops and shorts, 14 colours, two top cuts
    if 'tank' in have:
        TC=[('Black',1,3),('White',2,4),('Green',3,12),('Blush',4,5),('Red',5,9),('Gray',6,2),('Blue',7,1),('Teal',8,10),('Brown',9,11),('Baby Blue',10,8),('Yellow',11,14),('Pink',12,6),('Purple',13,13),('Mint',14,7)]
        TS='clothes\\tanktopshorts\\'; vt={};st={}
        for cn,v,s in TC:
            e=cn.replace(' ','')
            vs=txst(f'zzzUWVest{e}',f'{TS}SU Vest Base Color {v:02d}.dds',TS+'SU Vest Normal.dds') if v!=1 else None
            ss=txst(f'zzzUWShorts{e}',f'{TS}SU Shorts Base Color {s:02d}.dds',TS+'SU Shorts Normal.dds') if s!=1 else None
            sh=arma(f'zzzUWShorts{e}AA',SP,TS+'Shorts_1.nif',swap([('shorts',ss,0)]) if ss else None)
            ONE.append((f'Underwear - Shorts {cn}',SP,sh,TS+'Shorts_GND.nif'))
            for cut,fn,nm in(('',"TankTop","Tank Top and Shorts"),('Short',"TankTopSlutty","Short Tank Top and Shorts")):
                tp=arma(f'zzzUWTop{cut}{e}AA',SB,TS+fn+'_1.nif',swap([('top',vs,0)]) if vs else None)
                ONE.append((f"Bra - {nm.replace(' and Shorts','')} {cn}",SB,tp,TS+fn+'_GND.nif'))
                mk('tank',f'{nm} {cn}',[tp,sh],TS+fn+'_GND.nif',f'zzzUWSetTank{cut}{e}')
    # ---- basic linen
    if 'linen' in have:
        lt=arma('zzzUWLinenTopAA',SB,'clothes\\ds3\\ds3basicF_top_1.nif'); lp=arma('zzzUWLinenPantsAA',SP,'clothes\\ds3\\ds3basicF_pants_1.nif')
        ONE+=[('Bra - Basic Linen Top',SB,lt,'clothes\\ds3\\ds3basicFtop_GND.nif'),('Underwear - Basic Linen Pants',SP,lp,'clothes\\ds3\\ds3basicFpants_GND.nif')]
        mk('linen','Basic Linen Top and Pants',[lt,lp],'clothes\\ds3\\ds3basicFtop_GND.nif','zzzUWSetLinen')
    # ---- Vintage lace (matching bra and brief)
    if 'vintage' in have:
        VB='VintageUndies\\'; VT='VintageUndies\\'
        V=[('White',None,None,None,None),('Blue',(VT+'bra1\\blue\\bra1_c.dds',VT+'bra1\\blue\\bra1_n.dds'),(VT+'panty1\\panty1b_c.dds',VT+'panty1\\panty1b_n.dds'),(VT+'brief1\\lb_c.dds',VT+'brief1\\pantyn.dds'),0),('Green',(VT+'bra1\\green\\bra1_c.dds',VT+'bra1\\green\\bra1_n.dds'),(VT+'panty1\\panty1g_c.dds',VT+'panty1\\panty1g_n.dds'),(VT+'brief1\\g_c.dds',VT+'brief1\\pantyn.dds'),0),('Black',(VT+'bra1\\black\\bra1test.dds',VT+'bra1\\black\\bra1testn.dds'),(VT+'panty1\\panty1blk_c.dds',VT+'panty1\\panty1blk_n.dds'),(VT+'brief1\\blk_c.dds',VT+'brief1\\pantyn.dds'),0)]
        for cn,b_,h_,r_,_ in V:
            e=cn
            ba=arma(f'zzzUWVin{e}BraAA',SB,VB+'vintagebra1_1.nif',swap([('bra1out',txst(f'zzzUWVin{e}BraT',*b_),0)]) if b_ else None)
            hi=arma(f'zzzUWVin{e}HighAA',SP,VB+'vintagepanty1_1.nif',swap([('panty',txst(f'zzzUWVin{e}HighT',*h_),0)]) if h_ else None)
            br=arma(f'zzzUWVin{e}BriefAA',SP,VB+'vintagebrief1_1.nif',swap([('panty',txst(f'zzzUWVin{e}BriefT',*r_),0)]) if r_ else None)
            ONE+=[(f'Bra - Vintage {cn} Lace',SB,ba,VG),(f'Underwear - Vintage {cn} Lace, High-Cut',SP,hi,GND_P),(f'Underwear - Vintage {cn} Lace, Brief',SP,br,VB+'vintagebrief1_gnd.nif')]
            mk('vintage',f'Vintage {cn} Lace, High-Cut',[ba,hi],VB+'vintagebra1_gnd.nif',f'zzzUWSetVin{e}High'); mk('vintage',f'Vintage {cn} Lace, Brief',[ba,br],VB+'vintagebra1_gnd.nif',f'zzzUWSetVin{e}Brief')
    piece={}
    # ---- Lingerie Set: matching bra and panties only
    if 'lingerie' in have:
        rx=lambda b,idx:(struct.unpack('<I',b)[0]&0xffffff)|(idx<<24)
        def remap_swap(b,idx):
            n=struct.unpack_from('<I',b)[0]; i=4; out=P(n)
            for _ in range(n):
                l=struct.unpack_from('<I',b,i)[0]; nm=b[i+4:i+4+l]; fid,ix=struct.unpack_from('<II',b,i+4+l); i+=12+l; out+=P(l)+nm+P((fid&0xffffff)|((idx<<24) if fid>>24 else 0),ix)
            return out
        KIND=('Bra','Pantie')
        for d in armours(lingerie+'Lingerie Set.esp'):
            if 'FULL' in d:
                w=d['FULL'][:-1].decode().replace('Lingerie Set - ',''); kd=next((x for x in('Bra','Pantie','Garter Belt','Stockings','Heels') if w.startswith(x+' ')),None)
                if kd in KIND: piece[w[len(kd)+1:],kd]=d
        LC=sorted({c for c,_ in piece}); assert len(LC)==11,LC
        for c in LC:
            d=piece[c,'Bra']; m=nextmen(); mk_=armo('zzzUWSetLace'+c.replace(' ',''),'lingerie',f"Undergarments - {c} Lace Set",d['MOD4'][:-1].decode('latin1'),remap_swap(d['MO4S'],LING) if 'MO4S' in d else None,[body[m]]+[rx(piece[c,k]['MODL'],LING) for k in('Bra','Pantie')])
    new(); SINGLES=[]      # one number was used by a settings page once; it stays free so that nothing after it moves
    def single(n_,m_,a_,g_):
        i=new(); R['ARMO'].append(rec('ARMO',mine(i),f('EDID',z('zzzUWOne%03X'%i))+f('OBND',bytes(12))+f('FULL',z(n_))+f('MOD4',z(g_))+f('MO4T',T0)+(f('MO4S',COL[a_].replace(b'panty',b'Panty') if 'brief1_gnd' in g_ else COL[a_]) if COL[a_] else b'')+f('BOD2',P(m_,2))+f('RNAM',P(0x19))+f('KSIZ',P(3))+f('KWDA',P(0x6bbe8,0x8f95b,0xa8657))+f('DESC',b'\0')+f('MODL',P(a_))+f('DATA',struct.pack('<If',1,0))+f('DNAM',P(0)))); SINGLES.append((n_,mine(i)))
    for o_ in ONE: single(*o_)
    MEN=[]
    for k_,n_ in sorted(MENN.items()):
        i=new(); mm='%02d'%k_; sw_=swap([('Trousers',mtx[mm],0)]); g_='clothes\\ElMensUnderwear\\boxers_gnd.nif'; nn='Undergarments - Boxers, '+n_
        R['ARMO'].append(rec('ARMO',mine(i),f('EDID',z('zzzUWMenSet'+mm))+f('OBND',bytes(12))+f('FULL',z(nn))+f('MOD2',z(g_))+f('MO2T',T0)+f('MO2S',sw_)+f('MOD4',z(g_))+f('MO4T',T0)+f('MO4S',sw_)+f('BOD2',P(4|SB|SP,2))+f('YNAM',P(0x3e879))+f('ZNAM',P(0x3e909))+f('RNAM',P(0x19))+f('KSIZ',P(3))+f('KWDA',P(0x6bbe8,0x8f95b,0xa8657))+f('DESC',b'\0')+f('MODL',P(body[mm]))+f('DATA',struct.pack('<If',1,0))+f('DNAM',P(0)))); MEN.append((nn,mine(i)))
    # ---- pictures of the sets: top and bottom together
    def where(g): return next(b+'meshes/'+g.replace('\\','/') for b in(OUT,lingerie) if b and os.path.exists(b+'meshes/'+g.replace('\\','/')))
    def shifted(sw,k):
        if not sw: return 0,b''
        c,=struct.unpack_from('<I',sw); o=4; x=b''
        for _ in range(c): l,=struct.unpack_from('<I',sw,o); t_,i_=struct.unpack_from('<II',sw,o+4+l); x+=sw[o:o+4+l]+P(t_,i_+k); o+=12+l
        return c,x
    JOIN={}; UNDER={}; look1=lambda a_,g_: (g_,(COL[a_].replace(b'panty',b'Panty') if 'brief1_gnd' in g_ else COL[a_]) if COL[a_] else None)
    def finish(group):           # the joined picture, and the same set without the body slot, for under the player's clothes
        GR={a_:look1(a_,g_) for n_,m_,a_,g_ in ONE}; SETID={sid:nn for _,nn,sid in group}
        def look(nn):
            if nn in PAIR: return GR[PAIR[nn][0]],GR[PAIR[nn][1]]
            c=nn[len('Undergarments - '):-len(' Lace Set')]; q=lambda k:(lambda d:(d['MOD4'][:-1].decode('latin1'),remap_swap(d['MO4S'],LING) if 'MO4S' in d else None))(piece[c,k]); return q('Bra'),q('Pantie')
        for x_,rc in enumerate(R['ARMO']):
            sid,=struct.unpack_from('<I',rc,12); nn=SETID.get(sid)
            if not nn: continue
            (g1,s1),(g2,s2)=look(nn)
            if (g1,g2) not in JOIN: nf='clothes\\sets\\'+(os.path.basename(g1.replace('\\','/')).split('_')[0]+'_'+os.path.basename(g2.replace('\\','/')).split('_')[0]).lower()+'_gnd.nif'; JOIN[g1,g2]=(nf,join(where(g1),where(g2),OUT+'meshes/'+nf.replace('\\','/')))
            nf,k=JOIN[g1,g2]; c1,b1=shifted(s1,0); c2,b2=shifted(s2,k); o=b''
            for t_,v_ in fields(rc,24):
                if t_=='MO4S': continue
                o+=f(t_,z(nf) if t_=='MOD4' else v_)
                if t_=='MO4T' and c1+c2: o+=f('MO4S',P(c1+c2)+b1+b2)
            R['ARMO'][x_]=rec('ARMO',sid,o)
        mix_={struct.unpack_from('<I',x,12)[0]:x for x in R['ARMO']}
        for fm_,nn,sid in group:
            i=new(); o=b''; first=True
            for t_,v_ in fields(mix_[sid],24):
                if t_=='EDID': v_=z('zzzUWUnder%03X'%(sid&0xfff))
                if t_=='BOD2': v_=P(SB|SP,2)
                if t_=='MODL' and first: first=False; assert v_[3]==ME and struct.unpack('<I',v_)[0] in body.values(); continue
                o+=f(t_,v_)
            R['ARMO'].append(rec('ARMO',mine(i),o)); UNDER[sid]=mine(i)
    finish(list(SETS))
    # ---- your own sets come last, so adding one doesn't change the numbers of anything before it
    for k_,(n_,t_,b_,tg_,bg_) in enumerate(extra):
        ta=arma('zzzUWExtra%dTopAA'%k_,SB,t_); ba=arma('zzzUWExtra%dBottomAA'%k_,SP,b_); two=[('Bra - '+n_,SB,ta,tg_),('Underwear - '+n_,SP,ba,bg_)]; ONE+=two
        for o_ in two: single(*o_)
        mk('extra',n_,[ta,ba],tg_,'zzzUWSetExtra%d'%k_); finish(SETS[-1:])
    assert len({v[0] for v in JOIN.values()})==len(JOIN)
    assert len({n for n,_ in SINGLES})==len(SINGLES) and nid[0]<0x1000
    h=f('HEDR',struct.pack('<fII',1.7,sum(map(len,R.values())),nid[0]))+f('CNAM',z('DEFAULT'))+b''.join(f('MAST',z(m))+f('DATA',bytes(8)) for m in MASTERS)
    open(OUT+PLUG,'wb').write(rec('TES4',0,h,0x200)+b''.join(grp(t,R[t]) for t in('TXST','ARMO','ARMA')))
    # ---- "No Underwear": an invisible item, so that one in so many people goes without
    no=rec('ARMO',0x01000800,f('EDID',z('zzzUnderwearNone'))+f('OBND',bytes(12))+f('FULL',z('No Underwear'))+f('BOD2',P(0x40000000,2))+f('RNAM',P(0x19))+f('DESC',b'\0')+f('DATA',bytes(8))+f('DNAM',P(0)),4)
    open(OUT+NONE,'wb').write(rec('TES4',0,f('HEDR',struct.pack('<fII',1.7,2,0x801))+f('CNAM',z('DEFAULT'))+f('MAST',z('Skyrim.esm'))+f('DATA',bytes(8)),0x200)+grp('ARMO',[no]))
    # ---- who gets what: about half Caliente, a fifth tank tops, a tenth linen, the rest lace
    often=lambda fm,nm: {'caliente':2,'linen':22,'lingerie':2,'vintage':2,'extra':2}.get(fm) or (1 if 'Short Tank' in nm else 2)
    by=['; who can get what: woman or man, how often, item number in '+PLUG+', for women also the number of the under-clothes version, name (must match). none = one in this many goes without',f'none {none_in}']
    by+=[f'woman {often(a,b)} {i&0xffffff:x} {UNDER[i]&0xffffff:x} {b}' for a,b,i in SETS]+[f'man 1 {i&0xffffff:x} {b}' for b,i in MEN]
    os.makedirs(OUT+'SKSE/Plugins',exist_ok=True); open(OUT+'SKSE/Plugins/UnderwearBySex.txt','w',newline='\r\n').write('\n'.join(by)+'\n')
    lines=[f'Underwear = 0x{i&0xffffff:x}~{PLUG}' for a,b,i in SETS for _ in range(often(a,b))]+[f'Underwear = 0x{i&0xffffff:x}~{PLUG}' for _,i in MEN]
    if none_in>1: lines+=[f'Underwear = 0x800~{NONE}']*round(len(lines)/(none_in-1))
    random.shuffle(lines); own=open(ini,encoding='utf8',errors='replace').read(); own=own[own.index('[Blacklist]'):] if '[Blacklist]' in own else '[Log]\nDebug = false\n'
    open(OUT+'SKSE/Plugins/Underwear.ini','w',newline='\r\n').write('[General]\n'+'\n'.join(lines)+'\n\n'+own.replace('\r\n','\n'))
    return dict(sets=[(n,i&0xfff) for _,n,i in SETS],under=[(n,UNDER[i]&0xfff) for _,n,i in SETS],singles=[(n,i&0xfff) for n,i in SINGLES],men=[(n,i&0xfff) for n,i in MEN])
