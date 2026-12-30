# Critere 4 : chaque controle a sa place, net, de la bonne couleur, contre la maquette dessinee par Chrome. Usage :
#   python comparer_maquette.py <images de verif_habillage>/natif <images de rendre_maquette> [--types curseurs,boutons]
# Place : decalage (au dixieme de pixel d'ecran) qui superpose le mieux le controle et celui de la maquette.
# Limite du plan : 1 pixel de base. Limite plus severe ici : 1 pixel d'ecran, quand c'est plus petit.
# Nettete : contraste fin garde (100 % = autant que la maquette). Couleur : ecart moyen, sur 255.
import sys,os,collections,multiprocessing,numpy as np
from PIL import Image
cap,maq=sys.argv[1:3]; voulus=sys.argv[4].split(',') if '--types' in sys.argv else None
T={'curseurs':[(n,x,y,19,49) for n,x,y in [('BENDER DCO',34,147),('BENDER VCF',52,147),('BENDER LFO',70,147),('ARP RATE',227,33),('LFO RATE',249,33),('LFO DELAY',267,33),('DCO LFO',313,33),('PWM',331,33),('SUB',427,33),('NOISE',445,33),('HPF',470,33),('VCF FREQ',495,33),('VCF RES',513,33),('VCF ENV',549,33),('VCF LFO',567,33),('VCF KYBD',585,33),('VCA LEVEL',634,33),('ATTACK',656,33),('DECAY',674,33),('SUSTAIN',692,33),('RELEASE',710,33)]],
 'boutons':[(n,x,52,17,19) for n,x in [('TRANSPOSE',95),('HOLD',122),('ARPEGGIO',154),('PULSE',377),('SAW',393),('SUB',409),('CHORUS OFF',735),('CHORUS I',751),('CHORUS II',767)]],
 'temoins':[(n,x+3.5,42.5,10,9) for n,x in [('TRANSPOSE',95),('HOLD',122),('ARPEGGIO',154),('PULSE',377),('SAW',393),('SUB',409),('CHORUS I',751),('CHORUS II',767)]]+[('CLIP',52.5,126.5,10,10)],
 'leviers':[(n,x,y,9,24) for n,x,y in [('PORTAMENTO',92,161),('ARP MODE',175,46),('ARP RANGE',210,46),('LFO TRIG',294,46),('PWM',351,46),('VCF ENV',536,46),('VCA',614,45)]]+[('OCTAVE',389,84,24,9),('60/106',680,84,24,9)],
 'ronds':[('TUNE',46,69.5,16,16),('VOLUME',36,123.5,16,16),('PORTAMENTO',72,123.5,16,16)],'power':[('POWER',45,39,17,21)],'bender':[('BENDER',69,201,54,13)],
 'ecran':[('NOM DU SON (A11)',791,87,21,12),('WAVEFORM',830,68,48,10),('FLECHE GAUCHE',792,68,9,10),('FLECHE DROITE',907,68,9,10)],
 'icones':[('ENGRENAGE',742,76,16,16),('BANQUE',761,76,16,16)],
 'touches':[('TOUCHES %d'%i,129+i*88,111,88,107) for i in range(9)]}
def lire(d,n): return np.asarray(Image.open(os.path.join(d,n)).convert('RGB'),float)
def zone(a,x,y,w,h,s,m):
    y0,x0,y1,x1=int(y*s)-m,int(x*s)-m,int(np.ceil((y+h)*s))+m,int(np.ceil((x+w)*s))+m
    return np.pad(a,((40,40),(40,40),(0,0)),'edge')[y0+40:y1+40,x0+40:x1+40]
def decale(a,dy,dx):
    y0,x0=int(np.floor(dy)),int(np.floor(dx)); fy,fx=dy-y0,dx-x0; r=lambda j,i:np.roll(a,(j,i),(0,1))
    return (1-fy)*((1-fx)*r(y0,x0)+fx*r(y0,x0+1))+fy*((1-fx)*r(y0+1,x0)+fx*r(y0+1,x0+1))
