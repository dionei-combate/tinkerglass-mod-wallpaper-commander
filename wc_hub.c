/* Single native application, no additional subprocesses except existing gallery worker. */
#define _GNU_SOURCE 1
#include "tg_ui.h"
#include "wc_i18n.h"
#include "wc_hub.h"
#include "wc_native_ui.h"
static int wc_exit_requested;
int wc_hub_key(tg_ui *ui,int timeout_ms){
 int key=tg_ui_key(ui,timeout_ms);if(key==TG_UI_EXIT)wc_exit_requested=1;return key;
}
static int select_menu(int selection){
 tg_ui *ui=tg_ui_open_popup_at("wallpaper-commander",340,70,1240,940);
 if(!ui)return -1;
 tg_ui_key_sounds(ui);
 int choice=-1;
 for(;;){
  wc_draw_hub(ui,selection);
  if(tg_ui_present(ui)<0)break;
  int key=wc_hub_key(ui,-1);
  if(key==TG_UI_BACK||key==TG_UI_EXIT)break;
  if(key==TG_UI_UP||key==TG_UI_DOWN){selection=(selection+(key==TG_UI_UP?4:1))%5;continue;}
  if(key==TG_UI_OK||key==TG_UI_RIGHT){choice=selection;break;}
 }
 tg_ui_close(ui);return choice;
}
int main(int argc,char **argv){
 const char *by=getenv("TG_LAUNCHED_BY");if(!by||strcmp(by,"menu"))return 2;
 enum wc_entry_mode mode=wc_entry_mode_for(argc,argv);
 if(mode==WC_ENTRY_INVALID)return 2;
 if(mode==WC_ENTRY_WORKER)return wc_gallery_main(argc,argv);
 char *base[]={"wallpaper_commander",NULL};
 if(mode!=WC_ENTRY_HUB){
  int rc=mode==WC_ENTRY_GALLERY?wc_gallery_main(1,base):mode==WC_ENTRY_AWAKE?wc_awake_main(1,base):mode==WC_ENTRY_LANGUAGE?wc_language_main(1,base):wc_action_main(argc,argv);
  return rc==WC_APPLIED_EXIT?0:rc;
 }
 /* The legacy hub remains a private recovery-compatible default; no menu row launches it. */
 int selected=0;
 char *restore[]={"wallpaper_commander","--restore-dji",NULL};
 char *about[]={"wallpaper_commander","--about",NULL};
 while(!wc_exit_requested){
  int choice=select_menu(selected);if(choice<0)break;selected=choice;
  int rc= choice==0?wc_gallery_main(1,base):choice==1?wc_action_main(2,restore):choice==2?wc_awake_main(1,base):choice==3?wc_language_main(1,base):wc_action_main(2,about);
  if(rc==WC_APPLIED_EXIT)return 0;
  if(rc!=0)return rc;
 }
 return 0;
}
