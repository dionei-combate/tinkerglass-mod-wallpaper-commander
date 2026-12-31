/* Runtime gate for the exact audited N3 / versioned Tinkerglass build. */
#define _GNU_SOURCE 1
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "tg_contract.h"
#include "tgc.h"
#include "wc_runtime_1500.h"
struct bgl_runtime {int cfg,bg,own;};
static void bgl_runtime_close(struct bgl_runtime *r){
    if(r->cfg>=0)close(r->cfg);
    if(r->bg>=0)close(r->bg);
    if(r->own>=0)close(r->own);
    *r=(struct bgl_runtime){.cfg=-1,.bg=-1,.own=-1};
}
static int bgl_schema_ok(void){
    tgc_cfg_field f;
    if(tgc_cfg_field_get("background","picture",&f)!=1)return 0;
    return !strcmp(f.type,"enum")&&f.live&&!strcmp(f.def,"tinkerglass")&&
        !strcmp(f.opts,"tinkerglass|Aurora|Stars|Contours|My picture|DJI picture");
}
static int bgl_open_runtime(struct bgl_runtime *r){
    *r=(struct bgl_runtime){.cfg=-1,.bg=-1,.own=-1};
    char expected[TGC_PATH_MAX];
    int dir=wc_open_verified_index("background",BGL_BG_VERSION,expected);
    if(dir<0)return -1;
    if(!bgl_schema_ok()||!wc_current_matches(dir)){close(dir);return -1;}
    char cfg[TGC_PATH_MAX],bg[TGC_PATH_MAX];
    tgc_path(cfg,sizeof cfg,TG_PATH_CONFIG);
    tgc_join(bg,sizeof bg,TG_PATH_DATA,"background");
    r->cfg=wc_open_owned_dir(cfg);
    r->bg=wc_open_owned_dir(bg);
    r->own=wc_open_owned_dir(expected);
    int ok=r->cfg>=0&&r->bg>=0&&r->own>=0&&wc_current_matches(dir);
    close(dir);
    if(!ok){bgl_runtime_close(r);return -1;}
    return 0;
}

