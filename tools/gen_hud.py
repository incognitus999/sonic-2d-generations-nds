from PIL import Image,ImageDraw,ImageFilter
import glob,sys
fs=sorted(glob.glob('/home/claude/w/h/*.png'));U='/mnt/user-data/uploads/'
T=lambda i:Image.open(fs[i]).convert('RGBA')
def runs(im):
    a=im.split()[3].point(lambda v:255*(v>90));w,h=a.size;c=[a.crop((x,0,x+1,h)).getbbox() is not None for x in range(w)]
    o=[];s=None
    for x,v in enumerate(c+[0]):
        if v and s is None:s=x
        if not v and s is not None:
            g=im.crop((s,0,x,h));o.append(g.crop(g.split()[3].getbbox()));s=None
    assert len(o)>=10,len(o);return o[:10]
def fit(g,w,h,cw,ch):
    k=min(w/g.width,h/g.height);g=g.resize((max(1,round(g.width*k)),max(1,round(g.height*k))),1)
    c=Image.new('RGBA',(cw,ch));c.paste(g,((cw-g.width)//2,(ch-g.height)//2),g);return c
def outline(g,fill,edge):
    a=g.split()[3].point(lambda v:255*(v>100));c=Image.new('RGBA',g.size)
    c.paste(Image.new('RGBA',g.size,edge),(0,0),a.filter(ImageFilter.MaxFilter(3)));c.paste(Image.new('RGBA',g.size,fill),(0,0),a);return c
# ---- fondo inferior (coordenadas de la captura 3DS x0.4) ----
S=4;B=Image.new('RGBA',(256*S,192*S),(232,232,236,255));d=ImageDraw.Draw(B)
P=lambda pts,c:d.polygon([(x*S,y*S) for x,y in pts],fill=c)
def band(y,edge,up,c):
    P([(0,edge)]+[(x,y+(0 if (x//9)%2 else 9)*up) for x in range(0,271,9)]+[(256,edge)],c)
band(16,0,1,(10,10,10));band(12,0,1,(10,80,235));band(137,192,-1,(10,10,10));band(141,192,-1,(230,12,12))
t=T(7)
def put(im,x,y,w):
    im=im.resize((w*S,round(w*S*im.height/im.width)),1);B.alpha_composite(im,(x*S,y*S)) if x>=0 and y>=0 else B.paste(im,(x*S,y*S),im)
def part(box):
    p=t.crop(box);return p.crop(p.split()[3].getbbox())
put(part((97,0,176,71)),0,0,50);put(part((181,2,232,53)),34,148,30)
put(part((0,0,96,84)),0,146,52);put(part((174,82,251,126)),196,162,60)
for x,y,r in((222,112,8),(206,139,6),(236,128,11),(60,4,7),(90,20,4)):
    d.regular_polygon((x*S,y*S,(r+2)*S),5,fill=(10,10,10)) if False else None
d.rounded_rectangle((55*S,71*S-4,204*S,76*S+4),radius=8,fill=(255,214,0))
d.rectangle((55*S,71*S,204*S,76*S),fill=(255,255,255))
for box,x,y in(((0,86,76,115),3,63),((77,86,146,115),199,63)):put(part(box),x,y,50)
d.rounded_rectangle((89*S,27*S,167*S,53*S),radius=13*S,fill=(8,8,12))
put(T(11),94,28,25)
B=B.resize((256,192),1).convert('RGB').quantize(236,dither=0)
pal=B.getpalette()[:708];px=[v+3 for v in B.getdata()]
C=[(0,0,0),(40,224,248),(255,255,255)]+[tuple(pal[i:i+3]) for i in range(0,len(pal),3)];C+=[(0,0,0)]*(240-len(C))
rgb=lambda c:(c[0]>>3)|(c[1]>>3)<<5|(c[2]>>3)<<10|0x8000
def arr(n,v,t='unsigned char'):return f'const {t} {n}[{len(v)}] __attribute__((aligned(4))) = {{{",".join(map(str,v))}}};\n'
open('assets/bottom_bg.c','w').write('/* fondo inferior, generado por tools/gen_hud.py */\n'+arr('bottom_bg_pal',[rgb(c) for c in C],'unsigned short')+arr('bottom_bg_data',px))
# ---- sprites ----
sheets={}
def tiles(im):
    return [im.getpixel((x+i,y+j)) for y in range(0,im.height,8) for x in range(0,im.width,8) for j in range(8) for i in range(8)]
watch=fit(T(13),16,16,16,16);ring=fit(T(6),14,14,16,16)
tm=[fit(g,11,15,16,16) for g in runs(Image.open(U+'1798739846680_image.png').convert('RGBA'))]
for dots in((4,9),(11,)):
    c=Image.new('RGBA',(16,16));q=ImageDraw.Draw(c)
    for y in dots:q.rectangle((6,y,9,y+3),fill=(20,20,170));q.rectangle((7,y+1,8,y+2),fill=(0,210,255))
    tm.append(c)
sheets['top']=[watch,ring]
sheets['time']=tm
sys.path.insert(0,'tools')
from ring_digits import ring_digits
sheets['ring']=ring_digits()
# barra de boost a partir de la hoja grande (coordenadas de la imagen de 1024x1024)
H=Image.open(U+'1798740415884_image.png').convert('RGBA')
CH=[(145,153),(190,134),(400,132),(470,117),(560,87),(640,68),(788,63),(724,154)]
def barra(lv):
    im=H.crop((0,0,1024,200));m=Image.new('L',im.size);ImageDraw.Draw(m).polygon(CH,fill=255)
    im.paste((6,12,40,255),(0,0),m)
    if lv:
        lim=145+lv*64.5
        f=Image.new('L',im.size);ImageDraw.Draw(f).polygon([(0,0),(lim+45,0),(lim-20,200),(0,200)],fill=255)
        f=Image.composite(m,Image.new('L',im.size),f);im.paste((40,232,250,255),(0,0),f)
        if lv<10:
            gd=Image.new('L',im.size);ImageDraw.Draw(gd).polygon([(lim+45,0),(lim+90,0),(lim+25,200),(lim-20,200)],fill=255)
            im.paste((226,184,70,255),(0,0),Image.composite(m,Image.new('L',im.size),gd))
    return im.crop((18,20,952,184))
orb=H.crop((20,632,240,748));orb=orb.crop(orb.split()[3].getbbox())
boost=[]
for lv in range(11):
    c=Image.new('RGBA',(128,64))
    c.alpha_composite(barra(lv).resize((128,26),1),(0,36))
    c.alpha_composite(orb.resize((38,21),1),(1,23))
    b=Image.new('RGBA',(56,56));q=ImageDraw.Draw(b)
    q.ellipse((0,0,55,55),fill=(25,60,200),outline=(255,255,255),width=5)
    q.line((17,15,28,29),fill='white',width=7);q.line((39,15,28,29),fill='white',width=7);q.line((28,28,28,43),fill='white',width=7)
    c.alpha_composite(b.resize((14,14),1),(38,22))
    c.alpha_composite(T(14),(53,21))
    boost.append(c)
digL=Image.open(U+'1798739288534_image.png').convert('RGBA')
sheets_sub={'life':[fit(g,15,21,16,32) for g in runs(digL)]}
mk=[]
for i in(25,23,24,27,18,16,17,19):
    g=T(i).resize((32,32),1);a=g.split()[3].point(lambda v:255*(v>100));c=Image.new('RGBA',(32,32))
    c.paste((40,120,230,255),(0,0),a);c.paste((120,205,255,255),(0,0),a.filter(ImageFilter.MinFilter(3)));mk.append(c)
sheets_sub['mark']=mk;sheets_sub['star']=[fit(T(12),30,30,32,32)]
def palette_of(ims,n):
    px=[p[:3] for im in ims for p in im.getdata() if p[3]>110]
    s=Image.new('RGB',(len(px),1));s.putdata(px);q=s.quantize(n,dither=0);l=q.getpalette()[:n*3]
    return [tuple(l[i:i+3]) for i in range(0,len(l),3)]
def index(im,p):
    o=Image.new('P',im.size)
    o.putdata([0 if c[3]<=110 else 1+min(range(len(p)),key=lambda k:sum((c[j]-p[k][j])**2 for j in range(3))) for c in im.getdata()]);return o
out='#include "hud_data.h"\n';hdr='#pragma once\n'
for name,group,n in(('main',{**sheets,'boost':[b.crop((x,0,x+64,64)) for b in boost for x in(0,64)]},255),('sub',sheets_sub,255)):
    p=palette_of([i for v in group.values() for i in v],n)
    l=[0]+[rgb(c) for c in p];out+=arr(f'hud_{name}_pal',l,'unsigned short');hdr+=f'#define HUD_{name.upper()}_NCOL {len(l)}\nextern const unsigned short hud_{name}_pal[];\n'
    for k,v in group.items():
        out+=arr('hud_'+k,[b for i in v for b in tiles(index(i,p))]);hdr+=f'extern const unsigned char hud_{k}[];\n'
open('assets/hud_data.c','w').write(out);open('assets/hud_data.h','w').write(hdr)
# vista previa
V=Image.new('RGB',(256,388),(90,150,210));bg=Image.new('P',(256,192));bg.putdata(px);bg.putpalette([v for c in C for v in c]);V.paste(bg.convert('RGB'),(0,196))
def at(i,x,y):V.paste(i,(x,y),i)
at(watch,4,3);x=21
for ch in [0,10,3,4,11,9,8]:at(tm[ch],x,3);x+=10
at(ring,4,21);at(sheets['ring'][4],22,21);at(sheets['ring'][4],30,21);at(boost[7],4,128)
at(sheets_sub['star'][0],84,196+59);at(mk[0],84,196+57)
at(sheets_sub['life'][0],128,196+24);at(sheets_sub['life'][5],144,196+24)
V=V.point(lambda v:(v>>3)*255//31);V.resize((768,1164),0).save('/home/claude/w/preview.png')
exec(open('tools/hud_hd.py').read(),{'__file__':'tools/hud_hd.py'})
