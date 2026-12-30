# Reads and writes model files (.nif, for the old and the new game) and BodySlide slider data (.osd)
import os,struct
import numpy as np

def info(p):
    b=open(p,'rb').read(); i=b.index(b'\n')+1; ver,=struct.unpack_from('<I',b,i); i+=5; uv,n,bs=struct.unpack_from('<III',b,i); i+=12
    for _ in range(3): i+=1+b[i]
    if bs>=130: i+=1+b[i]
    nt,=struct.unpack_from('<H',b,i); i+=2; T=[]
    for _ in range(nt): l,=struct.unpack_from('<I',b,i); T.append(b[i+4:i+4+l].decode()); i+=4+l
    ix=struct.unpack_from('<%dH'%n,b,i); i+=2*n; sz=struct.unpack_from('<%dI'%n,b,i); i+=4*n
    ns,_=struct.unpack_from('<II',b,i); i+=8; S=[]
    for _ in range(ns): l,=struct.unpack_from('<I',b,i); S.append(b[i+4:i+4+l].decode('latin1')); i+=4+l
    ng,=struct.unpack_from('<I',b,i); i+=4+4*ng; B=[]
    for k in range(n): B.append((T[ix[k]&0x7fff],i,sz[k])); i+=sz[k]
    return b,bs,B,S

# shapes of an old-game model
def le(p):
    b,bs,B,S=info(p); out={}
    for k,(t,o,s) in enumerate(B):
        if t!='NiTriShape': continue
        nm,ne=struct.unpack_from('<iI',b,o); i=o+8+4*ne+4; fl,=struct.unpack_from('<I',b,i); i+=4
        tr=np.frombuffer(b,'<f4',3,i); rot=np.frombuffer(b,'<f4',9,i+12).reshape(3,3); sc,=struct.unpack_from('<f',b,i+48); i+=52+4; data,skin=struct.unpack_from('<ii',b,i)
        d=B[data][1]; n,=struct.unpack_from('<H',b,d+4); j=d+8; assert b[j]; j+=1; V=np.frombuffer(b,'<f4',3*n,j).reshape(-1,3); off=j; j+=12*n; vf,=struct.unpack_from('<H',b,j); j+=6; hn=b[j]; j+=1; N=np.frombuffer(b,'<f4',3*n,j).reshape(-1,3) if hn else None; noff=j; j+=12*n*hn
        if vf&0x1000 and hn: j+=24*n
        j+=16; hc=b[j]; j+=1+(16*n if hc else 0); UV=np.frombuffer(b,'<f4',2*n,j).reshape(-1,2) if vf&1 else None; j+=8*n*(vf&1); j+=6; nt,=struct.unpack_from('<H',b,j); j+=6; assert b[j]; j+=1; T=np.frombuffer(b,'<u2',3*nt,j).reshape(-1,3)
        out[S[nm]]=dict(V=V,N=N,T=T,UV=UV,tr=tr,rot=rot,sc=sc,off=off,noff=noff,hc=hc,vf=vf,k=k,data=data,skin=skin)
    return out

