/* Pinned SDK 1.11.0 native console presentation. No independent palette or skin. */
#ifndef WC_NATIVE_UI_H
#define WC_NATIVE_UI_H
#include "tg_ui.h"
#include "wc_i18n.h"
#include <stdbool.h>
#define WC_X 340
#define WC_Y 70
#define WC_W 1240
#define WC_H 940
static inline void wc_native_pane(tg_ui *ui,const char *title,const char *note,const char *status,const tg_ui_item *items,int n,int selection,const char *hint){
    const tg_ui_tab tab={.label="Wallpaper",.icon=TG_ICON_PICTURE};
    (void)tg_ui_load_palette(ui);
    tg_ui_screen s={.tabs=&tab,.ntabs=1,.tab=0,.focus=1,.dim_rail=1,
        .head={.title=title,.note=note,.status=status},.items=items,.n=n,.sel=selection,.hint=hint};
    tg_ui_pane(ui,&s);
}
/* Geometry used only for images, which the SDK's catalogue rows cannot display.
 * Mirrors the pinned native pane content bounds for regular and panel themes. */
static inline void wc_native_content(tg_ui *ui,int *x,int *w,int *y,int *bottom){
    const tg_style *s=tg_ui_style(ui);int panels=s&&(s->flags&TG_STYLE_PANELS);
    *x=WC_X+(panels?244+16+26:26+300+24);*w=WC_X+WC_W-26-*x;
    *y=WC_Y+(panels?78:26+115)+10;*bottom=WC_Y+WC_H-26-37-12;
}
static const char *const wc_menu_keys[]={"menu.gallery","menu.restore","menu.awake","language","menu.about"};
static inline void wc_draw_hub(tg_ui *ui,int selection){
    tg_ui_item items[5];const int icons[]={TG_ICON_PICTURE,TG_ICON_REBOOT,TG_ICON_DISPLAY,TG_ICON_SETTINGS,TG_ICON_INFO};
    for(int i=0;i<5;i++)items[i]=(tg_ui_item){.label=wc_tr(wc_menu_keys[i]),.kind=TG_ITEM_SUBMENU,.icon=icons[i]};
    wc_native_pane(ui,"Wallpaper Commander",NULL,NULL,items,5,selection,wc_tr("hub.controls"));
}
static inline void wc_draw_language(tg_ui *ui,int selection,int current,const char *message){
    const char*const keys[]={"language.en","language.pt","language.es","language.fr","language.de","language.zh"};
    tg_ui_item items[6];for(int i=0;i<6;i++)items[i]=(tg_ui_item){.label=wc_tr(keys[i]),.kind=TG_ITEM_ACTION,.dot=i==current?TG_UI_DOT_GREEN:0,.tag=i==current?"OK":NULL};
    wc_native_pane(ui,wc_tr("language"),message,NULL,items,6,selection,wc_tr("language.controls"));
}
static inline void wc_draw_awake(tg_ui *ui,int current,int pending,const char *message){
    const char*state=current<0?wc_tr("awake.unavailable"):current?wc_tr("awake.on"):wc_tr("awake.off");
    tg_ui_item items[]={{.label=wc_tr("menu.awake"),.kind=current<0?TG_ITEM_ROW:TG_ITEM_TOGGLE,.value=current<0?state:current?"1":"0",.dot=current<0?TG_UI_DOT_AMBER:current?TG_UI_DOT_GREEN:TG_UI_DOT_GREY},
        {.label=wc_tr("about.bench"),.kind=TG_ITEM_NOTE},{.label=wc_tr("awake.battery"),.kind=TG_ITEM_NOTE},{.label=wc_tr("awake.normal"),.kind=TG_ITEM_NOTE},{.label=wc_tr("awake.shutdown"),.kind=TG_ITEM_NOTE},
        {.label=message?message:state,.kind=TG_ITEM_NOTE}};
    wc_native_pane(ui,wc_tr("menu.awake"),NULL,NULL,items,6,current<0?-1:0,current<0?wc_tr("action.back"):pending?wc_tr("action.confirm"):current?wc_tr("awake.toggle_off"):wc_tr("awake.toggle_on"));
}
static inline void wc_draw_restore(tg_ui *ui,int stage,const char *msg){
    tg_ui_item items[]={{.label=wc_tr("restore.original"),.kind=stage==2?TG_ITEM_NOTE:TG_ITEM_ACTION,.icon=TG_ICON_PICTURE},
        {.label=wc_tr("restore.preserve"),.kind=TG_ITEM_NOTE}, {.label=stage==1?wc_tr("action.bench"):"",.kind=TG_ITEM_NOTE},
        {.label=msg?msg:"",.kind=TG_ITEM_NOTE}};
    wc_native_pane(ui,wc_tr("menu.restore"),NULL,NULL,items,4,stage==2?-1:0,stage==2?wc_tr("action.back"):stage==1?wc_tr("action.confirm"):wc_tr("action.restore"));
}
#endif
