/* Offline adversarial packet parser checks. WAF color JPEG and bounded exact alpha. */
#define _GNU_SOURCE 1
#include "wuffs-review/bgl_image_preview.c"
#include <assert.h>
static unsigned checks;
#define C(x) do{++checks;assert(x);}while(0)
int main(int argc,char**argv){
 C(argc==2);uint32_t out[8]={0xffffffff,0xffffffff,0xffffffff,0xffffffff,0xffffffff,0xffffffff,0xffffffff,0xffffffff};
 const uint8_t basic[]={2,0,0,3,0,255,3,128,10,128,0}; /* 2 zero, 3 opaque, 3 literal */
 C(!wc_about_alpha(basic,sizeof basic,NULL,8));C(!wc_about_alpha(basic,sizeof basic,out,8));
 C(out[0]==0&&out[1]==0&&out[2]==0xffffffff&&out[4]==0xffffffff&&out[5]==0x0affffff&&out[6]==0x80ffffff&&out[7]==0);
 C(wc_about_alpha(basic,sizeof basic,NULL,7)<0);C(wc_about_alpha(basic,sizeof basic,NULL,9)<0);
 for(size_t n=0;n<sizeof basic;n++)C(wc_about_alpha(basic,n,NULL,8)<0);
 uint8_t z[]={0,0,255};C(wc_about_alpha(z,sizeof z,NULL,8)<0);uint8_t l[]={0,128};C(wc_about_alpha(l,sizeof l,NULL,8)<0);
 uint8_t over[]={255,127,255};C(wc_about_alpha(over,sizeof over,NULL,8)<0);
 // Fuzz hostile/truncated alpha packets, never permit writes beyond a canary.
 uint32_t st=0x78123456;
 for(unsigned n=0;n<3000;n++){uint8_t fuzz[33];for(unsigned i=0;i<sizeof fuzz;i++){st=st*1664525u+1013904223u;fuzz[i]=(uint8_t)(st>>24);}uint32_t px[10];for(unsigned i=0;i<10;i++)px[i]=0xa5a5a5a5;int rc=wc_about_alpha(fuzz,n%sizeof fuzz,px+1,8);C(rc==0||rc==-1);C(px[0]==0xa5a5a5a5&&px[9]==0xa5a5a5a5);}
 FILE*f=fopen(argv[1],"rb");C(f);uint8_t head[244];C(fread(head,1,sizeof head,f)==sizeof head);C(!memcmp(head,"WCF3",4));
 uint32_t start=le32(head+8),end=le32(head+12);C(start==244&&end>start&&end-start<180000);
 size_t len=end-start;uint8_t*frame=malloc(len),*saved=malloc(len);uint32_t*pix=malloc(640*360*4u);C(frame&&saved&&pix);C(fread(frame,1,len,f)==len);C(!fclose(f));memcpy(saved,frame,len);
 C(!wc_about_frame_decode(frame,len,pix,640,360));C(wc_about_frame_decode(frame,len,pix,639,360)<0);C(wc_about_frame_decode(frame,len-1,pix,640,360)<0);C(wc_about_frame_decode(frame,20,pix,640,360)<0);
 frame[0]='X';C(wc_about_frame_decode(frame,len,pix,640,360)<0);memcpy(frame,saved,len);
 memset(frame+4,255,4);C(wc_about_frame_decode(frame,len,pix,640,360)<0);memcpy(frame,saved,len);
 uint32_t j=le32(frame+4);C(j<len-8);frame[8+j]=frame[9+j]=0;C(wc_about_frame_decode(frame,len,pix,640,360)<0);memcpy(frame,saved,len);
 frame[8]=0;C(wc_about_frame_decode(frame,len,pix,640,360)<0);
 free(frame);free(saved);free(pix);printf("PASS %u bounded alpha/JPEG parser and mutation/canary checks\n",checks);return 0;
}
