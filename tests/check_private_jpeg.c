/* Local-only QA. No images or private names are embedded in this binary. */
#include "wuffs-review/bgl_image_preview.c"
#include "bgl_jpeg_safe.h"
int main(int argc,char **argv){
 uint8_t *s=malloc(INPUT_LIMIT);uint32_t *p=malloc(BGL_PREVIEW_W*BGL_PREVIEW_H*4u);if(!s||!p||argc!=21)return 2;
 for(int i=1;i<argc;i++){FILE *f=fopen(argv[i],"rb");struct metrics m={0};if(!f)return 3;size_t n=fread(s,1,INPUT_LIMIT,f);int fail=ferror(f)||!feof(f);fclose(f);if(fail||!bgl_jpeg_safe(s,n)||bgl_image_preview(s,n,p,BGL_PREVIEW_W,BGL_PREVIEW_H,&m)||m.w!=1920||m.h!=1080){fprintf(stderr,"FAIL %d\n",i);return 4;}printf("PASS %d: %u x %u, safe JPEG, Wuffs full decode\n",i,m.w,m.h);}
 free(s);free(p);return 0;
}
