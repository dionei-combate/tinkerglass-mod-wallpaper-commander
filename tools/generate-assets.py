import argparse,json,struct,re
from pathlib import Path
from PIL import Image,ImageFont,ImageDraw
from fontTools.ttLib import TTFont
P=Path(__file__).resolve().parent.parent;F=P/'tools/font';parser=argparse.ArgumentParser();parser.add_argument('--write',action='store_true');write=parser.parse_args().write
catalog=json.loads((P/'wc_i18n_catalog.json').read_text())['strings'];roles=json.loads((F/'font-roles.json').read_text());all_latin={ord(ch) for row in catalog.values() for value in row.values() for ch in value if ord(ch)<0x3000};assert set(sum(roles.values(),[]))==set(catalog)
faces={'body':('Regular',34),'strong':('Bold',34),'small':('Regular',26),'title':('Bold',52),'mono':('Mono',26)}
for name,(face,size) in faces.items():
 base=(F/'base-atlases'/f'{name}.tgf').read_bytes();px,line_h,asc,n=struct.unpack_from('<HHHH',base,4);assert px==size
 table=base[16:16+n*20];data=bytearray(base[16+n*20:]);already={struct.unpack_from('<I',table,i*20)[0] for i in range(n)}
 wanted=all_latin|{ord(ch) for k in roles[name] for value in catalog[k].values() for ch in value};additions=[]
 fp=F/f'AtkinsonHyperlegible-{face}.ttf' if face!='Mono' else F/'AtkinsonHyperlegibleMono.ttf';cp=F/f'WC-CJK-SC-{"Bold" if face=="Bold" else "Regular"}.otf'
 latin=ImageFont.truetype(str(fp),size);cjk=ImageFont.truetype(str(cp),size)
 if face=='Mono':latin.set_variation_by_name(b'Regular')
 lmap=TTFont(fp).getBestCmap();cmap=TTFont(cp).getBestCmap()
 for c in sorted(wanted-already):
  assert c in lmap or c in cmap
  font=latin if c in lmap else cjk;ch=chr(c);x0,y0,x1,y1=font.getbbox(ch);w,h=x1-x0,y1-y0;adv=round(font.getlength(ch));fsasc,_=font.getmetrics();yoff=y0+asc-fsasc;assert h<=line_h;yoff=max(0,min(yoff,line_h-h));assert w>0 and h>0 and adv>0
  img=Image.new('L',(w,h),0);ImageDraw.Draw(img).text((-x0,-y0),ch,font=font,fill=255);assert img.getbbox()
  additions.append(struct.pack('<IHHhhHHI',c,w,h,x0,yoff,adv,0,len(data)));data.extend(img.tobytes())
 result=b'TGF1'+struct.pack('<HHHHI',px,line_h,asc,n+len(additions),0)+table+b''.join(additions)+bytes(data)
 target=P/'assets'/f'{name}.tgf'
 if write:target.write_bytes(result)
 else:assert target.read_bytes()==result
 print('PASS',name,n,len(additions),len(result))
img=Image.open(P/'source-art/title-alpha.png').convert('L');assert img.size==(1120,290);old=(P/'about_logo_alpha.h').read_text();assert b''.join(bytes([int(a)])*int(n) for n,a in re.findall(r'\{(\d+),(\d+)\}',old))==img.tobytes()
