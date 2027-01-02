#define _GNU_SOURCE 1
#define BGL_TX_TEST 1
#include "bgl_awake.h"
#include "wc_i18n.h"
#include "bgl_runtime_guard.c"
#include "bgl_gallery_transaction.c"
#include "bgl_sd_probe.c"
#include "bgl_catalog_posix.c"
#include <assert.h>
static unsigned checks;
#define CHECK(x) do { ++checks; if(!(x)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);exit(1);} }while(0)
static const char index_ok[] =
"tinkerglass-index 1\nversion 0.5.0-dev-75583543\nid 0123abcd\nsdk 1.11.0\n"
"mod core.settings 1.10.0 core\nmod core.display 1.2.0 core\n"
"mod wallpaper_commander 0.2.2 mod\nmod background 4.8.0 mod\nmod qol 0.4.0 mod\n";
static const char schema_ok[] =
"enum\tbackground\tpicture\ttinkerglass\tBackground\ttinkerglass|Aurora|Stars|Contours|My picture|DJI picture\n"
"live\tbackground\tpicture\n"
"bool\tqol\tstay_awake\t0\tStay awake\n"
"live\tqol\tstay_awake\n";
static void put(const char *p,const char *s){FILE*f=fopen(p,"wb");CHECK(f!=NULL);CHECK(fwrite(s,1,strlen(s),f)==strlen(s));CHECK(!fclose(f));}
static void mut(char *dst,const char *old,const char *replacement){
    const char *p=strstr(index_ok,old);assert(p);
    size_t a=(size_t)(p-index_ok);
    memcpy(dst,index_ok,a);strcpy(dst+a,replacement);strcat(dst,p+strlen(old));
}
static void parser_test(void){
    CHECK(wc_index_ok(index_ok,"background",BGL_BG_VERSION));
    CHECK(wc_index_ok(index_ok,"qol",BGL_QOL_VERSION));
    char b[2048];
    const char *bad[][2]={{"tinkerglass-index","tinkerglass-flat"},{"version 0.5.0-dev-75583543","version 0.5.0-dev-225afd69"},{"sdk 1.11.0","sdk 1.10.0"},{"id 0123abcd","id 0123abcz"},{"mod wallpaper_commander 0.2.2 mod\n","mod wallpaper_commander 0.2.1 mod\n"},{"mod background 4.8.0 mod\n","mod background 4.7.0 mod\n"},{"mod core.settings 1.10.0 core\n","mod core.settings 1.9.0 core\n"},{"mod core.display 1.2.0 core\n",""},{"mod background 4.8.0 mod\n",""},{"sdk 1.11.0\n","sdk 1.11.0\nsdk 1.11.0\n"},{"mod wallpaper_commander 0.2.2 mod\n","mod wallpaper_commander 0.2.2 mod\nmod wallpaper_commander 0.2.2 mod\n"},{"tinkerglass-index 1\n","mod unknown 1.0.0 mod\ntinkerglass-index 1\n"},{"mod background 4.8.0 mod\n","mod background 4.8.0 mod\nmod background 4.8.0 mod\n"},{"mod qol 0.4.0 mod\n","mod qol 0.4.0 mod"}};
    for(size_t i=0;i<sizeof bad/sizeof bad[0];++i){mut(b,bad[i][0],bad[i][1]);CHECK(!wc_index_ok(b,"background",BGL_BG_VERSION));}
    mut(b,"mod qol 0.4.0 mod\n","");CHECK(!wc_index_ok(b,"qol",BGL_QOL_VERSION));
    CHECK(wc_index_ok(b,"background",BGL_BG_VERSION)); /* optional dependency */
    mut(b,"mod qol 0.4.0 mod","mod qol 0.3.0 mod");CHECK(!wc_index_ok(b,"qol",BGL_QOL_VERSION));
    for(unsigned i=0;i<2000;i++){size_t n=strlen(index_ok);memcpy(b,index_ok,n+1);b[(i*7919u)%n]=(char)(1+i%126);(void)wc_index_ok(b,"background",BGL_BG_VERSION);}
    puts("PASS 2,000 mutated index inputs (sanitizer run)");
}
static unsigned char *loadjpg(const char *p,size_t *n){
    FILE *f=fopen(p,"rb");CHECK(f!=NULL);CHECK(!fseek(f,0,SEEK_END));long len=ftell(f);CHECK(len>0&&len<4*1024*1024);*n=(size_t)len;rewind(f);
    unsigned char *b=malloc(*n);CHECK(b!=NULL);CHECK(fread(b,1,*n,f)==*n);CHECK(!fclose(f));CHECK(bgl_jpeg_safe(b,*n));return b;
}
static void runtime_test(const char *root,const char *p1,const char*p2){
    char current[TGC_PATH_MAX],index[TGC_PATH_MAX],settings[TGC_PATH_MAX],own[TGC_PATH_MAX],cfg[TGC_PATH_MAX],bg[TGC_PATH_MAX],slot[TGC_PATH_MAX],qconf[TGC_PATH_MAX];
    CHECK(!setenv("TG_ROOT",root,1));CHECK(!setenv("TG_CURRENT_DIR",TG_PATH_CURRENT,1));
    tgc_path(current,sizeof current,TG_PATH_CURRENT);tgc_join(index,sizeof index,TG_PATH_CURRENT,TG_FILE_INDEX);tgc_join(settings,sizeof settings,TG_PATH_CURRENT,TG_FILE_SETTINGS);
    tgc_join(own,sizeof own,TG_PATH_DATA,BGL_MOD_ID);tgc_path(cfg,sizeof cfg,TG_PATH_CONFIG);tgc_join(bg,sizeof bg,TG_PATH_DATA,"background");
    tgc_join(slot,sizeof slot,bg,BGL_SLOT);tgc_join(qconf,sizeof qconf,cfg,BGL_QOL_CFG);
    CHECK(!setenv("TG_MOD_ID",BGL_MOD_ID,1));CHECK(!setenv("TG_LAUNCHED_BY","menu",1));CHECK(!setenv("TG_DATA_DIR",own,1));
    put(index,index_ok);put(settings,schema_ok);
    struct bgl_runtime r;
    CHECK(!bgl_open_runtime(&r));bgl_runtime_close(&r);
    int a=awake_gate();CHECK(a>=0);close(a);
    CHECK(!setenv("TG_LAUNCHED_BY","request",1));CHECK(bgl_open_runtime(&r)<0);CHECK(awake_gate()<0);
    CHECK(!setenv("TG_LAUNCHED_BY","menu",1));CHECK(!setenv("TG_DATA_DIR","/wrong",1));CHECK(bgl_open_runtime(&r)<0);CHECK(awake_gate()<0);CHECK(!setenv("TG_DATA_DIR",own,1));
    put(settings,"enum\tbackground\tpicture\tunknown\tText\tMy picture\n");CHECK(bgl_open_runtime(&r)<0);CHECK(awake_gate()<0);put(settings,schema_ok);
    CHECK(!unlink(index));CHECK(!symlink(settings,index));CHECK(bgl_open_runtime(&r)<0);CHECK(awake_gate()<0);CHECK(!unlink(index));put(index,index_ok);
    /* Two supported versions of BG/QoL are not interchangeable: reject mismatched. */
    char bad[2048];mut(bad,"mod background 4.8.0 mod","mod background 4.7.0 mod");put(index,bad);
    CHECK(bgl_open_runtime(&r)<0);a=awake_gate();CHECK(a>=0);close(a);put(index,index_ok);
    CHECK(!bgl_open_runtime(&r));
    /* All languages save/reopen using the new layout (flat-layout regression). */
    CHECK(wc_current_locale()==0&&wc_initial_valid);
    for(int i=1;i<WC_LANG_COUNT;i++){
        CHECK(wc_write_pref(i)==WC_OK);wc_locale=-1;CHECK(wc_current_locale()==i);
        CHECK(strcmp(wc_tr("menu.gallery"),"menu.gallery")!=0);
    }
    CHECK(wc_write_pref(0)==WC_OK);wc_locale=-1;CHECK(wc_current_locale()==0);
    char pref[TGC_PATH_MAX];tgc_join(pref,sizeof pref,own,WC_LANG_FILE);put(pref,"malformed\n");
    wc_locale=-1;CHECK(wc_current_locale()==0&&!wc_initial_valid);
    CHECK(wc_write_pref(1)==WC_INVALID);
    CHECK(!bgl_file_equals(r.own,WC_LANG_FILE,(const uint8_t*)"malformed\n",10,NULL));
    size_t n1,n2;unsigned char*b1=loadjpg(p1,&n1),*b2=loadjpg(p2,&n2);uint8_t h1[32],h2[32],wrong[32]={0};
    bgl_digest(b1,n1,h1);bgl_digest(b2,n2,h2);
    CHECK(bgl_apply_gallery_tx(r.cfg,r.bg,r.own,b1,n1,wrong)==BGL_CONFLICT);
    CHECK(bgl_apply_gallery_tx(r.cfg,r.bg,r.own,b1,n1-1,h1)==BGL_UNSUPPORTED);
    put(slot,"personal unrelated picture");CHECK(bgl_apply_gallery_tx(r.cfg,r.bg,r.own,b1,n1,h1)==BGL_CUSTOM_EXISTS);
    CHECK(bgl_file_equals(r.bg,BGL_SLOT,(const uint8_t*)"personal unrelated picture",26,NULL)==0);
    CHECK(!unlink(slot)); /* fixture only */
    CHECK(bgl_apply_gallery_tx(r.cfg,r.bg,r.own,b1,n1,h1)==BGL_APPLIED);
    CHECK(!bgl_file_equals(r.bg,BGL_SLOT,b1,n1,NULL));
    struct bgl_cfg_snapshot pic;CHECK(!bgl_snapshot_cfg(r.cfg,&pic)&&!strcmp(pic.picture,"My picture"));
    bgl_test_exchange_fail=1;
    CHECK(bgl_apply_gallery_tx(r.cfg,r.bg,r.own,b2,n2,h2)==BGL_UNSUPPORTED);
    CHECK(!bgl_file_equals(r.bg,BGL_SLOT,b1,n1,NULL));bgl_test_exchange_fail=0;
    CHECK(bgl_apply_gallery_tx(r.cfg,r.bg,r.own,b2,n2,h2)==BGL_APPLIED);CHECK(!bgl_file_equals(r.bg,BGL_SLOT,b2,n2,NULL));
    bgl_test_config_fail=1;
    CHECK(bgl_apply_gallery_tx(r.cfg,r.bg,r.own,b1,n1,h1)==BGL_IO_ERROR);
    CHECK(!bgl_file_equals(r.bg,BGL_SLOT,b2,n2,NULL));bgl_test_config_fail=0;
    CHECK(bgl_restore_dji_tx(r.cfg)==BGL_APPLIED);CHECK(!bgl_snapshot_cfg(r.cfg,&pic)&&!strcmp(pic.picture,"DJI picture"));
    CHECK(!bgl_file_equals(r.bg,BGL_SLOT,b2,n2,NULL));
    int lock=bgl_lock_cfg(r.cfg);CHECK(lock>=0);CHECK(bgl_apply_gallery_tx(r.cfg,r.bg,r.own,b1,n1,h1)==BGL_BUSY);close(lock);
    put(qconf,"fcc=0\nhide_low_power=0\nstay_awake=0\n");a=awake_gate();CHECK(a>=0);
    CHECK(awake_set(a,0,1)==BGL_APPLIED);
    const char *q="fcc=0\nhide_low_power=0\nstay_awake=1\n";CHECK(!bgl_file_equals(a,BGL_QOL_CFG,(const uint8_t*)q,strlen(q),NULL));
    CHECK(awake_set(a,0,1)==BGL_CONFLICT);CHECK(awake_set(a,1,0)==BGL_APPLIED);close(a);
    free(b1);free(b2);bgl_runtime_close(&r);
}
int main(int argc,char**argv){
    if(argc!=4)return 2;
    parser_test();runtime_test(argv[1],argv[2],argv[3]);
    CHECK(file_type("photo.JPG")==BGL_JPEG);CHECK(file_type("photo.png")==BGL_STATIC_OTHER);CHECK(file_type("photo.webp")==BGL_STATIC_OTHER);CHECK(file_type("photo.bmp")==BGL_STATIC_OTHER);CHECK(!file_type("flight.mp4"));CHECK(!file_type("x.gif"));CHECK(!file_type("../x.jpg"));CHECK(!file_type("folder/x.jpg"));
    FILE *f=tmpfile();CHECK(f!=NULL);
    fputs("32 17 179:1 / /mnt/media_rw/sdcard0 rw - exfat /dev/block/vold/sdcard0 rw\n",f);rewind(f);
    CHECK(bgl_mount_check(f,179,1)==BGL_MOUNT_OK);rewind(f);CHECK(bgl_mount_check(f,179,2)==BGL_MOUNT_UNPROVEN);fclose(f);
    printf("PASS %u checks: versioned runtime, exact dependencies, transactions, restoration, QoL, SD filtering.\n",checks);return 0;
}
