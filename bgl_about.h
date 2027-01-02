/* Native About: original private video frames; no audio, video plane or network. */
#ifndef BGL_ABOUT_H
#define BGL_ABOUT_H
#include "tg_ui.h"
#include "wc_i18n.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define ABOUT_X 340
#define ABOUT_Y 70
#define ABOUT_W 1240
#define ABOUT_H 940
#include "wc_native_ui.h"
#include "ui_internal.h"
#include "wc_about_logo.h"
static void about_center(tg_ui *ui,int x,int w,int font,int y,const char*label,uint32_t color){
    int tw=tg_ui_text_width(ui,font,label);if(tw<=0||tw>w-24)return;
    int tx=x+(w-tw)/2;unsigned l=((color>>16)&255u)*299u+((color>>8)&255u)*587u+(color&255u)*114u;
    uint32_t halo=l>=128000?0xe8000000u:0xe8ffffffu;
    for(int dy=-2;dy<=2;dy+=2)for(int dx=-2;dx<=2;dx+=2)if(dx||dy)tg_ui_text(ui,font,tx+dx,y+dy,label,halo);
    tg_ui_text(ui,font,tx,y,label,color|0xff000000u);
}
static void about_logo(tg_ui *ui,int x,int y){
    uint32_t *dst=tg_ui_pixels(ui);if(!dst||x<0||y<0||x+WC_LOGO_W>TG_UI_W||y+WC_LOGO_H>TG_UI_H)return;
    for(unsigned yy=0;yy<WC_LOGO_H;yy++)for(unsigned xx=0;xx<WC_LOGO_W;xx++){
        uint32_t src=wc_about_logo_pixels[(size_t)yy*WC_LOGO_W+xx];unsigned a=src>>24;if(!a)continue;
        uint32_t *out=&dst[(size_t)(y+yy)*TG_UI_W+x+xx];if(a==255){*out=src;continue;}
        unsigned da=*out>>24,weight=(da*(255-a)+127)/255,oa=a+weight;if(!oa)continue;uint32_t mixed=oa<<24;
        for(unsigned sh=0;sh<24;sh+=8)mixed|=(((((src>>sh)&255)*a+((*out>>sh)&255)*weight+oa/2)/oa)&255u)<<sh;*out=mixed;
    }
}
/* About alone is completely transparent, not a native card fill. Keep native
 * type/color/key handling; the full 1920x1080 canvas is the viewport. */
static void wc_about_layout(int*x,int*w,int*y,int*bottom){*x=WC_X+60;*w=WC_W-120;*y=WC_Y;*bottom=WC_Y+WC_H-70;}
static void about_draw_static(tg_ui *ui){
    (void)tg_ui_load_palette(ui);uint32_t *px=tg_ui_pixels(ui);if(!px)return;memset(px,0,(size_t)TG_UI_W*TG_UI_H*4);
    ui->pane_ok=0;tg_ui_targets_clear(ui);ui_state_message(ui,wc_tr("menu.about"),NULL);
    int x,w,y,bottom;wc_about_layout(&x,&w,&y,&bottom);uint32_t text=tg_ui_color(ui,TG_PAL_TEXT),muted=tg_ui_color(ui,TG_PAL_MUTED);
    about_logo(ui,x+(w-WC_LOGO_W)/2,y+(360-WC_LOGO_H)/2);y+=372;
    about_center(ui,x,w,TG_FONT_TITLE,y,"Dionei de Oliveira",text);y+=67;
    about_center(ui,x,w,TG_FONT_STRONG,y,"COMBATE FPV",text);y+=77;
    char version[128];snprintf(version,sizeof version,"%s %s | DJI Goggles N3",wc_tr("about.version"),BGL_CURRENT_VER);
    about_center(ui,x,w,TG_FONT_BODY,y,version,text);y+=55;
    about_center(ui,x,w,TG_FONT_BODY,y,"youtube.com/@combatefpv",text);y+=48;
    about_center(ui,x,w,TG_FONT_BODY,y,"instagram.com/combatefpv",text);y+=56;
    about_center(ui,x,w,TG_FONT_SMALL,y,wc_tr("about.independent"),muted);
    about_center(ui,x,w,TG_FONT_SMALL,WC_Y+WC_H-48,wc_tr("about.menu"),muted);
}
#include "wc_about_anim.h"
static int bgl_about_main(void){
    tg_ui *ui=tg_ui_open_popup_at("wallpaper-commander-about",ABOUT_X,ABOUT_Y,ABOUT_W,ABOUT_H);
    if(!ui)return 4;tg_ui_key_sounds(ui);
    about_draw_static(ui);
    if(!wc_orbit_run(ui)){
        for(;;){
            int key=wc_hub_key(ui,-1);
            if(key==TG_UI_BACK||key==TG_UI_EXIT||key==TG_UI_OK)break;
        }
    }
    tg_ui_close(ui);return 0;
}
#endif