def ecart(a,b,m):
    c=lambda z:z[m:-m,m:-m]; cout=lambda y,x:((c(a)-c(decale(b,y,x)))**2).mean()
    _,Y,X=min((cout(y,x),y,x) for y in range(-m+1,m) for x in range(-m+1,m)); return min((cout(Y+y/5,X+x/5),Y+y/5,X+x/5) for y in range(-4,5) for x in range(-4,5))[1:]
fin=lambda a:sum((np.diff(a,axis=k)**2).mean() for k in (0,1))
def mesure(cas):
        f,pct=cas; res=collections.defaultdict(list); s=pct/100
        for e in ('v0','v50','v100','eteint','appuye'):
            n=f'{f}-{pct}-{e}.png'; A,B=lire(cap,n),lire(maq,n)
            if A.shape!=B.shape: B=np.pad(B,((0,1),(0,1),(0,0)),'edge')[:A.shape[0],:A.shape[1]]
            for t,l in T.items():
                if voulus and t not in voulus or t=='touches' and e!='appuye' and e!='v0' or t!='power' and e=='eteint' and t!='temoins': continue
                for nom,x,y,w,h in l:
                    m=max(3,round(2*s)); a,b=zone(A,x,y,w,h,s,m),zone(B,x,y,w,h,s,m); ga,gb=a.mean(2),b.mean(2)
                    dy,dx=ecart(ga,gb,m); i=np.s_[m:-m,m:-m]
                    res[t].append((max(abs(dy),abs(dx)),max(abs(dy),abs(dx))/s,np.sqrt(fin(ga[i])/max(fin(gb[i]),1e-6)),abs(a[i]-b[i]).mean(),f'{nom} {f} {pct} {e}'))
        return res
if __name__=='__main__':
    res=collections.defaultdict(list)
    with multiprocessing.Pool(4) as p:
        for d in p.imap_unordered(mesure,[(f,pct) for pct in (300,200,150,125,100) for f in ('60','106')]):
            for t,r in d.items(): res[t]+=r
    echec=False
    # Poignees seules : image a 0 moins image a 100 %. Fentes et reperes fixes s'annulent.
    if not voulus:
        pire=(0,'')
        for f,pct in ((f,p) for p in (100,150,300) for f in ('60','106')):
            s=pct/100; m=max(3,round(2*s)); A,B=[lire(d,f'{f}-{pct}-v0.png')-lire(d,f'{f}-{pct}-v100.png')[:lire(d,f'{f}-{pct}-v0.png').shape[0]] for d in (cap,maq)]
            for nom,x,y,w,h in T['curseurs']+T['leviers']:
                if nom=='60/106': continue # suit la facade : meme position dans les deux images
                dy,dx=ecart(zone(A,x,y,w,h,s,m).mean(2),zone(B,x,y,w,h,s,m).mean(2),m); pire=max(pire,(max(abs(dy),abs(dx))/s,f'{nom} {f} {pct}'))
        echec|=pire[0]>1; print(f'{"PASSE" if pire[0]<=1 else "ECHEC"} poignees seules (curseurs et leviers) ; pire place {pire[0]:.2f} px base ({pire[1]})')
    for t,r in res.items():
        p,q,k,c=max(r),max(r,key=lambda z:z[1]),min(r,key=lambda z:z[2]),max(r,key=lambda z:z[3]); ok=q[1]<=1 and p[0]<=1.01 and k[2]>=.9; echec|=not ok
        print(f'{"PASSE" if ok else "ECHEC"} {t:9} {len(r):4d} comparaisons ; pire place {p[0]:.1f} px ecran ({p[4]}), {q[1]:.2f} px base ({q[4]}) ; nettete min {100*k[2]:.0f} % ({k[4]}) ; couleur (pour information, non jugee) max {c[3]:.1f} ({c[4]})')
    sys.exit(echec)
