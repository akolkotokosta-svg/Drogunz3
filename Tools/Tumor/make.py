import numpy as np
from scipy.ndimage import gaussian_filter as G

def marching_cubes(d,lvl,spacing):   # naive surface nets
    s=d<0; H=spacing[0]; nx,ny,nz=d.shape
    cs=sum(s[i:nx-1+i,j:ny-1+j,k:nz-1+k].astype(int) for i in(0,1) for j in(0,1) for k in(0,1)); act=(cs>0)&(cs<8); I=np.argwhere(act)
    idx=-np.ones(act.shape,int); idx[act]=np.arange(len(I)); P=np.zeros((len(I),3)); W=np.zeros(len(I)); cor=[np.array(c) for c in np.ndindex(2,2,2)]
    for a in cor:
        for ax in range(3):
            if a[ax]: continue
            b=a.copy(); b[ax]=1; da=d[tuple((I+a).T)]; db=d[tuple((I+b).T)]; m=(da<0)!=(db<0); t=np.where(m,da/np.where(m,da-db,1),0)
            P+=m[:,None]*(a+t[:,None]*(b-a)); W+=m
    V=(I+P/W[:,None])*H; F=[]
    for ax in range(3):
        o=[k for k in range(3) if k!=ax]; A=np.moveaxis(s,ax,0); E=A[:-1]!=A[1:]; q=np.argwhere(E); q=q[(q[:,1]>0)&(q[:,2]>0)&(q[:,1]<A.shape[1]-1)&(q[:,2]<A.shape[2]-1)]
        inside=A[:-1][tuple(q.T)]
        def at(du,dv):
            c=np.zeros((len(q),3),int); c[:,ax]=q[:,0]; c[:,o[0]]=q[:,1]+du; c[:,o[1]]=q[:,2]+dv; return idx[tuple(c.T)]
        v=np.stack([at(-1,-1),at(0,-1),at(0,0),at(-1,0)],1); flip=inside if ax!=1 else ~inside; v=np.where(flip[:,None],v,v[:,::-1]); F+=[v[:,[0,1,2]],v[:,[0,2,3]]]
    return V,np.vstack(F),None,None
rng=np.random.default_rng(11); H=2.4
x=np.arange(-200,200,H); z=np.arange(-14,150,H)
X,Y,Z=np.meshgrid(x,x,z,indexing='ij'); X=X.astype('f4');Y=Y.astype('f4');Z=Z.astype('f4')
def smin(a,b,k): h=np.clip(.5+.5*(b-a)/k,0,1); return b*(1-h)+a*h-k*h*(1-h)
def sph(c,r): return np.sqrt((X-c[0])**2+(Y-c[1])**2+(Z-c[2])**2)-r
d=np.sqrt(X**2/1.25+Y**2/1.15+(Z-30)**2*1.0)-58
d=smin(d,(np.sqrt((X/118)**2+(Y/112)**2+(Z/26)**2)-1)*26,24)
for i in range(26):   # lumps
    a=rng.uniform(0,6.28); e=rng.uniform(.05,1.2); r=rng.uniform(17,33); R=rng.uniform(50,68)
    c=(R*1.12*np.cos(a)*np.cos(e),R*1.08*np.sin(a)*np.cos(e),30+R*np.sin(e)*.95); d=smin(d,sph(c,r),9)
for i in range(60):
    a=rng.uniform(0,6.28); e=rng.uniform(.0,1.3); r=rng.uniform(7,14); R=rng.uniform(66,82)
    d=smin(d,sph((R*1.1*np.cos(a)*np.cos(e),R*1.05*np.sin(a)*np.cos(e),30+R*np.sin(e)*.9),r),5)
MD=np.array([-.5,0,.87]); MD/=np.linalg.norm(MD); MC=np.array([0,0,30])+MD*70   # mouth, towards the camera
u=np.array([0,1,0]);v=np.cross(MD,u)
px,py,pz=X-MC[0],Y-MC[1],Z-MC[2]; ax=px*MD[0]+py*MD[1]+pz*MD[2]; qu=py; qv=px*v[0]+py*v[1]+pz*v[2]; rr=np.sqrt((qu/1.25)**2+qv**2)
# roots
root=np.full(X.shape,1e3,'f4')
for i in range(12):
    th=i*6.28/12+rng.uniform(-.2,.2); L=rng.uniform(125,188); w=rng.uniform(.15,.45); f=rng.uniform(2,4); ph=rng.uniform(0,6)
    s=np.linspace(0,1,46); r=70+s*(L-70); t=th+w*np.sin(s*f+ph)*s*.9
    zz=np.where(r<110,26*np.sqrt(np.clip(1-(r/112)**2,0,1))+8,3.); zz=np.convolve(np.pad(zz,4,mode='edge'),np.ones(9)/9,'valid'); rad=11.5*(1-s)**.8+2.
    for k in range(46):
        c=(r[k]*np.cos(t[k]),r[k]*np.sin(t[k]),max(zz[k],2.)); 
        lo=[int(max(0,(c[j]-55-[x[0],x[0],z[0]][j])/H)) for j in range(3)]; hi=[int((c[j]+55-[x[0],x[0],z[0]][j])/H) for j in range(3)]
        sl=tuple(slice(a,b) for a,b in zip(lo,hi)); dd=np.sqrt((X[sl]-c[0])**2+(Y[sl]-c[1])**2+(Z[sl]-c[2])**2)-rad[k]; root[sl]=smin(root[sl],dd,4)
