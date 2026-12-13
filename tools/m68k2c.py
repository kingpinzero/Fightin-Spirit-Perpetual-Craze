#!/usr/bin/env python3
# Ricompilatore statico 68020 -> C per Fightin' Spirit CD32 (proof of concept)
# Input: immagini di codice rilocate (dai file della ISO) + punti di ingresso. Output: funzioni C per blocco base.
import struct, sys

class Unsupported(Exception): pass

SZ = {1: 8, 2: 16, 4: 32}
MASK = {1: '0xFFu', 2: '0xFFFFu', 4: '0xFFFFFFFFu'}

class Image:
    def __init__(self, name, base, data):
        self.name, self.base, self.data = name, base, data
    def has(self, a, n=2): return self.base <= a and a + n <= self.base + len(self.data)
    def w(self, a):
        if not self.has(a): raise Unsupported('fuori immagine %x' % a)
        o = a - self.base; return (self.data[o] << 8) | self.data[o + 1]
    def l(self, a): return (self.w(a) << 16) | self.w(a + 2)

def s8(v): return v - 0x100 if v & 0x80 else v
def s16(v): return v - 0x10000 if v & 0x8000 else v
def s32(v): return v - 0x100000000 if v & 0x80000000 else v
def h(v): return '0x%Xu' % (v & 0xFFFFFFFF)

class EA:
    def __init__(s, kind, reg=None, addr=None, imm=None):
        s.kind, s.reg, s.addr, s.imm = kind, reg, addr, imm
    def rd(s, sz):
        if s.kind == 'd': return 'D[%d]' % s.reg if sz == 4 else '(D[%d] & %s)' % (s.reg, MASK[sz])
        if s.kind == 'a': return 'A[%d]' % s.reg if sz == 4 else '(A[%d] & %s)' % (s.reg, MASK[sz])
        if s.kind == 'm': return 'RD%d(%s)' % (SZ[sz], s.addr)
        if s.kind == 'i': return h(s.imm & (0xFFFFFFFF if sz == 4 else (1 << SZ[sz]) - 1))
        raise Unsupported('rd')
    def wr(s, sz, v):
        if s.kind == 'd':
            if sz == 4: return 'D[%d] = %s;' % (s.reg, v)
            return 'D[%d] = (D[%d] & ~%s) | ((%s) & %s);' % (s.reg, s.reg, MASK[sz], v, MASK[sz])
        if s.kind == 'a': return 'A[%d] = %s;' % (s.reg, v)
        if s.kind == 'm': return 'WR%d(%s, %s);' % (SZ[sz], s.addr, v)
        raise Unsupported('wr')

class Ctx:
    def __init__(s, img, pc):
        s.img, s.pc = img, pc
        s.p = pc + 2
        s.op = img.w(pc)
        s.lines = []
        s.n = 0
        s.flow = 'next'      # next | jump | cond | call | dyn | exc | end
        s.target = None
        s.cond = None
    def ext16(s): v = s.img.w(s.p); s.p += 2; return v
    def ext32(s): v = s.img.l(s.p); s.p += 4; return v
    def tmp(s): s.n += 1; return 't%d' % s.n
    def emit(s, x): s.lines.append(x)
    @property
    def nxt(s): return s.p

    def index_expr(s, ext):
        r = (ext >> 12) & 7
        reg = ('A[%d]' if ext & 0x8000 else 'D[%d]') % r
        if not ext & 0x800: reg = 'SX16(%s)' % reg
        sc = (ext >> 9) & 3
        return '(%s << %d)' % (reg, sc) if sc else reg

    def ea_index(s, base_expr):
        extpos = s.p
        ext = s.ext16()
        if not ext & 0x100:  # formato breve
            return '(%s + %s + %s)' % (base_expr(extpos), s.index_expr(ext), h(s8(ext & 0xFF)))
        bs, is_, bds, iis = (ext >> 7) & 1, (ext >> 6) & 1, (ext >> 4) & 3, ext & 7
        if bds == 0: raise Unsupported('bd riservato')
        bd = 0 if bds == 1 else s16(s.ext16()) if bds == 2 else s32(s.ext32())
        base = '0u' if bs else base_expr(extpos)
        idx = '0u' if is_ else s.index_expr(ext)
        def od():
            if (iis & 3) == 2: return h(s16(s.ext16()))
            if (iis & 3) == 3: return h(s.ext32())
            return '0u'
        if iis == 0: return '(%s + %s + %s)' % (base, idx, h(bd))
        if is_ and iis > 3: raise Unsupported('iis')
        if iis < 4:   # pre-indicizzato
            return '(RD32(%s + %s + %s) + %s)' % (base, idx, h(bd), od())
        return '(RD32(%s + %s) + %s + %s)' % (base, h(bd), idx, od())

    def ea(s, mode, reg, sz, allow=None):
        """decodifica EA; emette le istruzioni con effetti collaterali; ritorna EA"""
        if mode == 0: return EA('d', reg)
        if mode == 1: return EA('a', reg)
        if mode in (2, 3, 4, 5, 6):
            t = s.tmp()
            if mode == 2: s.emit('uint32_t %s = A[%d];' % (t, reg))
            elif mode == 3:
                step = 2 if (sz == 1 and reg == 7) else sz
                s.emit('uint32_t %s = A[%d]; A[%d] += %d;' % (t, reg, reg, step))
            elif mode == 4:
                step = 2 if (sz == 1 and reg == 7) else sz
                s.emit('A[%d] -= %d; uint32_t %s = A[%d];' % (reg, step, t, reg))
            elif mode == 5: s.emit('uint32_t %s = A[%d] + %s;' % (t, reg, h(s16(s.ext16()))))
            else: s.emit('uint32_t %s = %s;' % (t, s.ea_index(lambda _p: 'A[%d]' % reg)))
            return EA('m', addr=t)
        if mode == 7:
            t = s.tmp()
            if reg == 0: s.emit('uint32_t %s = %s;' % (t, h(s16(s.ext16()))))
            elif reg == 1: s.emit('uint32_t %s = %s;' % (t, h(s.ext32())))
            elif reg == 2: p = s.p; s.emit('uint32_t %s = %s;' % (t, h(p + s16(s.ext16()))))
            elif reg == 3: s.emit('uint32_t %s = %s;' % (t, s.ea_index(lambda p: h(p))))
            elif reg == 4:
                if sz == 1: return EA('i', imm=s.ext16() & 0xFF)
                if sz == 2: return EA('i', imm=s.ext16())
                if sz == 4: return EA('i', imm=s.ext32())
                raise Unsupported('imm')
            else: raise Unsupported('mode7 %d' % reg)
            return EA('m', addr=t)
        raise Unsupported('mode')

    def ea_addr(s, mode, reg):
        """indirizzo di controllo (LEA/PEA/JMP/JSR): ritorna espressione C"""
        if mode == 2: return 'A[%d]' % reg
        if mode == 5: return '(A[%d] + %s)' % (reg, h(s16(s.ext16())))
        if mode == 6: return s.ea_index(lambda _p: 'A[%d]' % reg)
        if mode == 7:
            if reg == 0: return h(s16(s.ext16()))
            if reg == 1: return h(s.ext32())
            if reg == 2: p = s.p; return h(p + s16(s.ext16()))
            if reg == 3: return s.ea_index(lambda p: h(p))
        raise Unsupported('ea_addr')

    def static_target(s, mode, reg):
        """per JMP/JSR con destinazione costante"""
        save = s.p
        try:
            if mode == 7 and reg == 1: return s.img.l(s.p)
            if mode == 7 and reg == 2: return (s.p + s16(s.img.w(s.p))) & 0xFFFFFFFF
            if mode == 7 and reg == 0: return s16(s.img.w(s.p)) & 0xFFFFFFFF
        finally: s.p = save
        return None

