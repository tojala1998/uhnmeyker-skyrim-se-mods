# Inventory pictures: lays a worn model flat, and joins a top and a bottom into one picture.
# An existing ground model gives the outer node and the collision.
import struct
import numpy as np
from nif import parse,write

def skinned(p,only=None):                       # shapes of a worn mesh, in order: name, vertices (N x 40 bytes), triangles, shader, textures, alpha
    *_,B,S,_f=parse(p); out=[]
    for t,d in B:
        if t!='BSTriShape': continue
        nm,ne=struct.unpack_from('<II',d)
        if only and S[nm]!=only: continue
        q=8+4*ne+4+56+4+16; sk,sh,al=struct.unpack_from('<3i',d,q); sp=B[struct.unpack_from('<i',B[sk][1],4)[0]][1]
        npt,ds,vs=struct.unpack_from('<III',sp); assert npt==1 and vs==40; V=np.frombuffer(sp,np.uint8,ds,20).reshape(-1,vs).copy(); i=20+ds
        nv,ntr,nb,nst,nw=struct.unpack_from('<5H',sp,i); i+=10+2*nb; hv=sp[i]; i+=1+(2*nv if hv else 0); hw=sp[i]; i+=1+(4*nv*nw if hw else 0); i+=2*nst; hf=sp[i]; i+=1; assert nst==0
        i+=6*ntr if hf else 0; hb=sp[i]; i+=1+(nv*nw if hb else 0); i+=2+8; tri=np.frombuffer(sp,'<u2',3*ntr,i).reshape(-1,3); i+=6*ntr; assert i==len(sp),(i,len(sp)); assert tri.max()<len(V) and nv==len(V)
        shd=B[sh][1]; ts=struct.unpack_from('<i',shd,40)[0]; out.append((S[nm],V,tri,shd,B[ts][1],B[al][1] if al>=0 else None))
    return out
def gverts(p):
    *_,B,S,_f=parse(p); d=next(d for t,d in B if t=='BSTriShape'); ne,=struct.unpack_from('<I',d,4); q=8+4*ne+4+56+4+16+12; vd,nt,nv,ds=struct.unpack_from('<QHHI',d,q); V=np.frombuffer(d,np.uint8,nv*28,q+16).reshape(-1,28); return V
xyz=lambda V:V[:,:12].copy().view('<f4').reshape(-1,3).astype(float)
FLAT=0.4   # lies on the ground like the original ground models, front side up
LAY=np.array([[1,0,0],[0,0,1],[0,-1,0]],float)
def build(worn,tmpl,R,out,only=None):
    head0,ver,uv,bs,exp,B,S,foot=parse(tmpl); k=next(i for i,(t,_) in enumerate(B) if t=='BSTriShape'); base=[list(x) for x in B[:k]]; st=B[k][1]; S=list(S); sh=skinned(worn,only)
    P=[xyz(v)@R for _,v,*_ in sh]; al=np.vstack(P); tv=xyz(gverts(tmpl)); mid=lambda x:(x.min(0)+x.max(0))/2; off=mid(tv)-mid(al*[1,1,FLAT]); off[2]=tv[:,2].min()-al[:,2].min()*FLAT; nodes=[]; new=[]
    for (nm,V,tri,shd,tex,alp),p in zip(sh,P):
        p=p*[1,1,FLAT]+off; W=V[:,:28].copy(); W[:,:12]=p.astype('<f4').view(np.uint8).reshape(-1,12)
        n=W[:,20:23]/255*2-1; t=W[:,24:27]/255*2-1; bt=np.stack([V[:,12:16].copy().view('<f4')[:,0],W[:,23]/255*2-1,W[:,27]/255*2-1],1); n,t,bt=n@R,t@R,bt@R
        by=lambda x:np.clip(np.round((x+1)/2*255),0,255).astype(np.uint8); W[:,20:23]=by(n); W[:,24:27]=by(t); W[:,12:16]=bt[:,0].astype('<f4').view(np.uint8).reshape(-1,4); W[:,23]=by(bt[:,1]); W[:,27]=by(bt[:,2])
        if nm not in S: S.append(nm)
        c=mid(p); r=np.linalg.norm(p-c,axis=1).max(); me=k+len(new); nodes.append(me)
        s=bytearray(shd); fl,=struct.unpack_from('<I',s,16); struct.pack_into('<I',s,16,fl&~2); struct.pack_into('<i',s,40,me+2); assert struct.unpack_from('<iIi',s,4)==(-1,0,-1)
        ne,=struct.unpack_from('<I',st,4); mid_=st[8+4*ne:8+4*ne+4+56+4]; vd=0x1b00000650407; assert struct.unpack_from('<Q',st,8+4*ne+4+56+4+16+12)[0]==vd
        d=struct.pack('<II',S.index(nm),0)+mid_+struct.pack('<4f',*c,r)+struct.pack('<3i',-1,me+1,me+3 if alp else -1)+struct.pack('<QHHI',vd,len(tri),len(W),len(W)*28+len(tri)*6)+W.tobytes()+tri.astype('<u2').tobytes()+struct.pack('<I',0)
        new+=[['BSTriShape',d],['BSLightingShaderProperty',bytes(s)],['BSShaderTextureSet',tex]]+([['NiAlphaProperty',alp]] if alp else [])
    r=base[0][1]; ne,=struct.unpack_from('<I',r,4); q=8+4*ne+4+56+4; nc,=struct.unpack_from('<I',r,q); kids=struct.unpack_from('<%di'%nc,r,q+4); assert [x for x in kids if x>=0]==[k],kids
    base[0][1]=r[:q]+struct.pack('<I',len(nodes))+struct.pack('<%di'%len(nodes),*nodes)+r[q+4+4*nc:]
    write(out,(head0,ver,uv,bs,exp),base+new,S,foot); return P,off,sh

