/* Private R4: original TX12 silent visual frames. Never reconstruct a drone or
 * animate a static duplicate. One immutable indexed sequence, bounded memory;
 * exact 30fps source sampling with faster color JPEG and exact alpha, time-driven skip, no repeated work after 5.8s. */
#ifndef WC_ABOUT_ANIM_H
#define WC_ABOUT_ANIM_H
#include "ui_internal.h"
#include "tgc.h"
#include <time.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>
#define WC_ORBIT_FPS 30
#define WC_ORBIT_TOTAL_MS 5800
#define WC_ANIM_W 640
#define WC_ANIM_H 360
#define WC_ANIM_FRAMES 174
#define WC_ANIM_CHUNKS 3
#define WC_ANIM_PER_CHUNK 58
#define WC_ANIM_MAX_FRAME 180000
#define WC_ANIM_HEADER (8+4*(WC_ANIM_PER_CHUNK+1))
struct wc_orbit { int fd[WC_ANIM_CHUNKS],x,y,w,h;uint32_t offsets[WC_ANIM_CHUNKS][WC_ANIM_PER_CHUNK+1];uint8_t *encoded;uint32_t *pixels; };
int wc_about_frame_decode(uint8_t*,size_t,uint32_t*,unsigned,unsigned);
static int64_t wc_orbit_now(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return -1;return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000;}
static uint32_t wc_anim_le32(const uint8_t*q){return (uint32_t)q[0]|(uint32_t)q[1]<<8|(uint32_t)q[2]<<16|(uint32_t)q[3]<<24;}
static int wc_anim_pread(int fd,void*p,size_t n,off_t off){uint8_t*b=p;size_t pos=0;while(pos<n){ssize_t r=pread(fd,b+pos,n-pos,off+(off_t)pos);if(r<0&&errno==EINTR)continue;if(r<=0)return -1;pos+=(size_t)r;}return 0;}
static int wc_anim_assetdir(void){
#ifdef TG_HOST
 const char*p=getenv("WC_ABOUT_HOST_ASSETS");return p?open(p,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC):-1;
#else
 char expected[TGC_PATH_MAX];int fd=wc_open_verified_index("background",BGL_BG_VERSION,expected);if(fd<0)return -1;
 struct stat root,st;if(fstat(fd,&root)){close(fd);return -1;}
 const char*parts[]={"mods","wallpaper_commander","assets"};
 for(unsigned i=0;i<3;i++){int next=openat(fd,parts[i],O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);close(fd);fd=next;if(fd<0)return -1;if(fstat(fd,&st)||!S_ISDIR(st.st_mode)||st.st_dev!=root.st_dev){close(fd);return -1;}}
 return fd;
#endif
}
static void wc_orbit_free(struct wc_orbit*a){for(unsigned i=0;i<WC_ANIM_CHUNKS;i++)if(a->fd[i]>=0)close(a->fd[i]);free(a->encoded);free(a->pixels);}
static int wc_orbit_init(tg_ui *ui,struct wc_orbit*a){
 memset(a,0,sizeof *a);for(unsigned i=0;i<WC_ANIM_CHUNKS;i++)a->fd[i]=-1;int x,w,y,bottom;wc_about_layout(&x,&w,&y,&bottom);
 a->w=WC_ANIM_W;a->h=WC_ANIM_H;a->x=x+(w-a->w)/2;a->y=y;
 if(a->x<x||a->x+a->w>x+w||a->y<WC_Y||a->y+a->h>bottom||!ui->px)return -1;
 int dir=wc_anim_assetdir();if(dir<0)return -1;struct stat root,st;if(fstat(dir,&root)){close(dir);return -1;}
 int rc=-1;
 for(unsigned i=0;i<WC_ANIM_CHUNKS;i++){
  char name[48];snprintf(name,sizeof name,"about-orbit-%u.wcf",i);
  int fd=a->fd[i]=openat(dir,name,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);uint8_t buf[WC_ANIM_HEADER];
  if(fd<0||fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_dev!=root.st_dev||st.st_size<(off_t)WC_ANIM_HEADER||st.st_size>6*1024*1024||wc_anim_pread(fd,buf,sizeof buf,0)||memcmp(buf,"WCF3",4)||wc_anim_le32(buf+4)!=WC_ANIM_PER_CHUNK)goto done;
  for(unsigned k=0;k<=WC_ANIM_PER_CHUNK;k++){
   uint32_t v=wc_anim_le32(buf+8+4*k);a->offsets[i][k]=v;
   if((k==0&&v!=WC_ANIM_HEADER)||(k>0&&(v<=a->offsets[i][k-1]||v-a->offsets[i][k-1]>WC_ANIM_MAX_FRAME))||v>(uint64_t)st.st_size)goto done;
  }
  if(a->offsets[i][WC_ANIM_PER_CHUNK]!=(uint64_t)st.st_size)goto done;
 }
 a->encoded=malloc(WC_ANIM_MAX_FRAME);a->pixels=malloc((size_t)a->w*a->h*4);if(!a->encoded||!a->pixels)goto done;rc=0;
done: close(dir);if(rc)wc_orbit_free(a);return rc;
}
static int wc_orbit_frame(tg_ui*ui,struct wc_orbit*a,int frame){
 if(frame<0||frame>=WC_ANIM_FRAMES)return -1;unsigned chunk=(unsigned)frame/WC_ANIM_PER_CHUNK,k=(unsigned)frame%WC_ANIM_PER_CHUNK;
 uint32_t start=a->offsets[chunk][k],n=a->offsets[chunk][k+1]-start;
 if(!n||n>WC_ANIM_MAX_FRAME||wc_anim_pread(a->fd[chunk],a->encoded,n,start)||wc_about_frame_decode(a->encoded,n,a->pixels,a->w,a->h))return -1;
 // One actual popup band, fully overwritten including all transparent pixels.
 for(int y=0;y<a->h;y++)memcpy(ui->px+(size_t)(a->y+y)*TG_UI_W+a->x,a->pixels+(size_t)y*a->w,(size_t)a->w*4);
 ui->direct=0;ui->pane_ok=0;ui_damage(ui,(ui_box){a->x,a->y,a->x+a->w,a->y+a->h});return 0;
}
static int wc_orbit_run(tg_ui*ui){
 struct wc_orbit a;if(wc_orbit_init(ui,&a)){tgc_log('W',"wallpaper_commander","About original frames unavailable; static fallback");return tg_ui_present(ui)<0;}
 int64_t start=wc_orbit_now();int last=-1,rendered=0,published=0,skipped=0,cancelled=0,failed=start<0;
 for(;!failed;){
  int64_t now=wc_orbit_now();if(now<start){failed=1;break;}int elapsed=(int)(now-start),frame=elapsed>=WC_ORBIT_TOTAL_MS?WC_ANIM_FRAMES-1:elapsed*WC_ORBIT_FPS/1000;
  if(frame!=last){if(last>=0&&frame>last+1)skipped+=frame-last-1;if(wc_orbit_frame(ui,&a,frame)){failed=1;break;}if(last<0)ui->direct=1;uint32_t before=ui->popup_map?tg_popup_begin(ui->popup_map):0;if(tg_ui_present(ui)<0){failed=1;break;}uint32_t after=ui->popup_map?tg_popup_begin(ui->popup_map):0;if(after!=before&&after)published++;rendered++;last=frame;}
  // Hold the last source frame indefinitely without another update or CPU loop.
  if(elapsed>=WC_ORBIT_TOTAL_MS)break;
  int next=((last+1)*1000+WC_ORBIT_FPS-1)/WC_ORBIT_FPS;int64_t keyed=wc_orbit_now();if(keyed<start){failed=1;break;}int timeout=next-(int)(keyed-start);if(timeout<0)timeout=0;if(timeout>34)timeout=34;
  int key=wc_hub_key(ui,timeout);if(key==TG_UI_BACK||key==TG_UI_EXIT||key==TG_UI_OK){cancelled=1;break;}
 }
 int fallback_failed=0;if(failed&&!cancelled){about_draw_static(ui);fallback_failed=tg_ui_present(ui)<0;}
 tgc_log(failed?'W':'I',"wallpaper_commander","About original target %d fps, rendered %d published %d skipped %d, elapsed %lld ms, cancelled %d",WC_ORBIT_FPS,rendered,published,skipped,(long long)(wc_orbit_now()-start),cancelled);
 wc_orbit_free(&a);return cancelled||fallback_failed;
}
#endif