SIZE2 = {0: 1, 1: 2, 2: 4}

def translate(c):
    op = c.op
    g = op >> 12
    E = c.emit
    if g == 0: return tr_group0(c)
    if g in (1, 2, 3):   # MOVE / MOVEA
        sz = {1: 1, 3: 2, 2: 4}[g]
        src = c.ea((op >> 3) & 7, op & 7, sz)
        v = c.tmp(); E('uint32_t %s = %s;' % (v, src.rd(sz)))
        dmode, dreg = (op >> 6) & 7, (op >> 9) & 7
        if dmode == 1:
            if sz == 1: raise Unsupported('movea.b')
            E('A[%d] = %s;' % (dreg, 'SX16(%s)' % v if sz == 2 else v)); return
        dst = c.ea(dmode, dreg, sz)
        if dst.kind == 'i': raise Unsupported('move a imm')
        E(dst.wr(sz, v)); E('f_logic(&cc, %d, %s);' % (sz, v)); return
    if g == 4: return tr_group4(c)
    if g == 5: return tr_group5(c)
    if g == 6:   # Bcc / BRA / BSR
        cc = (op >> 8) & 15; d = op & 0xFF
        base = c.pc + 2
        if d == 0: d = s16(c.ext16())
        elif d == 0xFF: d = s32(c.ext32())
        else: d = s8(d)
        tgt = (base + d) & 0xFFFFFFFF
        if cc == 0: c.flow, c.target = 'jump', tgt; return
        if cc == 1: E('A[7] -= 4; WR32(A[7], %s);' % h(c.nxt)); c.flow, c.target = 'call', tgt; return
        c.flow, c.target, c.cond = 'cond', tgt, 'cond(&cc, %d)' % cc; return
    if g == 7:
        if op & 0x100: raise Unsupported('moveq invalido')
        r = (op >> 9) & 7; v = s8(op & 0xFF) & 0xFFFFFFFF
        E('D[%d] = %s; f_logic(&cc, 4, %s);' % (r, h(v), h(v))); return
    if g in (8, 9, 11, 12, 13): return tr_arith(c)
    if g == 14: return tr_shift(c)
    raise Unsupported('linea %X' % g)

