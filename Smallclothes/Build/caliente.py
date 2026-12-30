# Caliente Undies are part of the old game's CBBE body. This lifts them off that body, fits them to the 3BA body and writes them
# as BodySlide projects, with the 3BA sliders and the 3BA body's bone weights carried over.
import glob,os,struct,xml.etree.ElementTree as ET
import numpy as np
from nif import info,le,wosd
from geometry import vn,wl,knn
def subdiv(V,UV,T):
    e={}; V=list(V); UV=list(UV); N=[]
    def m(a,b):
        k=(min(a,b),max(a,b))
        if k not in e: e[k]=len(V); V.append((V[a]+V[b])/2); UV.append((UV[a]+UV[b])/2)
        return e[k]
    for a,b,c in T: x,y,z=m(a,b),m(b,c),m(c,a); N+=[(a,x,z),(x,b,y),(z,y,c),(x,y,z)]
    return np.array(V),np.array(UV),np.array(N)

def make(source,bodyslide,body):
    """source: the unpacked "Caliente's Beautiful Bodies Edition" download"""
    V0=body.V0; BT=body.T; sl=body.sliders; D=body.D; bw=wl(V0); slim=source+'04 Underwear Slim/%s/meshes/actors/character/character assets/femalebody_1.nif'
    a=le(slim%'00 Caliente Underwear'); a2=le(slim%'01 Caliente Underwear 2'); van=le(glob.glob(source+'06 Underwear Vanilla/00*/meshes/**/femalebody_1.nif',recursive=True)[0])['HeartClasp']
    src={n:a[n] for n in('BBEBra','BBEBraStraps','LeafClasp','BBEUndies')}; src['BBEUndies2']=a2['BBEUndies2']
    ri=np.where((V0[:,2]>58)&(V0[:,2]<116)&(abs(V0[:,0])<15))[0]; BN=vn(V0,BT,bw)
    b,bs,B,S=info(body.nif); so=B[body.skin][1]; sd,pt,rt,nb=struct.unpack_from('<iiiI',b,so); refs=struct.unpack_from('<%di'%nb,b,so+16)      # bone weights, from NiSkinData
    i=B[sd][1]+57; WT=np.zeros((len(V0),nb),np.float32); bx=[]
    for k in range(nb):
        bx.append(b[i:i+68]); n,=struct.unpack_from('<H',b,i+68); r=np.frombuffer(b,np.dtype([('i','<u2'),('w','<f4')]),n,i+70); WT[r['i'],k]=r['w']; i+=70+6*n
    bn=[S[struct.unpack_from('<i',b,B[r][1])[0]] for r in refs]
    SK=b[B[sd][1]:B[sd][1]+52]
    def field(P0,k=8):
        I,E=knn(P0,V0[ri],k); w=1/(E+.05)**2; w/=w.sum(1,keepdims=True); return ri[I],w
    def clear(G,T,V,N,want,it=25,R=.7):
        G=G.copy(); weld=wl(G); nw=weld.max()+1; K,KE=knn(G,G,min(24,len(G)-1)); kw=np.exp(-(KE/R)**2)
        ref=vn(G,T,weld)
        for q in range(it):
            I,E=knn(G,V[ri],6); bi=ri[I]; w=1/(E+.03); w/=w.sum(1,keepdims=True); pn=(N[bi]*w[:,:,None]).sum(1); pn/=np.maximum(np.linalg.norm(pn,axis=1,keepdims=True),1e-9); pp=(V[bi]*w[:,:,None]).sum(1); sd=((G-pp)*pn).sum(1); push=np.clip(want-sd,0,1.5)
            ce=G[T].mean(1); fn=np.cross(G[T[:,1]]-G[T[:,0]],G[T[:,2]]-G[T[:,0]]); fn/=np.maximum(np.linalg.norm(fn,axis=1,keepdims=True),1e-9)
            J,F=knn(ce,V[ri],6); bv=V[ri[J]]; bnn=N[ri[J]]; over=((bv-ce[:,None])*fn[:,None]).sum(2); agree=(bnn*fn[:,None]).sum(2)>.4
            lat=np.linalg.norm(bv-ce[:,None]-over[:,:,None]*fn[:,None],axis=2); rad=np.linalg.norm(G[T]-ce[:,None],axis=2).max(1); need=np.where(agree&(lat<rad[:,None]*.7)&(over>-want*.5)&(over<1.2),over+want*.5,0).max(1)
            for k in range(3): np.maximum.at(push,T[:,k],need)
            raw=push.max(); push=np.maximum(push,(push[K]*kw).max(1)); m=np.zeros(nw); np.maximum.at(m,weld,push); push=m[weld]
            if raw<.012: break
            d=pn[K]*kw[:,:,None]; d=d.sum(1); m=np.zeros((nw,3)); np.add.at(m,weld,d); d=m[weld]; d/=np.maximum(np.linalg.norm(d,axis=1,keepdims=True),1e-9)
            G+=d*np.minimum(push,.35)[:,None]*.85
        return G,q,float(raw)
    fitted={}
    for n,s in src.items():
        G=s['V'].astype(float); T=s['T'].astype(int); UV=s['UV'].astype(float)
        if n in('BBEBra','BBEUndies','BBEUndies2'): G,UV,T=subdiv(G,UV,T)
        fitted[n]=(clear(G,T,V0,BN,.0 if n=='LeafClasp' else .09)[0],UV,T)
    nodes={}      # bone name -> its placement (52 bytes)
    for k,(t,o,s) in enumerate(B):
        if t=='NiNode': nm,ne=struct.unpack_from('<iI',b,o); nodes[S[nm]]=b[o+16+4*ne:o+16+4*ne+52]
    get=lambda n:fitted[n]
    def heart():
        L=get('LeafClasp')[0]; H=van['V'].astype(float).copy(); H+=[L[:,0].mean()-H[:,0].mean(),L[:,1].min()-H[:,1].min(),L[:,2].mean()-H[:,2].mean()]; return H,van['UV'].astype(float),van['T'].astype(int)
    def tang(V,UV,T,N):
        e1=V[T[:,1]]-V[T[:,0]]; e2=V[T[:,2]]-V[T[:,0]]; d1=UV[T[:,1]]-UV[T[:,0]]; d2=UV[T[:,2]]-UV[T[:,0]]; r=np.where(d1[:,0]*d2[:,1]-d2[:,0]*d1[:,1]>=0,1.,-1.)[:,None]
        t=(e1*d2[:,1:]-e2*d1[:,1:])*r; q=(e2*d1[:,:1]-e1*d2[:,:1])*r; nz=lambda x:x/np.maximum(np.linalg.norm(x,axis=1,keepdims=True),1e-9); o=[]
        for f in(t,q):
            f=nz(f); a=np.zeros_like(V)
            for k in range(3): np.add.at(a,T[:,k],f)
            o.append(nz(a-N*(a*N).sum(1,keepdims=True)))
        return o     # tangent, bitangent
    def write(path,shapes):
        strs=[]; st=lambda s:strs.index(s) if s in strs else (strs.append(s) or len(strs)-1)
        pre=[]; used=[]
        for nm,(V,UV,T),slot,tex,kind in shapes:
            I,w=field(V); w2=np.zeros((len(V),nb)); 
            for k in range(I.shape[1]): w2+=WT[I[:,k]]*w[:,k:k+1]
            if kind=='clasp': w2[:]=w2.mean(0)
            o=np.argsort(-w2,1)[:,:4]; v=np.take_along_axis(w2,o,1); v[v<.004]=0; v/=v.sum(1,keepdims=True); bs_=sorted(set(o[v>0])); pre.append((o,v,bs_)); used+=[x for x in bs_ if x not in used]
        blocks=[]; add=lambda t,d:blocks.append((t,d)) or len(blocks)-1
        root=add('NiNode',b''); bid={x:add('NiNode',struct.pack('<iIiI',st(bn[x]),0,-1,0x8000e)+nodes[bn[x]]+struct.pack('<iII',-1,0,0)) for x in used}; sid=[]
        for (nm,(V,UV,T),slot,tex,kind),(o,v,bs_) in zip(shapes,pre):
            n=len(V); N=vn(V,T,wl(V)); tn,bt=tang(V,UV,T,N); q=lambda x:np.clip(np.round((x+1)*127.5),0,255).astype(np.uint8); loc=np.zeros(nb,int); loc[bs_]=range(len(bs_)); li=np.where(v>0,loc[o],0)
            dt=np.dtype([('p','<f4',3),('bx','<f4'),('uv','<f2',2),('n','u1',4),('t','u1',4),('w','<f2',4),('i','u1',4)]); assert dt.itemsize==40
            R=np.zeros(n,dt); R['p']=V; R['bx']=bt[:,0]; R['uv']=UV; R['n']=np.c_[q(N),q(bt[:,1])]; R['t']=np.c_[q(tn),q(bt[:,2])]; R['w']=v; R['i']=li; desc=0x5b0007065040a
            base=len(blocks); c=(V.max(0)+V.min(0))/2; rad=np.linalg.norm(V-c,axis=1).max(); tr=T.astype('<u2').tobytes()
            sh=struct.pack('<iIiI',st(nm),0,-1,14)+struct.pack('<3f9ff',0,0,0,1,0,0,0,1,0,0,0,1,1)+struct.pack('<i4f3iQHHII',-1,*c,rad,base+1,base+4,base+6,desc,len(T),n,0,0)
            assert len(sh)==120,len(sh)
            sid.append(add('BSTriShape',sh)); add('BSDismemberSkinInstance',struct.pack('<iiiI',base+2,base+3,root,len(bs_))+struct.pack('<%di'%len(bs_),*[bid[x] for x in bs_])+struct.pack('<IHH',1,257,slot))
            d=SK+struct.pack('<IB',len(bs_),1)
            for k,x in enumerate(bs_):
                m=(li==k)&(v>0); vi=np.where(m.any(1))[0]; a=np.zeros(len(vi),np.dtype([('i','<u2'),('w','<f4')])); a['i']=vi; a['w']=(v*m).sum(1)[vi]; d+=bx[x]+struct.pack('<H',len(vi))+a.tobytes()
            add('NiSkinData',d)
            p=struct.pack('<III',1,40*n,40)+struct.pack('<Q',desc)+R.tobytes()+struct.pack('<5H',n,len(T),len(bs_),0,4)+struct.pack('<%dH'%len(bs_),*range(len(bs_)))+b'\1'+np.arange(n,dtype='<u2').tobytes()+b'\1'+v.astype('<f4').tobytes()+b'\1'+tr+b'\1'+li.astype(np.uint8).tobytes()+struct.pack('<HQ',0,desc)[:2]+struct.pack('<Q',desc)+tr
            # trailing: LOD level u8 + global VB u8, vertex desc, triangle copy
            add('NiSkinPartition',p)
            env=kind=='clasp'
            add('BSLightingShaderProperty',struct.pack('<IiIiII',1 if env else 0,-1,0,-1,0x8240038b if env else 0x82400303,0x8011)+struct.pack('<4f',0,0,1,1)+struct.pack('<i',base+5)+struct.pack('<4f',0,0,0,1)+struct.pack('<I',3)+struct.pack('<9f',1,0,80,1,1,1,1,.3,2)+(struct.pack('<f',.2) if env else b''))
            add('BSShaderTextureSet',struct.pack('<I',9)+b''.join(struct.pack('<I',len(x))+x.encode() for x in(tex+['']*9)[:9])); add('NiAlphaProperty',struct.pack('<iIiHB',-1,0,-1,0x12ec,0))
        ch=[*bid.values(),*sid]; ident=struct.pack('<3f9ff',0,0,0,1,0,0,0,1,0,0,0,1,1); blocks[0]=('NiNode',struct.pack('<iIiI',st('Scene Root'),0,-1,0x8000e)+ident+struct.pack('<iI',-1,len(ch))+struct.pack('<%di'%len(ch),*ch)+struct.pack('<I',0))
        ty=[]; [ty.append(t) for t,_ in blocks if t not in ty]; sz=lambda s:struct.pack('<I',len(s))+s.encode()
        h=b'Gamebryo File Format, Version 20.2.0.7\n'+struct.pack('<IBIII',0x14020007,1,12,len(blocks),100)+b'\1\0'*3+struct.pack('<H',len(ty))+b''.join(map(sz,ty))+struct.pack('<%dH'%len(blocks),*[ty.index(t) for t,_ in blocks])+struct.pack('<%dI'%len(blocks),*[len(d) for _,d in blocks])+struct.pack('<II',len(strs),max(map(len,strs)))+b''.join(map(sz,strs))+struct.pack('<I',0)
        open(path,'wb').write(h+b''.join(d for _,d in blocks)+struct.pack('<II',1,0))
    def sliders(shapes):
        DD={}; M={}; FI={nm:field(s[0]) for nm,s,*_ in shapes}
        for n,sm,bg,inv,ds in sl:
            for d in ds:
                full=np.zeros((len(V0),3)); full[D[d]['i']]=D[d]['d']
                for nm,s,slot,tex,kind in shapes:
                    I,w=FI[nm]; x=(full[I]*w[:,:,None]).sum(1)
                    if kind=='clasp': x[:]=x.mean(0)
                    ix=np.where(np.abs(x).max(1)>1e-4)[0]
                    if len(ix): DD[nm+n]=(ix,x[ix]); M.setdefault(n,[]).append(nm)
        return DD,M
    T_='textures\\clothes\\CBBEUnderwear\\female\\'; t=lambda c,*n:[T_+c+'_c.dds',T_+c+'_n.dds',*n]
    cl=lambda c:t(c,'','','textures\\cubemaps\\ShinyBright_e.dds',T_+'ClaspMetal.dds')
    bra=[('Bra',get('BBEBra'),56,t('BBEBra'),''),('Straps',get('BBEBraStraps'),56,t('BBEBraStraps'),'')]
    SD=bodyslide+'ShapeData/caliente undies 3ba/'; os.makedirs(SD,exist_ok=True)
    SETS={'braleaf':bra+[('Clasp',get('LeafClasp'),56,cl('LeafClasp'),'clasp')],'braheart':bra+[('Clasp',heart(),56,cl('HeartClasp'),'clasp')],'brief':[('Undies',get('BBEUndies'),52,t('BBEUndies'),'')],'highleg':[('Undies',get('BBEUndies2'),52,t('BBEUndies'),'')]}
    osp=ET.Element('SliderSetInfo',version='1')
    for f,shapes in SETS.items():
        write(SD+f+'.nif',shapes); DD,M=sliders(shapes); wosd(SD+f+'.osd',DD)
        e=ET.SubElement(osp,'SliderSet',name='Caliente '+f); 
        for a,b_ in(('DataFolder','caliente undies 3ba'),('SourceFile',f+'.nif'),('OutputPath','meshes\\clothes\\calienteundies')): ET.SubElement(e,a).text=b_
        ET.SubElement(e,'OutputFile',GenWeights='true').text=f
        for nm,*_ in shapes: ET.SubElement(e,'Shape',target=nm).text=nm
        for n,sm,bg,inv,ds in sl:
            if n not in M: continue
            x=ET.SubElement(e,'Slider',name=n,invert=str(inv).lower(),small='%g'%sm,big='%g'%bg)
            for nm in M[n]: ET.SubElement(x,'Data',name=nm+n,target=nm,local='true').text=f'{f}.osd\\{nm}{n}'
    ET.ElementTree(osp).write(bodyslide+'SliderSets/caliente undies 3ba.osp',encoding='utf-8',xml_declaration=True)
