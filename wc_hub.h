#ifndef WC_HUB_H
#define WC_HUB_H
#include "tg_ui.h"
#include <string.h>
/* Successful commit closes the entire popup app so official Background can refresh stock UI. */
#define WC_APPLIED_EXIT 100
/* Explicit native menu routes, no hidden command shell or arbitrary args. */
enum wc_entry_mode {WC_ENTRY_INVALID=0,WC_ENTRY_HUB,WC_ENTRY_GALLERY,WC_ENTRY_RESTORE,WC_ENTRY_AWAKE,WC_ENTRY_LANGUAGE,WC_ENTRY_ABOUT,WC_ENTRY_WORKER};
static inline enum wc_entry_mode wc_entry_mode_for(int argc,char **argv){
 if(argc==1)return WC_ENTRY_HUB;if(argc==4&&argv&&argv[1]&&!strcmp(argv[1],"--preview-worker"))return WC_ENTRY_WORKER;
 if(argc!=2||!argv||!argv[1])return WC_ENTRY_INVALID;
 if(!strcmp(argv[1],"--gallery"))return WC_ENTRY_GALLERY;if(!strcmp(argv[1],"--restore-dji"))return WC_ENTRY_RESTORE;
 if(!strcmp(argv[1],"--awake"))return WC_ENTRY_AWAKE;if(!strcmp(argv[1],"--language"))return WC_ENTRY_LANGUAGE;
 if(!strcmp(argv[1],"--about"))return WC_ENTRY_ABOUT;return WC_ENTRY_INVALID;
}

int wc_hub_key(tg_ui *ui,int timeout_ms);
int wc_gallery_main(int argc,char **argv);
int wc_action_main(int argc,char **argv);
int wc_awake_main(int argc,char **argv);
int wc_language_main(int argc,char **argv);
#endif