def tr_group0(c):
    op = c.op; E = c.emit
    if op & 0x100 or (op >> 8) == 8:   # bit ops
        dyn = op & 0x100
        if dyn and ((op >> 3) & 7) == 1: raise Unsupported('movep')
        kind = (op >> 6) & 3       # 0 btst 1 bchg 2 bclr 3 bset
        if dyn: bit = 'D[%d]' % ((op >> 9) & 7)
        else: bit = h(c.ext16() & 0xFF)
        mode, reg = (op >> 3) & 7, op & 7
        sz = 4 if mode == 0 else 1
        dst = c.ea(mode, reg, sz)
        mod = 31 if sz == 4 else 7
        t = c.tmp(); E('uint32_t %s = 1u << (%s & %d);' % (t, bit, mod))
        v = c.tmp(); E('uint32_t %s = %s;' % (v, dst.rd(sz)))
        E('cc.z = (%s & %s) == 0;' % (v, t))
        if kind == 1: E(dst.wr(sz, '%s ^ %s' % (v, t)))
        elif kind == 2: E(dst.wr(sz, '%s & ~%s' % (v, t)))
        elif kind == 3: E(dst.wr(sz, '%s | %s' % (v, t)))
        return
    sub = (op >> 9) & 7
    szc = (op >> 6) & 3
    if szc == 3: raise Unsupported('cas/cmp2/chk2')
    sz = SIZE2[szc]
    mode, reg = (op >> 3) & 7, op & 7
    if sub in (0, 1, 5) and mode == 7 and reg == 4:   # ORI/ANDI/EORI a CCR/SR
        imm = c.ext16()
        opc = {0: '|', 1: '&', 5: '^'}[sub]
        if sz == 1:
            E('cc_save(&cc); cpu.sr = (cpu.sr & 0xFF00) | ((cpu.sr %s %s) & 0x1F); cc_load(&cc);' % (opc, h(imm & 0xFF)))
            return
        E('if (!SUPER) EXC2(8, %s, %s, K);' % (h(c.pc), h(c.pc)))
        E('cc_save(&cc); cpu_set_sr(cpu.sr %s %s); cc_load(&cc);' % (opc, h(imm)))
        c.flow = 'end'; return
    if sub == 7: raise Unsupported('moves')
    imm = c.ext16() & 0xFF if sz == 1 else c.ext16() if sz == 2 else c.ext32()
    dst = c.ea(mode, reg, sz)
    v = c.tmp(); E('uint32_t %s = %s;' % (v, dst.rd(sz)))
    if sub == 0: E(dst.wr(sz, 'f_logic(&cc, %d, %s | %s)' % (sz, v, h(imm))))
    elif sub == 1: E(dst.wr(sz, 'f_logic(&cc, %d, %s & %s)' % (sz, v, h(imm))))
    elif sub == 5: E(dst.wr(sz, 'f_logic(&cc, %d, %s ^ %s)' % (sz, v, h(imm))))
    elif sub == 2: E(dst.wr(sz, 'op_sub(&cc, %d, %s, %s)' % (sz, h(imm), v)))
    elif sub == 3: E(dst.wr(sz, 'op_add(&cc, %d, %s, %s)' % (sz, h(imm), v)))
    elif sub == 6: E('op_cmp(&cc, %d, %s, %s);' % (sz, h(imm), v))
    else: raise Unsupported('gruppo0 %d' % sub)

def movem_regs(mask, predec):
    regs = []
    for i in range(16):
        if mask & (1 << i):
            r = (15 - i) if predec else i
            regs.append(('D[%d]' % r) if r < 8 else ('A[%d]' % (r - 8)))
    return regs

