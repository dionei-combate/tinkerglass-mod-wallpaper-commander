#define _GNU_SOURCE 1
#define BGL_CURRENT_VER "0.2.2"
#include "wc_hub.h"
#include "bgl_about.h"
#include "palette.h"
#include <assert.h>
#include <inttypes.h>
static int key_calls,last_timeout;
int wc_hub_key(tg_ui *ui,int timeout){(void)ui;key_calls++;last_timeout=timeout;return TG_UI_BACK;}
static int64_t ns(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (int64_t)t.tv_sec*1000000000+t.tv_nsec;}
static uint32_t* copy_canvas(tg_ui*ui){uint32_t*p=malloc((size_t)TG_UI_W*TG_UI_H*4);assert(p);memcpy(p,ui->px,(size_t)TG_UI_W*TG_UI_H*4);return p;}
static int outside_equal(tg_ui*ui,const struct wc_orbit*a,const uint32_t*before){
 for(int y=0;y<TG_UI_H;y++){const uint32_t *p=ui->px+(size_t)y*TG_UI_W,*q=before+(size_t)y*TG_UI_W;
  if(y<a->y||y>=a->y+a->h){if(memcmp(p,q,TG_UI_W*4u))return 0;}else if(memcmp(p,q,(size_t)a->x*4)||memcmp(p+a->x+a->w,q+a->x+a->w,(size_t)(TG_UI_W-a->x-a->w)*4))return 0;
 }return 1;
}
static void raw_frame(tg_ui*ui){assert(fwrite(ui->px,4,(size_t)TG_UI_W*TG_UI_H,stdout)==(size_t)TG_UI_W*TG_UI_H);}
int main(int argc,char**argv){
 int preview=argc==2&&!strcmp(argv[1],"--preview");int alpha=argc==2&&!strcmp(argv[1],"--alpha");tg_ui*ui=tg_ui_open_canvas("wc-original-host-test");assert(ui);ui->popup=1;ui->pop_x=WC_X;ui->pop_y=WC_Y;ui->pop_w=WC_W;ui->pop_h=WC_H;
 const char*themes[]={"Original","DJI","Tinkerglass"};unsigned checked=0;int64_t sum=0,max=0;unsigned perf_n=0,published=0;unsigned min_zero=UINT32_MAX;
 if(preview||alpha){const tg_style*s=NULL;const tg_palette*p=theme_console("DJI",1,&s);tg_ui_set_palette(ui,p);tg_ui_set_style(ui,s);wc_locale=1;about_draw_static(ui);struct wc_orbit a;assert(!wc_orbit_init(ui,&a));if(alpha){assert(!wc_orbit_frame(ui,&a,WC_ANIM_FRAMES-1));raw_frame(ui);}else for(int f=0;f<WC_ANIM_FRAMES;f++){assert(!wc_orbit_frame(ui,&a,f));raw_frame(ui);}wc_orbit_free(&a);ui->popup=0;tg_ui_close(ui);return ferror(stdout)!=0;}
 for(int theme=0;theme<3;theme++){const tg_style*s=NULL;const tg_palette*p=theme_console(themes[theme],theme!=2,&s);tg_ui_set_palette(ui,p);tg_ui_set_style(ui,s);ui->pane_ok=0;
  for(int lang=0;lang<WC_LANG_COUNT;lang++){wc_locale=lang;about_draw_static(ui);uint32_t*before=copy_canvas(ui);struct wc_orbit a;assert(!wc_orbit_init(ui,&a));assert(a.w==640&&a.h==360&&a.x==640&&a.y==70&&a.x+a.w/2==960);assert(!before[(size_t)100*TG_UI_W+960]);assert(!before[(size_t)75*TG_UI_W+350]);assert(!before[(size_t)500*TG_UI_W+350]);checked+=3;
   const int fs[]={0,15,30,60,90,120,150,173};for(unsigned i=0;i<sizeof fs/sizeof fs[0];i++){ui->ndamage=0;assert(!wc_orbit_frame(ui,&a,fs[i]));assert(outside_equal(ui,&a,before));assert(ui->direct==0&&ui->ndamage==1);assert(ui->damage[0].x0==a.x&&ui->damage[0].x1==a.x+a.w&&ui->damage[0].y0==a.y&&ui->damage[0].y1==a.y+a.h);assert(ui->px[(size_t)a.y*TG_UI_W+a.x]==0);checked+=5;}
   assert(wc_orbit_frame(ui,&a,-1)<0&&wc_orbit_frame(ui,&a,WC_ANIM_FRAMES)<0);checked++;
   if(theme==1&&lang==1){tg_popup_hdr *h=calloc(1,sizeof *h+(size_t)WC_W*WC_H*4);assert(h);*h=(tg_popup_hdr){.magic=TG_POPUP_MAGIC,.x=WC_X,.y=WC_Y,.w=WC_W,.h=WC_H};assert(tg_popup_write(h,ui->px,TG_UI_W));tg_popup_rect r={a.x-WC_X,a.y-WC_Y,a.x+a.w-WC_X,a.y+a.h-WC_Y};
    for(int f=0;f<WC_ANIM_FRAMES;f++){int64_t t=ns();assert(!wc_orbit_frame(ui,&a,f));int changed=tg_popup_write_areas(h,ui->px+(size_t)WC_Y*TG_UI_W+WC_X,TG_UI_W,0,&r,1);int64_t dt=ns()-t;sum+=dt;if(dt>max)max=dt;perf_n++;
     unsigned zero=0;for(size_t z=0;z<(size_t)a.w*a.h;z++)if(!(a.pixels[z]>>24))zero++;if(zero<min_zero)min_zero=zero;assert(zero>60000&&outside_equal(ui,&a,before));
     if(changed){published++;uint32_t seq=tg_popup_begin(h);assert(seq&&!(seq&1)&&tg_popup_end(h,seq));assert(h->dx0>=r.x0&&h->dy0>=r.y0&&h->dx1<=r.x1&&h->dy1<=r.y1);}checked+=3;}
    free(h);
   }
   wc_orbit_free(&a);free(before);
  }
 }
 about_draw_static(ui);tg_popup_hdr *cancel=calloc(1,sizeof *cancel+(size_t)WC_W*WC_H*4);assert(cancel);*cancel=(tg_popup_hdr){.magic=TG_POPUP_MAGIC,.x=WC_X,.y=WC_Y,.w=WC_W,.h=WC_H};assert(tg_popup_write(cancel,ui->px,TG_UI_W));ui->canvas=0;ui->popup_map=cancel;key_calls=0;int64_t t0=ns();assert(wc_orbit_run(ui)==1);assert(key_calls==1&&last_timeout>=0&&last_timeout<=34&&ns()-t0<300000000);ui->popup_map=NULL;ui->canvas=1;free(cancel);checked++;
 // Missing frame assets must fall back to static crest, not black or a crash.
 const char*env=getenv("WC_ABOUT_HOST_ASSETS");assert(env);char*saved=strdup(env);assert(saved);assert(!setenv("WC_ABOUT_HOST_ASSETS","/nonexistent-wc-r4-assets",1));struct wc_orbit a;assert(wc_orbit_init(ui,&a)<0);assert(!setenv("WC_ABOUT_HOST_ASSETS",saved,1));free(saved);checked++;
 fprintf(stderr,"PASS %u original animation geometry/alpha/region/cancel controls; all %u source frames decoded; host decode + native premultiplication mean %.3f ms worst %.3f ms; %u changed frame publications; minimum transparent pixels %u/%u per frame. TARGET %d fps (not N3 measure).\n",checked,perf_n,sum/(double)perf_n/1e6,max/1e6,published,min_zero,WC_ANIM_W*WC_ANIM_H,WC_ORBIT_FPS);
 ui->popup=0;tg_ui_close(ui);return 0;
}
