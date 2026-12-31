#!/usr/bin/env python3
"""Create deterministic original procedural landscapes for gallery QA only."""
from pathlib import Path
from PIL import Image,ImageDraw
import math,random,sys
p=Path(sys.argv[1]); p.mkdir(parents=True,exist_ok=True)
W,H=1920,1080
palettes=[('Alpine',(18,43,78),(243,169,113),(45,86,107),(25,62,69),(255,218,155)),('Coast',(11,65,86),(103,217,208),(38,109,122),(23,79,91),(255,242,187)),('Aurora',(14,18,49),(75,143,142),(37,64,91),(18,46,61),(150,254,206)),('Dunes',(93,48,69),(245,172,113),(179,97,64),(113,65,74),(255,212,132)),('Evening',(42,34,80),(190,107,163),(93,74,127),(58,44,102),(247,201,198)),('Lake',(13,42,56),(119,174,179),(69,107,111),(25,73,80),(246,217,153))]
for idx,(name,top,end,far,near,sun) in enumerate(palettes):
 rng=random.Random(202600+idx); im=Image.new('RGB',(W,H)); d=ImageDraw.Draw(im)
 for y in range(H):
  t=y/H; color=tuple(round(a+(b-a)*t) for a,b in zip(top,end));d.line((0,y,W,y),fill=color)
 sx=350+idx*225; sy=260+idx%2*80; radius=88 if idx!=2 else 44
 d.ellipse((sx-radius,sy-radius,sx+radius,sy+radius),fill=sun)
 if idx==2:
  for _ in range(120):
   x=rng.randrange(W);y=rng.randrange(400);r=rng.choice([1,1,2]);d.ellipse((x,y,x+r*2,y+r*2),fill=(170,205,224))
 for layer,color in enumerate((far,near)):
  xs=list(range(-120,W+160,160)); pts=[]
  for x in xs:
   y=540+layer*165+int(100*math.sin(x/230+idx+layer))+rng.randrange(-65,66);pts.append((x,y))
  d.polygon(pts+[(W,H),(0,H)],fill=color)
 if idx in (1,5):
  for y in range(805,H,17):
   t=(y-805)/(H-805); col=tuple(round(a+(b-a)*t*.18) for a,b in zip(near,sun));x=rng.randrange(20,500);d.line((x,y,W-x,y),fill=col,width=2)
 im.save(p/f'{name}.jpg',quality=88,progressive=False,optimize=True)
print('Created six synthetic landscape JPEGs, no third-party imagery')