def tr_group4(c):
    op = c.op; E = c.emit
    mode, reg = (op >> 3) & 7, op & 7
    if op == 0x4E71: return                                   # NOP
    if op == 0x4E75: c.flow = 'dyn'; E('uint32_t np = RD32(A[7]); A[7] += 4;'); c.target = 'np'; return
    if op == 0x4E73:                                          # RTE
        E('if (!SUPER) EXC2(8, %s, %s, K);' % (h(c.pc), h(c.pc)))
        E('cc_save(&cc); cpu_rte(); RETX(K);'); c.flow = 'exc'; return
    if op == 0x4E77:                                          # RTR
        E('cc_save(&cc); { uint16_t ccr = RD16(A[7]); A[7] += 2; cpu.sr = (cpu.sr & 0xFF00) | (ccr & 0x1F); } cc_load(&cc);')
        E('uint32_t np = RD32(A[7]); A[7] += 4;'); c.flow, c.target = 'dyn', 'np'; return
    if op == 0x4E74:                                          # RTD
        d = s16(c.ext16()); E('uint32_t np = RD32(A[7]); A[7] += 4 + %s;' % h(d)); c.flow, c.target = 'dyn', 'np'; return
    if op == 0x4E72:                                          # STOP
        imm = c.ext16()
        E('if (!SUPER) EXC2(8, %s, %s, K);' % (h(c.pc), h(c.pc)))
        E('cpu_set_sr(%s); cc_load(&cc); recomp_stopped = 1;' % h(imm)); c.flow = 'end'; return
    if op == 0x4E76:                                          # TRAPV
        E('if (cc.v) EXC2(7, %s, %s, K);' % (h(c.nxt), h(c.pc))); return
    if op == 0x4E70: return                                   # RESET (ignorato)
    if op == 0x4AFC: E('EXC(4, %s, K);' % h(c.pc)); c.flow = 'exc'; return
    if (op & 0xFFF0) == 0x4E40:                               # TRAP
        E('EXC(%d, %s, K);' % (32 + (op & 15), h(c.nxt))); c.flow = 'exc'; return
    if (op & 0xFFF8) == 0x4E50:                               # LINK.W
        d = s16(c.ext16())
        E('A[7] -= 4; WR32(A[7], A[%d]); A[%d] = A[7]; A[7] += %s;' % (reg, reg, h(d))); return
    if (op & 0xFFF8) == 0x4808:                               # LINK.L
        d = s32(c.ext32())
        E('A[7] -= 4; WR32(A[7], A[%d]); A[%d] = A[7]; A[7] += %s;' % (reg, reg, h(d))); return
    if (op & 0xFFF8) == 0x4E58:                               # UNLK
        E('A[7] = A[%d]; A[%d] = RD32(A[7]); A[7] += 4;' % (reg, reg)); return
    if (op & 0xFFF0) == 0x4E60:                               # MOVE USP
        E('if (!SUPER) EXC2(8, %s, %s, K);' % (h(c.pc), h(c.pc)))
        if op & 8: E('A[%d] = cpu.usp;' % reg)
        else: E('cpu.usp = A[%d];' % reg)
        return
    if (op & 0xFFFE) == 0x4E7A:                               # MOVEC
        ext = c.ext16()
        E('if (!SUPER) EXC2(8, %s, %s, K);' % (h(c.pc), h(c.pc)))
        r = ('A[%d]' if ext & 0x8000 else 'D[%d]') % ((ext >> 12) & 7)
        cr = ext & 0xFFF
        field = {0x801: 'cpu.vbr', 0x002: 'cpu.cacr', 0x800: 'cpu.usp'}.get(cr)
        if op & 1:
            if field: E('%s = %s;' % (field, r))
        else:
            E('%s = %s;' % (r, field if field else '0u'))
        if op & 1: c.flow = 'end'
        return
    if (op & 0xFFC0) == 0x4EC0 or (op & 0xFFC0) == 0x4E80:    # JMP / JSR
        st = c.static_target(mode, reg)
        a = c.ea_addr(mode, reg)
        jsr = (op & 0xFFC0) == 0x4E80
        if st is not None:
            if jsr: E('A[7] -= 4; WR32(A[7], %s);' % h(c.nxt)); c.flow, c.target = 'call', st
            else: c.flow, c.target = 'jump', st
            return
        E('uint32_t np = %s;' % a)
        if jsr: E('A[7] -= 4; WR32(A[7], %s);' % h(c.nxt)); c.flow = 'dyncall'
        else: c.flow = 'dyn'
        c.target = 'np'; return
    if (op & 0xF1C0) == 0x41C0:                               # LEA
        a = c.ea_addr(mode, reg); E('A[%d] = %s;' % ((op >> 9) & 7, a)); return
    if (op & 0xFFC0) == 0x4840 and mode >= 2:                 # PEA
        a = c.ea_addr(mode, reg); t = c.tmp(); E('uint32_t %s = %s; A[7] -= 4; WR32(A[7], %s);' % (t, a, t)); return
    if (op & 0xFFF8) == 0x4840:                               # SWAP
        E('D[%d] = (D[%d] >> 16) | (D[%d] << 16); f_logic(&cc, 4, D[%d]);' % (reg, reg, reg, reg)); return
    if (op & 0xFFF8) == 0x4848: raise Unsupported('bkpt')
    if (op & 0xFFF8) == 0x4880:                               # EXT.W
        E('D[%d] = (D[%d] & 0xFFFF0000u) | (SX8(D[%d]) & 0xFFFF); f_logic(&cc, 2, D[%d]);' % (reg, reg, reg, reg)); return
    if (op & 0xFFF8) == 0x48C0:                               # EXT.L
        E('D[%d] = SX16(D[%d]); f_logic(&cc, 4, D[%d]);' % (reg, reg, reg)); return
    if (op & 0xFFF8) == 0x49C0:                               # EXTB.L
        E('D[%d] = SX8(D[%d]); f_logic(&cc, 4, D[%d]);' % (reg, reg, reg)); return
    if (op & 0xFB80) == 0x4880 and mode >= 2:                 # MOVEM
        sz = 4 if op & 0x40 else 2
        mask = c.ext16()
        if op & 0x400:   # memoria -> registri
            if mode == 3:
                regs = movem_regs(mask, False); t = c.tmp(); E('uint32_t %s = A[%d];' % (t, reg))
                for r in regs:
                    if r == 'A[%d]' % reg: E('%s += %d;' % (t, sz)); continue
                    E('%s = %s; %s += %d;' % (r, 'RD32(%s)' % t if sz == 4 else 'SX16(RD16(%s))' % t, t, sz))
                E('A[%d] = %s;' % (reg, t)); return
            a = c.ea_addr(mode, reg); t = c.tmp(); E('uint32_t %s = %s;' % (t, a))
            for r in movem_regs(mask, False):
                E('%s = %s; %s += %d;' % (r, 'RD32(%s)' % t if sz == 4 else 'SX16(RD16(%s))' % t, t, sz))
            return
        if mode == 4:
            regs = movem_regs(mask, True); t = c.tmp(); E('uint32_t %s = A[%d];' % (t, reg))
            vals = []
            for r in regs:
                v = c.tmp(); E('uint32_t %s = %s;' % (v, r)); vals.append(v)
            for v in vals:
                E('%s -= %d; WR%d(%s, %s);' % (t, sz, SZ[sz], t, v))
            E('A[%d] = %s;' % (reg, t)); return
        a = c.ea_addr(mode, reg); t = c.tmp(); E('uint32_t %s = %s;' % (t, a))
        for r in movem_regs(mask, False): E('WR%d(%s, %s); %s += %d;' % (SZ[sz], t, r, t, sz))
        return
    if (op & 0xFFC0) == 0x4C00 or (op & 0xFFC0) == 0x4C40:   # MULx.L / DIVx.L
        ext = c.ext16()
        src = c.ea(mode, reg, 4)
        s = c.tmp(); E('uint32_t %s = %s;' % (s, src.rd(4)))
        dl, dh = (ext >> 12) & 7, ext & 7
        signed, quad = (ext >> 11) & 1, (ext >> 10) & 1
        if (op & 0xFFC0) == 0x4C00:
            if signed: E('int64_t r = (int64_t)(int32_t)D[%d] * (int32_t)%s;' % (dl, s))
            else: E('int64_t r = (int64_t)((uint64_t)D[%d] * %s);' % (dl, s))
            if quad:
                E('D[%d] = (uint32_t)r; D[%d] = (uint32_t)((uint64_t)r >> 32); cc.n = r < 0; cc.z = r == 0; cc.v = 0; cc.c = 0;' % (dl, dh))
            else:
                ov = '(r != (int64_t)(int32_t)r)' if signed else '((uint64_t)r >> 32) != 0'
                E('D[%d] = (uint32_t)r; cc.n = (D[%d] >> 31) & 1; cc.z = D[%d] == 0; cc.v = %s; cc.c = 0;' % (dl, dl, dl, ov))
            return
        E('if (%s == 0) EXC2(5, %s, %s, K);' % (s, h(c.nxt), h(c.pc)))
        if quad:
            if signed:
                E('int64_t n_ = (int64_t)(((uint64_t)D[%d] << 32) | D[%d]); int64_t q = n_ / (int32_t)%s, rm = n_ %% (int32_t)%s;' % (dh, dl, s, s))
                E('if (q != (int64_t)(int32_t)q) { cc.v = 1; cc.c = 0; } else { D[%d] = (uint32_t)rm; D[%d] = (uint32_t)q; cc.n = q < 0; cc.z = q == 0; cc.v = 0; cc.c = 0; }' % (dh, dl))
            else:
                E('uint64_t n_ = ((uint64_t)D[%d] << 32) | D[%d]; uint64_t q = n_ / %s, rm = n_ %% %s;' % (dh, dl, s, s))
                E('if (q >> 32) { cc.v = 1; cc.c = 0; } else { D[%d] = (uint32_t)rm; D[%d] = (uint32_t)q; cc.n = (q >> 31) & 1; cc.z = q == 0; cc.v = 0; cc.c = 0; }' % (dh, dl))
        else:
            if signed:
                E('int32_t a_ = (int32_t)D[%d], b_ = (int32_t)%s;' % (dl, s))
                E('if (a_ == INT32_MIN && b_ == -1) { cc.v = 1; cc.c = 0; } else { int32_t q = a_ / b_, rm = a_ %% b_; if (%d != %d) D[%d] = (uint32_t)rm; D[%d] = (uint32_t)q; cc.n = q < 0; cc.z = q == 0; cc.v = 0; cc.c = 0; }' % (dh, dl, dh, dl))
            else:
                E('uint32_t q = D[%d] / %s, rm = D[%d] %% %s; if (%d != %d) D[%d] = rm; D[%d] = q; cc.n = q >> 31; cc.z = q == 0; cc.v = 0; cc.c = 0;' % (dl, s, dl, s, dh, dl, dh, dl))
        return
    if (op & 0xF140) == 0x4100:                               # CHK
        sz = 4 if (op & 0x180) == 0x100 else 2
        if (op & 0x180) not in (0x100, 0x180): raise Unsupported('chk')
        src = c.ea(mode, reg, sz); dr = (op >> 9) & 7
        sx = (lambda x: x) if sz == 4 else (lambda x: 'SX16(%s)' % x)
        E('{ int32_t v_ = (int32_t)%s, b_ = (int32_t)%s; if (v_ < 0) { cc.n = 1; EXC2(6, %s, %s, K); } if (v_ > b_) { cc.n = 0; EXC2(6, %s, %s, K); } }'
          % (sx('D[%d]' % dr), sx(src.rd(sz)), h(c.nxt), h(c.pc), h(c.nxt), h(c.pc)))
        return
    if (op & 0xFFC0) == 0x40C0:                               # MOVE from SR
        E('if (!SUPER) EXC2(8, %s, %s, K);' % (h(c.pc), h(c.pc)))
        dst = c.ea(mode, reg, 2); E(dst.wr(2, 'cc_sr(&cc)')); return
    if (op & 0xFFC0) == 0x42C0:                               # MOVE from CCR
        dst = c.ea(mode, reg, 2); E(dst.wr(2, '(cc_sr(&cc) & 0x1F)')); return
    if (op & 0xFFC0) == 0x44C0:                               # MOVE to CCR
        src = c.ea(mode, reg, 2); E('cc_save(&cc); cpu.sr = (cpu.sr & 0xFF00) | (%s & 0x1F); cc_load(&cc);' % src.rd(2)); return
    if (op & 0xFFC0) == 0x46C0:                               # MOVE to SR
        E('if (!SUPER) EXC2(8, %s, %s, K);' % (h(c.pc), h(c.pc)))
        src = c.ea(mode, reg, 2); t = c.tmp(); E('uint32_t %s = %s;' % (t, src.rd(2)))
        E('cpu_set_sr(%s); cc_load(&cc);' % t); c.flow = 'end'; return
    if (op & 0xFFC0) == 0x4AC0:                               # TAS
        dst = c.ea(mode, reg, 1); v = c.tmp(); E('uint32_t %s = %s; f_logic(&cc, 1, %s);' % (v, dst.rd(1), v)); E(dst.wr(1, '%s | 0x80' % v)); return
    szc = (op >> 6) & 3
    if szc == 3: raise Unsupported('g4 %04x' % op)
    sz = SIZE2[szc]
    hi = op & 0xFF00
    if hi in (0x4000, 0x4200, 0x4400, 0x4600, 0x4A00):
        dst = c.ea(mode, reg, sz)
        if hi == 0x4200: E(dst.wr(sz, '0u')); E('cc.n = 0; cc.z = 1; cc.v = 0; cc.c = 0;'); return
        v = c.tmp(); E('uint32_t %s = %s;' % (v, dst.rd(sz)))
        if hi == 0x4A00: E('f_logic(&cc, %d, %s);' % (sz, v)); return
        if hi == 0x4000: E(dst.wr(sz, 'op_negx(&cc, %d, %s)' % (sz, v))); return
        if hi == 0x4400: E(dst.wr(sz, 'op_neg(&cc, %d, %s)' % (sz, v))); return
        if hi == 0x4600: E(dst.wr(sz, 'f_logic(&cc, %d, ~%s)' % (sz, v))); return
    raise Unsupported('g4 %04x' % op)

