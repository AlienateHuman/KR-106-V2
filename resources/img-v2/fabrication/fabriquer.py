# Fabrique les pièces et les deux façades du KR-106 à 4x (base 940x224). Usage : python fabriquer.py
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops, ImageEnhance
S=4; SS=2; W,H=940,224
POLICE='C:/Windows/Fonts/bahnschrift.ttf'   # police Windows ; fabriquer_plugin.py la remplace par une police libre
src=lambda n: Image.open(f'sources/{n}.png').convert('RGB')
def save(im,n): im.save(f'pieces/{n}.png',optimize=True)
def masque(size,r):
    k=4; m=Image.new('L',(size[0]*k,size[1]*k),0)
    ImageDraw.Draw(m).rounded_rectangle((0,0,size[0]*k-1,size[1]*k-1),r*k,fill=255); return m.resize(size,Image.LANCZOS)
def piece(im,box,w,h,r,coupe=None):
    c=im.crop(box)
    if coupe:  # retire une bande au milieu pour changer les proportions sans déformer les bords
        # fondu enchaîné sur toute la face pour ne laisser aucun raccord
        a,b=coupe; A=np.asarray(c,float); n=A.shape[0]-(b-a); t=np.clip((np.arange(n)-18)/(n-46),0,1); t=(t*t*(3-2*t))[:,None,None]
        c=Image.fromarray((A[:n]*(1-t)+A[b-a:]*t).clip(0,255).astype('uint8'))
    c=c.resize((round(w*S),round(h*S)),Image.LANCZOS).filter(ImageFilter.UnsharpMask(1.2,60,2)); c.putalpha(masque(c.size,r*S)); return c
# boutons 17x19
for n,f,x in (('creme','boutons-1',51),('jaune','boutons-1',298),('orange','boutons-2',55),('sarcelle','boutons-2',302)):
    save(piece(src(f),(x,29,x+98,168),17,19,1.9,(58,88)),f'bouton-{n}')
# témoins
for n,x in (('eteint',66),('allume',313)):
    p=piece(src('temoins'),(x,54,x+70,126),7.4,7.4,3.7); save(p,f'temoin-{n}')
