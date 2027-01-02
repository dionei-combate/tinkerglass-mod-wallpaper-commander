/* Manual restore and About only; gallery uses removable media. */
#define _GNU_SOURCE 1
#include "tg_ui.h"
#include "wc_i18n.h"
#include "wc_hub.h"
#include "wc_native_ui.h"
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
int wc_action_main(int argc,char **argv){
 const char *by=getenv("TG_LAUNCHED_BY");if(!by||strcmp(by,"menu")||argc!=2)return 2;
 if(!strcmp(argv[1],"--about"))return bgl_about_main();
 if(strcmp(argv[1],"--restore-dji"))return 2;
 struct bgl_runtime rt;int valid=bgl_open_runtime(&rt)==0;
 tg_ui *ui=tg_ui_open_popup_at("wallpaper-commander-restore",340,70,BGL_ACTION_PW,BGL_ACTION_PH);
 if(!ui){bgl_runtime_close(&rt);return 4;}tg_ui_key_sounds(ui);
 int stage=valid?0:2,dirty=1;const char *msg=valid?NULL:wc_tr("status.unsupported");
 for(;;){
  if(dirty){wc_draw_restore(ui,stage,msg);if(tg_ui_present(ui)<0)break;dirty=0;}
  int key=wc_hub_key(ui,200);if(key==TG_UI_BACK||key==TG_UI_EXIT)break;
  if(key==TG_UI_OK&&valid&&stage==0){stage=1;msg=NULL;dirty=1;}
  else if(key==TG_UI_OK&&valid&&stage==1){
   tg_ui_hide(ui);tg_ui_close(ui);ui=NULL;
   int rc=BGL_UNSUPPORTED;bgl_runtime_close(&rt);if(!bgl_open_runtime(&rt))rc=bgl_restore_dji_tx(rt.cfg);
   tgc_log(rc==BGL_APPLIED?'I':'W',"wallpaper_commander","restore commit result %d; official Background owns visual refresh",rc);
   if(rc==BGL_APPLIED){bgl_runtime_close(&rt);return WC_APPLIED_EXIT;}
   stage=2;msg=status_text(rc);dirty=1;ui=tg_ui_open_popup_at("wallpaper-commander-restore",WC_X,WC_Y,WC_W,WC_H);if(!ui)break;tg_ui_key_sounds(ui);
  }
 }
 if(ui)tg_ui_close(ui);bgl_runtime_close(&rt);return 0;
}
