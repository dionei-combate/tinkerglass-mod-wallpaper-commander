/* Prototype JPEG-only thumbnail, using pinned Wuffs 0.4 alpha (not release-ready).
 * Caller supplies in-memory bytes from a read-only, identity-verified file.
 * No filesystem/network/USB access; single image per call; hard bounds before allocations.
 */
#define WUFFS_IMPLEMENTATION
#define WUFFS_CONFIG__STATIC_FUNCTIONS
#define WUFFS_CONFIG__MODULES
#define WUFFS_CONFIG__MODULE__BASE
#define WUFFS_CONFIG__MODULE__JPEG
#include "wuffs-v0.4.c"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define BGL_THUMB_W 340u
#define BGL_THUMB_H 191u
#define BGL_JPEG_INPUT_MAX (4u*1024u*1024u)
#define BGL_JPEG_MAX_PIXELS (1920u*1080u)
#define BGL_JPEG_WORK_MAX (16u*1024u*1024u)
struct bgl_thumb_metrics {uint32_t width,height;size_t pixel_bytes,work_bytes,decoder_bytes;};
/* Fit into canvas without distortions. Letterbox dark; sample with bounded nearest-centre mapping.
 * Image output is opaque BGRA as used by Tinkerglass. */
static void thumbnail_fit(uint32_t *out,const uint32_t *pixels,uint32_t w,uint32_t h) {
    for(size_t i=0;i<(size_t)BGL_THUMB_W*BGL_THUMB_H;i++)out[i]=0xff14191b;
    uint32_t dw=BGL_THUMB_W,dh=(uint32_t)((uint64_t)h*dw/w);
    if(dh>BGL_THUMB_H){dh=BGL_THUMB_H;dw=(uint32_t)((uint64_t)w*dh/h);}
    if(!dw)dw=1;if(!dh)dh=1;
    uint32_t x0=(BGL_THUMB_W-dw)/2,y0=(BGL_THUMB_H-dh)/2;
    for(uint32_t y=0;y<dh;y++)for(uint32_t x=0;x<dw;x++){
        uint32_t sy=(uint32_t)(((uint64_t)y*h+h/2)/dh),sx=(uint32_t)(((uint64_t)x*w+w/2)/dw);
        if(sy>=h)sy=h-1;if(sx>=w)sx=w-1;
        out[(size_t)(y0+y)*BGL_THUMB_W+x0+x]=pixels[(size_t)sy*w+sx]|0xff000000u;
    }
}
int bgl_decode_jpeg_thumb(uint8_t *src,size_t len,uint32_t *out,size_t out_pixels,struct bgl_thumb_metrics *m) {
    if(m)memset(m,0,sizeof *m);
    if(!src||!out||out_pixels!=(size_t)BGL_THUMB_W*BGL_THUMB_H||len<4||len>BGL_JPEG_INPUT_MAX||
       src[0]!=0xff||src[1]!=0xd8||src[len-2]!=0xff||src[len-1]!=0xd9)return -1;
    int rc=-1;uint8_t *pixels=NULL,*work=NULL;
    wuffs_jpeg__decoder *dec=wuffs_jpeg__decoder__alloc();if(!dec)return -1;
    wuffs_base__io_buffer buf=wuffs_base__ptr_u8__reader(src,len,true);
    wuffs_base__image_config ic={0};
    wuffs_base__status st=wuffs_jpeg__decoder__decode_image_config(dec,&ic,&buf);
    if(!wuffs_base__status__is_ok(&st))goto done;
    uint32_t w=wuffs_base__pixel_config__width(&ic.pixcfg),h=wuffs_base__pixel_config__height(&ic.pixcfg);
    if(!w||!h||w>1920||h>1920||(uint64_t)w*h>BGL_JPEG_MAX_PIXELS)goto done;
    size_t bytes=(size_t)w*h*4;
    wuffs_base__range_ii_u64 wr=wuffs_jpeg__decoder__workbuf_len(dec);
    if(wr.max_incl>BGL_JPEG_WORK_MAX||wr.max_incl>SIZE_MAX)goto done;
    size_t work_len=(size_t)wr.max_incl;
    pixels=calloc(1,bytes);work=malloc(work_len?work_len:1);
    if(!pixels||!work)goto done;
    wuffs_base__pixel_config pc;
    wuffs_base__pixel_config__set(&pc,WUFFS_BASE__PIXEL_FORMAT__BGRA_NONPREMUL,WUFFS_BASE__PIXEL_SUBSAMPLING__NONE,w,h);
    wuffs_base__pixel_buffer pb={0};
    st=wuffs_base__pixel_buffer__set_from_slice(&pb,&pc,wuffs_base__make_slice_u8(pixels,bytes));
    if(!wuffs_base__status__is_ok(&st))goto done;
    st=wuffs_jpeg__decoder__decode_frame(dec,&pb,&buf,WUFFS_BASE__PIXEL_BLEND__SRC,wuffs_base__make_slice_u8(work,work_len),NULL);
    if(!wuffs_base__status__is_ok(&st)||wuffs_jpeg__decoder__num_decoded_frames(dec)!=1)goto done;
    thumbnail_fit(out,(const uint32_t*)pixels,w,h);
    if(m){m->width=w;m->height=h;m->pixel_bytes=bytes;m->work_bytes=work_len;m->decoder_bytes=sizeof(*dec);}
    rc=0;
done:
    free(work);free(pixels);free(dec);
    return rc;
}