# bouton rond : on efface le trait, il est redessiné par le code pour pouvoir tourner
k=src('bouton-rond-et-power').crop((63,43,151,133)).resize((13*S*2,13*S*2),Image.LANCZOS)
a=np.asarray(k,float).copy(); n=a.shape[0]
gy,gx=np.mgrid[0:n,0:n]-(n-1)/2; ang=np.degrees(np.arctan2(gx,-gy)); p=np.clip((24-np.abs(ang))/8,0,1)[...,None]; a=a*(1-p)+a[::-1,::-1]*p  # secteur opposé, même brossage
k=Image.fromarray(a.clip(0,255).astype('uint8')).resize((13*S,13*S),Image.LANCZOS); k=ImageEnhance.Color(k).enhance(0); k.putalpha(masque(k.size,6.5*S)); save(k,'bouton-rond')
save(piece(src('bouton-rond-et-power'),(307,27,395,150),15,19,.7),'power')
q=piece(src('curseur-et-levier'),(29,53,171,148),13,8.6,.9); al=q.getchannel('A'); q=ImageEnhance.Brightness(q.convert('RGB')).enhance(1.55); d=ImageDraw.Draw(q)
d.rectangle((1,15,50,19),fill=(246,244,238)); d.line((1,20,50,20),fill=(120,118,114)); d.line((3,0,48,0),fill=(150,150,153)); d.line((2,1,49,1),fill=(104,104,107)); q.putalpha(al); save(q,'curseur')
v=[piece(src('curseur-et-levier'),(315,27,380,174),9,24,.9),piece(src('leviers'),(72,27,136,174),9,24,.9),piece(src('leviers'),(319,27,383,174),9,24,.9)]
v[2]=v[0].transpose(Image.FLIP_TOP_BOTTOM)  # levier bas plus lisible que la photo
for i,p in enumerate(v): save(p,f'levier-v{i}'); save(p.rotate(90,expand=True),f'levier-h{i}')
# touches
t=src('touches')
b=t.crop((138,151,232,611)); b=ImageEnhance.Color(b).enhance(.45); b=ImageEnhance.Brightness(b).enhance(1.0)
def blanche(im,dy):
    c=im.resize((round(21.3*S),(107+0)*S),Image.LANCZOS); o=Image.new('RGBA',(22*S,107*S),(8,8,9,255)); m=masque((c.width,c.height+20),1.3*S).crop((0,20,c.width,c.height+20)); o.paste(c,((22*S-c.width)//2,dy),m)
    d=ImageDraw.Draw(o,'RGBA'); x0=(22*S-c.width)//2; d.rectangle((x0,0,x0+1,107*S),fill=(255,255,255,120)); d.rectangle((x0+c.width-3,0,x0+c.width-1,107*S-6),fill=(60,58,54,90)); return o
save(blanche(b,0),'touche-blanche')
p=blanche(ImageEnhance.Brightness(b).enhance(.84),0); g=Image.new('L',(1,p.height)); [g.putpixel((0,y),max(0,150-int(y*1.4))) for y in range(p.height)]; p.paste((0,0,0,255),(0,0,p.width,p.height),g.resize(p.size)); save(p,'touche-blanche-enfoncee')
n=t.crop((401,192,460,568)); n=ImageEnhance.Brightness(n).enhance(1.12); n=ImageEnhance.Color(n).enhance(.3); q=piece(Image.merge('RGB',n.split()),(0,0,59,376),13.4,58,.9); save(q,'touche-noire')
r,gg,bb,al=q.split(); q2=ImageEnhance.Brightness(Image.merge('RGB',(r,gg,bb))).enhance(.62); q2.putalpha(al); save(q2,'touche-noire-enfoncee')

rng=np.random.default_rng(106)
def grain(w,h,f):
    z=rng.normal(0,1,(h,w)); z=np.asarray(Image.fromarray(((z*32)+128).clip(0,255).astype('uint8')).filter(ImageFilter.GaussianBlur(.8)),float)-128
    return z/ max(z.std(),1e-6)*f
def F(t,w): f=ImageFont.truetype(POLICE,round(t*S*SS)); f.set_variation_by_axes([w,75]); return f
SECT=[('POWER',22,86,'b',53.5),('TRANS',89,145,'b',103.5),('HOLD',89,145,'b',130),('ARPEGGIO',148,246,'a',197),('LFO',249,310,'r',279.3),('DCO',313,464,'r',387.5),('HPF',467,492,'r',479.3),('VCF',495,604,'r',549),('VCA',607,653,'r',630),('ENV',656,728,'r',692),('CHORUS',731,787,'a',759)]
SEP=[87,146,247,311,465,493,605,654,729]
CUR=[(34,147,1),(52,147,1),(70,147,0),(227,33,0),(249,33,1),(267,33,0),(313,33,1),(331,33,0),(427,33,1),(445,33,0),(470,33,-1),(495,33,1),(513,33,0),(549,33,1),(567,33,1),(585,33,0),(634,33,0),(656,33,1),(674,33,1),(692,33,1),(710,33,0)]
C='c';L='l';R='r'
TXT=[('ON/OFF',163.3,28.5,C),('MODE',190.5,28.5,C),('RANGE',214.8,28.5,C),('RATE',236.5,28.5,C),('UP',186.5,48.5,L),('UP/DN',186.5,57.7,L),('DN',186.5,66.7,L),('1',223.3,49,C),('2',223.3,57.7,C),('3',223.3,66.2,C),
('RATE',258,28.5,C),('DELAY',277,28.5,C),('MODE',298.5,28.5,C),('AUTO',298.5,39,C),('MAN',298.5,75.7,C),('LFO',322.5,28.5,C),('PWM',340.5,28.5,C),('LFO',363,49,L),('MAN',363,57.7,L),('ENV',363,66,L),('NORMAL',401.3,79.5,C),('DN',383.3,88.6,C),('UP',420,88.6,C),('SUB',437.5,28.5,C),('NOISE',454.5,28.5,C),('FREQ',479.5,28.5,C),('FREQ',504.5,28.5,C),('RES',522.5,28.5,C),('ENV',558.6,28.5,C),('LFO',576.6,28.5,C),('KYBD',594.5,28.5,C),('ENV',618.3,40,C),('GATE',618.3,75.7,C),('LEVEL',643.5,28.5,C),('+5',633.8,37.7,R),('0',633.8,57.7,R),('-5',633.8,77.7,R),('A',665.5,28.5,C),('D',683.5,28.5,C),('S',701.6,28.5,C),('R',719.5,28.5,C),('60',672,88.6,C),('106',712,88.6,C),('OFF',743.5,28.5,C),('I',759.7,28.5,C),('II',775.7,28.5,C),
('VOLUME',43.5,118,C),('PORTAMENTO',79,118,C),('DCO',43.5,143.3,C),('VCF',61.5,143.3,C),('LFO',79.5,143.3,C),('MONO',103.5,165.2,L),('POLY I',103.5,173.5,L),('POLY II',103.5,181.6,L)]
def env(x,y,s=1): return [(x-6,y+s*3.3),(x-5,y+s*2.6),(x-3.6,y-s*2),(x-2.4,y-s*3),(x-1,y-s*1.2),(x+2,y-s*.3),(x+3.6,y+s*2.4),(x+6,y+s*3.2)]
def pulse(x,y): return [(x-6.2,y+3.2),(x-6.2,y-3),(x,y-3),(x,y+3.2),(x+6.2,y+3.2),(x+6.2,y-3)]
LIG=[[(53.5,19),(53.5,39)],[(103.5,19),(103.5,42)],[(130.5,19),(130.5,42)],[(340.5,24.8),(340.5,21.8),(385.5,21.8),(385.5,30)],[(355.5,21.8),(355.5,45)],[(417.5,30),(417.5,21.8),(437.5,21.8),(437.5,24.8)],[(540.5,33),(540.5,21.8),(558.5,21.8),(558.5,24.8)],
[(98.5,118),(125,118),(125,181.6),(121.8,181.6)],[(121.8,165.2),(125,165.2)],[(121.8,173.5),(125,173.5)],[(43.5,197),(43.5,208),(67,208)],[(61.5,197),(61.5,208)],[(79.5,197),(79.5,199.6),(96,199.6),(96,203)],
[(362.8,40),(366,35),(369.5,40.5),(373,35.5)],pulse(385.5,35.6),[(396.5,38.8),(403.5,32.4),(403.5,38.8)],pulse(417.5,35.6),env(368.5,76),env(540.5,40),env(540.5,77,-1),env(618.3,29.5),[(613,87.6),(615.4,87.6),(615.4,82.4),(621.2,82.4),(621.2,87.6),(623.6,87.6)]]
def calque(fn):
    m=Image.new('L',(W*S*SS,H*S*SS),0); fn(ImageDraw.Draw(m),m); return m.resize((W*S,H*S),Image.LANCZOS)
q=S*SS
def texte(m,t,x,y,al,taille,poids):
    f=F(taille,poids); bb=f.getbbox(t); w=bb[2]-bb[0]; cap=f.getbbox('H'); hc=cap[3]-cap[1]; pad=round(hc*.6)
    im=Image.new('L',(w+2*pad,hc+2*pad),0); ImageDraw.Draw(im).text((pad-bb[0],pad-cap[1]),t,font=f,fill=255)
    k=.17; im=im.transform(im.size,Image.AFFINE,(1,k,-k*im.height/2,0,1,0),Image.BICUBIC)
    X=x*q-{C:im.width/2,L:pad,R:im.width-pad}[al]; m.paste(255,(round(X),round(y*q-im.height/2)),im)
def rect(d,x0,y0,x1,y1,v=255): d.rectangle((round(x0*q),round(y0*q),round(x1*q)-1,round(y1*q)-1),fill=v)
def ombre(m,dy,fl): return ImageChops.offset(m,0,round(dy*S)).filter(ImageFilter.GaussianBlur(fl*S))
def facade(nom,panneau,coul,bois):
    yy=np.linspace(0,1,H*S)[:,None]; xx=np.linspace(-1,1,W*S)[None]
    lum=1.10-.22*np.clip(yy/.5,0,1)-.10*xx**2
    z=np.array(panneau,float)[None,None]*lum[...,None]+(grain(W*S,H*S,1.7)+grain(W*S,H*S,1.0))[...,None]*(1 if nom=='60' else 1.5)
    im=Image.fromarray(z.clip(0,255).astype('uint8'))
    def ink(m,c,a=1.):  # encre : garde un peu du grain et de la lumière du panneau
        l=(lum*np.ones((1,W*S)))[...,None]; e=np.array(c,float)[None,None]*(.90+.10*l/l.max())+grain(W*S,H*S,1.6)[...,None]
        im.paste(Image.fromarray(e.clip(0,255).astype('uint8')),(0,0),m.point(lambda v:int(v*a)))
    for g in 'bar':
        def f(d,m):
            for t,x0,x1,k,_ in SECT:
                if k==g: rect(d,x0,6,x1,19); rect(d,x0,97,x1,99.6)
            if g=='b': rect(d,22,97,145,99.6)
        ink(calque(f),coul[g])
    ink(calque(lambda d,m:[rect(d,x+.1,19,x+.9,97) for x in SEP]),(214,213,208))
    ink(calque(lambda d,m:[texte(m,t,x,12.6,C,9.4,680) for t,_,_,k,x in SECT if k!='b']),(250,249,245))
    ink(calque(lambda d,m:[texte(m,t,x,12.6,C,9.4,680) for t,_,_,k,x in SECT if k=='b']),(34,34,36))
    ink(calque(lambda d,m:[texte(m,t,x,y,al,7.3,600) for t,x,y,al in TXT]),(240,239,234))
    def lig(d,m):
        for p in LIG: d.line([(round(a*q),round(b*q)) for a,b in p],fill=255,width=round(.85*q),joint='curve')
        d.arc((41.5*q,65.5*q,66.5*q,90.5*q),200,340,fill=255,width=round(.8*q))
        for x,y,s in ((42.3,73.8,1),(65.7,73.8,-1)): d.polygon([(x*q-1.6*q,y*q-1*q),(x*q+1.6*q,y*q-1*q),(x*q-s*.6*q,y*q+2.4*q)],fill=255)
        # bémol et dièse
        d.line([(37.6*q,61.5*q),(37.6*q,69.5*q)],fill=255,width=round(.8*q)); d.arc((36.2*q,65.4*q,40.4*q,69.8*q),-100,95,fill=255,width=round(.8*q))
        for a in (69,71): d.line([(a*q,62*q),(a*q,70*q)],fill=255,width=round(.7*q))
        for b in (64.9,67.7): d.line([(67.4*q,(b+.4)*q),(72.6*q,(b-.4)*q)],fill=255,width=round(.8*q))
    ink(calque(lig),(236,235,230))
    def grad(fort):
        def f(d,m):
            for x,y,e in CUR:
                n=[(44-i*40/3,1) for i in range(4)] if e<0 else [(44-i*4,i%5==0) for i in range(11)]
                for yy_,g in n:
                    if bool(g)==fort: rect(d,x+1,y+yy_+.15,x+18+max(e,0),y+yy_+.85)
        return f
    ink(calque(grad(False)),(150,150,148),.85); ink(calque(grad(True)),(232,231,226))
    # fentes
    fente=calque(lambda d,m:[d.rounded_rectangle(((x+7.4)*q,(y+.2)*q,(x+11.6)*q,(y+48.8)*q),2*q,fill=255) for x,y,_ in CUR])
    bord=ImageChops.offset(fente,0,2); im.paste((120,120,122) if nom=='106' else (74,74,76),(0,0),ImageChops.subtract(bord,fente).point(lambda v:v//2)); im.paste((9,9,10),(0,0),fente)
    lum2=calque(lambda d,m:[rect(d,x+10.3,y+2.5,x+10.9,y+46.5) for x,y,_ in CUR]).filter(ImageFilter.GaussianBlur(1.2)); im.paste((52,52,55),(0,0),lum2.point(lambda v:v//2))
    d=ImageDraw.Draw(im,'RGBA')
    # écrans : verre noir encastré
    for x0,y0,x1,y1 in ((790,7,918,81),(790,86,918,100)):
        b=(x0*S-6,y0*S-6,x1*S+5,y1*S+5); d.rounded_rectangle(b,8,fill=(6,6,7,255)); d.line((b[0]+6,b[3],b[2]-6,b[3]),fill=(255,255,255,46),width=2); d.rectangle((x0*S,y0*S,x1*S-1,y1*S-1),fill=(3,8,5,255))
    # arête du panneau, creux devant le clavier
    for i in range(5*S):
        a=i/(5*S); c=int(60*(1-a)**2)+8; d.line((20*S,(103*S)+i,922*S,(103*S)+i),fill=(c,c,c+1,255))
    d.line((20*S,103*S,922*S,103*S),fill=(255,255,255,70),width=2)
    d.rectangle((20*S,108*S,922*S,111*S),fill=(4,4,5,255)); d.rectangle((128*S,108*S,922*S,220*S),fill=(5,5,6,255))
    d.line((20*S,111*S,128*S,111*S),fill=(255,255,255,60),width=2)
    d.rectangle((20*S,218*S,922*S,H*S),fill=(7,7,8,255)); d.rectangle((0,0,W*S,2*S),fill=(9,9,10,255)); d.line((20*S,2*S+1,922*S,2*S+1),fill=(255,255,255,80),width=2)
    # joues
    for x0,miroir in ((0,0),(921,1)):
        w=19*S
        if bois:
            t=src('noyer').crop((40,0,150,689)); t=t.transpose(Image.FLIP_LEFT_RIGHT) if miroir else t; t=t.resize((w,H*S),Image.LANCZOS); t=ImageEnhance.Contrast(ImageEnhance.Brightness(t).enhance(.92)).enhance(1.1)
        else:
            t=Image.fromarray((np.full((H*S,w,3),27.)+grain(w,H*S,1.8)[...,None]).clip(0,255).astype('uint8'))
        a=np.asarray(t,float); u=np.linspace(0,1,w)[None,:,None]; v=np.linspace(0,1,H*S)[:,None,None]
        e=.55+.45*np.clip(np.minimum(u,1-u)*7,0,1)**.6; a=a*e*(1.12-.3*v); hl=np.exp(-((u-.22)/.07)**2)*(20 if bois else 26)*(1-.5*v); a=a+hl
        a[:3]*=.5; a[-6:]*=.45
        im.paste(Image.fromarray(a.clip(0,255).astype('uint8')),(x0*S,0))
        o=Image.new('L',(10*S,H*S)); o.putdata([int(150*(1-i/(10*S))**2) for _ in range(H*S) for i in range(10*S)])
        if miroir: im.paste((0,0,0),(911*S,0),o.transpose(Image.FLIP_LEFT_RIGHT).point(lambda v:v//2))
        else: im.paste((0,0,0),(19*S,0),o)
    im.save(f'pieces/facade-{nom}.png',optimize=True); print(nom,im.size)
facade('60',(37,37,39),{'r':(196,62,28),'a':(24,52,140),'b':(226,224,216)},True)
facade('106',(84,85,88),{'r':(158,30,38),'a':(84,150,204),'b':(224,221,208)},False)
