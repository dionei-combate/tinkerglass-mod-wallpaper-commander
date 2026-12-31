"""Generate/check four-language catalog offline. No network/device. Run --write only after source changes."""
import json,re,struct,sys
from pathlib import Path
p=Path(__file__).resolve().parent
c=json.loads((p/'wc_i18n_catalog.json').read_text(encoding='utf-8'))
L=['en-US','pt-BR','es','fr'];assert c['schema']==1 and c['languages']==L and c['default']=='en-US'
phrases=c['strings']
for k,row in phrases.items():
 assert set(row)==set(L) and all(isinstance(v,str) and v for v in row.values()),k
 fmt=lambda s:re.findall(r'%[a-zA-Z]+',s)
 assert all(fmt(v)==fmt(row['en-US']) for v in row.values()),k
def lit(s):return json.dumps(s,ensure_ascii=False)
header='/* Generated from wc_i18n_catalog.json; do not edit directly. */\nstatic const struct wc_phrase wc_phrases[]={\n'+''.join('{'+lit(k)+',{'+','.join(lit(row[l]) for l in L)+'}},\n' for k,row in phrases.items())+'};\n'
if '--write' in sys.argv:(p/'wc_i18n_catalog.h').write_text(header,encoding='utf-8')
assert (p/'wc_i18n_catalog.h').read_text(encoding='utf-8')==header,'run --write after edits'
files=['bgl_first_readonly_review.c','bgl_awake.c','bgl_static_action.c','bgl_about.h','wc_language.c','wc_hub.c']
allow={'Wallpaper Commander','DJI Gallery','COMBATE FPV','Dionei Santos de Oliveira','COMBATE FPV | Brasil','DJI Goggles N3 01.00.0900','Dionei Santos de Oliveira | COMBATE FPV | Brasil','COMBATE FPV | Brazil','Dionei Santos de Oliveira | COMBATE FPV | Brazil','English (United States)','Português do Brasil','Español','Français'}
for f in files:
 text=(p/f).read_text(encoding='utf-8')
 for k in re.findall(r'wc_tr\("([^"]+)"\)',text):assert k in phrases,(f,k)
 # Explicit list of human-facing source literals remaining; technical tokens and brand exempt.
 for v in re.findall(r'(?<!wc_tr\()"([^"\n]+)"',text):
  if ' ' in v and re.match(r'[A-ZÀ-ÿ]',v) and len(v)<160:assert v in allow,(f,v)
for font in ('body','strong','small','title','mono'):
 b=(p/'assets'/f'{font}.tgf').read_bytes()
 assert b[:4]==b'TGF1';n=struct.unpack_from('<H',b,10)[0]
 widths={struct.unpack_from('<I',b,16+i*20)[0]:struct.unpack_from('<H',b,16+i*20+12)[0] for i in range(n)}
 for k,row in phrases.items():
  for l,v in row.items():
   assert set(map(ord,v))<=set(widths),(font,k,l)
 # Screen titles/controls actual role, 1140 pixel bounds.
 keys=[k for k in phrases if k.startswith('menu.') or k.startswith('language.')]
 if font=='title': keys=['language','menu.gallery','menu.restore','menu.awake','menu.about','about.legal','about.features']
 if font=='small':keys=['language.controls','action.confirm','action.apply','action.restore']
 if font=='strong':keys=[k for k in phrases if k.startswith('about.')]
 if font=='body':keys=['language.pt','language.en','language.es','language.fr']
 if font not in ('title','small','strong','body'):keys=[]
 for k in keys:
  for l,v in phrases[k].items():
   w=sum(widths[ord(ch)] for ch in v)
   assert w<=1140,(font,k,l,w)
print('PASS catalog',len(phrases),'keys',len(L),'languages; placeholder parity; source display-string gate; atlas glyphs and width gates')
