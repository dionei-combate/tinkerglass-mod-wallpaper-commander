/* Wallpaper Commander experimental conversion; requires WC_CONVERSION_ENABLED. */
#include <setjmp.h>
#include <math.h>
#include <jpeglib.h>
#include <jerror.h>


#define OW 1920u
#define OH 1080u
#define OUTCAP (4u*1024u*1024u)
struct enc {
    struct jpeg_compress_struct c;
    struct jpeg_error_mgr err;
    jmp_buf jump;
    struct jpeg_destination_mgr dst;
    unsigned char *out;
    size_t cap,n;
    uint8_t row[OW*3];
};
static void fatal(j_common_ptr ptr){
    struct enc* e=ptr->client_data;
    longjmp(e->jump,1);
}
static void init_dst(j_compress_ptr c){
    struct enc* e=c->client_data;
    e->dst.next_output_byte=e->out;e->dst.free_in_buffer=e->cap;
}
static boolean full_dst(j_compress_ptr c){
    ERREXIT(c,JERR_BUFFER_SIZE);
    return FALSE;
}
static void end_dst(j_compress_ptr c){
    struct enc* e=c->client_data;e->n=e->cap-e->dst.free_in_buffer;
}
static int wc_encode(const uint32_t*p,uint8_t*out,size_t cap,int q,size_t*n){
    if(!p||!out||!cap||cap>OUTCAP||!n)return -1;
    struct enc* e=calloc(1,sizeof(*e));if(!e)return -1;
    e->out=out;e->cap=cap;e->c.err=jpeg_std_error(&e->err);e->err.error_exit=fatal;
    e->c.client_data=e;
    /* Heap-held state is safe after longjmp. jpeg_destroy tolerates partial creation. */
    if(setjmp(e->jump)){jpeg_destroy_compress(&e->c);free(e);return -1;}
    jpeg_create_compress(&e->c);
    e->dst.init_destination=init_dst;e->dst.empty_output_buffer=full_dst;e->dst.term_destination=end_dst;e->c.dest=&e->dst;
    e->c.image_width=OW;e->c.image_height=OH;e->c.input_components=3;e->c.in_color_space=JCS_RGB;
    jpeg_set_defaults(&e->c);jpeg_set_quality(&e->c,q,TRUE);
    e->c.optimize_coding=FALSE;e->c.arith_code=FALSE;e->c.dct_method=JDCT_ISLOW;
    for(int k=0;k<3;k++){e->c.comp_info[k].h_samp_factor=1;e->c.comp_info[k].v_samp_factor=1;}
    jpeg_start_compress(&e->c,TRUE);
    while(e->c.next_scanline<OH){
        const uint32_t* s=p+(size_t)e->c.next_scanline*OW;
        for(unsigned x=0;x<OW;x++){e->row[3*x]=s[x]>>16;e->row[3*x+1]=s[x]>>8;e->row[3*x+2]=s[x];}
        JSAMPROW line=e->row;if(jpeg_write_scanlines(&e->c,&line,1)!=1){jpeg_destroy_compress(&e->c);free(e);return -1;}
    }
    jpeg_finish_compress(&e->c);*n=e->n;jpeg_destroy_compress(&e->c);free(e);return 0;
}
/* TIFF orientation only, bounded IFD0; all other metadata is intentionally stripped.
 * Unsupported ICC/color-managed sources fail honestly rather than silently altering color. */
static uint16_t wc_tiff16(const uint8_t*p,int le){return le?(uint16_t)(p[0]|p[1]<<8):(uint16_t)(p[0]<<8|p[1]);}
static uint32_t wc_tiff32(const uint8_t*p,int le){return le?le32(p):be32(p);}
static int wc_exif_orientation(const uint8_t*p,size_t n){
    if(n>=6&&!memcmp(p,"Exif\0\0",6)){p+=6;n-=6;}if(n<8)return 0;
    int le=!memcmp(p,"II",2);if(!le&&memcmp(p,"MM",2))return 0;if(wc_tiff16(p+2,le)!=42)return 0;
    uint32_t off=wc_tiff32(p+4,le);if(off<8||off>n-2)return 0;unsigned count=wc_tiff16(p+off,le);if(count>256||(size_t)count>(n-off-2)/12)return 0;
    int orientation=1,seen=0;for(unsigned i=0;i<count;i++){const uint8_t*q=p+off+2+i*12u;if(wc_tiff16(q,le)!=0x112)continue;
      if(seen++||wc_tiff16(q+2,le)!=3||wc_tiff32(q+4,le)!=1)return 0;orientation=wc_tiff16(q+8,le);if(orientation<1||orientation>8)return 0;}
    return orientation;
}
/* Only color profiles that are matrix/TRC sRGB within tight numerical tolerances
 * may be discarded. Arbitrary Adobe RGB/P3/LUT profiles need color management. */
