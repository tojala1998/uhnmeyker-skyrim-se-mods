# Checks the finished plugin: every model and texture it names is there, and every color swap points at a part that exists.
import os,struct
from nif import info
from plugin import PLUG,fields

def check(OUT,others):
    b=open(OUT+PLUG,'rb').read(); n,=struct.unpack_from('<I',b,4); me=sum(1 for t,_ in fields(b[24:24+n]) if t=='MAST'); i=24+n; recs=[]; bad=0
    while i<len(b):
        g,=struct.unpack_from('<I',b,i+4); j=i+24
        while j<i+g: l,_,k=struct.unpack_from('<III',b,j+4); recs.append((b[j:j+4].decode(),k,list(fields(b[j+24:j+24+l])))); j+=24+l
        i+=g
    ids={k for _,k,_ in recs}; roots=[OUT]+[o for o in others if o]; seen={}
    def find(kind,p):
        p=p.replace('\\','/'); p=p if p.lower().startswith(kind+'/') else kind+'/'+p; return next((r+p for r in roots if os.path.exists(r+p)),None)
    def say(*t): nonlocal bad; bad+=1; print('  ',*t)
    def shapes(p):
        if p not in seen:
            f=find('meshes',p); seen[p]=None
            if f: nb,_,B,S=info(f); seen[p]=[S[struct.unpack_from('<i',nb,o)[0]] for t,o,s in B if t in('BSTriShape','BSDynamicTriShape','BSSubIndexTriShape')]
        return seen[p]
    for t,k,s in recs:
        d=dict(s)
        if t=='TXST':
            for a in('TX00','TX01'):
                if not find('textures',d[a][:-1].decode()): say('texture missing:',d[a][:-1].decode())
        for a in('MOD2','MOD3','MOD4') if t in('ARMO','ARMA') else ():
            if a not in d: continue
            p=d[a][:-1].decode('latin1'); sh=shapes(p); sw=d.get('MO'+a[3]+'S')
            if p.lower().startswith('actors\\'): continue                 # the body itself
            if sh is None: say('model missing:',p); continue
            for _ in range(struct.unpack_from('<I',sw)[0] if sw else 0):
                q=4 if _==0 else q; l,=struct.unpack_from('<I',sw,q); nm=sw[q+4:q+4+l].decode('latin1'); fid,ix=struct.unpack_from('<II',sw,q+4+l); q+=12+l
                if fid>>24==me and fid not in ids: say('color not in the plugin:',nm,hex(fid))
                if ix>=len(sh) or sh[ix].lower()!=nm.lower(): say('color for a part that does not exist:',p,nm,ix,sh)
        for a,v in s:
            if a=='MODL' and v[3]==me and struct.unpack('<I',v)[0] not in ids: say('unknown piece in',hex(k))
    return bad
