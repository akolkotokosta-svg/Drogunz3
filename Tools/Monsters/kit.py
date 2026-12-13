import numpy as np, sys
from scipy.ndimage import gaussian_filter as GF, map_coordinates as mc
src=open('tumor/make.py').read(); exec(src[src.index('def marching_cubes'):src.index('rng=np.random')] if src.index('def marching_cubes')<src.index('rng=np.random') else src[src.index('def marching_cubes'):src.index("    return V,np.vstack(F),None,None")]+"    return V,np.vstack(F),None,None\n")
def smin(a,b,k): h=np.clip(.5+.5*(b-a)/k,0,1); return b*(1-h)+a*h-k*h*(1-h)
class Mon:
    def __init__(s,name,seed=1,H=1.6): s.n=name; s.P=[]; s.B=[]; s.H=H; s.rng=np.random.default_rng(seed)
    def bone(s,n,p,h,t=None): s.B.append([n,p,tuple(map(float,h)),t])
    def bone2(s,n,p,h):
        s.bone(n+'_l',p if not p.endswith('_') else p+'l',h); s.bone(n+'_r',p if not p.endswith('_') else p+'r',(h[0],-h[1],h[2]))
    # g: f flesh, b bone/plate, g glow
    def cone(s,b,pts,r,g='f',k=4,fib=0):
        pts=[np.array(p,float) for p in pts]; r=list(r)
        if len(r)==2 and len(pts)>2: r=list(np.linspace(r[0],r[1],len(pts)))
        for i in range(len(pts)-1): s.P.append(('c',b,g,k,pts[i],pts[i+1],r[i],r[i+1],fib))
    def ell(s,b,c,r,g='f',k=6):
        r=np.ones(3)*np.array(r,float); s.P.append(('e',b,g,k,np.array(c,float),r))
    def cone2(s,b,pts,r,g='f',k=4,fib=0):
        for sg,sf in ((1,'_l'),(-1,'_r')): s.cone(b+sf if b.endswith('!')==0 and not b.startswith('=') else b.strip('=!'),[(p[0],p[1]*sg,p[2]) for p in pts],r,g,k,fib)
    def ell2(s,b,c,r,g='f',k=6):
        for sg,sf in ((1,'_l'),(-1,'_r')): s.ell(b+sf if not b.startswith('=') else b[1:],(c[0],c[1]*sg,c[2]),r,g,k)
    @staticmethod
    def pd(p,X,Y,Z):
        if p[0]=='e':
            c,r=p[4],p[5]; k0=np.sqrt(((X-c[0])/r[0])**2+((Y-c[1])/r[1])**2+((Z-c[2])/r[2])**2); k1=np.sqrt(((X-c[0])/r[0]**2)**2+((Y-c[1])/r[1]**2)**2+((Z-c[2])/r[2]**2)**2)
            return k0*(k0-1)/np.maximum(k1,1e-6)
        a,b,ra,rb,f=p[4:9]; ab=b-a; L2=ab@ab+1e-9; px,py,pz=X-a[0],Y-a[1],Z-a[2]; t=np.clip((px*ab[0]+py*ab[1]+pz*ab[2])/L2,0,1)
        dx,dy,dz=px-ab[0]*t,py-ab[1]*t,pz-ab[2]*t; d=np.sqrt(dx*dx+dy*dy+dz*dz)-(ra+(rb-ra)*t)
        if f:
            u=np.cross(ab,[.31,.2,.93]); u/=np.linalg.norm(u); v=np.cross(ab,u); v/=np.linalg.norm(v); ph=np.arctan2(dx*v[0]+dy*v[1]+dz*v[2],dx*u[0]+dy*u[1]+dz*u[2])
            bulge=np.sin(np.pi*t); d=d-f*(.5+.5*np.cos(5*ph+3.5*t))*(.35+bulge)+f*.5
        return d
    def bb(s,p):
        if p[0]=='e': return p[4]-p[5],p[4]+p[5]
        m=max(p[6],p[7]); return np.minimum(p[4],p[5])-m,np.maximum(p[4],p[5])+m
    def build(s,noise=.8,fine=.3,tris=14000):
        H=s.H; lo=np.min([s.bb(p)[0] for p in s.P],0)-8; hi=np.max([s.bb(p)[1] for p in s.P],0)+8
        ax=[np.arange(lo[i],hi[i],H) for i in range(3)]; sh=[len(a) for a in ax]; D={g:np.full(sh,60.,'f4') for g in 'fbg'}
        for p in s.P:
            a,b=s.bb(p); i0=[max(0,int((a[i]-14-lo[i])/H)) for i in range(3)]; i1=[int((b[i]+14-lo[i])/H)+1 for i in range(3)]; sl=tuple(slice(x,y) for x,y in zip(i0,i1))
            X,Y,Z=np.meshgrid(ax[0][sl[0]],ax[1][sl[1]],ax[2][sl[2]],indexing='ij',sparse=True); d=s.pd(p,X,Y,Z).astype('f4')
            D[p[2]][sl]=smin(D[p[2]][sl],d,p[3] if p[2]=='f' else 1.0)
        n1=GF(s.rng.standard_normal(sh),3.2);n1/=n1.std(); n2=GF(s.rng.standard_normal(sh),1.3);n2/=n2.std()
        f=D['f']+n1*noise+n2*fine; d=np.minimum(smin(f,D['b']+n2*.12,1.2),D['g']).astype('f4')
        V,F,_,_=marching_cubes(d,0,(H,H,H)); C=(V/H).T; sm=lambda g:mc(g,C,order=1)
        cav=np.clip(.5+sm(GF(d,3.5))/6,0,1); db,df,dg=sm(D['b']),sm(D['f']),sm(D['g']); bone=np.clip((df-db+.3)/1.0,0,1)*(db<1.2); glow=np.exp(-np.clip(dg,0,99)/1.1)
        V=V+lo; names=[b[0] for b in s.B]; W=np.full((len(V),len(names)),99.)
        for p in s.P:
            j=names.index(p[1]); pd=s.pd(p[:8]+(0,) if p[0]=='c' else p,V[:,0],V[:,1],V[:,2]); W[:,j]=np.minimum(W[:,j],np.maximum(pd,-6))
        w=np.exp(-(W-W.min(1,keepdims=True))/2.2); o=np.argsort(-w,1)[:,:4]; ww=np.take_along_axis(w,o,1); ww[ww<.03]=0; ww/=ww.sum(1,keepdims=True)
        z=(V[:,2]-V[:,2].min())/np.ptp(V[:,2])
        np.savez(f'mon/{s.n}.npz',V=V,F=F,U0=np.c_[bone,glow],U1=np.c_[cav,z],wi=o,ww=ww,bn=np.array(names),bp=np.array([b[1] or '' for b in s.B]),bh=np.array([b[2] for b in s.B]),tris=tris); print(s.n,len(V),len(F),V.min(0).round(),V.max(0).round())
