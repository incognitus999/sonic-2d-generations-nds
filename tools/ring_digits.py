"""Numeros del contador de anillos: mismo alto, misma linea base y sombra negra."""
from PIL import Image
import os
def ring_digits():
    im=Image.open(os.path.join(os.path.dirname(__file__),'ring_digits.png')).convert('RGBA')
    a=im.split()[3].point(lambda v:255*(v>90));runs=[];s=None
    for x in range(im.width+1):
        v=x<im.width and a.crop((x,0,x+1,im.height)).getbbox() is not None
        if v and s is None:s=x
        if not v and s is not None:
            box=a.crop((s,0,x,im.height)).getbbox();runs.append(im.crop((s,box[1],x,box[3])));s=None
    assert len(runs)==10
    out=[]
    for g in runs:
        while g.height>11:                      # el 4 traia 1 px de mas: se quita una fila central
            m=g.height//2;n=Image.new('RGBA',(g.width,g.height-1))
            n.paste(g.crop((0,0,g.width,m)),(0,0));n.paste(g.crop((0,m+1,g.width,g.height)),(0,m));g=n
        mask=g.split()[3].point(lambda v:255*(v>90))
        c=Image.new('RGBA',(16,16));black=Image.new('RGBA',g.size,(0,0,0,255))
        x=(9-g.width)//2;y=2
        c.paste(black,(x+1,y+1),mask);c.paste(black,(x+1,y+2),mask)   # sombrita negra
        solid=g.copy();solid.putalpha(mask);c.paste(solid,(x,y),mask)
        out.append(c)
    return out
