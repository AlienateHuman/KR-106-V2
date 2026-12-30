# Compare les fenetres avant / apres le changement de couleurs : memes tailles, memes traits et lettres au meme endroit.
# Usage : python comparer_fenetres.py <dossier avant> <dossier apres>   (dossiers de « verif_habillage ... fenetres »)
import sys, os, numpy as np
from PIL import Image, ImageFilter
def lum(c):
    c=[v/255 for v in c]; c=[v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4 for v in c]; return .2126*c[0]+.7152*c[1]+.0722*c[2]
def contraste(a,b): a,b=sorted((lum(a),lum(b)),reverse=True); return (a+.05)/(b+.05)
echec=False
def juge(ok,t):
    global echec; echec|=not ok; print('OK    ' if ok else 'ECHEC ',';',t)
fond,vif,moyen,inactif,survol,grille=(3,8,5),(70,255,110),(50,180,78),(28,102,45),(22,72,33),(16,48,24)
for nom,a,b,mini in (('texte',vif,fond,7),('texte survole',vif,survol,7),('texte choisi',fond,vif,7),('notes de l\'aide',moyen,fond,4.5),('notes de l\'aide, survol',moyen,survol,3),('inactif',inactif,fond,2.8),
                     ('survol contre fond',survol,fond,1.65),('infobulle',(242,240,235),(8,8,9),7),('infobulle, 2e ligne',(169,167,161),(8,8,9),4.5)):
    juge(contraste(a,b)>=mini,f'contraste {nom} : {contraste(a,b):.1f} (minimum {mini})')
def erode(m): return np.asarray(Image.fromarray((m*255).astype('uint8')).filter(ImageFilter.MinFilter(5)))>0   # garde les aplats, pas les bords des lettres
av,ap=sys.argv[1:3]
for f in sorted(os.listdir(av)):
    if not f.endswith('.png') or 'human' in f: continue   # human tune tire des valeurs au hasard
    if not os.path.exists(f'{av}/{f}'): continue
    if not os.path.exists(f'{ap}/{f}'): juge(False,f'{f} absente'); continue
    A,B=[np.asarray(Image.open(f'{d}/{f}').convert('RGB'),int) for d in (av,ap)]
    if A.shape!=B.shape: juge(False,f'{f} : taille {A.shape} -> {B.shape}'); continue
    if f.startswith(('sauver','effacer','erreur')):         # texte blanc sur gris -> vert sur noir : lettres = plus qu'a mi-chemin entre le fond et 255
        L=[(I[...,1]-np.median(I[...,1]))/(255-np.median(I[...,1]))>.5 for I in (A,B)]; e=(L[0]^L[1]).sum()/max(1,L[0].sum())
        juge(e<.15,f'{f} : meme taille {A.shape[1]} x {A.shape[0]}, lettres au meme endroit, {100*e:.1f} % d\'ecart ({L[0].sum()} pixels)'); continue
    if f.startswith('survol'): d=abs(A-B).max(2)>3; d=d.any(1).sum(),d.any(0).sum(); juge(max(d)<=40,f'{f} : seule l\'icone change, {d[1]} x {d[0]} pixels'); continue
    if f.startswith(('infobulle','saisie','midi')): d=abs(A-B).max(2)>3; d=d.any(1).sum(),d.any(0).sum(); juge(d[0]<=200 and d[1]<=260,f'{f} : changement limite a {d[1]} x {d[0]} pixels'); continue
    seuil=200 if f.startswith('aide') else 150   # aide : les notes ont ete eclaircies expres (vert 128 -> 180), on ne suit que le vert vif
    lettres=[(I[...,1]>seuil)&(I[...,0]<100)&(I[...,2]<140) for I in (A,B)]
    ecart=(lettres[0]^lettres[1]).sum()/max(1,lettres[0].sum())
    S=[erode(abs(I-np.array(k)).max(2)<=1) for I,k in ((A,(0,60,0)),(B,survol))]   # ligne ou case survolee, au meme endroit
    d=(S[0]^S[1]).sum()/max(1,S[0].sum())
    if S[0].sum()+S[1].sum()>200: juge(d<.05,f'{f} : survol au meme endroit, {100*d:.1f} % d\'ecart ({S[0].sum()} pixels)')
    juge(ecart<.06,f'{f} : lettres et traits vifs au meme endroit, {100*ecart:.1f} % d\'ecart ({lettres[0].sum()} pixels)')
sys.exit(echec)
