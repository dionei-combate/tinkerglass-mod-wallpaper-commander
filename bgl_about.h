/* Silent one-shot typographic crawl, native popup with static procedural distant stars.
 * Large bold text on a receding plane; no music, video, wallpaper read,
 * firmware writes, worker, persistent loop or opaque card. */
#ifndef BGL_ABOUT_H
#define BGL_ABOUT_H
#include "tg_ui.h"
#include "wc_i18n.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "about_logo_alpha.h"
#define ABOUT_X 340
#define ABOUT_Y 70
#define ABOUT_W 1240
#define ABOUT_H 940
#define ABOUT_TOP 96
#define ABOUT_BOTTOM 930
#define ABOUT_FOOT_Y 950
#define ABOUT_FOOT_H 60
#define ABOUT_MS 42000
#define ABOUT_INTRO_MS 4200
#define ABOUT_FPS 24
#define ABOUT_FRAME_MS ((1000+ABOUT_FPS-1)/ABOUT_FPS)
#define ABOUT_MAX_FRAMES ((ABOUT_MS+ABOUT_FRAME_MS-1)/ABOUT_FRAME_MS+1)
#define ABOUT_CPU_MS 3500
#define ABOUT_MEMORY_MAX (8u*1024u*1024u)
#define ABOUT_GOLD 0xffffd54fu
#define ABOUT_WHITE 0xfff8f2deu
#define ABOUT_RED 0xffff7777u
#ifndef BGL_ABOUT_CLOCK
#define BGL_ABOUT_CLOCK clock_gettime
#endif
struct about_def {const char *text;int font,height,gap;uint32_t color;};
#define HEAD(t,h,g) {t,TG_FONT_TITLE,h,g,ABOUT_GOLD}
#define BODY(t,h,g) {t,TG_FONT_STRONG,h,g,ABOUT_GOLD}
#define RED(t,h,g) {t,TG_FONT_STRONG,h,g,ABOUT_GOLD}
static const struct about_def about_defs[]={
 BODY("WALLPAPER",92,0), BODY("COMMANDER",92,0),
 HEAD("about.local",100,20),
 BODY("about.micro",88,25),
 BODY("about.sd_required",92,30),
 BODY("about.dji_dcim",88,20),
 BODY("about.gallery_short",92,30),
 BODY("about.formats",86,15),
 BODY("about.limits",88,35),
 BODY("about.apply_short",92,25),
 BODY("menu.restore",92,25),
 BODY("about.awake_short",88,35),
 BODY("about.limited",92,15),
 BODY("about.reversible",92,35),
};
#undef HEAD
#undef BODY
#undef RED
#define ABOUT_ROWS (sizeof about_defs/sizeof about_defs[0])
struct about_row {uint32_t *px;int w,h;double y,vw,vh;};
struct about_atlas {struct about_row rows[ABOUT_ROWS];uint32_t *footer;uint8_t *logo;double height;size_t bytes;};
static int64_t about_clock(clockid_t id){struct timespec t;if(BGL_ABOUT_CLOCK(id,&t))return -1;return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000;}
static void about_line(tg_ui*ui,int font,int y,const char*s,uint32_t color){
 int width=tg_ui_text_width(ui,font,s);if(width<=0||width>ABOUT_W-12)return;
 int x=(TG_UI_W-width)/2;const uint32_t edge=0xff071014u;
 for(int dy=-2;dy<=2;dy+=2)for(int dx=-2;dx<=2;dx+=2)if(dx||dy)tg_ui_text(ui,font,x+dx,y+dy,s,edge);
 tg_ui_text(ui,font,x,y,s,color);
}
static void about_clear(tg_ui*ui){uint32_t*p=tg_ui_pixels(ui);if(p)memset(p,0,(size_t)TG_UI_W*TG_UI_H*4);}
static void about_sky(tg_ui*ui){
 uint32_t*p=tg_ui_pixels(ui);if(!p)return;
 for(int y=ABOUT_Y;y<ABOUT_Y+ABOUT_H;y++){uint32_t *dst=p+(size_t)y*TG_UI_W+ABOUT_X;for(int x=0;x<ABOUT_W;x++)dst[x]=0xff080b16u;}
 uint32_t seed=0x73c791abu;for(unsigned i=0;i<420;i++){
  seed=seed*1664525u+1013904223u;int x=ABOUT_X+4+(int)(seed%(ABOUT_W-8));
  seed=seed*1664525u+1013904223u;int y=ABOUT_Y+4+(int)(seed%(ABOUT_H-8));
  unsigned q=55+(seed>>24)%155;p[(size_t)y*TG_UI_W+x]=0xff000000u|q<<16|q<<8|(q+18);
  if(i%13==0){p[(size_t)y*TG_UI_W+x+1]=0xff565e78u;p[(size_t)(y+1)*TG_UI_W+x]=0xff565e78u;}
 }
}
static void about_idle(tg_ui*ui){
 about_sky(ui);
 about_line(ui,TG_FONT_TITLE,250,"Wallpaper Commander",ABOUT_GOLD);
 about_line(ui,TG_FONT_TITLE,700,"Dionei Santos de Oliveira",ABOUT_GOLD);
 about_line(ui,TG_FONT_STRONG,756,wc_tr("about.creator"),ABOUT_WHITE);
 about_line(ui,TG_FONT_BODY,800,(wc_current_locale()==0?"COMBATE FPV | Brazil":"COMBATE FPV | Brasil"),ABOUT_GOLD);
 about_line(ui,TG_FONT_SMALL,846,"youtube.com/@combatefpv",ABOUT_WHITE);
 about_line(ui,TG_FONT_SMALL,880,"instagram.com/combatefpv",ABOUT_WHITE);
 about_line(ui,TG_FONT_STRONG,960,wc_tr("about.read"),ABOUT_GOLD);
}
/* Two legible static pages; no timed loop, OK swaps page, BACK exits. */
static void about_draw_page(tg_ui*ui,int details){
 char version_text[128],version_text2[128];snprintf(version_text,sizeof version_text,"%s %s | Core 225afd69 | SDK 1.10.0",wc_tr("about.version"),BGL_CURRENT_VER);snprintf(version_text2,sizeof version_text2,"%s %s | DJI Goggles N3",wc_tr("about.version"),BGL_CURRENT_VER);about_sky(ui);about_line(ui,TG_FONT_TITLE,100,"Wallpaper Commander",ABOUT_GOLD);
 if(!details){
  about_line(ui,TG_FONT_TITLE,174,"Dionei Santos de Oliveira",ABOUT_GOLD);
  about_line(ui,TG_FONT_STRONG,238,wc_tr("about.creator"),ABOUT_WHITE);
  about_line(ui,TG_FONT_STRONG,280,(wc_current_locale()==0?"COMBATE FPV | Brazil":"COMBATE FPV | Brasil"),ABOUT_GOLD);
  about_line(ui,TG_FONT_TITLE,344,wc_tr("about.legal"),ABOUT_RED);
  about_line(ui,TG_FONT_STRONG,418,wc_tr("about.independent"),ABOUT_RED);
  about_line(ui,TG_FONT_STRONG,474,wc_tr("about.dji"),ABOUT_RED);
  about_line(ui,TG_FONT_STRONG,530,wc_tr("about.risk"),ABOUT_RED);
  about_line(ui,TG_FONT_STRONG,572,wc_tr("about.law"),ABOUT_RED);
  about_line(ui,TG_FONT_STRONG,628,wc_tr("about.bench"),ABOUT_RED);
  about_line(ui,TG_FONT_STRONG,710,wc_tr("about.community"),ABOUT_WHITE);
  about_line(ui,TG_FONT_STRONG,758,wc_tr("about.license"),ABOUT_WHITE);
  about_line(ui,TG_FONT_BODY,815,version_text,ABOUT_WHITE);
  about_line(ui,TG_FONT_BODY,855,"DJI Goggles N3 01.00.0900",ABOUT_WHITE);
  about_line(ui,TG_FONT_STRONG,960,wc_tr("about.gallery_action"),ABOUT_GOLD);
 }else{
  about_line(ui,TG_FONT_STRONG,178,wc_tr("about.manager"),ABOUT_WHITE);
  about_line(ui,TG_FONT_STRONG,224,wc_tr("about.slogan"),ABOUT_GOLD);
  about_line(ui,TG_FONT_TITLE,292,wc_tr("about.features"),ABOUT_GOLD);
  about_line(ui,TG_FONT_STRONG,350,wc_tr("about.gallery_sd"),ABOUT_WHITE);
  about_line(ui,TG_FONT_BODY,395,wc_tr("source.dji_readonly"),ABOUT_GOLD);
  about_line(ui,TG_FONT_STRONG,442,wc_tr("about.format_static"),ABOUT_WHITE);
  about_line(ui,TG_FONT_STRONG,490,wc_tr("menu.restore"),ABOUT_WHITE);
  about_line(ui,TG_FONT_STRONG,530,wc_tr("about.awake"),ABOUT_WHITE);
  about_line(ui,TG_FONT_BODY,572,wc_tr("about.sleep"),ABOUT_WHITE);
  about_line(ui,TG_FONT_STRONG,640,wc_tr("about.sd_required"),ABOUT_GOLD);
  about_line(ui,TG_FONT_STRONG,695,wc_tr("about.preserved"),ABOUT_WHITE);
  about_line(ui,TG_FONT_BODY,785,(wc_current_locale()==0?"Dionei Santos de Oliveira | COMBATE FPV | Brazil":"Dionei Santos de Oliveira | COMBATE FPV | Brasil"),ABOUT_GOLD);
  about_line(ui,TG_FONT_BODY,835,version_text2,ABOUT_WHITE);
  about_line(ui,TG_FONT_STRONG,960,wc_tr("about.detail"),ABOUT_GOLD);
 }
}
static __attribute__((unused)) void about_draw(tg_ui*ui){about_draw_page(ui,0);}
static void about_atlas_free(struct about_atlas*a){for(size_t i=0;i<ABOUT_ROWS;i++)free(a->rows[i].px);free(a->footer);free(a->logo);memset(a,0,sizeof *a);}
static int about_prepare(tg_ui*ui,struct about_atlas*a){
 memset(a,0,sizeof *a);uint32_t*px=tg_ui_pixels(ui);if(!px)return -1;
 double y=0; size_t nlogo=ABOUT_LOGO_W*ABOUT_LOGO_H; a->logo=malloc(nlogo);if(!a->logo)goto fail; a->bytes=nlogo;size_t at=0;for(size_t i=0;i<sizeof about_logo_runs/sizeof about_logo_runs[0];i++){size_t n=about_logo_runs[i].n;if(n>nlogo-at)goto fail;memset(a->logo+at,about_logo_runs[i].a,n);at+=n;}if(at!=nlogo)goto fail;
 for(size_t i=0;i<ABOUT_ROWS;i++){
  const struct about_def*d=&about_defs[i];about_clear(ui);about_line(ui,d->font,400,wc_tr(d->text),d->color);
  int xl=ABOUT_X+ABOUT_W,xr=ABOUT_X-1,yt=500,yb=350;
  for(int sy=350;sy<500;sy++)for(int x=ABOUT_X;x<ABOUT_X+ABOUT_W;x++)if(px[(size_t)sy*TG_UI_W+x]>>24){if(x<xl)xl=x;if(x>xr)xr=x;if(sy<yt)yt=sy;if(sy>yb)yb=sy;}
  if(xr<xl||yb<yt)goto fail;
  /* add one transparent edge for safe bilinear sample */
  if(xl>ABOUT_X)xl--;if(xr<ABOUT_X+ABOUT_W-1)xr++;if(yt>350)yt--;if(yb<499)yb++;
  struct about_row*r=&a->rows[i];r->w=xr-xl+1;r->h=yb-yt+1;if(r->w<2||r->h<2)goto fail;
  size_t n=(size_t)r->w*r->h*4;if(n>ABOUT_MEMORY_MAX-a->bytes)goto fail;r->px=malloc(n);if(!r->px)goto fail;a->bytes+=n;
  for(int j=0;j<r->h;j++)memcpy(r->px+(size_t)j*r->w,px+(size_t)(yt+j)*TG_UI_W+xl,(size_t)r->w*4);
  r->vh=d->height;r->vw=(double)r->w*r->vh/r->h;if(r->vw>ABOUT_W-10){r->vw=ABOUT_W-10;r->vh=r->vw*r->h/r->w;}
  r->y=y;if(i>=2)y+=r->vh+d->gap;
 }
 a->height=y;size_t fbytes=(size_t)ABOUT_W*ABOUT_FOOT_H*4;if(fbytes>ABOUT_MEMORY_MAX-a->bytes)goto fail;a->footer=malloc(fbytes);if(!a->footer)goto fail;a->bytes+=fbytes;
 about_clear(ui);about_line(ui,TG_FONT_STRONG,960,wc_tr("about.skip"),ABOUT_GOLD);
 for(int y0=0;y0<ABOUT_FOOT_H;y0++)memcpy(a->footer+(size_t)y0*ABOUT_W,px+(size_t)(ABOUT_FOOT_Y+y0)*TG_UI_W+ABOUT_X,(size_t)ABOUT_W*4);
 return 0;
 fail:about_atlas_free(a);return -1;
}
static uint32_t about_sample(const uint32_t*r0,const uint32_t*r1,int x,unsigned fx,unsigned fy){
 unsigned w[4]={(256-fx)*(256-fy),fx*(256-fy),(256-fx)*fy,fx*fy};uint32_t p[4]={r0[x],r0[x+1],r1[x],r1[x+1]};
 uint32_t a=0,r=0,g=0,b=0;for(unsigned i=0;i<4;i++){unsigned k=(p[i]>>24)*w[i];a+=k;r+=((p[i]>>16)&255)*k;g+=((p[i]>>8)&255)*k;b+=(p[i]&255)*k;}
 if(a<32768)return 0;unsigned oa=(a+32768)/65536;return oa<<24|((r+a/2)/a)<<16|((g+a/2)/a)<<8|((b+a/2)/a);
}
/* Strong tapered plane, width 30% at the top and 88% at the base. For
 * each scanline y, s(y) is its scale; logarithmic inverse y mapping keeps
 * vertical glyph scale consistent with horizontal taper. No whole-sheet
 * raster or fullscreen video; only a tightly cropped native glyph row. */