def tr_group5(c):
    op = c.op; E = c.emit
    mode, reg = (op >> 3) & 7, op & 7
    if (op & 0xC0) == 0xC0:
        cc = (op >> 8) & 15
        if mode == 1:   # DBcc
            d = s16(c.ext16()); tgt = (c.pc + 2 + d) & 0xFFFFFFFF
            E('int dbt_ = 0; if (!cond(&cc, %d)) { uint16_t w_ = (D[%d] - 1) & 0xFFFF; D[%d] = (D[%d] & 0xFFFF0000u) | w_; dbt_ = w_ != 0xFFFF; }' % (cc, reg, reg, reg))
            c.flow, c.target, c.cond = 'cond', tgt, 'dbt_'; return
        if mode == 7 and reg in (2, 3, 4): raise Unsupported('trapcc')
        dst = c.ea(mode, reg, 1); E(dst.wr(1, '(cond(&cc, %d) ? 0xFFu : 0u)' % cc)); return
    q = (op >> 9) & 7 or 8
    sz = SIZE2[(op >> 6) & 3]
    sub = op & 0x100
    if mode == 1:
        E('A[%d] %s= %d;' % (reg, '-' if sub else '+', q)); return
    dst = c.ea(mode, reg, sz)
    v = c.tmp(); E('uint32_t %s = %s;' % (v, dst.rd(sz)))
    E(dst.wr(sz, 'op_%s(&cc, %d, %d, %s)' % ('sub' if sub else 'add', sz, q, v)))

