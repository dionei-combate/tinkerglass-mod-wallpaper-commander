#define _GNU_SOURCE 1
#include "tg_ui.h"
#include "wc_i18n.h"
#include "wc_hub.h"
#include "wc_native_ui.h"
int wc_language_main(int argc,char **argv){
 (void)argv;const char *by=getenv("TG_LAUNCHED_BY");if(argc!=1||!by||strcmp(by,"menu"))return 2;
 tg_ui *ui=tg_ui_open_popup_at("wallpaper-commander-language",340,70,1240,940);if(!ui)return 4;tg_ui_key_sounds(ui);
 int sel=wc_current_locale();const char *message=NULL;
 for(;;){
 wc_draw_language(ui,sel,wc_current_locale(),message);
 if(tg_ui_present(ui)<0)break;
 int key=wc_hub_key(ui,-1);
 if(key==TG_UI_BACK||key==TG_UI_EXIT)break;
 if(key==TG_UI_UP||key==TG_UI_DOWN){sel=(sel+(key==TG_UI_UP?WC_LANG_COUNT-1:1))%WC_LANG_COUNT;message=NULL;continue;}
 if(key!=TG_UI_OK)continue;
 int rc=wc_write_pref(sel);message=wc_tr(wc_write_message(rc));
 }
 tg_ui_close(ui);return 0;
}
