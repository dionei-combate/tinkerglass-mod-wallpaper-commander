/* Single native application, no additional subprocesses except existing gallery worker. */
#define _GNU_SOURCE 1
#include "tg_ui.h"
#include "wc_i18n.h"
#include "wc_hub.h"
static int wc_exit_requested;
int wc_hub_key(tg_ui *ui,int timeout_ms){
 int key=tg_ui_key(ui,timeout_ms);if(key==TG_UI_EXIT)wc_exit_requested=1;return key;
}
static const char *const menu_keys[]={"menu.gallery","menu.restore","menu.awake","language","menu.about"};
static int select_menu(int selection){
 tg_ui *ui=tg_ui_open_popup_at("wallpaper-commander",340,70,1240,940);
 if(!ui)return -1;
 int choice=-1;
 for(;;){
  uint32_t *px=tg_ui_pixels(ui);if(!px)break;memset(px,0,(size_t)TG_UI_W*TG_UI_H*4);
  uint32_t fg=tg_ui_color(ui,TG_PAL_TEXT),a=tg_ui_color(ui,TG_PAL_ACCENT),muted=tg_ui_color(ui,TG_PAL_MUTED);
  tg_ui_rect(ui,340,70,1240,940,tg_ui_corner(ui,40),tg_ui_color(ui,TG_PAL_CARD)|0xff000000u);
  tg_ui_text(ui,TG_FONT_TITLE,390,120,"Wallpaper Commander",fg);
  for(int i=0;i<5;i++){
   int y=240+i*130;
   tg_ui_rect(ui,390,y,1140,100,tg_ui_corner(ui,12),tg_ui_color(ui,TG_PAL_TILE)|0xff000000u);
   if(i==selection)tg_ui_outline(ui,390,y,1140,100,tg_ui_corner(ui,12),4,a);
   tg_ui_text(ui,TG_FONT_BODY,425,y+32,wc_tr(menu_keys[i]),i==selection?a:fg);
  }
  tg_ui_text(ui,TG_FONT_SMALL,390,945,wc_tr("hub.controls"),muted);
  if(tg_ui_present(ui)<0)break;
  int key=wc_hub_key(ui,-1);
  if(key==TG_UI_BACK||key==TG_UI_EXIT)break;
  if(key==TG_UI_UP||key==TG_UI_DOWN){selection=(selection+(key==TG_UI_UP?4:1))%5;continue;}
  if(key==TG_UI_OK){choice=selection;break;}
 }
 tg_ui_close(ui);return choice;
}
int main(int argc,char **argv){
 const char *by=getenv("TG_LAUNCHED_BY");if(!by||strcmp(by,"menu"))return 2;
 /* Existing preview worker uses exactly its own argv shape and inherited menu provenance. */
 if(argc==4&&!strcmp(argv[1],"--preview-worker"))return wc_gallery_main(argc,argv);
 if(argc!=1)return 2;
 int selected=0;
 char *base[]={"wallpaper_commander",NULL};
 char *restore[]={"wallpaper_commander","--restore-dji",NULL};
 char *about[]={"wallpaper_commander","--about",NULL};
 while(!wc_exit_requested){
  int choice=select_menu(selected);if(choice<0)break;selected=choice;
  int rc= choice==0?wc_gallery_main(1,base):choice==1?wc_action_main(2,restore):choice==2?wc_awake_main(1,base):choice==3?wc_language_main(1,base):wc_action_main(2,about);
  if(rc!=0)return rc;
 }
 return 0;
}