def tr_arith(c):
    op = c.op; E = c.emit; g = op >> 12
    mode, reg = (op >> 3) & 7, op & 7
    rx = (op >> 9) & 7
    opm = (op >> 6) & 7
    if g in (8, 12) and opm in (3, 7):     # DIVU/DIVS.W  MULU/MULS.W
        src = c.ea(mode, reg, 2); s = c.tmp(); E('uint32_t %s = %s;' % (s, src.rd(2)))
        signed = opm == 7
        if g == 12:
            if signed: E('D[%d] = (uint32_t)((int32_t)(int16_t)D[%d] * (int32_t)(int16_t)%s);' % (rx, rx, s))
            else: E('D[%d] = (D[%d] & 0xFFFF) * %s;' % (rx, rx, s))
            E('f_logic(&cc, 4, D[%d]);' % rx); return
        E('if (%s == 0) EXC2(5, %s, %s, K);' % (s, h(c.nxt), h(c.pc)))
        if signed:
            E('{ int32_t a_ = (int32_t)D[%d], b_ = (int16_t)%s; if (a_ == INT32_MIN && b_ == -1) { cc.v = 1; cc.c = 0; cc.n = 0; cc.z = 1; } else { int32_t q = a_ / b_, rm = a_ %% b_;'
              ' if (q < -32768 || q > 32767) { cc.v = 1; cc.c = 0; } else { D[%d] = ((uint32_t)rm << 16) | (q & 0xFFFF); cc.n = (q >> 15) & 1; cc.z = (q & 0xFFFF) == 0; cc.v = 0; cc.c = 0; } } }' % (rx, s, rx))
        else:
            E('{ uint32_t q = D[%d] / %s, rm = D[%d] %% %s; if (q > 0xFFFF) { cc.v = 1; cc.c = 0; } else { D[%d] = (rm << 16) | q; cc.n = (q >> 15) & 1; cc.z = q == 0; cc.v = 0; cc.c = 0; } }' % (rx, s, rx, s, rx))
        return
    if g in (9, 13) and opm in (3, 7):     # SUBA / ADDA
        sz = 4 if opm == 7 else 2
        src = c.ea(mode, reg, sz); s = c.tmp(); E('uint32_t %s = %s;' % (s, src.rd(sz)))
        if sz == 2: s = 'SX16(%s)' % s
        E('A[%d] %s= %s;' % (rx, '-' if g == 9 else '+', s)); return
    if g == 11 and opm in (3, 7):          # CMPA
        sz = 4 if opm == 7 else 2
        src = c.ea(mode, reg, sz); s = c.tmp(); E('uint32_t %s = %s;' % (s, src.rd(sz)))
        if sz == 2: s = 'SX16(%s)' % s
        E('op_cmp(&cc, 4, %s, A[%d]);' % (s, rx)); return
    sz = SIZE2[opm & 3]
    if g == 12 and opm in (5, 6) and mode in (0, 1):   # EXG
        if opm == 5 and mode == 0: a, b = 'D[%d]' % rx, 'D[%d]' % reg
        elif opm == 5: a, b = 'A[%d]' % rx, 'A[%d]' % reg
        else: a, b = 'D[%d]' % rx, 'A[%d]' % reg
        E('{ uint32_t x_ = %s; %s = %s; %s = x_; }' % (a, a, b, b)); return
    if g in (8, 12) and opm == 4 and mode in (0, 1): raise Unsupported('abcd/sbcd')
    if g in (8,) and opm in (5, 6) and mode in (0, 1): raise Unsupported('pack/unpk')
    if g in (9, 13) and opm >= 4 and mode in (0, 1):   # ADDX/SUBX
        fn = 'op_subx' if g == 9 else 'op_addx'
        if mode == 0: E('D[%d] = (D[%d] & ~%s) | %s(&cc, %d, D[%d], D[%d]);' % (rx, rx, MASK[sz], fn, sz, reg, rx)); return
        step = lambda r: 2 if (sz == 1 and r == 7) else sz
        E('A[%d] -= %d; uint32_t s_ = RD%d(A[%d]); A[%d] -= %d; uint32_t d_ = RD%d(A[%d]);' % (reg, step(reg), SZ[sz], reg, rx, step(rx), SZ[sz], rx))
        E('WR%d(A[%d], %s(&cc, %d, s_, d_));' % (SZ[sz], rx, fn, sz)); return
    if g == 11 and opm >= 4 and mode == 1:   # CMPM
        step = lambda r: 2 if (sz == 1 and r == 7) else sz
        E('uint32_t s_ = RD%d(A[%d]); A[%d] += %d; uint32_t d_ = RD%d(A[%d]); A[%d] += %d; op_cmp(&cc, %d, s_, d_);'
          % (SZ[sz], reg, reg, step(reg), SZ[sz], rx, rx, step(rx), sz)); return
    if g == 11 and opm >= 4:                 # EOR Dn,<ea>
        dst = c.ea(mode, reg, sz); v = c.tmp(); E('uint32_t %s = %s;' % (v, dst.rd(sz)))
        E(dst.wr(sz, 'f_logic(&cc, %d, %s ^ D[%d])' % (sz, v, rx))); return
    if g == 11:                              # CMP
        src = c.ea(mode, reg, sz); s = c.tmp(); E('uint32_t %s = %s;' % (s, src.rd(sz)))
        E('op_cmp(&cc, %d, %s, D[%d]);' % (sz, s, rx)); return
    opname = {8: 'or', 9: 'sub', 12: 'and', 13: 'add'}[g]
    def apply(a, b):   # a = sorgente, b = destinazione
        if opname == 'or': return 'f_logic(&cc, %d, %s | %s)' % (sz, a, b)
        if opname == 'and': return 'f_logic(&cc, %d, %s & %s)' % (sz, a, b)
        return 'op_%s(&cc, %d, %s, %s)' % (opname, sz, a, b)
    if opm < 4:      # <ea> op Dn -> Dn
        src = c.ea(mode, reg, sz); s = c.tmp(); E('uint32_t %s = %s;' % (s, src.rd(sz)))
        E(EA('d', rx).wr(sz, apply(s, 'D[%d]' % rx))); return
    dst = c.ea(mode, reg, sz); v = c.tmp(); E('uint32_t %s = %s;' % (v, dst.rd(sz)))
    E(dst.wr(sz, apply('D[%d]' % rx, v)))

