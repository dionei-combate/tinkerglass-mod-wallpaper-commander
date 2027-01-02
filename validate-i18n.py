"""Generate/check six-language catalog offline. No network/device. Run --write only after source changes."""
import json,re,struct,sys
from pathlib import Path
p=Path(__file__).resolve().parent
c=json.loads((p/'wc_i18n_catalog.json').read_text(encoding='utf-8'))
L=['en-US','pt-BR','es','fr','de-DE','zh-CN'];assert c['schema']==1 and c['languages']==L and c['default']=='en-US'
phrases=c['strings']
for k,row in phrases.items():
 assert set(row)==set(L) and all(isinstance(v,str) and v for v in row.values()),k
 fmt=lambda s:re.findall(r'%[a-zA-Z]+',s)
 assert all(fmt(v)==fmt(row['en-US']) for v in row.values()),k
def lit(s):return json.dumps(s,ensure_ascii=False)
header='/* Generated from wc_i18n_catalog.json; do not edit directly. */\nstatic const struct wc_phrase wc_phrases[]={\n'+''.join('{'+lit(k)+',{'+','.join(lit(row[l]) for l in L)+'}},\n' for k,row in phrases.items())+'};\n'
if '--write' in sys.argv:(p/'wc_i18n_catalog.h').write_text(header,encoding='utf-8')
assert (p/'wc_i18n_catalog.h').read_text(encoding='utf-8')==header,'run --write after edits'
files=['bgl_first_readonly_review.c','bgl_awake.c','bgl_static_action.c','bgl_about.h','wc_language.c','wc_hub.c','wc_native_ui.h']
allow={'COMBATE FPV | %s','Dionei de Oliveira | %s','Wallpaper Commander','DJI Gallery','COMBATE FPV','Dionei de Oliveira','Core 75583543 | SDK 1.11.0','COMBATE FPV | Brasil','DJI Goggles N3 01.00.1500','Dionei de Oliveira | COMBATE FPV | Brasil','COMBATE FPV | Brazil','Dionei de Oliveira | COMBATE FPV | Brazil','English (United States)','Português do Brasil','Español','Français','SD probe state %d: %s (device %u:%u)','SD verified but mount open/revalidation failed: errno %d (%s)','SD opened verified mount %s'}
for f in files:
 text=(p/f).read_text(encoding='utf-8')
 for k in re.findall(r'wc_tr\("([^"]+)"\)',text):assert k in phrases,(f,k)
 # Explicit list of human-facing source literals remaining; technical tokens and brand exempt.
 for v in re.findall(r'(?<!wc_tr\()"([^"\n]+)"',text):
  if ' ' in v and re.match(r'[A-ZÀ-ÿ]',v) and len(v)<160:assert v in allow,(f,v)
roles=json.loads((p/'tools/font/font-roles.json').read_text());assert set(sum(roles.values(),[]))==set(phrases)
for f in files:
 text=(p/f).read_text()
 for call in re.finditer(r'(?:tg_ui_text|about_line|caption)\(ui,TG_FONT_(\w+),[^;\n]*?;',text):
  role=call.group(1).lower()
  for key in re.findall(r'wc_tr\("([^"]+)"\)',call.group(0)):assert key in roles[role],(f,role,key)
 for role,key in re.findall(r'\b(HEAD|BODY)\("([^"]+)"',text):
  if key in phrases:assert key in roles['title' if role=='HEAD' else 'strong']
for font in ('body','strong','small','title','mono'):
 b=(p/'assets'/f'{font}.tgf').read_bytes();assert b[:4]==b'TGF1';n=struct.unpack_from('<H',b,10)[0]
 widths={struct.unpack_from('<I',b,16+i*20)[0]:struct.unpack_from('<H',b,16+i*20+12)[0] for i in range(n)}
 for k in roles[font]:
  for l,v in phrases[k].items():
   assert set(map(ord,v))<=set(widths),(font,k,l)
   assert sum(widths[ord(ch)] for ch in v)<=1140,(font,k,l)
print("PASS",len(phrases),"keys",len(L),"languages; glyphs/widths/placeholders")
