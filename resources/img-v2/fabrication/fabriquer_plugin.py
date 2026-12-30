# Façades du vrai plugin : mêmes dessins que fabriquer.py (maquette 2), avec deux différences seulement :
#   1. police libre Mona Sans (OFL, dossier police/) au lieu de Bahnschrift ;
#   2. repères des curseurs absents (le plugin les dessine lui-même, ils changent en mode synchro).
# Sorties dans pieces-plugin/ ; les pièces de la maquette (pieces/) ne sont jamais réécrites.
# Usage : python fabriquer_plugin.py
import numpy as np
from PIL import Image, ImageFilter
code=open('fabriquer.py',encoding='utf-8').read()
def change(a,b):
    global code
    assert code.count(a)==1,(a,code.count(a)); code=code.replace(a,b)
change("POLICE='C:/Windows/Fonts/bahnschrift.ttf'","POLICE='police/pane-sans-var.woff2'")
change("f.set_variation_by_axes([w,75])","f.set_variation_by_axes([75,min(900,w+GRAS)])")   # axes de Mona Sans : largeur, graisse
change("round(t*S*SS)","round(t*S*SS*TAILLE)")
change("if bool(g)==fort: rect(","if False: rect(")   # même nombre de tirages de grain : le reste de l'image ne bouge pas
code=code.replace("pieces/","pieces-plugin/")
GRAS=40; TAILLE=.973   # même hauteur de capitale que la maquette (mesurée : 284 contre 292)
exec(compile(code,'fabriquer.py','exec'))
# Pièces du plugin : l'ombre de la maquette est déjà dans l'image (flou 2.6 = écart type 1.3, décalage 1.7), marge M de 5 px de base.
M=5*S
from PIL import ImageDraw
P=lambda n: Image.open(f'pieces-plugin/{n}.png').convert('RGBA')
def ombree(c,force,sortie):
    a=Image.new('L',(c.width+2*M,c.height+2*M)); a.paste(c.getchannel('A'),(M,M+round(1.7*S)))
    o=Image.new('RGBA',a.size); o.putalpha(a.filter(ImageFilter.GaussianBlur(1.3*S)).point(lambda v:round(v*force))); o.alpha_composite(c,(M,M)); o.save(f'pieces-plugin/{sortie}-ombre.png',optimize=True)
def voile(c,boite,rayon,force):   # voile noir de la maquette (bouton enfoncé, POWER éteint)
    v=Image.new('RGBA',c.size); m=Image.new('L',(c.width*4,c.height*4)); ImageDraw.Draw(m).rounded_rectangle([q*S*4 for q in boite],rayon*S*4,fill=round(255*force))
    v.putalpha(m.resize(c.size,Image.LANCZOS)); r=Image.alpha_composite(c,v); return r
ombree(P('curseur'),.75,'curseur')
ombree(P('curseur').resize((round(10.8*S),14*S),Image.LANCZOS).rotate(-90,expand=True),.7,'molette')   # bender : le curseur couché
for n in ('creme','jaune','orange','sarcelle'):
    ombree(P(f'bouton-{n}'),.55,f'bouton-{n}'); ombree(voile(P(f'bouton-{n}'),(.6,.6,16.4,18.4),1.6,.16),.25,f'bouton-{n}-enfonce')
for n in ('v0','v1','v2','h0','h1','h2'): ombree(P(f'levier-{n}'),.35,f'levier-{n}')
ombree(P('bouton-rond'),.6,'bouton-rond'); ombree(P('power'),.5,'power'); ombree(voile(P('power'),(4.5,3.5,10.5,6.5),0,.72),.5,'power-eteint')
ombree(P('touche-noire'),.75,'touche-noire'); ombree(P('touche-noire-enfoncee'),.35,'touche-noire-enfoncee')
# témoin allumé avec son halo (rayon 10 px de base) ; l'image fait 21 x 21 px de base, témoin au centre
# La maquette AJOUTE la lumiere du halo. Un PNG ne sait que melanger : on ajoute sur le temoin, et autour on choisit
# la couleur et l'opacite qui donnent le meme resultat sur un fond gris de 60 (entre les facades 60 et 106).
n=21*S; y,x=np.mgrid[0:n,0:n]-(n-1)/2; h=np.clip((np.hypot(x,y)/S-1)/9,0,1); a=.42*(1-h); plus=np.dstack([255*a,(60-20*h)*a,(40-10*h)*a])
t=Image.new('RGBA',(n,n)); l=P('temoin-allume'); t.alpha_composite(l,((n-l.width)//2,)*2); t=np.asarray(t,float); at=t[...,3:]/255
ah=plus[...,:1]/195; ch=60+plus/np.maximum(ah,1e-6); ao=at+ah*(1-at); co=(np.minimum(t[...,:3]+plus,255)*at+ch*ah*(1-at))/np.maximum(ao,1e-6)
Image.fromarray(np.dstack([co,255*ao]).round().clip(0,255).astype('uint8'),'RGBA').save('pieces-plugin/temoin-allume-halo.png',optimize=True)
