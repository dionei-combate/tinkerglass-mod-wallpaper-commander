/* Manual submenu control; uses optional existing QoL 0.4.0 only. */
#define _GNU_SOURCE 1
#include "tg_ui.h"
#include "wc_i18n.h"
#include "wc_hub.h"
#include "wc_native_ui.h"
#include "bgl_awake.h"
static int current_state(void){
    int fd=awake_gate();if(fd<0)return -1;struct awake_snapshot s;int ok=!awake_snapshot(fd,&s);close(fd);return ok?s.state:-1;
}
int wc_awake_main(int argc,char **argv){
    (void)argv;if(argc!=1)return 2;
    const char *by=getenv("TG_LAUNCHED_BY");if(!by||strcmp(by,"menu"))return 2;
    tg_ui *ui=tg_ui_open_popup_at("bgl-awake",WC_X,WC_Y,WC_W,WC_H);if(!ui)return 4;tg_ui_key_sounds(ui);
    int current=current_state(),pending=0;
    const char *msg=current<0?wc_tr("awake.qol"):NULL;
    for(;;){
        wc_draw_awake(ui,current,pending,msg);if(tg_ui_present(ui)<0)break;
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