def verts(d):
    ne,=struct.unpack_from('<I',d,4); q=8+4*ne+4+56+4+16+12; vd,nt,nv,ds=struct.unpack_from('<QHHI',d,q); st=(vd&15)*4; return np.frombuffer(d,np.uint8,nv*st,q+16).reshape(nv,st)[:,:12].copy().view('<f4').astype(float)
def shapes(B): return [i for i,(t,_) in enumerate(B) if t=='BSTriShape']
def join(top,bottom,out,gap=2.0):
    *h,B,S,foot=parse(top); *_,B2,S2,_f=parse(bottom); B=[list(x) for x in B]; S=list(S); n=len(shapes(B))
    a=np.vstack([verts(B[i][1]) for i in shapes(B)]); b=np.vstack([verts(B2[i][1]) for i in shapes(B2)]); mid=lambda v:(v.min(0)+v.max(0))/2
    off=np.array([mid(a)[0]-mid(b)[0],a[:,1].max()+gap-b[:,1].min(),a[:,2].min()-b[:,2].min()]); add=[]
    # the whole picture stays centred where the top alone was, so it sits right in the menu
    shift=np.array([0,-(gap+np.ptp(b[:,1]))/2,0]); off=off+shift
    def moved(d,o,name=None,refs=None):
        nm,ne=struct.unpack_from('<II',d); p=8+4*ne+4+4; t=np.array(struct.unpack_from('<3f',d,p)); assert np.allclose(struct.unpack_from('<9f',d,p+12),np.eye(3).ravel()) and abs(struct.unpack_from('<f',d,p+48)[0]-1)<1e-6
        x=struct.pack('<II',nm if name is None else name,ne if refs is None else 0)+(d[8:8+4*ne] if refs is None else b'')+d[8+4*ne:]; x=bytearray(x); e=0 if refs else 4*ne
        # the game ignores a shape's own position in item pictures, so the points themselves are moved, and the shape's centre with them
        c=8+e+4+56+4; struct.pack_into('<3f',x,c,*(np.array(struct.unpack_from('<3f',x,c))+o)); w=c+16+12; vd,nt,nv,ds=struct.unpack_from('<QHHI',x,w); st=(vd&15)*4
        V=np.frombuffer(bytes(x[w+16:w+16+nv*st]),np.uint8).reshape(nv,st).copy(); V[:,:12]=(V[:,:12].copy().view('<f4')+o).astype('<f4').view(np.uint8).reshape(-1,12); x[w+16:w+16+nv*st]=V.tobytes(); x=bytes(x)
        if refs: x=bytearray(x); struct.pack_into('<3i',x,8+4+56+4+16,*refs); x=bytes(x)
        return x
    for i in shapes(B): B[i][1]=moved(B[i][1],shift)
    for i in shapes(B2):
        d=B2[i][1]; nm,ne=struct.unpack_from('<II',d); sk,sh,al=struct.unpack_from('<3i',d,8+4*ne+4+56+4+16); assert sk==-1 and B2[sh][0]=='BSLightingShaderProperty'
        me=len(B)+len(add); s=bytearray(B2[sh][1]); assert struct.unpack_from('<Ii',s,8)==(0,-1); struct.pack_into('<i',s,4,-1); ts,=struct.unpack_from('<i',s,40); assert B2[ts][0]=='BSShaderTextureSet'; struct.pack_into('<i',s,40,me+2)
        if S2[nm] not in S: S.append(S2[nm])
        new=[['BSTriShape',moved(d,off,S.index(S2[nm]),(-1,me+1,me+3 if al>=0 else -1))],['BSLightingShaderProperty',bytes(s)],['BSShaderTextureSet',B2[ts][1]]]
        if al>=0: x=B2[al][1]; assert struct.unpack_from('<Ii',x,4)==(0,-1); new.append(['NiAlphaProperty',struct.pack('<i',-1)+x[4:]])
        B[0][1]=addkid(B[0][1],me); add+=new
    write(out,h,B+add,S,foot); return n
def addkid(r,k):
    ne,=struct.unpack_from('<I',r,4); q=8+4*ne+4+56+4; nc,=struct.unpack_from('<I',r,q); return r[:q]+struct.pack('<I',nc+1)+r[q+4:q+4+4*nc]+struct.pack('<i',k)+r[q+4+4*nc:]
