#!/usr/bin/env python3
"""Embed the owner-approved transparent embroidered crest, no background treatment."""
import argparse,hashlib
from pathlib import Path
from PIL import Image
p=Path(__file__).resolve().parent.parent
parser=argparse.ArgumentParser();parser.add_argument('crest',type=Path);a=parser.parse_args()
raw=a.crest.read_bytes();im=Image.open(a.crest).convert('RGBA');alpha=im.getchannel('A');assert alpha.getextrema()[0]==0 and alpha.getextrema()[1]>220,'Transparent original crest required'
b=alpha.getbbox();assert b;im=im.crop(b);im.thumbnail((250,250),Image.Resampling.LANCZOS);assert im.width>30 and im.height>30
im.save(p/'source-art/wc-about-logo.png');pixels=[(a<<24)|(r<<16)|(g<<8)|b for r,g,b,a in im.getdata()]
lines=['/* Owner-approved crest; only aspect-preserving resize and transparent bounds crop. */',f'#define WC_LOGO_W {im.width}',f'#define WC_LOGO_H {im.height}','static const uint32_t wc_about_logo_pixels[]={']
for i in range(0,len(pixels),12):lines.append(','.join(f'0x{x:08x}u' for x in pixels[i:i+12])+',')
lines.append('};\n');(p/'wc_about_logo.h').write_text('\n'.join(lines));print('Crest SHA256',hashlib.sha256(raw).hexdigest(),'render',im.width,im.height)
