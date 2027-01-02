import numpy as np, subprocess, sys, os, hashlib, struct, json
from pathlib import Path
from scipy import ndimage as ndi
from PIL import Image
W,H=768,432
if len(sys.argv)!=3:raise SystemExit('usage: generate-original-orbit.py USER_OWNED_VIDEO_ONLY.mp4 OUT_ASSET_DIR')
src=sys.argv[1];out=Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
assert hashlib.sha256(Path(src).read_bytes()).hexdigest()=='745c9753d31323cc2f383fb72a059bbb50109a4fe897dd86d7d16aa16bbcac88','exact approved source required'
# exact video frames only, 30 fps by selecting every fourth source frame (final hold keeps R4 last frame) (no synthesized motion).
cmd=['ffmpeg','-hide_banner','-loglevel','error','-i',src,'-vf',f"select=not(mod(n\\,4))*not(eq(n\\,692))+eq(n\\,694),scale={W}:{H}:flags=lanczos",' -vsync'.strip(),'0','-f','rawvideo','-pix_fmt','rgb24','pipe:1']
dec=subprocess.Popen(cmd,stdout=subprocess.PIPE)
def read():
 b=dec.stdout.read(W*H*3)
 return np.frombuffer(b,dtype=np.uint8).reshape(H,W,3).astype(np.float32) if len(b)==W*H*3 else None
first=read()
Y,X=np.mgrid[0:H,0:W]; rad=np.sqrt((X-(W-1)/2)**2+(Y-(H-1)/2)**2)
rb=(rad/3).astype(int)
profile=np.array([np.percentile(first[rb==i],45,axis=0) for i in range(rb.max()+1)])
profile=ndi.gaussian_filter1d(profile,1.1,axis=0)
base=profile[rb]
st=ndi.generate_binary_structure(2,1)
d4=np.sqrt((np.arange(-4,5)[:,None])**2+(np.arange(-4,5)[None,:])**2)<=4
d2=np.sqrt((np.arange(-2,3)[:,None])**2+(np.arange(-2,3)[None,:])**2)<=2
# Foreground segmentation separates dense embroidery from thin luminous effects.
def matte(f):
 delta=np.max(np.abs(f-base),axis=2)
 # robust background reject; high-difference strokes retained but dark embroidery
 # is made opaque within connected dense components rather than green-keying.
 hi=delta>22
 dense=ndi.binary_opening(hi,d4)
 dense=ndi.binary_closing(dense,d2)
 lab,n=ndi.label(dense); sz=np.bincount(lab.ravel()); sz[0]=0
 dense=sz[lab]>80
 dense=ndi.binary_fill_holes(dense)
 dense=ndi.binary_dilation(dense,d2)&ndi.binary_dilation(hi,d2)
 # Full interiors with dark uniform patches: closing and fill separately per dense body.
 dense=ndi.binary_fill_holes(ndi.binary_closing(dense,d2))
 smooth=np.clip((delta-10)/30,0,1); smooth=smooth*smooth*(3-2*smooth)
 # reject background/noisy specks by requiring connection near substantive difference 
 significant=ndi.binary_dilation(ndi.binary_opening(delta>23,st),iterations=2)
 smooth*=significant
 a=np.maximum(smooth,ndi.gaussian_filter(dense.astype(np.float32),0.7))
 a=np.where(dense,1,a)
 a=np.where(a<.045,0,a)
 # Undo background contribution in soft antialiased edges and light streaks.
 rgb=np.clip((f-base*(1-a[...,None]))/np.maximum(a[...,None],.01),0,255)
 rgba=np.dstack((rgb,a*255)).astype(np.uint8)
 rgba[rgba[:,:,3]==0,:3]=0
 return Image.fromarray(rgba,'RGBA').resize((640,360),Image.Resampling.LANCZOS)

# Original matte, faster baseline JPEG colors plus bit-exact RLE alpha.
import io
def encode_alpha(arr):
 a=np.asarray(arr,dtype=np.uint8).reshape(-1)
 edges=np.flatnonzero(a[1:]!=a[:-1])+1
 starts=np.r_[0,edges];ends=np.r_[edges,len(a)]
 out=bytearray();lit=bytearray()
 def flush():
  while lit:
   n=min(len(lit),32767);out.extend(struct.pack('<H',0x8000|n));out.extend(lit[:n]);del lit[:n]
 for i,j in zip(starts,ends):
  n=int(j-i)
  if n>=4:
   flush()
   while n:
    k=min(n,32767);out.extend(struct.pack('<HB',k,int(a[i])));n-=k
  else:
   lit.extend(a[i:j].tobytes())
   if len(lit)>=32760:flush()
 flush()
 return bytes(out)
def decode_alpha(b,n):
 p=0;out=bytearray()
 while p<len(b):
  count=struct.unpack_from('<H',b,p)[0];p+=2;k=count&32767;assert k
  if count&32768:out.extend(b[p:p+k]);p+=k
  else:out.extend(bytes([b[p]])*k);p+=1
 assert p==len(b) and len(out)==n
 return bytes(out)
group=[];meta=[];psnr=[];alpha_sizes=[]
for n in range(174):
 f=first if n==0 else read()
 if f is None:raise RuntimeError('truncated source')
 a=matte(f);arr=np.asarray(a);alpha=encode_alpha(arr[:,:,3]);assert decode_alpha(alpha,640*360)==arr[:,:,3].tobytes()
 b=io.BytesIO();a.convert('RGB').save(b,format='JPEG',quality=94,subsampling=2,optimize=True,progressive=False)
 jpg=b.getvalue();payload=b'WAF1'+struct.pack('<I',len(jpg))+jpg+alpha
 group.append(payload);alpha_sizes.append(len(alpha))
 rgb=np.array(Image.open(io.BytesIO(jpg)).convert('RGB'),dtype=np.float32);vis=arr[:,:,3]>200
 mse=np.mean((rgb[vis]-arr[:,:,:3][vis])**2) if vis.any() else 0
 psnr.append(10*np.log10(255*255/max(mse,1e-8)))
 if n in (0,30,60,90,120,150,173):
  prev=np.dstack([rgb.astype(np.uint8),arr[:,:,3]]);Image.fromarray(prev,'RGBA').save(out/f'proof-{n:03}.png')
 if len(group)==58:
  ix=n//58;offset=[8+59*4]
  for v in group:offset.append(offset[-1]+len(v))
  blob=b'WCF3'+struct.pack('<I',58)+struct.pack('<59I',*offset)+b''.join(group)
  assert len(blob)<6*1024*1024 and max(map(len,group))<=180000
  p=out/f'about-orbit-{ix}.wcf';p.write_bytes(blob)
  meta.append({'name':p.name,'bytes':len(blob),'sha256':hashlib.sha256(blob).hexdigest(),'count':58,'max_frame_bytes':max(map(len,group))})
  group.clear();print(n,flush=True)
assert not group and dec.wait()==0
print(json.dumps(meta,indent=2));print('total bytes',sum(x['bytes'] for x in meta),'alpha RLE mean',np.mean(alpha_sizes),'visible RGB PSNR median/min',float(np.median(psnr)),float(np.min(psnr)))
