# "Perpetual Craze": schermata originale in pixel art, 320x256 a 32 colori, disegnata da zero da questo programma. Del vecchio titolo usa solo il nome.
# Uso: python3 tools/tribute.py CARTELLA_CARATTERI [src/tribute_data.c]
# Caratteri: Bungee (David Jonathan Ross) e Knewave (Tyler Finck), licenza SIL OFL 1.1, come bungee.ttf e knewave.ttf
import numpy as np,sys; from PIL import Image,ImageDraw,ImageFont
CAR=sys.argv[1].rstrip('/')+'/'; W,H=320,256; K=8
PAL=['000000','0b0820','1a1040','2c1a5e','46247c','6a2f92','96399a','c44a92','ea6a84','ffa07a',   # 0-9 notte
     'fff6d8','ffe7a0','ffcf6a','f2a848',                                                    # 10-13 luna
     '06231f','0c4238','14705a','28a077','6fd69a','d6ffd0',                                   # 14-19 drago
     'ffffff','c8ecff','7cc0f8','3c7ce0','2444a8','141c60',                                   # 20-25 ghiaccio
     'ffd0ee','ff6cc4','e01f8c','8c1060','ff4030','ffd800']                                   # 26-31 craze, fuoco, oro
P=np.array([[int(c[i:i+2],16) for i in(0,2,4)] for c in PAL],np.uint8); assert len(P)==32
B=np.array([[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]])/16+1/32; Y,X=np.mgrid[0:H,0:W]; D=B[Y%4,X%4]
def sfuma(v,L): v=np.clip(v,0,.9999)*(len(L)-1); i=v.astype(int); return np.array(L)[np.clip(i+((v-i)>D),0,len(L)-1)]
I=np.zeros((H,W),int); r=np.random.RandomState(11)
def forma(f):      # si disegna 8 volte piu' grande e si tiene il punto se e' coperto per meta'
    m=Image.new('L',(W*K,H*K)); f(ImageDraw.Draw(m)); return np.asarray(m.resize((W,H),Image.BOX))>127
poli=lambda p:forma(lambda d:d.polygon([(x*K,y*K) for x,y in p],fill=255))
def giro(m,n=1):
    o=m.copy()
    for _ in range(n): q=o.copy(); q[1:]|=o[:-1]; q[:-1]|=o[1:]; q[:,1:]|=o[:,:-1]; q[:,:-1]|=o[:,1:]; o=q
    return o
