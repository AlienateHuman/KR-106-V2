"""Rendus REAPER : <dossier>/<cas>-O1|O2|V1|V2.wav (flottants 32 bits). O = original, V = KR-106 V2.
Le plancher est l'original compare a lui-meme. Usage : python comparer_reaper.py <dossier>"""
import sys, pathlib
import numpy as np
d = pathlib.Path(sys.argv[1]); mal = n = 0
def lire(p):
    b = p.read_bytes(); i = b.index(b"data"); return np.frombuffer(b[i + 8:i + 8 + int.from_bytes(b[i + 4:i + 8], "little")], "<f4").astype(float)
db = lambda v: "zero" if v == 0 else f"{20 * np.log10(v):.1f} dB"
for p in sorted(d.glob("*-O1.wav")):
    cas = p.name[:-7]; x = {k: lire(d / f"{cas}-{k}.wav") for k in ("O1", "O2", "V1", "V2")}
    e = lambda a, b: np.abs(x[a] - x[b]).max()
    plancher, ecart = e("O1", "O2"), max(e("O1", "V1"), e("O2", "V2")); n += 1
    ok = np.abs(x["O1"]).max() > 0.01 and ecart <= plancher * 1.42; mal += not ok
    print(f"{'OK   ' if ok else 'ECHEC'} {cas:18} crete {db(np.abs(x['O1']).max())} ; original contre lui-meme {db(plancher)} ; V2 contre original {db(e('O1','V1'))} et {db(e('O2','V2'))}")
print("TOUT PASSE" if n and not mal else "ECHEC"); sys.exit(bool(mal or not n))