# shapes of a Special Edition model
def se(p):
    b,bs,B,S=info(p); out={}
    for k,(t,o,s) in enumerate(B):
        if t not in('BSTriShape','BSDynamicTriShape','BSSubIndexTriShape'): continue
        nm,ne=struct.unpack_from('<iI',b,o); i=o+8+4*ne+4+4; tr=np.frombuffer(b,'<f4',3,i); rot=np.frombuffer(b,'<f4',9,i+12).reshape(3,3); sc,=struct.unpack_from('<f',b,i+48); i+=52+4+16; skin,sh,al=struct.unpack_from('<iii',b,i); i+=12
        desc,=struct.unpack_from('<Q',b,i); nt,nv,ds=struct.unpack_from('<HHI',b,i+8); j=i+16; vs=(desc&15)*4; full=True; T=None
        if ds: T=np.frombuffer(b,'<u2',3*nt,j+nv*vs).reshape(-1,3); src=j
        elif skin>=0:
            sk=B[skin][1]; part=struct.unpack_from('<iii',b,sk)[1]; q=B[part][1]; npart,ds,vs2=struct.unpack_from('<III',b,q); assert vs2==vs; src=q+20; e=src+ds; nv=ds//vs; Tl=[]
            for _ in range(npart):
                a,ntr,nb,nst,w=struct.unpack_from('<5H',b,e); e+=10+2*nb; f=b[e]; e+=1; e+=2*a if f else 0; f=b[e]; e+=1; e+=4*w*a if f else 0
                L=struct.unpack_from('<%dH'%nst,b,e); e+=2*nst; f=b[e]; e+=1
                if f: assert nst==0; e+=6*ntr
                f=b[e]; e+=1; e+=w*a if f else 0; e+=2; e+=8; Tl.append(np.frombuffer(b,'<u2',3*ntr,e).reshape(-1,3)); e+=6*ntr
            T=np.concatenate(Tl)
        R=np.frombuffer(b,np.uint8,nv*vs,src).reshape(nv,vs); g=lambda o,c,dt: R[:,o:o+c].copy().view(dt)
        fl=desc>>44; V=g(0,12,'<f4'); uo=((desc>>8)&15)*4; no=((desc>>16)&15)*4; so=((desc>>28)&15)*4; co=((desc>>24)&15)*4
        out[S[nm]]=dict(V=V,T=T,tr=tr,rot=rot,sc=sc,UV=g(uo,4,'<f2') if fl&2 else None,N=(g(no,4,'u1')[:,:3]/127.5-1) if fl&8 else None,W=g(so,8,'<f2') if fl&0x40 else None,BI=g(so+8,4,'u1') if fl&0x40 else None,skin=skin,k=k,fl=fl,vs=vs,desc=desc,color=g(co,4,'u1') if fl&0x20 else None)
    return out

# slider data
def osd(p):
    b=open(p,'rb').read(); v,c=struct.unpack_from('<II',b,4); i=12; D={}
    for _ in range(c):
        l=b[i]; n=b[i+1:i+1+l].decode(); i+=1+l; m,=struct.unpack_from('<H',b,i); i+=2; a=np.frombuffer(b,np.dtype([('i','<u2'),('d','<f4',3)]),m,i); i+=14*m; D[n]=a
    assert i==len(b); return D
def wosd(p,D):
    o=b'\0DSO'+struct.pack('<II',1,len(D))
    for n,(ix,d) in D.items():
        a=np.zeros(len(ix),np.dtype([('i','<u2'),('d','<f4',3)])); a['i']=ix; a['d']=d; o+=bytes([len(n)])+n.encode()+struct.pack('<H',len(ix))+a.tobytes()
    open(p,'wb').write(o)

# whole files, block by block
def parse(p):
    b=open(p,'rb').read(); i=b.index(b'\n')+1; head0=b[:i]; ver=b[i:i+5]; i+=5; uv,n,bs=struct.unpack_from('<III',b,i); i+=12; e0=i
    for _ in range(3): i+=1+b[i]
    if bs>=130: i+=1+b[i]
    exp=b[e0:i]; nt,=struct.unpack_from('<H',b,i); i+=2; T=[]
    for _ in range(nt): l,=struct.unpack_from('<I',b,i); T.append(b[i+4:i+4+l].decode()); i+=4+l
    ix=struct.unpack_from('<%dH'%n,b,i); i+=2*n; sz=struct.unpack_from('<%dI'%n,b,i); i+=4*n
    ns,_=struct.unpack_from('<II',b,i); i+=8; S=[]
    for _ in range(ns): l,=struct.unpack_from('<I',b,i); S.append(b[i+4:i+4+l].decode('latin1')); i+=4+l
    ng,=struct.unpack_from('<I',b,i); assert ng==0; i+=4; B=[]
    for k in range(n): B.append([T[ix[k]&0x7fff],bytes(b[i:i+sz[k]])]); i+=sz[k]
    return head0,ver,uv,bs,exp,B,S,b[i:]
def write(p,h,B,S,foot):
    head0,ver,uv,bs,exp=h; T=list(dict.fromkeys(t for t,_ in B)); o=head0+ver+struct.pack('<III',uv,len(B),bs)+exp+struct.pack('<H',len(T))
    for t in T: o+=struct.pack('<I',len(t))+t.encode()
    o+=struct.pack('<%dH'%len(B),*[T.index(t) for t,_ in B])+struct.pack('<%dI'%len(B),*[len(d) for _,d in B])+struct.pack('<II',len(S),max(map(len,S)))
    for s in S: o+=struct.pack('<I',len(s))+s.encode('latin1')
    o+=struct.pack('<I',0)+b''.join(d for _,d in B)+foot; os.makedirs(os.path.dirname(p),exist_ok=True); open(p,'wb').write(o)
