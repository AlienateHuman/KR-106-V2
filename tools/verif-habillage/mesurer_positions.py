# Critere 4 : place et nettete, contre la maquette. Usage :
#   python mesurer_positions.py <images de verif_habillage> <maquette/nano-banana>
# Place : decalage qui superpose le mieux chaque zone de la capture et la meme zone de la maquette,
# au dixieme de pixel d'ecran, rendu en pixels de base (limite du plan : 1). Nettete : part du contraste fin gardee
# par rapport a la maquette reduite une seule fois a la meme taille (100 % = aussi net que possible).
import sys, numpy as np
from PIL import Image
cap,maq=sys.argv[1:3]; S=4; pire=0; echecs=0; nettete=[]; opacite=[]
# Zones de la facade sans controle par-dessus : titres, textes, traits, joues, contours
ZONES={'titre POWER':(24,7,84,18),'titre ARPEGGIO':(150,7,244,18),'titre DCO':(330,7,440,18),'titre VCF':(520,7,580,18),'titre CHORUS':(733,7,786,18),
 'textes ARPEGGIO':(150,22,230,32),'textes LFO':(250,22,309,32),'textes VCF':(496,22,603,32),'textes ENV':(657,22,727,32),'formes ondes':(361,29,410,40.5),
 'NORMAL':(385,76,418,83),'60':(664,84,678,93),'106':(705,84,722,93),'VOLUME PORTAMENTO':(24,114,97,122),'MONO POLY':(102,161,124,186),'bas des sections':(148,95,787,101)}
def gris(i): return np.asarray(i.convert('L'),float)
def bords(a): return np.diff(a,axis=0)[:,:-1],np.diff(a,axis=1)[:-1]
def decale(a,dy,dx):  # sous-pixel, par interpolation
    y0,x0=int(np.floor(dy)),int(np.floor(dx)); fy,fx=dy-y0,dx-x0; r=lambda j,i:np.roll(a,(j,i),(0,1))
    return (1-fy)*((1-fx)*r(y0,x0)+fx*r(y0,x0+1))+fy*((1-fx)*r(y0+1,x0)+fx*r(y0+1,x0+1))
def decalage(a,b,m):
    c=lambda z:z[m:-m,m:-m]
    def cout(dy,dx): return ((c(a)-c(decale(b,dy,dx)))**2).mean()
    e=min(((cout(y,x),y,x) for y in range(-m+1,m) for x in range(-m+1,m)))
    f=min(((cout(e[1]+y/10,e[2]+x/10),e[1]+y/10,e[2]+x/10) for y in range(-9,10) for x in range(-9,10)))
    return f[1],f[2]
cur=Image.open(maq+'/pieces/curseur.png'); 
for mode in ('60','106'):
    ref4=Image.open(f'{maq}/pieces-plugin/facade-{mode}.png').convert('RGB'); orig4=Image.open(f'{maq}/pieces/facade-{mode}.png').convert('RGB')
    for pct in (100,125,150,200,300):
        s=pct/100; im=Image.open(f'{cap}/{mode}-{pct}-v50.png').convert('RGB'); ref=ref4.resize(im.size,Image.LANCZOS); orig=orig4.resize(im.size,Image.LANCZOS)
        ga,gr,go=gris(im),gris(ref),gris(orig); l=[]
        for n,(x0,y0,x1,y1) in ZONES.items():
            z=np.s_[int(y0*s):int(np.ceil(y1*s)),int(x0*s):int(np.ceil(x1*s))]
            d=decalage(ga[z],go[z],max(2,round(1.6*s))); l.append((max(abs(d[0]),abs(d[1]))/s,n))
            nettete.append((np.sqrt(sum((b**2).mean() for b in bords(ga[z]))/sum((b**2).mean() for b in bords(gr[z]))),f'{mode} {pct} {n}'))
        m=max(l); pire=max(pire,m[0]); echecs+=m[0]>1; print(f'facade {mode} {pct:3d} % : pire ecart {m[0]:.2f} px de base ({m[1]})')
        # curseur VCF FREQ : la capture contre le curseur pose par la formule de la maquette
        e=[]
        for v in (0,21,50,87,100):
            c=gris(Image.open(f'{cap}/{mode}-{pct}-v{v}.png')); cx,cy=495+3+6.5,33+44.5-v/100*40; k=16
            mod=Image.new('RGB',(26*k,18*k),(20,20,20)); q=cur.resize((13*k,round(8.6*k)),Image.LANCZOS); mod.paste(q,(round(6.5*k),round((9-4.3)*k)),q)
            X0,Y0=int((cx-13)*s),int((cy-9)*s); W,H=round(26*s),round(18*s)
            b=(k*(X0/s-(cx-13)),k*(Y0/s-(cy-9))); t=gris(mod.transform((W*4,H*4),Image.AFFINE,(k/s/4,0,b[0],0,k/s/4,b[1]),Image.BICUBIC).resize((W,H),Image.BOX))
            # on ne compare que le corps du curseur
            yy,xx=np.mgrid[0:H,0:W]; px,py=(X0+xx+.5)/s-cx,(Y0+yy+.5)/s-cy; w=((abs(px)<5.5)&(abs(py)<3.6)).astype(float)
            a=c[Y0:Y0+H,X0:X0+W]; best=min(((w*(a-decale(t,dy/10,dx/10))**2).sum(),dy/10/s,dx/10/s) for dy in range(-int(15*s),int(15*s)+1,1) for dx in range(-int(12*s),int(12*s)+1,2))
            e.append((max(abs(best[1]),abs(best[2])),v,best[1:],a.max()))
            # opacite : contraste du corps du curseur, capture contre modele (une poignee pale baisse ce rapport)
            q=decale(t,best[1]*s,best[2]*s); k2=w>0; opacite.append((a[k2].std()/q[k2].std(),f'{mode} {pct} v{v}'))
        m=max(e); pire=max(pire,m[0]); echecs+=m[0]>1; print(f'curseur {mode} {pct:3d} % : pire ecart {m[0]:.2f} px de base (valeur {m[1]} %), trait le plus clair {min(x[3] for x in e):.0f}/255')
nettete.sort(); print('nettete la plus basse :',', '.join(f'{100*a:.0f} % ({n})' for a,n in nettete[:3]))
opacite.sort(); print(f'curseur, contraste garde : {100*opacite[0][0]:.0f} % ({opacite[0][1]}) a {100*opacite[-1][0]:.0f} %')
flou=nettete[0][0]<.9 or opacite[0][0]<.9
print('PIRE ECART %.2f px de base'%pire,'; ECHEC' if echecs or flou else '; PASSE'); sys.exit(bool(echecs or flou))
