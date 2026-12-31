/* Wallpaper Commander experimental conversion; requires WC_CONVERSION_ENABLED. */
#include <setjmp.h>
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
/* For this first C proof, don't silently ignore orientation or ICC metadata.
 * The Python host design supports both; the native version fails closed until
 * a bounded parser and color management policy are implemented. */
static int wc_metadata_supported(const uint8_t*p,size_t n,enum type k){
    if(k==PNG_STATIC){
       size_t off=8;
       while(off+12<=n){
          uint32_t z=be32(p+off);if(z>n-off-12)return 0;const uint8_t*tag=p+off+4;
          if(!memcmp(tag,"eXIf",4)||!memcmp(tag,"iCCP",4))return 0;
          off+=12u+z;
       }
       return off==n;
    }
    if(k==WEBP_STATIC){
       size_t off=12;
       while(off+8<=n){
          uint32_t z=le32(p+off+4);size_t rem=n-off-8;
          if(z>rem||(z&1u)>rem-z)return 0;
          if(!memcmp(p+off,"EXIF",4)||!memcmp(p+off,"ICCP",4))return 0;
          off+=8u+z+(z&1u);
       }
       return off==n;
    }
    /* BMP v4/v5 may carry color profiles; avoid silently discarding them. */
    return k==BMP_STATIC&&n>=26&&(le32(p+14)==12u||le32(p+14)==40u);
}

