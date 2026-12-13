#!/usr/bin/env python3
"""Prepara la ricompilazione dal TUO CD: scompatta i moduli del gioco presi dalla cartella dati installata
(FightinSpirit_data, creata dal setup) in work/unp. Poi: python3 tools/gen.py  ->  gen/*.c  ->  make
Uso: python3 tools/prepare.py <cartella FightinSpirit_data>"""
import sys, os, glob
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from unpack import unpack
src = sys.argv[1]; unp = os.environ.get('FS_UNP', 'work/unp'); os.makedirs(unp, exist_ok=True)
names = ['CdMain.bin', 'CdEngine0.bin', 'CdEngine1.bin', 'CdEngine2.bin', 'Logo.bin', 'CdEndpart.bin', 'CdLoader.bin'] + \
        sorted(os.path.basename(f) for f in glob.glob(os.path.join(src, 'Char*.aic')))
for n in names:
    d = open(os.path.join(src, n), 'rb').read()
    open(os.path.join(unp, n + '.unp'), 'wb').write(bytes(unpack(d)))
    print(n)
print('ok: ora  FS_ISO=%s python3 tools/gen.py' % src)
