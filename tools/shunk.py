import sys,struct,pickle
def parse(d,verbose=True):
    p=0
    def L():
        nonlocal p; v=struct.unpack('>I',d[p:p+4])[0]; p+=4; return v
    n=L(); L(); L(); sizes=[L() for _ in range(n)]
    hunks=[]; relocs=[]; cur=-1
    while p<len(d):
        t=L()&0x3fffffff
        if t in(0x3e9,0x3ea):
            sz=L()*4; hunks.append(['CODE' if t==0x3e9 else 'DATA',d[p:p+sz],sizes[len(hunks)]]); p+=sz
        elif t==0x3eb: L(); hunks.append(['BSS',b'',sizes[len(hunks)]])
        elif t==0x3ec:
            while True:
                c=L()
                if c==0: break
                tgt=L(); offs=[L() for _ in range(c)]; relocs.append((len(hunks)-1,tgt,offs))
        elif t==0x3f2: pass
        elif t in(0x3e7,0x3e8): p+=L()*4
        else: break
    if verbose:
        for i,h in enumerate(hunks): print(i,h[0],len(h[1]),hex(h[2]>>30),(h[2]&0x3fffffff)*4)
        for r in relocs: print(' reloc in',r[0],'->',r[1],len(r[2]))
    return hunks,relocs
if __name__=='__main__':
    for f in sys.argv[1:]:
        print('==',f); h,r=parse(open(f,'rb').read()); pickle.dump([(x[0],x[1]) for x in h],open(f+'.hunks','wb')); pickle.dump(r,open(f+'.relocs','wb'))