def tr_shift(c):
    op = c.op; E = c.emit
    if (op & 0xF8C0) == 0xE8C0:   # bitfield
        ext = c.ext16()
        kind = (op >> 8) & 7   # 0 tst 1 extu 2 chg 3 exts 4 clr 5 ffo 6 set 7 ins
        mode, reg = (op >> 3) & 7, op & 7
        off = 'D[%d]' % ((ext >> 6) & 7) if ext & 0x800 else str((ext >> 6) & 31)
        wid = '(((D[%d] - 1) & 31) + 1)' % (ext & 7) if ext & 0x20 else str(((ext & 31) - 1) % 32 + 1)
        dr = (ext >> 12) & 7
        E('int32_t bo_ = (int32_t)%s; int bw_ = %s;' % (off, wid))
        if mode == 0:
            E('uint32_t f_ = bf_getreg(D[%d], bo_, bw_);' % reg)
            put = lambda v: E('D[%d] = bf_putreg(D[%d], bo_, bw_, %s);' % (reg, reg, v))
        else:
            a = c.ea_addr(mode, reg); E('uint32_t ba_ = %s, dummy_; uint32_t f_ = (uint32_t)bf_getmem(ba_, bo_, bw_, &dummy_);' % a)
            put = lambda v: E('bf_putmem(ba_, bo_, bw_, %s);' % v)
        E('cc.n = (f_ >> (bw_ - 1)) & 1; cc.z = f_ == 0; cc.v = 0; cc.c = 0;')
        if kind == 1: E('D[%d] = f_;' % dr)
        elif kind == 3: E('D[%d] = bw_ == 32 ? f_ : (uint32_t)(((int32_t)(f_ << (32 - bw_))) >> (32 - bw_));' % dr)
        elif kind == 2: put('~f_')
        elif kind == 4: put('0u')
        elif kind == 6: put('0xFFFFFFFFu')
        elif kind == 7:
            E('uint32_t iv_ = bw_ == 32 ? D[%d] : D[%d] & ((1u << bw_) - 1); cc.n = (iv_ >> (bw_ - 1)) & 1; cc.z = iv_ == 0;' % (dr, dr)); put('iv_')
        elif kind == 5:
            E('{ int i_; for (i_ = 0; i_ < bw_; i_++) if ((f_ >> (bw_ - 1 - i_)) & 1) break; D[%d] = bo_ + i_; }' % dr)
        return
    if (op & 0xC0) == 0xC0:       # shift in memoria (word, 1 bit)
        kind = (op >> 9) & 3; left = (op >> 8) & 1
        if op & 0x800: raise Unsupported('shift mem')
        dst = c.ea((op >> 3) & 7, op & 7, 2); v = c.tmp(); E('uint32_t %s = %s;' % (v, dst.rd(2)))
        E(dst.wr(2, 'op_shift(&cc, 2, %d, %d, %s, 1)' % (kind, left, v))); return
    sz = SIZE2[(op >> 6) & 3]
    kind = (op >> 3) & 3; left = (op >> 8) & 1
    reg = op & 7; cnt = (op >> 9) & 7
    if op & 0x20: cntx = '(D[%d] & 63)' % cnt
    else: cntx = str(cnt or 8)
    E(EA('d', reg).wr(sz, 'op_shift(&cc, %d, %d, %d, D[%d], %s)' % (sz, kind, left, reg, cntx)))

