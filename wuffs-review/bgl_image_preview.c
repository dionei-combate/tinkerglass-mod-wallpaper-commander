/* Bounded static JPEG/PNG/BMP/WebP preview only.
 * Input memory is caller-owned and capped; decoded image, work buffer and output are bounded.
 */
#define WUFFS_IMPLEMENTATION
#define WUFFS_CONFIG__STATIC_FUNCTIONS
#define WUFFS_CONFIG__MODULES
#define WUFFS_CONFIG__MODULE__BASE
#define WUFFS_CONFIG__MODULE__ADLER32
#define WUFFS_CONFIG__MODULE__CRC32
#define WUFFS_CONFIG__MODULE__DEFLATE
#define WUFFS_CONFIG__MODULE__ZLIB
#define WUFFS_CONFIG__MODULE__JPEG
#define WUFFS_CONFIG__MODULE__PNG
#define WUFFS_CONFIG__MODULE__BMP
#define WUFFS_CONFIG__MODULE__VP8
#define WUFFS_CONFIG__MODULE__WEBP
#include "wuffs-v0.4.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define BGL_THUMB_W 340u
#define BGL_THUMB_H 191u
#define BGL_PREVIEW_W 960u
#define BGL_PREVIEW_H 540u
#define INPUT_LIMIT (4u*1024u*1024u)
#define WORK_LIMIT (16u*1024u*1024u)
enum type {INVALID,JPEG_STATIC,PNG_STATIC,BMP_STATIC,WEBP_STATIC};
static uint32_t be32(const uint8_t *p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static uint32_t le32(const uint8_t *p){return (uint32_t)p[3]<<24|(uint32_t)p[2]<<16|(uint32_t)p[1]<<8|p[0];}
static enum type detect(uint8_t *p,size_t len) {
    static const uint8_t png[]={137,80,78,71,13,10,26,10};
    if(!p||len<12||len>INPUT_LIMIT)return INVALID;
    if(p[0]==0xff&&p[1]==0xd8&&p[len-2]==0xff&&p[len-1]==0xd9)return JPEG_STATIC;
    if(!memcmp(p,png,8)){
        size_t pos=8;unsigned chunks=0;int animation=0,ended=0;
        while(pos+12<=len&&++chunks<=4096){
            uint32_t n=be32(p+pos);if(n>len-pos-12)return INVALID;
            const uint8_t *k=p+pos+4;
            if(!memcmp(k,"acTL",4)||!memcmp(k,"fcTL",4)||!memcmp(k,"fdAT",4))animation=1;
            pos+=(size_t)n+12;
            if(!memcmp(k,"IEND",4)){ended=(n==0&&pos==len);break;}
        }
        return !ended?INVALID:animation?INVALID:PNG_STATIC;
    }
    if(!memcmp(p,"RIFF",4)&&!memcmp(p+8,"WEBP",4)){
        if((uint64_t)le32(p+4)+8!=len)return INVALID;
        size_t pos=12;unsigned chunks=0;int anim=0;
        while(pos+8<=len&&++chunks<=4096){
            const uint8_t *k=p+pos;uint32_t n=le32(p+pos+4);
            uint64_t next=(uint64_t)pos+8+n+(n&1u);if(next>len)return INVALID;
            if(!memcmp(k,"ANIM",4)||!memcmp(k,"ANMF",4))anim=1;
            if(!memcmp(k,"VP8X",4)){if(n<10)return INVALID;if(p[pos+8]&2)anim=1;}
            pos=(size_t)next;
        }
        return pos!=len?INVALID:anim?INVALID:WEBP_STATIC;
    }
    if(p[0]=='B'&&p[1]=='M'&&le32(p+2)==len)return BMP_STATIC;
    return INVALID;
}
struct metrics{unsigned w,h;size_t pixels,work;};
static uint32_t composite(uint32_t argb){
    unsigned a=argb>>24, inv=255-a;
    unsigned b=(((argb)&255)*a+27*inv+127)/255;
    unsigned g=(((argb>>8)&255)*a+25*inv+127)/255;
    unsigned r=(((argb>>16)&255)*a+20*inv+127)/255;
    return 0xff000000u|(r<<16)|(g<<8)|b;
}
/* Use the concrete typed decoder functions. UBSan identified an incompatible
 * function pointer call in the generic image_decoder vtable path. The direct
 * API is the documented low-level Wuffs API and avoids that dispatch. */
static void *new_decoder(enum type k) {
    switch(k) {
    case JPEG_STATIC:return wuffs_jpeg__decoder__alloc();
    case PNG_STATIC:return wuffs_png__decoder__alloc();
    case BMP_STATIC:return wuffs_bmp__decoder__alloc();
    case WEBP_STATIC:return wuffs_webp__decoder__alloc();
    default:return NULL;
    }
}
static wuffs_base__status config_direct(enum type k,void *d,wuffs_base__image_config *ic,wuffs_base__io_buffer *b) {
    switch(k) {
    case JPEG_STATIC:return wuffs_jpeg__decoder__decode_image_config((wuffs_jpeg__decoder*)d,ic,b);
    case PNG_STATIC:return wuffs_png__decoder__decode_image_config((wuffs_png__decoder*)d,ic,b);
    case BMP_STATIC:return wuffs_bmp__decoder__decode_image_config((wuffs_bmp__decoder*)d,ic,b);
    case WEBP_STATIC:return wuffs_webp__decoder__decode_image_config((wuffs_webp__decoder*)d,ic,b);
    default:return wuffs_base__make_status(wuffs_base__error__bad_argument);
    }
}
static wuffs_base__range_ii_u64 work_direct(enum type k,void *d) {
    switch(k) {
    case JPEG_STATIC:return wuffs_jpeg__decoder__workbuf_len((wuffs_jpeg__decoder*)d);
    case PNG_STATIC:return wuffs_png__decoder__workbuf_len((wuffs_png__decoder*)d);
    case BMP_STATIC:return wuffs_bmp__decoder__workbuf_len((wuffs_bmp__decoder*)d);
    case WEBP_STATIC:return wuffs_webp__decoder__workbuf_len((wuffs_webp__decoder*)d);
    default:return wuffs_base__make_range_ii_u64(0,UINT64_MAX);
    }
}
static wuffs_base__status frame_direct(enum type k,void *d,wuffs_base__pixel_buffer *pb,wuffs_base__io_buffer *b,wuffs_base__slice_u8 work) {
    switch(k) {
    case JPEG_STATIC:return wuffs_jpeg__decoder__decode_frame((wuffs_jpeg__decoder*)d,pb,b,WUFFS_BASE__PIXEL_BLEND__SRC,work,NULL);
    case PNG_STATIC:return wuffs_png__decoder__decode_frame((wuffs_png__decoder*)d,pb,b,WUFFS_BASE__PIXEL_BLEND__SRC,work,NULL);
    case BMP_STATIC:return wuffs_bmp__decoder__decode_frame((wuffs_bmp__decoder*)d,pb,b,WUFFS_BASE__PIXEL_BLEND__SRC,work,NULL);
    case WEBP_STATIC:return wuffs_webp__decoder__decode_frame((wuffs_webp__decoder*)d,pb,b,WUFFS_BASE__PIXEL_BLEND__SRC,work,NULL);
    default:return wuffs_base__make_status(wuffs_base__error__bad_argument);
    }
}
static uint64_t frames_direct(enum type k,void *d) {
    switch(k) {
    case JPEG_STATIC:return wuffs_jpeg__decoder__num_decoded_frames((wuffs_jpeg__decoder*)d);
    case PNG_STATIC:return wuffs_png__decoder__num_decoded_frames((wuffs_png__decoder*)d);
    case BMP_STATIC:return wuffs_bmp__decoder__num_decoded_frames((wuffs_bmp__decoder*)d);
    case WEBP_STATIC:return wuffs_webp__decoder__num_decoded_frames((wuffs_webp__decoder*)d);
    default:return 0;
    }
}
int bgl_image_preview(uint8_t *p,size_t n,uint32_t *out,unsigned ow,unsigned oh,struct metrics *m){
  if(!m||!out||!((ow==BGL_THUMB_W&&oh==BGL_THUMB_H)||(ow==BGL_PREVIEW_W&&oh==BGL_PREVIEW_H)||(ow==1920&&oh==1080)))return -1;
  memset(m,0,sizeof *m);
  enum type k=detect(p,n);
  void *d=new_decoder(k);
  if(!d)return -1;
  uint8_t *pixels=NULL,*work=NULL;
  int rc=-1;
  wuffs_base__io_buffer buf=wuffs_base__ptr_u8__reader(p,n,true);
  wuffs_base__image_config ic={0};
  wuffs_base__status st=config_direct(k,d,&ic,&buf);
  if(!wuffs_base__status__is_ok(&st))goto done;
  uint32_t w=wuffs_base__pixel_config__width(&ic.pixcfg),h=wuffs_base__pixel_config__height(&ic.pixcfg);
  if(!w||!h||w>1920||h>1920||(uint64_t)w*h>1920u*1080u)goto done;
  size_t bytes=(size_t)w*h*4;
  wuffs_base__range_ii_u64 wr=work_direct(k,d);
  if(wr.max_incl>WORK_LIMIT)goto done;
  size_t wl=(size_t)wr.max_incl;
  pixels=calloc(1,bytes);work=malloc(wl?wl:1);if(!pixels||!work)goto done;
  wuffs_base__pixel_config pc;wuffs_base__pixel_config__set(&pc,WUFFS_BASE__PIXEL_FORMAT__BGRA_NONPREMUL,WUFFS_BASE__PIXEL_SUBSAMPLING__NONE,w,h);
  wuffs_base__pixel_buffer pb={0};
  st=wuffs_base__pixel_buffer__set_from_slice(&pb,&pc,wuffs_base__make_slice_u8(pixels,bytes));
  if(!wuffs_base__status__is_ok(&st))goto done;
  st=frame_direct(k,d,&pb,&buf,wuffs_base__make_slice_u8(work,wl));
  if(!wuffs_base__status__is_ok(&st)||frames_direct(k,d)!=1)goto done;
  for(size_t i=0;i<(size_t)ow*oh;i++)out[i]=0xff14191b;
  uint32_t dw=ow,dh=(uint32_t)((uint64_t)h*dw/w);
  if(dh>oh){dh=oh;dw=(uint32_t)((uint64_t)w*dh/h);}
  if(!dw)dw=1;if(!dh)dh=1;
  const uint32_t *px=(const uint32_t*)pixels;
  uint32_t left=(ow-dw)/2,top=(oh-dh)/2;
  for(uint32_t y=0;y<dh;y++)for(uint32_t x=0;x<dw;x++){
#ifdef WC_CONVERSION_ENABLED
      if(ow==1920&&oh==1080){
          uint32_t sxq=dw>1?(uint32_t)(((uint64_t)x*(w-1)<<16)/(dw-1)):0;
          uint32_t syq=dh>1?(uint32_t)(((uint64_t)y*(h-1)<<16)/(dh-1)):0;
          unsigned sx=sxq>>16,sy=syq>>16,x1=sx+1<w?sx+1:sx,y1=sy+1<h?sy+1:sy;
          unsigned fx=sxq&65535u,fy=syq&65535u;
          uint32_t a=composite(px[(size_t)sy*w+sx]),b=composite(px[(size_t)sy*w+x1]);
          uint32_t c=composite(px[(size_t)y1*w+sx]),d=composite(px[(size_t)y1*w+x1]),result=0xff000000u;
          for(unsigned sh=0;sh<24;sh+=8){
              unsigned hi=((((a>>sh)&255u)*(65536u-fx)+((b>>sh)&255u)*fx+32768u)>>16);
              unsigned lo=((((c>>sh)&255u)*(65536u-fx)+((d>>sh)&255u)*fx+32768u)>>16);
              unsigned ch=(hi*(65536u-fy)+lo*fy+32768u)>>16;
              result|=ch<<sh;
          }
          out[(size_t)(top+y)*ow+left+x]=result;
          continue;
      }
#endif
      uint32_t sx=(uint32_t)((uint64_t)x*w/dw),sy=(uint32_t)((uint64_t)y*h/dh);
      out[(size_t)(top+y)*ow+left+x]=composite(px[(size_t)sy*w+sx]);
  }
  m->w=w;m->h=h;m->pixels=bytes;m->work=wl;rc=0;
done:
  free(pixels);free(work);free(d);return rc;
}