static void about_frame(tg_ui*ui,const struct about_atlas*a,int64_t elapsed){
 if(elapsed>=ABOUT_MS){about_idle(ui);return;}if(elapsed<0)elapsed=0;
 uint32_t*px=tg_ui_pixels(ui);if(!px||!a->footer)return;
  about_sky(ui);
 if(elapsed<ABOUT_INTRO_MS){
  double u=(double)elapsed/ABOUT_INTRO_MS,scale=pow(0.055,u),fade=1.0;
  if(u>0.72)fade=(1.0-u)/0.28;
  double w=ABOUT_LOGO_W*scale,h=ABOUT_LOGO_H*scale;
  int x0=(int)((TG_UI_W-w)*0.5),y0=(int)(540-h*0.5-70*u),x1=x0+(int)w,y1=y0+(int)h;
  for(int y=y0;y<y1;y++){if(y<ABOUT_Y||y>=ABOUT_Y+ABOUT_H)continue;double sy=(y-y0)*(ABOUT_LOGO_H-1)/h;int iy=(int)sy;double fy=sy-iy;
   if(iy<0||iy>=ABOUT_LOGO_H-1)continue;
   for(int x=x0;x<x1;x++){if(x<=ABOUT_X||x>=ABOUT_X+ABOUT_W-1)continue;double sx=(x-x0)*(ABOUT_LOGO_W-1)/w;int ix=(int)sx;double fx=sx-ix;
    if(ix<0||ix>=ABOUT_LOGO_W-1)continue;
    const uint8_t*r0=a->logo+(size_t)iy*ABOUT_LOGO_W+ix,*r1=r0+ABOUT_LOGO_W;
    unsigned v=(unsigned)(fade*((r0[0]*(1-fx)+r0[1]*fx)*(1-fy)+(r1[0]*(1-fx)+r1[1]*fx)*fy));
    if(v){unsigned bg=8;px[(size_t)y*TG_UI_W+x]=0xff000000u|((bg+(255-bg)*v/255)<<16)|((bg+(213-bg)*v/255)<<8)|(22+(79-22)*v/255);}
   }
  }
  return;
 }
 const double lo=0.30,hi=0.88,delta=hi-lo,logratio=log(hi/lo),span=(ABOUT_BOTTOM-ABOUT_TOP)*logratio/delta;
 const double start=-span,end=a->height+5,u=(double)(elapsed-ABOUT_INTRO_MS)/(ABOUT_MS-ABOUT_INTRO_MS),scroll=start+(end-start)*u;
 size_t rowidx=2;while(rowidx<ABOUT_ROWS&&a->rows[rowidx].y+a->rows[rowidx].vh<scroll)rowidx++;
 for(int y=ABOUT_TOP;y<ABOUT_BOTTOM;y++){
  double t=(double)(y-ABOUT_TOP)/(ABOUT_BOTTOM-ABOUT_TOP),s=lo+delta*t,plane=scroll+span*log(s/lo)/logratio;
  while(rowidx<ABOUT_ROWS&&plane>=a->rows[rowidx].y+a->rows[rowidx].vh)rowidx++;if(rowidx==ABOUT_ROWS)break;
  const struct about_row*r=&a->rows[rowidx];if(plane<r->y)continue;
  double sy=(plane-r->y)*(r->h-1)/r->vh;if(sy<0||sy>=r->h-1)continue;int iy=(int)sy;unsigned fy=(unsigned)((sy-iy)*256.0);
  double width=r->vw*s,step=(r->w-1)/width,left=(ABOUT_W-width)*0.5;int x0=(int)ceil(left),x1=(int)floor(left+width);if(x0<0)x0=0;if(x1>=ABOUT_W)x1=ABOUT_W-1;
  const uint32_t*r0=r->px+(size_t)iy*r->w,*r1=r0+r->w;uint32_t*dst=px+(size_t)y*TG_UI_W+ABOUT_X;double sx=(x0-left)*step;
  unsigned fade=255;if(elapsed>ABOUT_MS-600)fade=(unsigned)((ABOUT_MS-elapsed)*255/600);
  for(int x=x0;x<=x1;x++,sx+=step){if(sx<0||sx>=r->w-1)continue;int ix=(int)sx;uint32_t color=about_sample(r0,r1,ix,(unsigned)((sx-ix)*256.0),fy);if(fade<255)color=(color&0xffffffu)|((color>>24)*fade/255)<<24;unsigned av=color>>24;if(av){uint32_t bg=dst[x];unsigned rv=((color>>16&255)*av+(bg>>16&255)*(255-av))/255;unsigned gv=((color>>8&255)*av+(bg>>8&255)*(255-av))/255;unsigned bv=((color&255)*av+(bg&255)*(255-av))/255;dst[x]=0xff000000u|rv<<16|gv<<8|bv;}}
 }
 about_line(ui,TG_FONT_BODY,960,wc_tr("about.menu"),ABOUT_GOLD);
}
static int bgl_about_main(void){
 tg_ui*ui=tg_ui_open_popup_at("wallpaper-commander-about",ABOUT_X,ABOUT_Y,ABOUT_W,ABOUT_H);if(!ui)return 4;
 struct about_atlas a;int prepared=about_prepare(ui,&a)==0;int64_t started=about_clock(CLOCK_MONOTONIC),cpu=about_clock(CLOCK_PROCESS_CPUTIME_ID);unsigned frames=0;int closed=0;
 if(prepared&&started>=0&&cpu>=0){int64_t next=started;for(;;){int64_t now=about_clock(CLOCK_MONOTONIC),c=about_clock(CLOCK_PROCESS_CPUTIME_ID);if(now<started||c<cpu||now-started>=ABOUT_MS||c-cpu>=ABOUT_CPU_MS||frames>=ABOUT_MAX_FRAMES)break;
  if(now>=next){about_frame(ui,&a,now-started);if(tg_ui_present(ui)<0){closed=1;break;}frames++;next=now+ABOUT_FRAME_MS;}
  now=about_clock(CLOCK_MONOTONIC);if(now<0)break;int timeout=next>now?(int)(next-now):0;if(timeout>ABOUT_FRAME_MS)timeout=ABOUT_FRAME_MS;int key=wc_hub_key(ui,timeout);if(key==TG_UI_BACK||key==TG_UI_EXIT){closed=1;break;}if(key==TG_UI_OK)break;
 }}
 if(prepared)about_atlas_free(&a); /* no atlas retained in the pause */
 if(!closed){int page=-1;about_idle(ui);if(tg_ui_present(ui)>=0){for(;;){int key=wc_hub_key(ui,-1);if(key==TG_UI_BACK||key==TG_UI_EXIT)break;if(key==TG_UI_OK){page=page<0?1:!page;about_draw_page(ui,page);if(tg_ui_present(ui)<0)break;}}}}
 tg_ui_close(ui);return 0;
}
#endif
