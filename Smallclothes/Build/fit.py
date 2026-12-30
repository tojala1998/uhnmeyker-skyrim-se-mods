# Fits one BodySlide project to a list of body presets: wherever a body would poke through the cloth, the cloth moves out a little,
# and the slider data is bent for the presets that still need it. Run by build.py, one process for each project.
import os,struct,sys,xml.etree.ElementTree as ET
import numpy as np
from nif import info,se,osd,wosd
from geometry import vn,wl,knn
from body import Body

def fit(bodyslide,setname,names):
    SH=bodyslide; fix=True; report=[]; body=Body(bodyslide); V0=body.V0; BT=body.T; PR=body.presets; morph=body.shape; bw=wl(V0); BN=vn(V0,BT,bw)
    low=30 if 'Pants' in setname else 58; ri=np.where((V0[:,2]>low)&(V0[:,2]<116)&(abs(V0[:,0])<15))[0]; G=None
    for f in(SH+'SliderSets/smallclothes.osp',SH+'SliderSets/caliente undies 3ba.osp'):
        if not os.path.exists(f): continue
        for e in ET.parse(f).getroot().iter('SliderSet'):
            if e.get('name')==setname: G=e
    fold=G.findtext('DataFolder'); path=SH+'ShapeData/'+fold+'/'+G.findtext('SourceFile'); shapes=se(path); OS={}
    def dat(ref):
        a,n=ref.split('\\'); OS.setdefault(a,osd(SH+'ShapeData/'+fold+'/'+a)); return OS[a].get(n)
    SL={}
    for x in G.findall('Slider'):
        if x.get('zap'): continue
        for d in x: 
            q=dat(d.text)
            if q is not None: SL.setdefault(d.get('target'),[]).append((x.get('name'),float(x.get('small') or 0),float(x.get('big') or 0),x.get('invert')=='true',q))
    combo=[(p,w) for p in names for w in(0,1)]; bodies=[]
    for p,w in combo: M=morph(p,w); bodies.append((M,vn(M,BT,bw)))
    fbody=lambda s:s.startswith('3BA')
    raw=open(path,'rb').read(); _,_,B2,S2=info(path); buf=bytearray(raw)
    NEW={}
    for nm,s in shapes.items():
        if fbody(nm) or nm=='Clasp': continue
        V=s['V'].astype(float).copy(); T=s['T'].astype(int); off=np.zeros_like(V); weld=wl(V); nw=weld.max()+1; K,KE=knn(V,V,16); kw=np.exp(-(KE/.6)**2)
        def pose(p,w):
            D_=np.zeros_like(V)
            for n,sm_,b_,inv,q in SL.get(nm,[]):
                v=PR[p].get((n,'b' if w else 's'),b_ if w else sm_)/100; v=1-v if inv else v
                if v: D_[q['i']]+=q['d']*v
            return D_
        PD=[pose(*c) for c in combo]; NB=None
        def test(V,marg):
            out=np.zeros(len(T)); res=[]
            for c,(M,N) in enumerate(bodies):
                X=V+PD[c]; ce=X[T].mean(1); fn=np.cross(X[T[:,1]]-X[T[:,0]],X[T[:,2]]-X[T[:,0]]); fn/=np.maximum(np.linalg.norm(fn,axis=1,keepdims=True),1e-9); J=cand; bv=M[J]; ov=((bv-ce[:,None])*fn[:,None]).sum(2); lat=np.linalg.norm(bv-ce[:,None]-ov[:,:,None]*fn[:,None],axis=2); rad=np.linalg.norm(X[T]-ce[:,None],axis=2).max(1)
                ok=((N[J]*fn[:,None]).sum(2)>.4)&(lat<np.maximum(rad,.15)[:,None]*.75)&(ov<1); o=np.where(ok,ov,-9).max(1); res.append((100*(o>.02).mean(),max(o.max(),0))); out=np.maximum(out,o+marg)
            return np.maximum(out,0),np.array(res)
        cand=ri[knn(V[T].mean(1),V0[ri],16)[0]]; n0,r0=test(V,0)
        if fix:
            pn=BN[ri[knn(V,V0[ri],6)[0]]].mean(1); pn=(pn[K]*kw[:,:,None]).sum(1); m=np.zeros((nw,3)); np.add.at(m,weld,pn); pn=m[weld]; pn/=np.maximum(np.linalg.norm(pn,axis=1,keepdims=True),1e-9)
            for r in range(8):
                need,_=test(V+off,.05); need[need<.055]=0
                if need.max()<.02: break
                pu=np.zeros(len(V)); [np.maximum.at(pu,T[:,k],np.minimum(need,.25)) for k in range(3)]; pu=np.maximum(pu,(pu[K]*kw).max(1)); m=np.zeros(nw); np.maximum.at(m,weld,pu); off+=pn*m[weld][:,None]; l=np.linalg.norm(off,axis=1,keepdims=True); off*=np.minimum(1,.45/np.maximum(l,1e-9))
        if fix:                                   # what is left: bend the slider data for the bodies that need it
            extra=[np.zeros_like(V) for _ in combo]; allb=bodies; allp=PD
            for c in range(len(combo)):
                bodies=[allb[c]]; PD=[allp[c]]
                for r in range(6):
                    need,_=test(V+off,.03); need[need<.031]=0
                    if need.max()<.02: break
                    pu=np.zeros(len(V)); [np.maximum.at(pu,T[:,k],np.minimum(need,.3)) for k in range(3)]; pu=np.maximum(pu,(pu[K]*kw).max(1)); m=np.zeros(nw); np.maximum.at(m,weld,pu); e=pn*m[weld][:,None]; extra[c]+=e; PD=[PD[0]+e]
            bodies=allb; qs=SL.get(nm,[])
            val=lambda q,p,w:(lambda v:1-v if q[3] else v)(PR[p].get((q[0],'b' if w else 's'),q[2] if w else q[1])/100)
            A_=np.array([[val(q,p,w) for q in qs] for p,w in combo]); Y=np.array([x.ravel() for x in extra])
            C_=A_.T@np.linalg.solve(A_@A_.T+np.eye(len(combo))*.02,Y); pass
            for j,q in enumerate(qs):
                full=np.zeros_like(V); full[q[4]['i']]=q[4]['d']; full+=C_[j].reshape(-1,3); ix=np.where(np.abs(full).max(1)>1e-4)[0]; a=np.zeros(len(ix),q[4].dtype); a['i']=ix; a['d']=full[ix]; qs[j]=(*q[:4],a); NEW[(nm,q[0])]=a
            PD=[pose(*x) for x in combo]
        n1,r1=test(V+off,0); report.append(f'{setname[:26]:26s} {nm:8s} body showing through, worst preset: {r0[:,0].max():.1f}% before, {r1[:,0].max():.2f}% after')
        if fix and off.any():
            sk=B2[s['skin']][1]; part=struct.unpack_from('<iii',raw,sk)[1]; q=B2[part][1]+20; vs=s['vs']; NV=(V+off).astype('<f4')
            for i in range(len(V)): buf[q+i*vs:q+i*vs+12]=NV[i].tobytes()
    if fix and NEW:
        ref={(d.get('target'),x.get('name')):d.text.split('\\') for x in G.findall('Slider') for d in x}; ch={}
        for k,a in NEW.items(): ch.setdefault(ref[k][0],{})[ref[k][1]]=a
        for f,m in ch.items():
            D2=dict(OS[f]); D2.update(m); wosd(SH+'ShapeData/'+fold+'/'+f,{n:(a['i'],a['d']) for n,a in D2.items()})
    if fix: open(path+'.new','wb').write(buf); os.replace(path+'.new',path)
    return report

if __name__=='__main__': print('\n'.join(fit(sys.argv[1],sys.argv[2],sys.argv[3].split('|'))))
