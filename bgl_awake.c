/* Manual submenu control; uses optional existing QoL 0.3.0 only. */
#define _GNU_SOURCE 1
#include "tg_ui.h"
#include "wc_i18n.h"
#include "wc_hub.h"
#include "bgl_awake.h"
static void draw(tg_ui *ui,int current,int pending,const char *message){
    uint32_t *px=tg_ui_pixels(ui);if(!px)return;
    memset(px,0,(size_t)TG_UI_W*TG_UI_H*4);
    uint32_t fg=tg_ui_color(ui,TG_PAL_TEXT),muted=tg_ui_color(ui,TG_PAL_MUTED),accent=tg_ui_color(ui,TG_PAL_ACCENT);
    tg_ui_rect(ui,340,180,1240,720,tg_ui_corner(ui,40),tg_ui_color(ui,TG_PAL_CARD)|0xff000000u);
    tg_ui_outline(ui,340,180,1240,720,tg_ui_corner(ui,40),2,tg_ui_color(ui,TG_PAL_CARD_EDGE));
    tg_ui_text(ui,TG_FONT_TITLE,390,230,wc_tr("menu.awake"),fg);
    tg_ui_text(ui,TG_FONT_BODY,390,327,current<0?wc_tr("awake.unavailable"):current?wc_tr("awake.on"):wc_tr("awake.off"),accent);
    tg_ui_text(ui,TG_FONT_BODY,390,405,wc_tr("about.bench"),fg);
    tg_ui_text(ui,TG_FONT_SMALL,390,472,wc_tr("awake.battery"),muted);
    tg_ui_text(ui,TG_FONT_SMALL,390,520,wc_tr("awake.normal"),muted);
    tg_ui_text(ui,TG_FONT_SMALL,390,566,wc_tr("awake.shutdown"),muted);
    if(message)tg_ui_text(ui,TG_FONT_SMALL,390,652,message,fg);
    tg_ui_text(ui,TG_FONT_BODY,390,760,current<0?wc_tr("action.back"):pending?wc_tr("action.confirm"):current?wc_tr("awake.toggle_off"):wc_tr("awake.toggle_on"),accent);
}
static int current_state(void){
    int fd=awake_gate();if(fd<0)return -1;struct awake_snapshot s;int ok=!awake_snapshot(fd,&s);close(fd);return ok?s.state:-1;
}
int wc_awake_main(int argc,char **argv){
    (void)argv;if(argc!=1)return 2;
    const char *by=getenv("TG_LAUNCHED_BY");if(!by||strcmp(by,"menu"))return 2;
    tg_ui *ui=tg_ui_open_popup_at("bgl-awake",340,180,1240,720);if(!ui)return 4;
    int current=current_state(),pending=0;
    const char *msg=current<0?wc_tr("awake.qol"):NULL;
    for(;;){
        draw(ui,current,pending,msg);if(tg_ui_present(ui)<0)break;
        int key=wc_hub_key(ui,-1);
        if(key==TG_UI_BACK||key==TG_UI_EXIT)break;
        if(key!=TG_UI_OK||current<0)continue;
        if(!pending){pending=1;msg=current?wc_tr("awake.confirm_off"):wc_tr("awake.confirm_on");continue;}
        int fd=awake_gate();int rc=fd<0?BGL_UNSUPPORTED:awake_set(fd,current,!current);if(fd>=0)close(fd);
        pending=0;current=current_state();
        msg=rc==BGL_APPLIED?wc_tr("awake.saved"):rc==BGL_BUSY?wc_tr("status.busy"):wc_tr("awake.failed");
    }
    tg_ui_close(ui);return 0;
}

