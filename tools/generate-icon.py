#!/usr/bin/env python3
"""Original, code-native Wallpaper Commander icon. No external images."""
import struct
from pathlib import Path
from PIL import Image, ImageDraw
p=Path(__file__).resolve().parent.parent
S=4; N=128
im=Image.new('RGBA',(N*S,N*S),(0,0,0,0)); d=ImageDraw.Draw(im)
def box(x): return tuple(int(k*S) for k in x)
def rounded(x,r,fill,outline=None,width=1): d.rounded_rectangle(box(x),radius=r*S,fill=fill,outline=outline,width=width*S)
def poly(a,fill): d.polygon([(int(x*S),int(y*S)) for x,y in a],fill=fill)
# Rounded deep-teal tile, neutral and recognizable at small scale.
rounded((5,5,123,123),25,'#091b27','#d4ab54',3)
rounded((12,12,116,116),20,'#112e3b')
# Rear wallpaper card: a warm gold edge gives layered-paper identity.
rounded((26,20,108,82),10,'#a17d40','#f3cf78',3)
# Main landscape card.
rounded((17,34,101,106),11,'#143b51','#f1c96b',3)
# Clip the artwork to the bounded interior by design, with flat landscape planes.
poly([(21,84),(43,55),(63,79),(76,64),(97,84),(97,94),(21,94)],'#46b9bc')
poly([(21,90),(40,74),(59,87),(76,70),(97,87),(97,98),(21,98)],'#1b697b')
d.ellipse(box((74,45,87,58)),fill='#f6d584')
# Strong lower strip symbolizes the selected wallpaper, no external brand mark.
rounded((31,97,87,101),2,'#f1c96b')
im=im.resize((N,N),Image.Resampling.LANCZOS)
(p/'assets/wallpaper-commander-icon.rgba').write_bytes(b'NC01'+struct.pack('<II',N,N)+im.tobytes())
im.save(p/'assets/wallpaper-commander-icon.png')
print('NC01 128x128 RGBA',len(im.tobytes())+12)
