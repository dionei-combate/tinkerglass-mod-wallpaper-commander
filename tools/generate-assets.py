#!/usr/bin/env python3
"""Verify or regenerate the licensed glyph atlases and original title raster."""
import argparse, importlib.util, itertools, json, re
from pathlib import Path
from PIL import Image

p=Path(__file__).resolve().parent.parent
args=argparse.ArgumentParser()
args.add_argument('--write',action='store_true')
write=args.parse_args().write
spec=importlib.util.spec_from_file_location('fontgen',p/'tools/font/gen_font.py')
g=importlib.util.module_from_spec(spec); spec.loader.exec_module(g)
codepoints=json.loads((p/'tools/font/glyphs.json').read_text(encoding='utf-8'))
phrases=json.loads((p/'wc_i18n_catalog.json').read_text(encoding='utf-8'))['strings']
g.CHARS=sorted(set(chr(n) for n in codepoints)|set(''.join(v for row in phrases.values() for v in row.values())))
for name,(face,px) in g.FONTS.items():
    target=p/'assets'/f'{name}.tgf'; new=g.build(face,px)
    if write: target.write_bytes(new)
    else: assert target.read_bytes()==new, target.name
    print('PASS',target.name,len(new))
# The original 1120x290 grayscale alpha-mask is the editable title bitmap.
img=Image.open(p/'source-art/title-alpha.png').convert('L'); assert img.size==(1120,290)
old=(p/'about_logo_alpha.h').read_text(encoding='utf-8')
expected=b''.join(bytes([int(a)])*int(n) for n,a in re.findall(r'\{(\d+),(\d+)\}',old))
if write and expected!=img.tobytes():
    runs=[]
    for a, grp in itertools.groupby(img.tobytes()):
        n=sum(1 for _ in grp)
        while n: k=min(n,65535);runs.append((k,a));n-=k
    body=',\n'.join('{%d,%d}'%x for x in runs)+',\n'
    pre=old.split('static const struct about_logo_run about_logo_runs[]={')[0]
    (p/'about_logo_alpha.h').write_text(pre+'static const struct about_logo_run about_logo_runs[]={\n'+body+'};\n',encoding='utf-8')
else:
    assert expected==img.tobytes(),'title alpha mismatch'
print('PASS original title alpha')
