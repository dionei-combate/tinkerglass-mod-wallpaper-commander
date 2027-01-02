#define _GNU_SOURCE 1
#define WC_CONVERSION_ENABLED 1
#include "bgl_preview_worker.c"
#define CHECK(x) do { ++checks; if(!(x)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);exit(1);} }while(0)
static int checks;
static uint8_t* load(const char *path,size_t*n){FILE*f=fopen(path,"rb");CHECK(f);CHECK(!fseek(f,0,SEEK_END));long z=ftell(f);CHECK(z>0&&(unsigned long)z<=INPUT_LIMIT);*n=(size_t)z;rewind(f);uint8_t*p=malloc(*n);CHECK(p);CHECK(fread(p,1,*n,f)==*n);fclose(f);return p;}
int main(int argc,char**argv){
 if(argc!=9)return 2;
 uint32_t*pix=malloc((size_t)OW*OH*4);uint32_t*thumb=malloc((size_t)BGL_THUMB_W*BGL_THUMB_H*4);uint8_t*jpeg=malloc(OUTCAP);
 CHECK(pix&&thumb&&jpeg);
 struct metrics m;
 uint8_t*src;size_t n,jn;
 src=load(argv[1],&n);CHECK(bgl_image_preview(src,n,thumb,BGL_THUMB_W,BGL_THUMB_H,&m)==0);CHECK(bgl_jpeg_safe(src,n));CHECK(bgl_image_preview(src,n-1,thumb,BGL_THUMB_W,BGL_THUMB_H,&m)!=0);free(src);
 for(int i=2;i<=4;i++){
   src=load(argv[i],&n);enum type k=detect(src,n);CHECK(k!=INVALID);CHECK(wc_metadata_supported(src,n,k));CHECK(!bgl_image_preview(src,n,pix,OW,OH,&m));
   CHECK(!wc_encode(pix,jpeg,OUTCAP,92,&jn));CHECK(bgl_jpeg_safe(jpeg,jn));CHECK(!bgl_image_preview(jpeg,jn,thumb,BGL_THUMB_W,BGL_THUMB_H,&m));CHECK(m.w==1920&&m.h==1080);CHECK(bgl_image_preview(src,n-1,thumb,BGL_THUMB_W,BGL_THUMB_H,&m)!=0);
   free(src);
 }
 for(int i=5;i<=7;i++){src=load(argv[i],&n);CHECK(bgl_image_preview(src,n,thumb,BGL_THUMB_W,BGL_THUMB_H,&m)!=0);free(src);}
 src=load(argv[8],&n);CHECK(detect(src,n)==PNG_STATIC);CHECK(wc_metadata_supported(src,n,PNG_STATIC));CHECK(wc_metadata_orientation(src,n,PNG_STATIC)==6);free(src);
 CHECK(wc_encode(pix,jpeg,16,92,&jn)!=0); /* encoder cap */
 free(pix);free(thumb);free(jpeg);
 printf("PASS %d media checks: JPEG preview, PNG/WebP/BMP conversion, malformed/animated/large and metadata rejection.\n",checks);return 0;
}
