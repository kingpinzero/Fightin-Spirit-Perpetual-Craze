# Perpetual Craze: dalla foto dello schermo (unica nota) a 320x256, 32 colori -> src/tribute_data.c
import cv2, numpy as np, sys
im = cv2.imread(sys.argv[1])
d = cv2.bilateralFilter(im, 9, 40, 9)
d = cv2.fastNlMeansDenoisingColored(d, None, 6, 6, 7, 21)
s = cv2.resize(d, (320, 256), interpolation=cv2.INTER_AREA)
bl = cv2.GaussianBlur(s, (0, 0), 1.0); s = cv2.addWeighted(s, 1.8, bl, -0.8, 0)
s = np.vstack([np.zeros((5, 320, 3), np.uint8), s[:-5]])          # PERPETUAL lontano dal bordo
Z = s.reshape(-1, 3).astype(np.float32)
cv2.setRNGSeed(1)
_, lab, cen = cv2.kmeans(Z, 32, None, (cv2.TERM_CRITERIA_EPS + cv2.TERM_CRITERIA_MAX_ITER, 30, 0.5), 4, cv2.KMEANS_PP_CENTERS)
cen = cen.astype(np.uint8); L = lab.reshape(256, 320); out = L.copy()
for y in range(1, 255):
    for x in range(1, 319):
        c = np.bincount(L[y-1:y+2, x-1:x+2].flatten())
        if c[L[y, x]] <= 1: out[y, x] = c.argmax()
# il nero del cielo esattamente nero (indice 0)
k = int(np.argmin(cen.astype(int).sum(1))); cen[k] = 0
order = [k] + [i for i in range(32) if i != k]; inv = {o: i for i, o in enumerate(order)}
pal = cen[order]; idx = np.vectorize(inv.get)(out).astype(np.uint8)
with open(sys.argv[2], 'w') as f:
    f.write('/* Perpetual Craze: tributo al titolo provvisorio, ricostruito dalla foto dello schermo (tools/tribute.py) */\n#include <stdint.h>\n')
    f.write('const uint32_t tribute_pal[32] = {' + ','.join('0x%06x' % ((int(c[2]) << 16) | (int(c[1]) << 8) | int(c[0])) for c in pal) + '};\n')
    f.write('const uint8_t tribute_px[256 * 320] = {\n')
    b = idx.flatten()
    for i in range(0, len(b), 40): f.write(','.join(str(v) for v in b[i:i+40]) + ',\n')
    f.write('};\n')
cv2.imwrite('/tmp/pc/trib.png', cv2.resize(pal[idx][:, :, ::-1][:, :, ::-1], (640, 512), interpolation=cv2.INTER_NEAREST))
