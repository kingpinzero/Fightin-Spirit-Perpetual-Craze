# Logo e icona del progetto: pixel art originale, disegnata da questo programma (niente grafica del gioco ne' del vecchio Perpetual Craze)
# Usa il drago, la luna e i lottatori di tools/tribute.py.   Uso: python3 tools/logo.py CARTELLA_CARATTERI
import sys, os, shutil, numpy as np
from PIL import Image
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'tribute.py')).read()
a, b, c, d, e = (src.index(k) for k in ('# cielo', 'CX,CY,R=', '# rocce', '# --- scritte', 'P1=scritta('))
NO = 63; g = {}; exec(src[:a] + src[b:c].replace('# luna', 'I[:]=%d' % NO, 1).replace('I[al&(D<.62-(d-59)/46)]=7', 'pass'), g)      # solo luna, drago e lottatori, senza cielo
PAL = np.zeros((64, 4), np.uint8); PAL[:32, :3] = g['P']; PAL[:32, 3] = 255
for i, h in enumerate(('fffbe0', 'ffe45c', 'ffb52a', 'ff7a1c', 'e83a1a', 'a81420', '5c0a20')): PAL[32 + i] = [int(h[j:j + 2], 16) for j in (0, 2, 4)] + [255]
S = g['I'].copy(); CX, CY = g['CX'], g['CY']; exec(src[d:e], g); giro = g['giro']
W, H = 760, 230; B = g['B']; Y, X = np.mgrid[0:H, 0:W]; D = B[Y % 4, X % 4]; g.update(W=W, H=H); L = np.full((H, W), NO)
def sfuma(v, l): v = np.clip(v, 0, .9999) * (len(l) - 1); i = v.astype(int); return np.array(l)[np.clip(i + ((v - i) > D), 0, len(l) - 1)]
sm = lambda m, y, x: np.roll(m, (y, x), (0, 1))
ox, oy = 380 - CX, 100 - CY      # l'emblema al centro
y0 = max(0, -oy); T = S[y0:y0 + H - max(0, oy)]; L[max(0, oy):max(0, oy) + T.shape[0], ox:ox + 320] = T
F = g['CAR'] + 'knewave.ttf'
def parola(t, x, y, l, h, col, bordo, alone, arco):
    m = g['scritta'](t, F, h, x, y, l, arco=arco, obl=.14); s = np.zeros_like(m)
    for k in range(1, 8): s |= sm(m, k, k * 2 // 3)
    o = giro(m | s, 5); L[giro(o, 2)] = 0; L[o] = 20; L[giro(m | s, 3)] = 0; q = s & ~m; L[q] = bordo[0]; L[q & (sm(m, 2, 1) | sm(m, 1, 1) | sm(m, 3, 2))] = bordo[1]
    u = (X - x) / l * 2 - 1; v = (Y - y) / (h * (1 + arco * u * u)); L[m] = sfuma(v, col)[m]
    su = m & ~sm(m, 2, 0); L[su] = 20; L[m & ~sm(m, 0, 1)] = alone; L[m & ~sm(m, -2, -1) & ~su] = bordo[1]
parola("FIGHTIN'", 19, 84, 314, 82, [32, 33, 33, 34, 34, 35, 36, 36], (38, 37), 33, .10)
parola('SPIRIT', 436, 84, 298, 82, [20, 21, 21, 22, 22, 23, 24, 24], (25, 24), 21, .10)
def riga(t, x, y, l, h, c):
    m = g['scritta'](t, g['CAR'] + 'bungee.ttf', h, x, y, l, sp=1); L[giro(m | sm(m, 2, 0), 3)] = 0; L[sm(m, 2, 0)] = c[1]; L[m] = c[0]
riga('CD32 REMASTER', 60, 203, 196, 17, (12, 29)); riga('PERPETUAL CRAZE TRIBUTE', 290, 203, 410, 17, (27, 29))
for x, y, q in ((60, 96, 8), (286, 108, 6), (478, 98, 7), (690, 118, 8)):      # scintille
    L[y, x - q:x + q + 1] = 20; L[y - q:y + q + 1, x] = 20; L[y - 2:y + 3, x - 1:x + 2] = 20; L[y - 1:y + 2, x - 2:x + 3] = 20
Image.fromarray(PAL[L]).save('art/logo.png'); shutil.copy('art/logo.png', 'docs/logo.png')
# icona: l'emblema dentro il cielo viola
q = 100; E = S[CY - q:CY + q, CX - q + 6:CX + q + 6].copy(); yy, xx = np.mgrid[0:2 * q, 0:2 * q]; g2 = np.clip(yy / (2. * q), 0, .999) * 6; l = np.array([1, 2, 3, 4, 5, 6, 7]); k = g2.astype(int)
ang = np.hypot(np.maximum(np.abs(xx - q + .5) - (q - 34), 0), np.maximum(np.abs(yy - q + .5) - (q - 34), 0)); cielo = l[k + ((g2 - k) > B[yy % 4, xx % 4])]
E = np.where(E == NO, cielo, E); E[ang > 28] = 20; E[ang > 31] = 1; E[ang > 34] = NO
im = Image.fromarray(PAL[E]); im = im.resize((800, 800), Image.NEAREST).resize((256, 256), Image.LANCZOS); im.save('art/icon.png')
im.save('win/icon.ico', sizes=[(n, n) for n in (16, 24, 32, 48, 64, 128, 256)])
with open('src/setup_art.c', 'w') as f:
    f.write('/* logo e icona originali (tools/logo.py) */\n')
    for n in ('logo', 'icon'):
        z = open('art/%s.png' % n, 'rb').read(); f.write('const unsigned char art_%s[] = {\n' % n)
        for i in range(0, len(z), 32): f.write(','.join(map(str, z[i:i + 32])) + ',\n')
        f.write('};\nconst unsigned int art_%s_size = %d;\n' % (n, len(z)))
