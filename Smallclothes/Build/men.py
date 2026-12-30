# El Men's Underwear is an old-game mod: this turns its model into a Special Edition one.
# The game's own male body says which triangles belong to the calves and forearms.
import struct
import numpy as np
u=struct.unpack_from
def load(p):
    b=open(p,'rb').read(); i=b.index(b'\n')+1; h0=b[:i+4+1+4]; i+=9; nb,bs=u('<II',b,i); i+=8; j=i
    for _ in range(3): i+=1+b[i]
    exp=b[j:i]; nt=u('<H',b,i)[0]; i+=2; T=[]
    for _ in range(nt): n=u('<I',b,i)[0]; T.append(b[i+4:i+4+n].decode()); i+=4+n
    idx=u('<%dH'%nb,b,i); i+=2*nb; sz=u('<%dI'%nb,b,i); i+=4*nb; ns,mx=u('<II',b,i); i+=8; S=[]
    for _ in range(ns): n=u('<I',b,i)[0]; S.append(b[i+4:i+4+n]); i+=4+n
    ng=u('<I',b,i)[0]; i+=4; assert ng==0; B=[]
    for k in range(nb): B.append([T[idx[k]],b[i:i+sz[k]]]); i+=sz[k]
    return h0,bs,exp,S,mx,B,b[i:]
