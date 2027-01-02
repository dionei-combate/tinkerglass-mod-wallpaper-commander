#define _GNU_SOURCE 1
#define BGL_CURRENT_VER "0.2.2"
#include "wc_hub.h"
#include "bgl_about.h"
#include <assert.h>
#include "ui_internal.h"
#include "wc_hub.h"
int wc_hub_key(tg_ui *ui,int timeout){(void)ui;(void)timeout;return TG_UI_EXIT;}
static void width_ok(tg_ui*ui,int font,const char*s){int w=tg_ui_text_width(ui,font,s);int x,room,y,b;wc_about_layout(&x,&room,&y,&b);assert(w>0&&w<=room-24);}
int main(int argc,char**argv){
    assert(argc==2);tg_ui *ui=tg_ui_open_canvas("about-static-test");assert(ui);ui->popup=1;ui->pop_x=WC_X;ui->pop_y=WC_Y;ui->pop_w=WC_W;ui->pop_h=WC_H;
    (void)tg_ui_load_palette(ui);size_t bytes=(size_t)TG_UI_W*TG_UI_H*4;
    uint32_t *snapshot=malloc(bytes);assert(snapshot);
    for(int i=0;i<WC_LANG_COUNT;i++){
        wc_locale=i;
        char version[128];snprintf(version,sizeof version,"%s %s | DJI Goggles N3",wc_tr("about.version"),BGL_CURRENT_VER);
        width_ok(ui,TG_FONT_TITLE,"Dionei de Oliveira");width_ok(ui,TG_FONT_BODY,version);width_ok(ui,TG_FONT_STRONG,"COMBATE FPV");width_ok(ui,TG_FONT_BODY,"youtube.com/@combatefpv");width_ok(ui,TG_FONT_BODY,"instagram.com/combatefpv");width_ok(ui,TG_FONT_SMALL,wc_tr("about.independent"));assert(WC_LOGO_W==WC_LOGO_H&&WC_LOGO_W==250);
        about_draw_static(ui);uint32_t *pixels=tg_ui_pixels(ui);memcpy(snapshot,pixels,bytes);
        int x,w,y,b;wc_about_layout(&x,&w,&y,&b);assert((pixels[(size_t)(y+3)*TG_UI_W+x+3]>>24)==0);assert((pixels[(size_t)(WC_Y+WC_H/2)*TG_UI_W+WC_X+12]>>24)==0);assert((pixels[(size_t)(WC_Y+12)*TG_UI_W+WC_X+12]>>24)==0);assert((pixels[(size_t)(y+180)*TG_UI_W+x+w/2]>>24)>220);
        about_draw_static(ui);assert(!memcmp(snapshot,pixels,bytes));
        char path[1024];snprintf(path,sizeof path,"%s/about-%s.ppm",argv[1],wc_codes[i]);FILE *f=fopen(path,"wb");assert(f);
        fprintf(f,"P6\n%d %d\n255\n",ABOUT_W,ABOUT_H);
        for(int y=ABOUT_Y;y<ABOUT_Y+ABOUT_H;y++)for(int x=ABOUT_X;x<ABOUT_X+ABOUT_W;x++){
            uint32_t q=pixels[(size_t)y*TG_UI_W+x];unsigned char rgb[3]={q>>16,q>>8,q};assert(fwrite(rgb,1,3,f)==3);
        }assert(!fclose(f));printf("PASS static transparent About %s, 6 text widths within native content, crest and deterministic frame\n",wc_codes[i]);
    }
    free(snapshot);ui->popup=0;tg_ui_close(ui);return 0;
}