d=smin(d,root,12)
vn=np.full(X.shape,1e3,'f4')   # thin glowing veins from the mouth to the floor
for i in range(17):
    a=rng.uniform(0,6.28); amp=rng.uniform(.2,.6); ph=rng.uniform(0,6); s=np.linspace(0,1,120); e=1.25-s*1.25; t=a+amp*np.sin(s*7+ph)*s
    for k in range(120):
        Dr=np.array([np.cos(t[k])*np.cos(e[k]),np.sin(t[k])*np.cos(e[k]),np.sin(e[k])]); q=np.array([0,0,14])+np.arange(150,30,-1.5)[:,None]*Dr; ix=((q-[x[0],x[0],z[0]])/H).astype(int).clip(0,np.array(X.shape)-1)
        w=np.argmax(d[ix[:,0],ix[:,1],ix[:,2]]<0); c=q[w]
        lo=[max(0,int((c[j]-14-[x[0],x[0],z[0]][j])/H)) for j in range(3)]; hi=[int((c[j]+14-[x[0],x[0],z[0]][j])/H) for j in range(3)]; sl=tuple(slice(p,q2) for p,q2 in zip(lo,hi))
        vn[sl]=np.minimum(vn[sl],np.sqrt((X[sl]-c[0])**2+(Y[sl]-c[1])**2+(Z[sl]-c[2])**2)-(3.2-1.4*s[k]))
d=smin(d,vn,3)
lip=np.sqrt((rr-37)**2+(ax-5)**2)-11; d=smin(d,lip,10)
mouth=np.sqrt((rr/32)**2+((ax+2)/46)**2)-1; d=np.maximum(d,-mouth*22)
n1=G(rng.standard_normal(X.shape),4);n1/=n1.std(); n2=G(rng.standard_normal(X.shape),1.6);n2/=n2.std(); d=d+n1*1.9+n2*.55
# boils on the surface
P=[]
while len(P)<16:
    a=rng.uniform(0,6.28);e=rng.uniform(.15,1.25); D=np.array([np.cos(a)*np.cos(e),np.sin(a)*np.cos(e),np.sin(e)])
    if D@MD>.78 or any(np.dot(D,q[1])>.9 for q in P): continue
    t=np.arange(130,20,-1.); pts=np.array([0,0,30])+t[:,None]*D; ix=((pts-[x[0],x[0],z[0]])/H).astype(int).clip(0,np.array(X.shape)-1); dv=d[ix[:,0],ix[:,1],ix[:,2]]
    k=np.argmax(dv<0); P.append((pts[k],D,rng.uniform(6,12)))
boil=np.full(X.shape,1e3,'f4')
for c,D,r in P: boil=np.minimum(boil,sph(c-D*r*.3,r))
d=smin(d,boil,5)
d[:,:,0]=5
V,F,N,_=marching_cubes(d,0,spacing=(H,H,H)); V+=[x[0],x[0],z[0]]; 
from scipy.ndimage import map_coordinates as mc
C=((V-[x[0],x[0],z[0]])/H).T
samp=lambda g: mc(g,C,order=1)
R=np.hypot(V[:,0],V[:,1]); ss=lambda t:np.clip(t,0,1)**2*(3-2*np.clip(t,0,1))
pulse=ss((V[:,2]-2)/45)*(1-ss((R-95)/45)); 
glow=np.maximum(np.exp(-np.clip(samp(boil),0,99)/2.0), ss((1.05-np.sqrt(samp(rr)**2/32**2+0))*2)*(samp(ax)<2)*(samp(ax)>-60)*(R<80))
vein=np.exp(-np.clip(samp(vn),0,99)/1.3)*.6; glow=np.maximum(glow,vein)
phase=(R+np.clip(105-V[:,2],0,None)*.6)/200; bone=np.zeros(len(V))
# teeth
TV=[];TF=[];o=len(V)
for ring,(num,r0,ln,lean) in enumerate(((17,33,27,.85),(13,26,20,.55))):
    for i in range(num):
        a=(i+ring*.5)*6.283/num+rng.uniform(-.08,.08); rad=np.array([np.cos(a)*1.25,np.sin(a)]); base=MC+u*rad[0]*r0+v*rad[1]*r0+MD*(3-ring*8)
        inw=-(u*np.cos(a)+v*np.sin(a)); tip=base+(MD*(1-lean*.5)+inw*lean*.75)*ln*rng.uniform(.7,1.15); ax1=(tip-base)/np.linalg.norm(tip-base); s1=np.cross(ax1,[.3,.5,.8]);s1/=np.linalg.norm(s1);s2=np.cross(ax1,s1); w=rng.uniform(2.6,3.8)
        b=len(TV)+o; m=8
        for q in range(m): TV.append(base+w*(np.cos(q*6.283/m)*s1+np.sin(q*6.283/m)*s2))
        TV.append(tip); TF+=[(b+q,b+(q+1)%m,b+m) for q in range(m)]
TV=np.array(TV); tm=np.array([0.6]*len(TV))
V=np.vstack([V,TV]); F=np.vstack([F[:,::1],np.array(TF)]); 
pulse=np.r_[pulse,tm]; glow=np.r_[glow,tm*0]; phase=np.r_[phase,tm*0+.2]; bone=np.r_[bone,tm*0+1]
# outward winding for the skin
n=np.cross(V[F[:,1]]-V[F[:,0]],V[F[:,2]]-V[F[:,0]]); cen=V[F].mean(1)
if np.mean(n[:o,2]*(cen[:o,2]>60))<0: F[:len(F)-len(TF)]=F[:len(F)-len(TF),::-1]
np.savez('tumor/t.npz',V=V,F=F,U0=np.c_[pulse,glow],U1=np.c_[phase,bone]); print(len(V),len(F),V.min(0),V.max(0))
