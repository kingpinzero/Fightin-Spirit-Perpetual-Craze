#!/usr/bin/env python3
# genera il C ricompilato per tutti i moduli noti di Fightin' Spirit CD32
import sys, struct, os, glob
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from shunk import parse
import m68k2c as T

U = os.environ.get('FS_UNP', 'work/unp') + '/'
ISO = os.environ.get('FS_ISO', 'work/data') + '/'
OUT = os.environ.get('FS_GEN', 'gen')
os.makedirs(OUT, exist_ok=True)

def hunkfile_image(path, bases):
    """FSCD: vero file hunk AmigaDOS"""
    d = open(path, 'rb').read(); p = 0
    L = lambda o: struct.unpack('>I', d[o:o+4])[0]
    p = 8; n = L(p); p += 4; first, last = L(p), L(p+4); p += 8
    sizes = []
    for i in range(first, last + 1): sizes.append((L(p) & 0x3FFFFFFF) * 4); p += 4
    code = None; hidx = 0
    while p < len(d):
        t = L(p) & 0x3FFFFFFF; p += 4
        if t in (0x3E9, 0x3EA):
            sz = L(p) * 4; p += 4
            if hidx == 0: code = bytearray(d[p:p+sz])
            p += sz
        elif t == 0x3EB: p += 4
        elif t == 0x3EC:
            while True:
                c = L(p); p += 4
                if not c: break
                tg = L(p); p += 4
                for k in range(c):
                    o = L(p); p += 4
                    if hidx == 0: struct.pack_into('>I', code, o, (struct.unpack('>I', code[o:o+4])[0] + bases[tg]) & 0xFFFFFFFF)
        elif t == 0x3F2: hidx += 1
        else: break
    return bytes(code)

def overlay_image(name, base):
    h_, r = parse(open(U + name + '.bin.unp', 'rb').read(), False)
    code = bytearray(h_[0][1]); bases = [base, base + len(code)]
    seeds = {base}
    for src, tgt, offs in r:
        if src != 0: continue
        for o in offs:
            v = (struct.unpack('>I', code[o:o+4])[0] + bases[tgt]) & 0xFFFFFFFF
            struct.pack_into('>I', code, o, v)
            if tgt == 0: seeds.add(v)
    return bytes(code), seeds

def fnv(b):
    h = 0xcbf29ce484222325
    for x in b: h = ((h ^ x) * 0x100000001b3) & 0xFFFFFFFFFFFFFFFF
    return h

images = []
fscd = hunkfile_image(ISO + 'FSCD', [0x1208, 0x2db88, 0xe1fc0, 0x195e58])
images.append((T.Image('FSCD', 0x1208, fscd), {0x1208}))
for name in ['CdMain', 'CdEngine0', 'CdEngine1', 'CdEngine2', 'Logo', 'CdEndpart']:
    code, seeds = overlay_image(name, 0x2db88)
    images.append((T.Image(name, 0x2db88, code), seeds))
images.append((T.Image('CdLoader', 0x1637c0, open(U + 'CdLoader.bin.unp', 'rb').read()), {0x1637c0}))
for f in sorted(glob.glob(U + 'Char*.aic.unp')):
    nm = os.path.basename(f).split('.')[0] + 'aic'
    images.append((T.Image(nm, 0x1837c0, open(f, 'rb').read()), set()))

for f in sorted(glob.glob('extra/*.bin')):
    nm = os.path.basename(f)[:-4]; base = int(nm.split('_')[-1], 16)
    images.append((T.Image(nm.split('_')[0], base, open(f, 'rb').read()), set()))

misses = set()
if os.path.exists('misses.txt'):
    for l in open('misses.txt'):
        l = l.strip()
        if l: misses.add(int(l, 16))

total_blocks = total_instr = 0
names = []
for img, seeds in images:
    seeds = set(seeds) | {m for m in misses if img.has(m)}
    blocks = T.discover(img, seeds)
    if not blocks: continue
    names.append(img.name)
    with open('%s/gen_%s.c' % (OUT, img.name), 'w') as f:
        f.write('#include "rt.h"\n#include <stdint.h>\n')
        for a in sorted(blocks):
            body, ln = blocks[a]
            f.write('static int B_%06x(void) { cc_t cc; cc_load(&cc);\n%s\n}\n' % (a, '\n'.join(body)))
            total_instr += sum(1 for x in body if x.startswith('{'))
        f.write('const block_t blocks_%s[] = {\n' % img.name)
        for a in sorted(blocks):
            body, ln = blocks[a]
            o = a - img.base
            f.write('{0x%06x, %d, 0x%016xull, B_%06x},\n' % (a, ln, fnv(img.data[o:o+ln]), a))
        f.write('{0, 0, 0, 0}};\n')
    total_blocks += len(blocks)
    print('%-12s %6d blocchi' % (img.name, len(blocks)))
with open(OUT + '/gen_index.c', 'w') as f:
    f.write('#include "rt.h"\n')
    for n in names: f.write('extern const block_t blocks_%s[];\n' % n)
    f.write('const block_t *all_blocks[] = {%s, 0};\n' % ', '.join('blocks_' + n for n in names))
    f.write('const char *all_block_names[] = {%s, 0};\n' % ', '.join('"%s"' % n for n in names))
print('totale', total_blocks, 'blocchi,', total_instr, 'istruzioni tradotte; istruzioni non supportate distinte:', len(T.unsupported_at))
