# Small geometry helpers
import numpy as np

def vn(V,T,weld=None):
    f=np.cross(V[T[:,1]]-V[T[:,0]],V[T[:,2]]-V[T[:,0]]); n=np.zeros_like(V)
    for k in range(3): np.add.at(n,T[:,k],f)
    if weld is not None: m=np.zeros((weld.max()+1,3)); np.add.at(m,weld,n); n=m[weld]
    return n/np.maximum(np.linalg.norm(n,axis=1,keepdims=True),1e-9)
wl=lambda V: np.unique(np.round(V,3),axis=0,return_inverse=True)[1].ravel()
def knn(P,Q,k,c=1.6):
    """k nearest points of Q for each P, using a grid of cells"""
    P=np.asarray(P,float); lo=np.minimum(P.min(0),Q.min(0))-c; key=lambda X:np.floor((X-lo)/c).astype(int); qc=key(Q); g={}
    for n,t in enumerate(map(tuple,qc)): g.setdefault(t,[]).append(n)
    pc=key(P); u,inv=np.unique(pc,axis=0,return_inverse=True); inv=inv.ravel(); od=np.argsort(inv,kind='stable'); st=np.searchsorted(inv[od],np.arange(len(u)+1)); I=np.zeros((len(P),k),int); E=np.zeros((len(P),k))
    for a,cell in enumerate(u):
        r=1
        while True:
            cand=[x for dx in range(-r,r+1) for dy in range(-r,r+1) for dz in range(-r,r+1) for x in g.get((cell[0]+dx,cell[1]+dy,cell[2]+dz),())]
            if len(cand)>=k*3 or r>5: break
            r+=1
        cand=np.array(cand); w=od[st[a]:st[a+1]]; d=((P[w,None]-Q[cand][None])**2).sum(2); j=np.argpartition(d,k-1,1)[:,:k]; e=np.take_along_axis(d,j,1); o=e.argsort(1); I[w]=cand[np.take_along_axis(j,o,1)]; E[w]=np.sqrt(np.take_along_axis(e,o,1))
    return I,E
