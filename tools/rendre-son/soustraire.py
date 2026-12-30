"""Soustrait deux dossiers de rendre_son (*.raw, flottants 32 bits) ou deux fichiers .wav 24 bits.
Usage : python soustraire.py <avant> <apres>. Sort en erreur si un seul echantillon differe."""
import sys, pathlib, wave
import numpy as np

def lire(p):
    if p.suffix == ".raw":
        return np.fromfile(p, "<f4").astype(np.float64)
    with wave.open(str(p)) as w:
        b = np.frombuffer(w.readframes(w.getnframes()), np.uint8).reshape(-1, 3).astype(np.int32)
    v = b[:, 0] | b[:, 1] << 8 | b[:, 2] << 16
    return np.where(v >= 1 << 23, v - (1 << 24), v) / 8388608.0

a, b = map(pathlib.Path, sys.argv[1:3])
paires = [(a, b)] if a.is_file() else [(p, b / p.name) for p in sorted(a.glob("*.raw"))]
mal = 0 if paires else 1
for p, q in paires:
    x, y = lire(p), lire(q)
    if len(x) != len(y) or len(x) == 0:
        print(p.name, "longueurs differentes", len(x), len(y)); mal += 1; continue
    d = np.abs(x - y); mal += d.max() > 0
    db = lambda v: "silence total" if v == 0 else f"{20 * np.log10(v):.1f} dB"
    print(f"{p.name:24} {len(x)} echantillons, crete du son {db(np.abs(x).max())}, plus grande difference {db(d.max())}, {int((d > 0).sum())} differents")
print("DIFFERENCE NULLE" if mal == 0 else f"{mal} fichier(s) differents")
sys.exit(int(mal > 0))
