# Fait dessiner la vraie maquette par Chrome, dans les memes etats que verif_habillage. Usage :
#   python rendre_maquette.py <maquette/maquette-2.html> <dossier de sortie>
# La page est servie sur ce PC seulement (127.0.0.1), avec un script ajoute a la fin ; le fichier d'origine n'est pas touche.
import http.server,os,subprocess,sys,tempfile,threading
html,out=os.path.abspath(sys.argv[1]),os.path.abspath(sys.argv[2]); os.makedirs(out,exist_ok=True); fini=threading.Event()
JS='''<script>(async()=>{while(!I['facade-60']?.complete||!Object.keys(TABLES).length||son!==0||!cv.width)await new Promise(r=>setTimeout(r,100));
await document.fonts.load('9px Seg');await new Promise(r=>setTimeout(r,500));requestAnimationFrame=()=>0;
Object.defineProperty(window,'devicePixelRatio',{value:1});
const image=async n=>{dessine();const b=await new Promise(r=>cv.toBlob(r));await fetch('/image/'+n,{method:'POST',body:b})};
for(const f of [60,106])for(const pct of [100,125,150,200,300]){z=pct/100;
 const etat=t=>{for(let i=0;i<45;i++)v[i]=t;for(const i of [20,21,22,23,24,25,27,28,32,34,35])v[i]=t>=.5?1:0;for(const i of [29,30,31,33,39])v[i]=Math.round(t*2);
  if(t==.5)v[9]=1/3;v[26]=0;v[38]=1;v[43]=f==106?1:0;v[41]=0;fondu=cible=v[43];touches.clear();appui=null;bulle=null;cv.width=Math.round(W*z);cv.height=Math.round(H*z)};
 for(const t of [0,.5,1]){etat(t);await image(`${f}-${pct}-v${t*100}`)}
 etat(1);v[38]=0;await image(`${f}-${pct}-eteint`);
 etat(0);for(const n of [0,1,2,14,15,18,27,40,41,59])touches.add(n);v[23]=1;appui={type:'btn',i:23};await image(`${f}-${pct}-appuye`)}
await fetch('/fini',{method:'POST'})})().catch(e=>fetch('/erreur',{method:'POST',body:String(e.stack)}))</script>'''
class S(http.server.SimpleHTTPRequestHandler):
    def __init__(s,*a): super().__init__(*a,directory=os.path.dirname(html))
    def log_message(s,*a): pass
    def do_GET(s):
        if s.path!='/': return super().do_GET()
        b=(open(html,encoding='utf-8').read()+JS).encode(); s.send_response(200); s.send_header('Content-Type','text/html; charset=utf-8'); s.send_header('Content-Length',str(len(b))); s.end_headers(); s.wfile.write(b)
    def do_POST(s):
        b=s.rfile.read(int(s.headers.get('Content-Length') or 0)); s.send_response(200); s.send_header('Content-Length','0'); s.end_headers()
        if s.path.startswith('/image/'): open(os.path.join(out,os.path.basename(s.path)+'.png'),'wb').write(b)
        else: print(s.path,b.decode()); fini.set()
srv=http.server.ThreadingHTTPServer(('127.0.0.1',0),S); threading.Thread(target=srv.serve_forever,daemon=True).start()
with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as d:
    p=subprocess.Popen([r'C:\Program Files\Google\Chrome\Application\chrome.exe','--headless=new','--user-data-dir='+d,'--no-first-run','--window-size=1200,800',f'http://127.0.0.1:{srv.server_port}/'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    ok=fini.wait(120); p.terminate(); p.wait()
print(len(os.listdir(out)),'images'); sys.exit(not ok)