#define WC_ICC_LIMIT (128u*1024u)
static double wc_icc_fixed(const uint8_t*p){return (double)(int32_t)be32(p)/65536.0;}
static int wc_icc_xyz(const uint8_t*p,size_t n,int which){
    static const double xyz[3][3]={{.43607,.22249,.01392},{.38506,.71689,.09708},{.14308,.06062,.71410}};
    if(n<20||memcmp(p,"XYZ ",4))return 0;for(int i=0;i<3;i++)if(fabs(wc_icc_fixed(p+8+i*4)-xyz[which][i])>.006)return 0;return 1;
}
static int wc_icc_trc(const uint8_t*p,size_t n){
    if(n<12)return 0;if(!memcmp(p,"para",4)){
      unsigned f=(unsigned)p[8]*256+p[9];if((f!=3&&f!=4)||n<(f==3?32u:40u))return 0;
      const double wanted[]={2.4,1./1.055,.055/1.055,1./12.92,.04045,0,0};
      for(unsigned i=0;i<(f==3?5u:7u);i++)if(fabs(wc_icc_fixed(p+12+4*i)-wanted[i])>(i==0?.015:.003))return 0;return 1;
    }
    if(memcmp(p,"curv",4))return 0;uint32_t count=be32(p+8);if(count<64||count>8192||count>(n-12)/2)return 0;
    unsigned prev=0;for(uint32_t i=0;i<count;i++){double x=(double)i/(count-1),want=x<=.04045?x/12.92:pow((x+.055)/1.055,2.4);unsigned val=(unsigned)p[12+2*i]*256+p[13+2*i];if(val<prev||fabs(val/65535.0-want)>.012)return 0;prev=val;}return 1;
}
static int wc_icc_srgb(const uint8_t*p,size_t n){
    if(n<132||n>WC_ICC_LIMIT||be32(p)!=n||memcmp(p+16,"RGB XYZ ",8)||memcmp(p+36,"acsp",4))return 0;
    uint32_t count=be32(p+128);if(!count||count>64||count>(n-132)/12)return 0;unsigned seen=0;
    for(uint32_t i=0;i<count;i++){const uint8_t*t=p+132+12*i;uint32_t o=be32(t+4),z=be32(t+8);if(o<132+12*count||o>n||z>n-o||z<8)return 0;
      if((t[0]=='A'||t[0]=='D')&&t[1]=='2'&&t[2]=='B')return 0;if(t[0]=='B'&&t[1]=='2'&&(t[2]=='A'||t[2]=='D'))return 0;
      const char *const names[]={"rXYZ","gXYZ","bXYZ","rTRC","gTRC","bTRC"};for(int k=0;k<6;k++)if(!memcmp(t,names[k],4)){
        if((seen&(1u<<k))||!(k<3?wc_icc_xyz(p+o,z,k):wc_icc_trc(p+o,z)))return 0;seen|=1u<<k;}
    }return seen==63;
}
static int wc_icc_png_srgb(const uint8_t*p,size_t n){
    size_t k=0;while(k<n&&k<=79&&p[k])k++;if(!k||k>79||k+2>=n||p[k]||p[k+1])return 0;
    const uint8_t*q=p+k+2;size_t z=n-k-2;wuffs_zlib__decoder*d=wuffs_zlib__decoder__alloc();uint8_t*out=malloc(WC_ICC_LIMIT);if(!d||!out){free(d);free(out);return 0;}
    wuffs_base__io_buffer src=wuffs_base__ptr_u8__reader((uint8_t*)q,z,true),dst=wuffs_base__ptr_u8__writer(out,WC_ICC_LIMIT);
    wuffs_base__range_ii_u64 r=wuffs_zlib__decoder__workbuf_len(d);uint8_t*work=r.max_incl<=WORK_LIMIT?malloc(r.max_incl?r.max_incl:1):NULL;int ok=0;
    if(work){wuffs_base__status st=wuffs_zlib__decoder__transform_io(d,&dst,&src,wuffs_base__make_slice_u8(work,(size_t)r.max_incl));ok=wuffs_base__status__is_ok(&st)&&src.meta.ri==z&&wc_icc_srgb(out,dst.meta.wi);}free(work);free(out);free(d);return ok;
}
static int wc_metadata_orientation(const uint8_t*p,size_t n,enum type k){
    int orient=1,seen=0;
    if(k==JPEG_STATIC){size_t off=2;unsigned markers=0;while(off+4<=n&&++markers<=2048){if(p[off++]!=0xff)return 0;while(off<n&&p[off]==0xff)off++;if(off+3>n)return 0;unsigned tag=p[off++];size_t z=(size_t)p[off]*256+p[off+1];if(z<2||z>n-off)return 0;const uint8_t*q=p+off+2;size_t len=z-2;off+=z;
      if(tag==0xda)return orient;if(tag==0xe1&&len>=6&&!memcmp(q,"Exif\0\0",6)){if(seen++||!(orient=wc_exif_orientation(q,len)))return 0;}
      if(tag==0xe2&&len>=12&&!memcmp(q,"ICC_PROFILE\0",12)&&(len<14||q[12]!=1||q[13]!=1||!wc_icc_srgb(q+14,len-14)))return 0;
    }return 0;}
    if(k==PNG_STATIC){size_t off=8;while(off+12<=n){uint32_t z=be32(p+off);if(z>n-off-12)return 0;const uint8_t*tag=p+off+4;
      if(!memcmp(tag,"iCCP",4)&&!wc_icc_png_srgb(p+off+8,z))return 0;if(!memcmp(tag,"eXIf",4)){if(seen++||!(orient=wc_exif_orientation(p+off+8,z)))return 0;}off+=12u+z;}return off==n?orient:0;}
    if(k==WEBP_STATIC){size_t off=12;while(off+8<=n){uint32_t z=le32(p+off+4);size_t rem=n-off-8;if(z>rem||(z&1u)>rem-z)return 0;
      if(!memcmp(p+off,"ICCP",4)&&!wc_icc_srgb(p+off+8,z))return 0;if(!memcmp(p+off,"EXIF",4)){if(seen++||!(orient=wc_exif_orientation(p+off+8,z)))return 0;}off+=8u+z+(z&1u);}return off==n?orient:0;}
    /* BMP v4/v5 may carry ICC; baseline OS/2 and Windows headers are safe. */
    return k==BMP_STATIC&&n>=26&&(le32(p+14)==12u||le32(p+14)==40u);
}
static int wc_metadata_supported(const uint8_t*p,size_t n,enum type k){return wc_metadata_orientation(p,n,k)>0;}
#define WC_JPEG_MAX_DIM 8192u
#define WC_JPEG_MAX_PIXELS (24u*1024u*1024u)
#define WC_JPEG_PROGRESSIVE_MAX (3u*1024u*1024u)
struct wc_dec {struct jpeg_decompress_struct j;struct jpeg_error_mgr err;jmp_buf jump;uint32_t *pixels;uint8_t *row;};
static void wc_dec_fatal(j_common_ptr p){struct wc_dec*d=p->client_data;longjmp(d->jump,1);}
static void wc_dec_message(j_common_ptr p,int level){if(level<0)wc_dec_fatal(p);}
/* Baseline JPEG is decoded with native scaled DCT, allowing common 12/20MP photos
 * without allocating original pixels. Progressive coefficients remain separately capped.
 * Reject a libjpeg warning (truncation/corruption), no backing store, no source writes. */
