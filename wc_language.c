#define _GNU_SOURCE 1
#include "tg_ui.h"
#include "wc_i18n.h"
#include "wc_hub.h"
static const char *const autonyms[WC_LANG_COUNT]={"language.en","language.pt","language.es","language.fr","language.de","language.zh"};
int wc_language_main(int argc,char **argv){
 (void)argv;const char *by=getenv("TG_LAUNCHED_BY");if(argc!=1||!by||strcmp(by,"menu"))return 2;
 tg_ui *ui=tg_ui_open_popup_at("wallpaper-commander-language",340,70,1240,940);if(!ui)return 4;
 int sel=wc_current_locale();const char *message=NULL;
 for(;;){
 uint32_t *px=tg_ui_pixels(ui);if(!px)break;memset(px,0,(size_t)TG_UI_W*TG_UI_H*4);
 uint32_t fg=tg_ui_color(ui,TG_PAL_TEXT),a=tg_ui_color(ui,TG_PAL_ACCENT),m=tg_ui_color(ui,TG_PAL_MUTED);
 tg_ui_rect(ui,340,70,1240,940,tg_ui_corner(ui,40),tg_ui_color(ui,TG_PAL_CARD)|0xff000000u);
 tg_ui_text(ui,TG_FONT_TITLE,390,120,wc_tr("language"),fg);
 tg_ui_text(ui,TG_FONT_BODY,390,220,wc_tr("language.choose"),m);
 for(int i=0;i<WC_LANG_COUNT;i++){
 int y=260+i*98;tg_ui_rect(ui,390,y,1140,82,tg_ui_corner(ui,12),tg_ui_color(ui,TG_PAL_TILE)|0xff000000u);
 if(i==sel)tg_ui_outline(ui,390,y,1140,82,tg_ui_corner(ui,12),4,a);
 tg_ui_text(ui,TG_FONT_BODY,420,y+16,wc_tr(autonyms[i]),i==wc_current_locale()?a:fg);
 }
 if(message)tg_ui_text(ui,TG_FONT_SMALL,390,860,message,a);
 tg_ui_text(ui,TG_FONT_SMALL,390,930,wc_tr("language.controls"),m);
 if(tg_ui_present(ui)<0)break;
 int key=wc_hub_key(ui,-1);
 if(key==TG_UI_BACK||key==TG_UI_EXIT)break;
 if(key==TG_UI_UP||key==TG_UI_DOWN){sel=(sel+(key==TG_UI_UP?WC_LANG_COUNT-1:1))%WC_LANG_COUNT;message=NULL;continue;}
 if(key!=TG_UI_OK)continue;
 int rc=wc_write_pref(sel);message=wc_tr(wc_write_message(rc));
 }
 tg_ui_close(ui);return 0;
}
