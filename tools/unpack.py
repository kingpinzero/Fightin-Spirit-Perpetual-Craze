import sys,struct
M=0xffffffff
def unpack(data):
    usz,psz=struct.unpack('>II',data[:8]); src=data[8:8+psz]
    out=bytearray(usz+0x4400); a1=usz; a2=psz
    def rw():
        nonlocal a2; a2-=2; return (src[a2]<<8)|src[a2+1]
    d0=rw(); a2-=4; d6=struct.unpack('>I',src[a2:a2+4])[0]
    d7=(16-d0)&0xffff; d6>>=(d7&63); d7=d0
    st={'d6':d6,'d7':d7}
    def gb():
        d6=st['d6']; st['d7']=(st['d7']-1)&0xffff
        if st['d7']!=0:
            c=d6&1; st['d6']=d6>>1; return c
        st['d7']=16; c=d6&1; d6>>=1
        d6=(rw()<<16)|(d6&0xffff); st['d6']=d6; return c
    def getn(n):
        d6=st['d6']; v=d6&((1<<n)-1); d6>>=n; d7=st['d7']-n
        if d7<=0:
            d7+=16; r=d7&31
            d6=((d6>>r)|(d6<<(32-r)))&M if r else d6
            d6=(d6&0xffff0000)|rw()
            d6=((d6<<r)|(d6>>(32-r)))&M if r else d6
        st['d6']=d6; st['d7']=d7&0xffff; return v
    def lit(n):
        nonlocal a1
        for _ in range(n): a1-=1; out[a1]=getn(8)
    def cp(off,n):
        nonlocal a1
        a3=a1+off
        for _ in range(n): a1-=1; a3-=1; out[a1]=out[a3]
    while a1>0:
        if gb(): lit(1); continue
        if not gb(): d1,d4=1,1
        elif not gb(): d1,d4=2,3
        elif not gb(): d1,d4=4,7
        else: d1,d4=8,0x17
        d4+=getn(d1)
        if d4==0x16:
            d4=14+(getn(5) if gb() else getn(14)); lit(d4+1); continue
        if d4>0x16: d4-=1
        if gb():
            if gb(): off=getn(14)+0x220
            else: off=getn(5)
        else: off=getn(9)+0x20
        cp(off,d4+1)
    return bytes(out[:usz])
if __name__=='__main__':
    for f in sys.argv[1:]:
        o=unpack(open(f,'rb').read()); open(f+'.unp','wb').write(o); print(f,len(o),o[:16].hex())
