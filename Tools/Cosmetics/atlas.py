import math, random
from PIL import Image, ImageDraw, ImageFilter
N=256; A=Image.new('L',(N*4,N*4),0); S=4
def cell(i,f,blur=1.2,glow=10):
    im=Image.new('L',(N*S,N*S),0); d=ImageDraw.Draw(im); f(d,N*S/2,N*S*.40); im=im.resize((N,N),Image.LANCZOS).filter(ImageFilter.GaussianBlur(blur))
    g=im.filter(ImageFilter.GaussianBlur(glow)); im=Image.composite(im,g.point(lambda v:int(v*.55)),im) if glow else im
    A.paste(im,((i%4)*N,(i//4)*N))
P=lambda c,r,pts:[(c+x*r,c+y*r) for x,y in pts]
def dot(d,c,r): d.ellipse((c-r*.45,c-r*.45,c+r*.45,c+r*.45),255)
def ring(d,c,r): d.ellipse((c-r,c-r,c+r,c+r),outline=255,width=int(r*.12))
def star(d,c,r): d.polygon([(c+(r if k%2==0 else r*.36)*math.sin(k*math.pi/5),c-(r if k%2==0 else r*.36)*math.cos(k*math.pi/5)) for k in range(10)],255)
def petal(d,c,r):
    p=[(c+r*.55*math.sin(t)*(1-.35*math.cos(t)),c-r*math.cos(t)) for t in [k*6.283/60 for k in range(60)]]; d.polygon(p,235); d.line((c,c+r*.8,c,c-r*.4),fill=120,width=int(r*.05))
def feather(d,c,r):
    for k in range(-9,10):
        y=c+k*r*.1; w=r*.34*math.sqrt(max(0,1-(k/10)**2))
        for s in(1,-1): d.polygon([(c,y),(c+s*w,y-r*.22),(c+s*w*.9,y-r*.12),(c,y+r*.07)],210)
    d.line((c,c-r*.95,c,c+r*1.05),fill=255,width=int(r*.06))
def skull(d,c,r):
    d.ellipse((c-r*.8,c-r*.95,c+r*.8,c+r*.5),255); d.rounded_rectangle((c-r*.45,c+r*.2,c+r*.45,c+r*.95),r*.12,255)
    for s in(1,-1): d.ellipse((c+s*r*.36-r*.24,c-r*.3,c+s*r*.36+r*.24,c+r*.2),0)
    d.polygon([(c,c+r*.14),(c-r*.12,c+r*.42),(c+r*.12,c+r*.42)],0)
    for k in(-1,0,1): d.line((c+k*r*.22,c+r*.6,c+k*r*.22,c+r*.95),fill=0,width=int(r*.06))
def bone(d,c,r):
    d.line((c-r*.6,c+r*.6,c+r*.6,c-r*.6),fill=255,width=int(r*.26))
    for s in(1,-1):
        for o in((.18,-.12),(-.12,.18)): d.ellipse((c+s*(r*.62+0)+o[0]*r*s-r*.22,c-s*r*.62+o[1]*r*-s-r*.22,c+s*r*.62+o[0]*r*s+r*.22,c-s*r*.62+o[1]*r*-s+r*.22),255)
def heart(d,c,r,s=1,oy=0): d.polygon([(c+r*.058*16*math.sin(t)**3,c+oy-s*r*.058*(13*math.cos(t)-5*math.cos(2*t)-2*math.cos(3*t)-math.cos(4*t))) for t in [k*6.283/80 for k in range(80)]],255)
def spade(d,c,r): heart(d,c,r*.9,-1,-r*.1); d.polygon([(c,c+r*.1),(c-r*.35,c+r*.95),(c+r*.35,c+r*.95)],255)
def diamond(d,c,r): d.polygon([(c,c-r),(c+r*.68,c),(c,c+r),(c-r*.68,c)],255)
def snow(d,c,r):
    for k in range(6):
        a=k*1.0472; ex,ey=c+r*math.cos(a),c+r*math.sin(a); d.line((c,c,ex,ey),fill=255,width=int(r*.09))
        for t in(.45,.7):
            for s in(1,-1): x,y=c+r*t*math.cos(a),c+r*t*math.sin(a); d.line((x,y,x+r*.28*math.cos(a+s*.9),y+r*.28*math.sin(a+s*.9)),fill=255,width=int(r*.07))
def bolt(d,c,r): d.polygon(P(c,r,[(.15,-1),(-.5,.1),(-.05,.1),(-.25,1),(.5,-.25),(.05,-.25),(.4,-1)]),255)
def rune(d,c,r):
    w=int(r*.08); d.ellipse((c-r,c-r,c+r,c+r),outline=255,width=w); d.ellipse((c-r*.8,c-r*.8,c+r*.8,c+r*.8),outline=200,width=int(w*.6))
    for k in range(12): a=k*.5236; d.line((c+r*.8*math.cos(a),c+r*.8*math.sin(a),c+r*math.cos(a),c+r*math.sin(a)),fill=255,width=int(w*.7))
    d.polygon([(c+r*.78*math.sin(k*2.0944),c-r*.78*math.cos(k*2.0944)) for k in range(3)],outline=255,width=w); d.ellipse((c-r*.3,c-r*.16,c+r*.3,c+r*.36),outline=255,width=w); d.ellipse((c-r*.1,c,c+r*.1,c+r*.2),fill=255)
def coin(d,c,r): d.ellipse((c-r*.9,c-r*.9,c+r*.9,c+r*.9),fill=150,outline=255,width=int(r*.14)); d.line((c,c-r*.6,c,c+r*.6),fill=255,width=int(r*.12)); d.arc((c-r*.34,c-r*.46,c+r*.34,c+r*.02),90,360,255,int(r*.12)); d.arc((c-r*.34,c-r*.04,c+r*.34,c+r*.46),270,180,255,int(r*.12))
def bee(d,c,r):
    for s in(1,-1): d.ellipse((c+s*r*.45-r*.4,c-r*.75,c+s*r*.45+r*.4,c+r*.05),fill=120)
    d.ellipse((c-r*.34,c-r*.6,c+r*.34,c+r*.9),255)
    for k in(.0,.32,.6): d.rectangle((c-r*.36,c+k*r-r*.07,c+r*.36,c+k*r+r*.07),fill=30)
def pump(d,c,r):
    for k in(-.5,0,.5): d.ellipse((c+k*r-r*.5,c-r*.65,c+k*r+r*.5,c+r*.8),190)
    d.rectangle((c-r*.1,c-r*.95,c+r*.1,c-r*.6),fill=160)
    for s in(1,-1): d.polygon([(c+s*r*.2,c),(c+s*r*.62,c),(c+s*r*.44,c-r*.4)],0)
    d.polygon([(c-r*.6,c+r*.25),(c-r*.3,c+r*.4),(c-r*.15,c+r*.25),(c,c+r*.42),(c+r*.15,c+r*.25),(c+r*.3,c+r*.4),(c+r*.6,c+r*.25),(c+r*.3,c+r*.66),(c-r*.3,c+r*.66)],0)
F=[dot,ring,star,petal,feather,skull,bone,spade,heart,diamond,snow,bolt,rune,coin,bee,pump]
for i,f in enumerate(F): cell(i,f,blur=14 if f is dot else 1.2,glow=30 if f is dot else 9)
A.convert('RGB').save('cos/T_Shapes.png')