# ------------------------------------------------------------------ blocchi
MAXLEN = 120

def decode(img, pc):
    c = Ctx(img, pc)
    translate(c)
    return c

def build_block(img, start, entries):
    """ritorna (codice C, lunghezza in byte, successori statici)"""
    pc = start; body = []; k = 0; succ = []; endpc = start
    while True:
        try:
            c = decode(img, pc)
        except Unsupported as e:
            if k == 0: return None, 0, []
            body.append('RET(%s, %d);' % (h(pc), k)); succ.append(('unsup', pc)); break
        k += 1; endpc = c.p
        lines = [l.replace('K)', '%d)' % k) for l in c.lines]
        body.append('{ ' + ' '.join(lines))
        f = c.flow
        if f == 'next':
            body.append('}')
            pc = c.p
            if k >= MAXLEN or pc in entries:
                body.append('RET(%s, %d);' % (h(pc), k)); succ.append(pc); break
            continue
        if f == 'cond':
            body.append('if (%s) RET(%s, %d); }' % (c.cond, h(c.target), k)); succ.append(c.target)
            pc = c.p; succ.append(pc)
            if k >= MAXLEN or pc in entries: body.append('RET(%s, %d);' % (h(pc), k)); break
            continue
        if f in ('jump', 'call'):
            body.append('RET(%s, %d); }' % (h(c.target), k)); succ.append(c.target)
            if f == 'call': succ.append(c.p)
            break
        if f in ('dyn', 'dyncall'):
            body.append('RET(np, %d); }' % k)
            if f == 'dyncall': succ.append(c.p)
            break
        if f == 'end':
            body.append('RET(%s, %d); }' % (h(c.p), k)); succ.append(c.p); break
        if f == 'exc':
            body.append('}'); break
    return body, endpc - start, succ

unsupported_at = set()
def discover(img, seeds):
    entries = set(a for a in seeds if img.has(a))
    work = sorted(entries)
    blocks = {}
    while work:
        a = work.pop()
        if a in blocks or not img.has(a) or a & 1: continue
        body, ln, succ = build_block(img, a, entries)
        if body is None: blocks[a] = None; continue
        blocks[a] = (body, ln)
        unsup = [x[1] for x in succ if isinstance(x, tuple)]
        succ = [x for x in succ if not isinstance(x, tuple)]
        for u in unsup: unsupported_at.add(u)
        for s in succ:
            if img.has(s) and s not in entries and not s & 1:
                entries.add(s); work.append(s)
    return {a: b for a, b in blocks.items() if b}

def block_extent(img, start):
    """byte coperti dal blocco: dall'inizio alla fine dell'ultima istruzione decodificata"""
    pc = start
    entries = set()
    while True:
        try: c = decode(img, pc)
        except Unsupported: return pc - start
        pc = c.p
        if c.flow in ('jump', 'call', 'dyn', 'dyncall', 'end', 'exc'): return pc - start