static int wc_decode_jpeg_scaled(const uint8_t*bytes,size_t n,uint32_t*out,unsigned ow,unsigned oh,struct metrics*m,int orientation){
    memset(m,0,sizeof *m);if(orientation<1||orientation>8||!bytes||n<12||n>INPUT_LIMIT)return -1;
    struct wc_dec*d=calloc(1,sizeof *d);if(!d)return -1;d->j.err=jpeg_std_error(&d->err);d->err.error_exit=wc_dec_fatal;d->err.emit_message=wc_dec_message;d->j.client_data=d;int rc=-1;
    if(setjmp(d->jump))goto done;jpeg_create_decompress(&d->j);d->j.mem->max_memory_to_use=20L*1024L*1024L;
    jpeg_mem_src(&d->j,bytes,(unsigned long)n);if(jpeg_read_header(&d->j,TRUE)!=JPEG_HEADER_OK)goto done;
    m->w=d->j.image_width;m->h=d->j.image_height;uint64_t raw=(uint64_t)m->w*m->h;
    if(!m->w||!m->h||m->w>WC_JPEG_MAX_DIM||m->h>WC_JPEG_MAX_DIM||raw>WC_JPEG_MAX_PIXELS||d->j.data_precision!=8||(d->j.progressive_mode&&raw>WC_JPEG_PROGRESSIVE_MAX))goto done;
    if(d->j.jpeg_color_space!=JCS_GRAYSCALE&&d->j.jpeg_color_space!=JCS_YCbCr&&d->j.jpeg_color_space!=JCS_RGB)goto done;
    d->j.out_color_space=JCS_RGB;d->j.dct_method=JDCT_ISLOW;d->j.scale_num=1;
    for(unsigned den=1;den<=8;den*=2){d->j.scale_denom=den;jpeg_calc_output_dimensions(&d->j);if(bgl_wuffs_dimensions_ok(d->j.output_width,d->j.output_height))break;}
    if(!bgl_wuffs_dimensions_ok(d->j.output_width,d->j.output_height)||!jpeg_start_decompress(&d->j)||d->j.output_components!=3)goto done;
    unsigned w=d->j.output_width,h=d->j.output_height;if(!bgl_wuffs_dimensions_ok(w,h))goto done;d->pixels=malloc((size_t)w*h*4);d->row=malloc((size_t)w*3);if(!d->pixels||!d->row)goto done;
    while(d->j.output_scanline<h){unsigned y=d->j.output_scanline;JSAMPROW row=d->row;if(jpeg_read_scanlines(&d->j,&row,1)!=1)goto done;
      for(unsigned x=0;x<w;x++)d->pixels[(size_t)y*w+x]=0xff000000u|((uint32_t)d->row[x*3]<<16)|((uint32_t)d->row[x*3+1]<<8)|d->row[x*3+2];}
    if(!jpeg_finish_decompress(&d->j)||d->j.src->bytes_in_buffer!=0)goto done;
    bgl_render_scaled(d->pixels,w,h,out,ow,oh,orientation);m->pixels=(size_t)w*h*4;rc=0;
done:jpeg_destroy_decompress(&d->j);free(d->pixels);free(d->row);free(d);return rc;
}
/* Wuffs' WebP frame decoder is conservative with extended metadata chunks.
 * Remove only validated sRGB/EXIF (and unused XMP) from a bounded private input
 * copy before decoding; original file digest/bytes remain unchanged. */