def refparts(p):
    h,bs,e,S,mx,B,f=load(p); k=[i for i,x in enumerate(B) if x[0]=='BSTriShape'][1]; d=B[k+3][1]; n,ds,vs=u('<III',d); V=np.array([u('<3f',d,20+q*vs) for q in range(ds//vs)]); t=np.array(u('<3f',B[k][1],16)); o=20+ds; out=[]
    for _ in range(n):
        nv,nt,nbn,ns,nw=u('<5H',d,o); o+=10+2*nbn+1+2*nv+1+4*nv*nw+2*ns+1+6*nt+1+nv*nw+2+8; out.append(np.array(u('<%dH'%(3*nt),d,o)).reshape(-1,3)); o+=6*nt
    return V+t,out
def geo(d):
    i=4; nv,_,_,hv=u('<HBBB',d,i); i+=5; g={}; r=lambda n,c:(np.frombuffer(d,'<f4',n*c,i).reshape(n,c))
    g['v']=r(nv,3); i+=12*nv; fl,crc=u('<HI',d,i); i+=6; hn=d[i]; i+=1
    if hn:
        g['n']=r(nv,3); i+=12*nv
        if fl&0xF000: g['t']=r(nv,3); i+=12*nv; g['b']=r(nv,3); i+=12*nv
    g['s']=d[i:i+16]; i+=16; hc=d[i]; i+=1; C=r(nv,4) if hc else np.ones((nv,4)); g['c']=float(np.abs(C-1).max()); i+=16*nv*hc
    if fl&1: g['uv']=r(nv,2); i+=8*nv
    i+=2+4; nt,_,ht=u('<HIB',d,i); i+=7; g['f']=np.array(u('<%dH'%(3*nt),d,i)).reshape(-1,3); i+=6*nt; mg=u('<H',d,i)[0]; i+=2
    for _ in range(mg): i+=2+2*u('<H',d,i)[0]
    assert i==len(d),(i,len(d)); return g
def weights(d,nv):
    i=52; nb,hw=u('<IB',d,i); i+=5; W=[[] for _ in range(nv)]
    for b in range(nb):
        i+=52+16; n=u('<H',d,i)[0]; i+=2
        for _ in range(n): v,w=u('<Hf',d,i); i+=6; W[v].append((w,b))
    assert i==len(d); I=np.zeros((nv,4),int); X=np.zeros((nv,4))
    for v,l in enumerate(W):
        l=sorted(l,reverse=True)[:4]; s=sum(w for w,_ in l); assert s>0
        for k,(w,b) in enumerate(l): I[v,k]=b; X[v,k]=w/s
    return nb,I,X
def convert(source,game_body):
    h0,bs,exp,S,mx,B,foot=load(source); assert bs==83; S=[b'Trousers' if x==b'Trousers.001' else x for x in S]; drop=[]; RV,RP=refparts(game_body); rep=[]
    for k,(t,d) in enumerate(B):
        if t!='NiTriShape': continue
        data,skin=u('<ii',d,72); shader,alpha=u('<ii',d,89); g=geo(B[data][1]); drop.append(data); nv=len(g['v']); sk=B[skin][1]; sd,sp,root,nb=u('<iiiI',sk); n2,I,X=weights(B[sd][1],nv); assert n2==nb
        msn=bool(u('<I',B[shader][1],20 if False else 4+4+4*u('<I',B[shader][1],8)[0]+4+4)[0]&0x1000)
        assert g['c']<.02 and 'uv' in g,g['c']
        if msn: desc,vs=0x4300050000408,32
        else: desc,vs=0x5b0007065040a,40; assert 't' in g
        q=lambda a:np.clip(np.rint((a+1)*127.5),0,255).astype('u1')
        V=bytearray()
        for v in range(nv):
            V+=struct.pack('<3f',*g['v'][v])+struct.pack('<f',0 if msn else g['b'][v][0])+struct.pack('<2e',*g['uv'][v])
            if not msn: V+=bytes(q(g['n'][v]))+bytes(q(g['b'][v][1:2]))+bytes(q(g['t'][v]))+bytes(q(g['b'][v][2:3]))
            V+=struct.pack('<4e',*X[v])+bytes(int(x) for x in I[v])
        assert len(V)==nv*vs
        F=g['f']; parts=[(0x101,32,F)]
        if msn:
            P=g['v']+np.array(u('<3f',d,16)); near=[]
            D=((P[:,None]-RV[None])**2).sum(2); m=D.argmin(1); ok=D.min(1)<.0025; calf={frozenset(x) for x in RP[1].tolist()}; fore={frozenset(x) for x in RP[2].tolist()}
            lab=np.zeros(len(F),int); cs={x for y in calf for x in y}; fs={x for y in fore for x in y}
            for i,f in enumerate(F):
                if ok[f].all():
                    r=[int(m[x]) for x in f]
                    if all(x in cs for x in r): lab[i]=1
                    elif all(x in fs for x in r): lab[i]=2
            rep.append(('body verts matching the game body',int(ok.sum()),nv,'tris',[int((lab==z).sum()) for z in(0,1,2)],'ref',[len(x) for x in RP])); parts=[(0x101,32,F[lab==0]),(0x101,38,F[lab==1]),(1,34,F[lab==2])]; parts=[x for x in parts if len(x[2])]
        Z=struct.pack('<IIIQ',len(parts),len(V),vs,desc)+bytes(V)
        for _,_,f in parts:
            vm=np.unique(f); inv={int(a):b for b,a in enumerate(vm)}; Z+=struct.pack('<5H',len(vm),len(f),nb,0,4)+struct.pack('<%dH'%nb,*range(nb))+b'\1'+vm.astype('<u2').tobytes()+b'\1'+X[vm].astype('<f4').tobytes()+b'\1'+np.array([inv[int(x)] for x in f.ravel()],'<u2').tobytes()+b'\1'+I[vm].astype('u1').tobytes()+b'\0\0'+struct.pack('<Q',desc)+f.astype('<u2').tobytes()
        B[sp][1]=Z; B[skin][1]=sk[:16+4*nb]+struct.pack('<I',len(parts))+b''.join(struct.pack('<HH',a,s) for a,s,_ in parts)
        B[k]=['BSTriShape',d[:72]+g['s']+struct.pack('<iii',skin,shader,alpha)+struct.pack('<QHHII',desc,0,0,0,0)]; assert len(B[k][1])==120
        rep.append((S[u('<i',d)[0]].decode(),'verts',nv,'tris',len(F),'msn',msn,'bones',nb))
    keep=[k for k in range(len(B)) if k not in drop]; M={a:b for b,a in enumerate(keep)}; M[-1]=-1
    def rm(d,o,n=1):
        d=bytearray(d)
        for z in range(n): struct.pack_into('<i',d,o+4*z,M[u('<i',d,o+4*z)[0]])
        return bytes(d)
    N=[]
    for k in keep:
        t,d=B[k]
        if t in('NiNode','BSTriShape'):
            e=u('<I',d,4)[0]; d=rm(d,8,e+1); assert e==0; d=rm(d,68)
            if t=='NiNode': c=u('<I',d,72)[0]; d=rm(d,76,c); f=u('<I',d,76+4*c)[0]; d=rm(d,80+4*c,f); assert 80+4*c+4*f==len(d)
            else: d=rm(d,88,3)
        elif t=='BSDismemberSkinInstance': d=rm(d,0,3); d=rm(d,16,u('<I',d,12)[0])
        elif t=='BSLightingShaderProperty': assert u('<I',d,8)[0]==0; d=rm(d,12); d=rm(d,40)
        else: assert t in('NiSkinData','NiSkinPartition','BSShaderTextureSet'),t
        N.append((t,d))
    T=list(dict.fromkeys(t for t,_ in N)); s=lambda x:struct.pack('<I',len(x))+x
    out=h0+struct.pack('<II',len(N),100)+exp+struct.pack('<H',len(T))+b''.join(s(t.encode()) for t in T)+struct.pack('<%dH'%len(N),*[T.index(t) for t,_ in N])+struct.pack('<%dI'%len(N),*[len(d) for _,d in N])+struct.pack('<II',len(S),max(map(len,S)))+b''.join(map(s,S))+struct.pack('<I',0)+b''.join(d for _,d in N)+rmfoot(foot,M)
    return out,rep
def rmfoot(f,M): n=u('<I',f)[0]; return struct.pack('<I',n)+b''.join(struct.pack('<i',M[x]) for x in u('<%di'%n,f,4))
