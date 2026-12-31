/* Manual restore and About only; gallery uses removable media. */
#define _GNU_SOURCE 1
#include "tg_ui.h"
#include "wc_i18n.h"
#include "wc_hub.h"
#include "bgl_static_transaction.c"
#include "bgl_runtime_guard.c"
#include "bgl_about.h"
#define BGL_ACTION_PW 1240
#define BGL_ACTION_PH 940
static const char *status_text(int rc){
 switch(rc){
  case BGL_APPLIED:return wc_tr("status.applied");
  case BGL_BUSY:return wc_tr("status.busy");
  case BGL_CUSTOM_EXISTS:return wc_tr("status.custom");
  case BGL_UNSUPPORTED:return wc_tr("status.unsupported");
  case BGL_CONFLICT:return wc_tr("status.conflict");
  case BGL_UNCERTAIN:return wc_tr("status.uncertain");
  default:return wc_tr("status.failed");
 }
}
static void action_draw(tg_ui *ui,int stage,const char *msg){
 uint32_t *px=tg_ui_pixels(ui);if(!px)return;
 memset(px,0,(size_t)TG_UI_W*TG_UI_H*4);
 uint32_t fg=tg_ui_color(ui,TG_PAL_TEXT),muted=tg_ui_color(ui,TG_PAL_MUTED),accent=tg_ui_color(ui,TG_PAL_ACCENT);
 tg_ui_rect(ui,340,70,BGL_ACTION_PW,BGL_ACTION_PH,tg_ui_corner(ui,40),tg_ui_color(ui,TG_PAL_CARD)|0xff000000u);
 tg_ui_outline(ui,340,70,BGL_ACTION_PW,BGL_ACTION_PH,tg_ui_corner(ui,40),2,tg_ui_color(ui,TG_PAL_CARD_EDGE));
 tg_ui_text(ui,TG_FONT_TITLE,390,112,wc_tr("menu.restore"),fg);
 tg_ui_text(ui,TG_FONT_SMALL,390,175,"Wallpaper Commander",muted);
 tg_ui_text(ui,TG_FONT_TITLE,390,300,wc_tr("restore.original"),accent);
 tg_ui_text(ui,TG_FONT_BODY,390,400,wc_tr("restore.preserve"),fg);
 if(stage==1){tg_ui_rect(ui,390,817,1140,68,tg_ui_corner(ui,12),0xff223a3b);tg_ui_text(ui,TG_FONT_BODY,415,830,wc_tr("action.bench"),accent);}
 if(msg)tg_ui_text(ui,TG_FONT_SMALL,390,910,msg,fg);
 tg_ui_text(ui,TG_FONT_SMALL,390,960,stage==2?wc_tr("action.back"):stage==1?wc_tr("action.confirm"):wc_tr("action.restore"),muted);
}
int wc_action_main(int argc,char **argv){
 const char *by=getenv("TG_LAUNCHED_BY");if(!by||strcmp(by,"menu")||argc!=2)return 2;
 if(!strcmp(argv[1],"--about"))return bgl_about_main();
 if(strcmp(argv[1],"--restore-dji"))return 2;
 struct bgl_runtime rt;int valid=bgl_open_runtime(&rt)==0;
 tg_ui *ui=tg_ui_open_popup_at("wallpaper-commander-restore",340,70,BGL_ACTION_PW,BGL_ACTION_PH);
 if(!ui){bgl_runtime_close(&rt);return 4;}
 int stage=valid?0:2,dirty=1;const char *msg=valid?NULL:wc_tr("status.unsupported");
 for(;;){
  if(dirty){action_draw(ui,stage,msg);if(tg_ui_present(ui)<0)break;dirty=0;}
  int key=wc_hub_key(ui,200);if(key==TG_UI_BACK||key==TG_UI_EXIT)break;
  if(key==TG_UI_OK&&valid&&stage==0){stage=1;msg=NULL;dirty=1;}
  else if(key==TG_UI_OK&&valid&&stage==1){
   action_draw(ui,1,wc_tr("restore.working"));if(tg_ui_present(ui)<0)break;
   int rc=BGL_UNSUPPORTED;bgl_runtime_close(&rt);
   if(!bgl_open_runtime(&rt))rc=bgl_restore_dji_tx(rt.cfg);
   stage=2;msg=status_text(rc);dirty=1;
  }
 }
 tg_ui_close(ui);bgl_runtime_close(&rt);return 0;
}
