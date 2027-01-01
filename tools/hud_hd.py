"""Anillo, reloj, numeros del tiempo (paleta propia) y franja redondeada. Parchea assets/hud_data.*"""
from PIL import Image,ImageDraw
import os,re
D=os.path.dirname(os.path.abspath(__file__));A=os.path.join(D,'..','assets')
L=lambda n:Image.open(os.path.join(D,n)).convert('RGBA')
def res(g,w,h):return g.convert('RGBa').resize((w,h),Image.LANCZOS).convert('RGBA')
def canvas(g,x,y,w=16,h=32):
    c=Image.new('RGBA',(w,h));c.paste(g,(x,y));return c
# anillo a 18 px y reloj a su tamano original (20x22)
r=L('hud_ring_icon.png').crop((1,1,15,15));ring=canvas(res(r,18,18),7,7,32,32)
watch=canvas(L('hud_watch.png'),0,0,32,32)
# numeros
S=L('hud_time_digits.png');a=S.split()[3].point(lambda v:255*(v>140));runs=[];s=None
for x in range(S.width+1):
    v=x<S.width and a.crop((x,0,x+1,S.height)).getbbox() is not None
    if v and s is None:s=x
    if not v and s is not None:
        b=a.crop((s,0,x,S.height)).getbbox();runs.append((s,x,b));s=None
assert len(runs)==10
top=min(b[1] for *_,b in runs);bot=max(b[3] for *_,b in runs)
def digit(i,h,y):
    s,e,_=runs[i];g=S.crop((s,top,e,bot));w=round(g.width*h/g.height)
    return canvas(res(g,w,h),0,y),w
def dots(cys):                      # dos puntos y punto, con el mismo degradado y borde
    k=8;c=Image.new('RGBA',(8*k,32*k));q=ImageDraw.Draw(c)
    for cy in cys:
        q.ellipse((0,(cy-3)*k,6*k,(cy+3)*k),fill=(8,0,160,255))
        q.ellipse((1.2*k,(cy-1.8)*k,4.8*k,(cy+1.8)*k),fill=(0,110+cy*7,255,255))
    return canvas(res(c,8,32),0,0)
big=[digit(i,19,2) for i in range(10)];small=[digit(i,14,7) for i in range(10)]
times=[d for d,w in big]+[dots((8,16)),dots((18,))]+[d for d,w in small]
# cada glifo pegado a la izquierda; avance = ancho visible + 1 px de separacion
TW=[]
for n,im in enumerate(times):
    l,_,r,_=im.split()[3].point(lambda v:255*(v>110)).getbbox()
    c=Image.new('RGBA',im.size);c.paste(im.crop((l,0,r,im.height)),(0,0));times[n]=c;TW.append(r-l+1)
ims=[ring,watch]+times
px=[p[:3] for im in ims for p in im.getdata() if p[3]>110]
t=Image.new('RGB',(len(px),1));t.putdata(px);q=t.quantize(255,dither=0).getpalette()[:765]
P=[tuple(q[i:i+3]) for i in range(0,len(q),3)]
cache={}
def idx(p):
    if p[3]<=110:return 0
    k=p[:3]
    if k not in cache:cache[k]=1+min(range(len(P)),key=lambda n:sum((k[j]-P[n][j])**2 for j in range(3)))
    return cache[k]
def tiles(im):return [idx(im.getpixel((x+i,y+j))) for y in range(0,im.height,8) for x in range(0,im.width,8) for j in range(8) for i in range(8)]
pal=[0]+[(c[0]>>3)|(c[1]>>3)<<5|(c[2]>>3)<<10|0x8000 for c in P]
def arr(n,v,ty='unsigned char'):return f'const {ty} {n}[{len(v)}] __attribute__((aligned(4))) = {{{",".join(map(str,v))}}};\n'
f=os.path.join(A,'hud_data.c');s=open(f).read()
s=re.sub(r'const unsigned (short hud_hd_pal|char hud_time_w)\[.*\n','',s)
for n,v in(('hud_top',tiles(ring)+tiles(watch)),('hud_time',[b for im in times for b in tiles(im)])):
    s,k=re.subn(rf'const unsigned char {n}\[.*\n',lambda m:arr(n,v),s);assert k==1
s+=arr('hud_hd_pal',pal,'unsigned short')+arr('hud_time_w',TW);open(f,'w').write(s)
h=os.path.join(A,'hud_data.h');s=open(h).read()
if 'hud_hd_pal' not in s:open(h,'a').write(f'#define HUD_HD_NCOL {len(pal)}\nextern const unsigned short hud_hd_pal[];\nextern const unsigned char hud_time_w[];\n')