static uint8_t *wc_webp_normalized_input(const uint8_t*p,size_t n,size_t*outn){
    size_t off=12;int strip=0;while(off+8<=n){uint32_t z=le32(p+off+4);size_t rem=n-off-8;if(z>rem||(z&1u)>rem-z)return NULL;
      if(!memcmp(p+off,"ICCP",4)||!memcmp(p+off,"EXIF",4)||!memcmp(p+off,"XMP ",4))strip=1;off+=8u+z+(z&1u);}if(off!=n||!strip){*outn=n;return NULL;}
    if(n>4u*1024u*1024u)return NULL;uint8_t*b=malloc(n);if(!b)return NULL;memcpy(b,p,12);size_t at=12;off=12;
    while(off+8<=n){uint32_t z=le32(p+off+4);size_t chunk=8u+z+(z&1u);if(memcmp(p+off,"ICCP",4)&&memcmp(p+off,"EXIF",4)&&memcmp(p+off,"XMP ",4)){
      if(!memcmp(p+off,"VP8X",4)&&z>=10&&!(p[off+8]&~(0x20|0x08|0x04))){off+=chunk;continue;}
      memcpy(b+at,p+off,chunk);if(!memcmp(b+at,"VP8X",4)&&z>=10)b[at+8]&=(uint8_t)~(0x20|0x08|0x04);at+=chunk;}off+=chunk;}
    uint32_t riff=(uint32_t)(at-8);for(int i=0;i<4;i++)b[4+i]=(uint8_t)(riff>>(8*i));*outn=at;return b;
}
static int wc_decode_source(uint8_t*p,size_t n,uint32_t*out,unsigned ow,unsigned oh,struct metrics*m,enum type k,int orientation){
    if(k==JPEG_STATIC&&!bgl_jpeg_safe(p,n))return wc_decode_jpeg_scaled(p,n,out,ow,oh,m,orientation);
    if(k==WEBP_STATIC){size_t clean=0;uint8_t*b=wc_webp_normalized_input(p,n,&clean);if(b){int rc=bgl_image_preview_oriented(b,clean,out,ow,oh,m,orientation);free(b);return rc;}}
    return bgl_image_preview_oriented(p,n,out,ow,oh,m,orientation);
}