# cielo
I[:]=sfuma(np.clip((Y-20)/178,0,1)**1.15,[1,2,2,3,3,4,5,6,7,8,9])
for _ in range(95): x,y=r.randint(0,W),r.randint(0,120); I[y,x]=r.choice([5,6,22,20])
for x,y in((24,74),(296,60),(52,112),(281,118),(12,130)): I[y,x-1:x+2]=21; I[y-1:y+2,x]=21; I[y,x]=20
# nuvole a strisce
for cx,cy,l,a in((40,150,46,4),(286,146,52,5),(20,168,40,3),(300,172,46,4),(70,182,38,3),(250,184,44,3)):
    for k in range(5): xx=cx+r.randint(-l//2,l//2); m=((X-xx)/(l*.55))**2+((Y-cy-r.randint(-a,a))/(a*.8))**2<1; I[m]=np.where((Y[m]%2)==0,7,6) if cy<165 else np.where((Y[m]%2)==0,8,7)
CX,CY,R=160,122,72
# luna
d=np.hypot(X-CX,Y-CY); al=(d<R+16)&(d>=59); I[al&(D<.62-(d-59)/46)]=7
lu=d<59; v=.10+.85*np.clip((Y-CY+59)/118,0,1)+.12*((X-CX)/59)**2; I[lu]=sfuma(v,[10,10,11,11,12,12,13,13,9])[lu]
for x,y,q in((136,92,11),(190,104,8),(178,82,5),(128,122,7),(196,136,9)): m=np.hypot(X-x,(Y-y)*1.1)<q; I[m&lu&(D<.55)]=12; m2=m&~(np.hypot(X-x-1.4,(Y-y-1.4)*1.1)<q); I[m2&lu]=13
# drago che si morde la coda
TH=np.degrees(np.arctan2(Y-CY,X-CX)); T0=-28.; s=((TH-T0)%360)/360.; ar=s*2*np.pi*R; w=11.5*np.clip(1-np.clip((s-.42)/.58,0,1)**1.7*.86,.1,1)*np.clip(.80+s*2.4,0,1); rr=np.hypot(X-CX,Y-CY); u=(rr-R)/w
corpo=np.abs(u)<=1
cr=rr-R-w; pas=11.; fa=(ar%pas)/pas; sp=(cr>-1)&(cr<(1-fa)*7.5*np.clip(w/9,0,1.1))&(s>.06)&(s<.97)
nx,ny=np.cos(np.radians(TH)),np.sin(np.radians(TH)); uu=np.clip(u,-1,1); lz=np.sqrt(1-uu**2); lum=(-(nx*uu)*.42-(ny*uu)*.62+lz*.68)
riga=np.floor((u+1)*w/3.6).astype(int); aa=ar+(riga%2)*2.9; ca=(aa%5.8)/5.8; cb=(((u+1)*w)%3.6)/3.6; sc=((ca-.5)*2)**2+(1-cb)**2; t=lum+np.where(sc>1.02,-.36,np.where(sc<.32,.10,0))
tinta=np.array([14,15,16,17,18,19]); I[giro(corpo|sp)]=0; q=np.clip(((t+.12)/1.12*6),0,5.99).astype(int); I[corpo]=tinta[q][corpo]
pan=corpo&(u<-.36)&(w>3); I[pan]=np.where((ar[pan]%5)<1.2,13,np.where(lum[pan]>.62,10,np.where(lum[pan]>.25,11,12)))
I[sp&~corpo]=np.where(fa[sp&~corpo]<.35,31,30)
# testa: disegnata in piano, poi girata lungo l'anello (x avanti = verso la coda da mordere)
a0=np.radians(T0); hx,hy=CX+R*np.cos(a0),CY+R*np.sin(a0); av=np.array([np.sin(a0),-np.cos(a0)]); fu=np.array([np.cos(a0),np.sin(a0)]); SC=1.12
def tst(L,c,bordo=0):
    m=poli([tuple(np.array([hx,hy])+SC*(av*x+fu*y)) for x,y in L]); 
    if bordo: I[giro(m)&~m]=0
    I[m]=c; return m
# y positivo = fuori dall'anello
for L in ([(-10,8),(-30,26),(-20,12),(-34,14),(-20,4)],[(-12,-6),(-30,-14),(-18,-8),(-27,-3),(-12,1)]): tst(L,30,1)      # criniera
for L in ([(-2,10),(-10,22),(-24,33),(-15,20),(-9,9)],[(5,12),(1,24),(-9,37),(-3,22),(-1,11)]): m=tst(L,12,1); I[m&(D<.4)]=11      # corna
g=tst([(-8,-9),(4,-14),(18,-15),(27,-11),(22,-8),(8,-6),(-2,-3)],16,1); I[g&(D<.35)]=15      # mandibola
tst([(2,-5),(22,-8),(27,-6),(26,2),(4,2)],29)      # bocca
c=tst([(-14,-9),(-15,6),(-8,13),(4,14),(12,10),(22,11),(30,8),(33,2),(29,-1),(16,0),(4,-2),(0,-8)],17,1)
def loc(): x=(X+.5-hx)/SC; y=(Y+.5-hy)/SC; return x*av[0]+y*av[1],x*fu[0]+y*fu[1]
lx,ly=loc(); I[c&(ly>8)&(D<.7)]=18; I[c&(ly>11)]=18; I[c&(ly<2.5)&(D<.6)]=16; I[c&(lx<-9)&(D<.5)]=16
for L in ([(8,9),(13,14),(16,9)],[(-3,12),(2,17),(5,12)]): tst(L,19)      # arcate
tst([(24,8),(28,12),(31,7)],19); tst([(26,6),(29,7),(29,5)],14)      # narice
tst([(3,6),(8,10),(13,6),(8,4)],0); tst([(4.5,6.2),(8,9),(12,6.2),(8,5)],31); tst([(7.4,5.4),(8.6,8.8),(9.2,5.4)],0)      # occhio
for x in(7,12,17,22): tst([(x,0),(x+3.2,0),(x+1.6,-4.6)],20)
tst([(27,0),(31,1),(28.6,-7)],20)
for x in(10,15,20): tst([(x,-7.4),(x+3,-7.6),(x+1.4,-3.6)],20)
def baffo(L):
    L=[np.array([hx,hy])+SC*(av*x+fu*y) for x,y in L]; m=forma(lambda d:d.line([(p[0]*K,p[1]*K) for p in L],fill=255,width=int(1.5*K),joint='curve')); I[giro(m)&~m&(I!=17)]=0; I[m]=12
baffo([(30,6),(38,14),(37,24),(30,31),(33,38)]); baffo([(26,-10),(30,-19),(24,-27),(27,-34)])
# due lottatori contro la luna
def corpo_(pezzi,ox,oy,mir=1,k=1.0):
    m=np.zeros((H,W),bool)
    for L in pezzi:
        if len(L)==3 and not isinstance(L[2],tuple): (x,y),q,_=L; m|=forma(lambda d:d.ellipse([((ox+mir*x*k)-q*k)*K,((oy+y*k)-q*k)*K,((ox+mir*x*k)+q*k)*K,((oy+y*k)+q*k)*K],fill=255))
        else: m|=poli([(ox+mir*x*k,oy+y*k) for x,y in L])
    return m
calcio=[((-9,-31),5.2,0),[(-13,-35),(-22,-40),(-17,-34),(-25,-34),(-14,-30)],[(-15,-26),(-4,-27),(2,-20),(1,-8),(-6,-3),(-14,-6),(-17,-16)],   # testa, benda, busto
  [(-5,-26),(3,-29),(9,-35),(13,-33),(9,-27),(3,-21),(-3,-20)],[(-15,-25),(-24,-18),(-26,-8),(-22,-7),(-19,-15),(-12,-18)],   # braccia
  [(-6,-12),(6,-14),(20,-17),(35,-21),(37,-26),(41,-25),(41,-17),(36,-14),(21,-9),(6,-3),(-6,-2)],[(-13,-8),(-5,-6),(-3,2),(-13,8),(-21,14),(-26,13),(-26,9),(-20,6),(-13,0)]]   # gamba tesa, gamba raccolta
guardia=[((-2,-38.5),5.0,0),[(-4,-35),(1,-35),(2,-30),(-5,-30)],[(-6,-41),(-14,-38),(-12,-36),(-16,-33),(-6,-37)],[(-9,-28),(-4,-32),(3,-32),(8,-28),(8,-22),(6,-16),(7,-10),(-6,-10),(-5,-17),(-8,-22)],[(3,-31),(9,-30),(16,-36),(14,-42),(18,-44),(21,-36),(12,-25),(5,-24)],[(-6,-29),(-9,-22),(-3,-17),(7,-20),(12,-25),(10,-28),(5,-24),(-2,-22),(-4,-26)],
  [(-7,-14),(6,-15),(12,-8),(13,3),(17,4),(17,7),(8,7),(7,-4),(0,-7),(-9,0),(-17,7),(-24,7),(-24,4),(-19,2),(-13,-7)],[(-8,-15),(-15,-8),(-14,-3),(-9,-10),(-4,-13)]]
A=corpo_(calcio,143,112,1,1.02); G=corpo_(guardia,203,143,-1,1.08)
for m in(A,G):
    I[m]=1; lato=m&~np.roll(m,(1,1),(0,1)); I[lato]=5; I[m&~np.roll(m,1,0)]=6; e=m&~np.roll(m,-1,1); I[e&(D<.5)]=4
# lampo dell'urto
ux,uy=183,91; dd=np.hypot(X-ux,Y-uy); th=np.arctan2(Y-uy,X-ux); ra=6+7*np.abs(np.cos(th*3+.4))**9+6*np.abs(np.cos(th*4+1.1))**14
I[dd<ra+1.5]=30; I[dd<ra]=31; I[dd<ra*.66]=10; I[dd<ra*.36]=20
# rocce, pini, acqua
prof=199-6*np.sin(np.arange(W)/23.)-4*np.sin(np.arange(W)/9.+1)-26*np.exp(-(np.arange(W)/34.)**2)-30*np.exp(-((W-np.arange(W))/30.)**2); prof=np.where(np.abs(np.arange(W)-160)<86,204,prof).astype(int)
for x in range(W): I[prof[x]:212,x]=1; I[prof[x],x]=4 if x%3 else 5
for x0,h in((10,58),(27,44),(43,30),(311,64),(293,47),(277,32)):
    b=prof[min(x0,W-1)]+6
    for yy in range(b-h,b):
        t=yy-(b-h); ww=.6+t*.16+(t%7)*.62; y1=min(yy,204); xx=np.arange(W); f=np.abs(xx-x0+.0)<=ww+(1 if (t+x0)%5==0 else 0); I[y1,f]=1; k=f&(xx-x0>ww-1.2 if x0<160 else x0-xx>ww-1.2); I[y1,k&((yy%2)==0)]=3
I[205:]=sfuma(np.clip((Y-205)/51.,0,1),[4,3,3,2,2,1,1,1])[205:]
for y in range(206,H):
    z=(y-205)/51; 
    for _ in range(int(9+9*z)): x=r.randint(0,W); l=r.randint(3,9+int(10*z)); I[y,x:x+l]=r.choice([3,4,5]) if z<.5 else r.choice([2,3])
    ampi=int(34*(1-z*.35)); 
    for _ in range(int(7*(1-z)+1.5)): x=160+int(r.randn()*ampi*.55); l=r.randint(3,13); I[y,max(0,x-l):x+l]=r.choice([12,13,9,8] if z<.45 else [6,7,5])
I[205]=9; I[205,::3]=8
# --- scritte
def scritta(t,f,px,x0,y0,larg,arco=0,obl=0,sp=0):      # maschera a punti interi
    F=ImageFont.truetype(f,px*K); wt=sum(F.getlength(c)+sp*K for c in t); m=Image.new('L',(int(wt)+40*K,int(px*2.2*K))); d=ImageDraw.Draw(m); x=20*K
    for c in t: d.text((x,px*.4*K),c,font=F,fill=255); x+=F.getlength(c)+sp*K
    a=np.asarray(m); ys,xs=np.nonzero(a>127); a=a[ys.min():ys.max()+1,xs.min():xs.max()+1]; h=int(px); im=Image.fromarray(a).resize((larg*K,h*K),Image.LANCZOS); a=np.asarray(im); o=np.zeros((H*K,W*K),np.uint8)
    for i in range(larg*K):
        u=(i/(larg*K)-.5)*2; hh=int(h*K*(1+arco*u*u)); col=np.asarray(Image.fromarray(a[:,i:i+1]).resize((1,hh),Image.BILINEAR))[:,0]
        X_=x0*K+i
        for j0 in(0,): 
            yy=np.arange(hh)+y0*K; xx=X_-((yy-y0*K)*obl).astype(int); k=(xx>=0)&(xx<W*K)&(yy>=0)&(yy<H*K); o[yy[k],xx[k]]=np.maximum(o[yy[k],xx[k]],col[k])
    return np.asarray(Image.fromarray(o).resize((W,H),Image.BOX))>127
def riga_in_lettera(m):      # 0 in cima alla lettera, 1 in fondo, colonna per colonna
    top=np.where(m.any(0),m.argmax(0),0); bot=np.where(m.any(0),H-1-m[::-1].argmax(0),1); return top,bot
P1=scritta('PERPETUAL',CAR+'bungee.ttf',31,9,8,302,arco=.42,sp=-1)
sh=np.zeros_like(P1)
for k in range(1,6): sh|=np.roll(P1,k,0)
o=giro(P1|sh,1); I[giro(o)]=0; I[o]=25; low=sh&~P1; I[low]=29; I[low&~np.roll(low,-1,0)]=1; I[low&(np.roll(P1,1,0))]=28
xs=np.arange(W); u=(xs-9)/302*2-1; hh=31*(1+.42*u*u); v=np.clip((Y-8)/hh[None],0,1)
ice=np.full((H,W),0); L=[20,20,21,21,22,22,23,24,25,20,21,22,22,23]; ice=np.array(L)[np.clip((v*len(L)).astype(int),0,len(L)-1)]
fr=v*len(L)-np.floor(v*len(L)); ice2=np.array(L)[np.clip((v*len(L)).astype(int)+1,0,len(L)-1)]; k7=(v*len(L)).astype(int); ice=np.where((fr>D)&(k7!=8)&(k7!=7),ice2,ice); I[P1]=ice[P1]
su=P1&~np.roll(P1,1,0); I[su]=20; sx=P1&~np.roll(P1,1,1); I[sx]=21; dx=P1&~np.roll(P1,-1,1); I[dx]=24; gi=P1&~np.roll(P1,-1,0); I[gi]=24
P2=scritta('CRAZE',CAR+'knewave.ttf',50,66,147,196,arco=.10,obl=.16)
sh=np.zeros_like(P2)
for k in range(1,5): sh|=np.roll(P2,(k,k),(0,1))
o=giro(P2|sh,2); I[giro(o)]=0; I[o]=20; o1=giro(P2|sh,1); I[o1]=1; low=sh&~P2; I[low]=29; v=np.clip((Y-147)/52,0,.999); L=[10,26,26,27,27,28,28,29]; I[P2]=sfuma(v,L)[P2]
su=P2&~np.roll(P2,1,0); I[su]=20; gi=P2&~np.roll(P2,(-1,-1),(0,1)); I[gi&~su]=29
for x,y,q in((92,154,5),(238,150,6),(178,152,4)):      # scintille
    I[y,x-q:x+q+1]=20; I[y-q:y+q+1,x]=20; I[y-1:y+2,x-1:x+2]=20; I[y,x-q]=I[y,x+q]=I[y-q,x]=I[y+q,x]=26
Image.fromarray(P[I]).save('tributo.png')
def scrivi(out):
    with open(out,'w') as f:
        f.write('/* Perpetual Craze: omaggio al primo nome del gioco. Disegno originale in pixel art, fatto da tools/tribute.py: del vecchio titolo usa solo il nome */\n#include <stdint.h>\n')
        f.write('const uint32_t tribute_pal[32] = {'+','.join('0x%s'%c for c in PAL)+'};\nconst uint8_t tribute_px[256 * 320] = {\n'); f.write(',\n'.join(','.join(map(str,q)) for q in I.tolist())); f.write('\n};\n')
if len(sys.argv)>2: scrivi(sys.argv[2])
