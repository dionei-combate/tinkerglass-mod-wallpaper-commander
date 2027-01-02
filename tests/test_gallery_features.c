/* Offline only. Tests use a caller-created disposable synthetic root. */
#define _GNU_SOURCE 1
#define WC_CONVERSION_ENABLED 1
#include "bgl_first_readonly_review.c"
#include <assert.h>
#include "ui_internal.h"
#include "bgl_about.h"
#include "palette.h"
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);exit(1);}}while(0)
int wc_hub_key(tg_ui *ui,int timeout){(void)ui;(void)timeout;return TG_UI_EXIT;}
static void put(const char*p,const void*b,size_t n){FILE*f=fopen(p,"wb");CHECK(f&&fwrite(b,1,n,f)==n&&!fclose(f));}
static void path(char*p,const char*root,const char*tail){CHECK(snprintf(p,1024,"%s/%s",root,tail)<1024);}
static void setup(const char*r){char p[1024];CHECK(!setenv("TG_ROOT",r,1));CHECK(!setenv("TG_CURRENT_DIR",TG_PATH_CURRENT,1));path(p,r,"data/tinkerglass/data/wallpaper_commander");CHECK(!setenv("TG_DATA_DIR",p,1));CHECK(!setenv("TG_MOD_ID",WC_MOD_ID,1));CHECK(!setenv("TG_LAUNCHED_BY","menu",1));}
static void fav_test(const char*r){
    struct wc_favourites d;uint8_t a[32]={1},b[32]={2},zero[32]={0};CHECK(wc_fav_load(&d)==WC_OK&&d.n==0);
    CHECK(wc_fav_set(123,a,1,&d)==WC_OK&&d.n==1&&wc_fav_find(&d,123,a)>=0);
    CHECK(wc_fav_set(123,a,1,&d)==WC_OK&&d.n==1);CHECK(wc_fav_set(123,b,1,&d)==WC_OK&&d.n==2);
    CHECK(wc_fav_load(&d)==WC_OK&&d.n==2&&wc_fav_hint(&d,123)&&!wc_fav_hint(&d,124));
    CHECK(wc_fav_find(&d,124,a)<0&&wc_fav_find(&d,123,zero)<0);
    CHECK(wc_fav_set(123,zero,1,&d)==WC_INVALID);CHECK(wc_fav_set(8*1024*1024+1,a,1,&d)==WC_INVALID);
    uint8_t bytes[WC_FAV_LIMIT];size_t n=wc_fav_serialize(&d,bytes);struct wc_favourites check;CHECK(!wc_fav_parse(bytes,n,&check)&&check.n==2);
    CHECK(wc_fav_parse(bytes,n-1,&check)<0);bytes[8]=0;bytes[9]=0;bytes[10]=0;bytes[11]=0;CHECK(wc_fav_parse(bytes,n,&check)<0);
    n=wc_fav_serialize(&d,bytes);memcpy(bytes+8+WC_FAV_RECORD,bytes+8,WC_FAV_RECORD);CHECK(wc_fav_parse(bytes,n,&check)<0);
    CHECK(wc_fav_set(123,b,0,&d)==WC_OK&&d.n==1&&wc_fav_find(&d,123,b)<0);CHECK(wc_fav_set(123,b,0,&d)==WC_OK&&d.n==1);
    char db[1024],lock[1024],saved[1024];path(db,r,"data/tinkerglass/data/wallpaper_commander/" WC_FAV_FILE);path(lock,r,"data/tinkerglass/data/wallpaper_commander/" WC_FAV_LOCK);path(saved,r,"saved-favorites");
    int fd=open(lock,O_RDONLY|O_CLOEXEC);CHECK(fd>=0&&!flock(fd,LOCK_EX));CHECK(wc_fav_set(123,b,1,&d)==WC_LOCK);close(fd);
    CHECK(!rename(db,saved));CHECK(!symlink(saved,db));CHECK(wc_fav_load(&d)==WC_INVALID);CHECK(wc_fav_set(123,b,1,&d)==WC_INVALID);CHECK(!unlink(db));CHECK(!rename(saved,db));CHECK(wc_fav_load(&d)==WC_OK&&d.n==1);
    CHECK(!rename(db,saved));put(db,"invalid",7);CHECK(wc_fav_load(&d)==WC_INVALID);CHECK(wc_fav_set(123,b,1,&d)==WC_INVALID);
    struct stat st;CHECK(!stat(db,&st)&&st.st_size==7);CHECK(!unlink(db));CHECK(!rename(saved,db));CHECK(wc_fav_load(&d)==WC_OK&&d.n==1);
    CHECK(!setenv("TG_DATA_DIR","/wrong",1));CHECK(wc_fav_set(123,b,1,&d)==WC_DIR);setup(r);
}
static void hash_fd(int fd,uint8_t*d){uint8_t b[256];ssize_t z=read(fd,b,sizeof b);CHECK(z>0&&z<=(ssize_t)sizeof b);bgl_digest(b,(size_t)z,d);}
static size_t find_entry(const struct bgl_catalog*c,const char*n){for(size_t i=0;i<c->n;i++)if(!strcmp(c->item[i].name,n))return i;return SIZE_MAX;}
static void view_test(const char*r){
    char photos[1024],p[1024],q[1024],other[1024];path(photos,r,"sd/DCIM");path(other,r,"other/DCIM");path(p,photos,"B.jpg");path(q,photos,"a.png");
    uint8_t a[123]={1},b[123]={2};put(p,a,sizeof a);put(q,b,sizeof b);path(p,photos,"C.webp");put(p,b,sizeof b);
    int fd=open(photos,O_RDONLY|O_DIRECTORY|O_CLOEXEC);CHECK(fd>=0);struct bgl_catalog *c=calloc(1,sizeof *c);CHECK(c&&!bgl_catalog_read(fd,c)&&c->n==3);
    size_t ai=find_entry(c,"a.png"),bi=find_entry(c,"B.jpg"),ci=find_entry(c,"C.webp");CHECK(ai!=SIZE_MAX&&bi!=SIZE_MAX&&ci!=SIZE_MAX);
    struct wc_favourites db;uint8_t hash_a[32],hash_b[32];bgl_digest(a,sizeof a,hash_a);bgl_digest(b,sizeof b,hash_b);CHECK(wc_fav_set(sizeof a,hash_a,1,&db)==WC_OK);
    struct wc_gallery_view *v=calloc(1,sizeof *v);CHECK(v);wc_view_refresh(v,c,&db,1);wc_view_build(v,c,WC_SORT_NAME,0);
    CHECK(v->n==3&&v->index[0]==ai&&v->index[1]==bi&&v->index[2]==ci);CHECK(v->match[ai]==0&&v->match[bi]==0);
    c->item[ai].mtime.tv_sec=100;c->item[bi].mtime.tv_sec=200;c->item[ci].mtime.tv_sec=50;
    wc_view_build(v,c,WC_SORT_DATE,0);CHECK(v->index[0]==bi&&v->index[1]==ai&&v->index[2]==ci);
    wc_view_digest(v,c,&db,1,ai,hash_b);wc_view_digest(v,c,&db,1,bi,hash_a);wc_view_digest(v,c,&db,1,ci,hash_b);
    wc_view_build(v,c,WC_SORT_NAME,1);CHECK(v->n==1&&v->index[0]==bi&&v->match[bi]==1&&v->match[ai]==-1);CHECK(wc_view_id(v,5)==SIZE_MAX);
    size_t pos=0;CHECK(wc_view_key(v,&pos,TG_UI_UP)==WC_NAV_OPTIONS);CHECK(wc_view_key(v,&pos,TG_UI_OK)==WC_NAV_PREVIEW);CHECK(wc_view_key(v,&pos,TG_UI_RIGHT)==WC_NAV_IDLE&&pos==0);
    wc_view_build(v,c,WC_SORT_NAME,0);CHECK(wc_view_key(v,&pos,TG_UI_RIGHT)==WC_NAV_MOVED&&pos==1);CHECK(wc_view_key(v,&pos,TG_UI_LEFT)==WC_NAV_MOVED&&pos==0);CHECK(wc_view_key(v,&pos,TG_UI_DOWN)==WC_NAV_IDLE);CHECK(wc_options_key(0,TG_UI_UP)==2&&wc_options_key(2,TG_UI_DOWN)==0);
    /* Rename the original synthetic file; same bytes retain favourite, stale path is rejected. */
    CHECK(!bgl_catalog_read(fd,c));bi=find_entry(c,"B.jpg");path(p,photos,"B.jpg");path(q,photos,"renamed.jpg");CHECK(!rename(p,q));CHECK(bgl_reopen_selected(fd,c,bi)<0);CHECK(!bgl_catalog_read(fd,c));bi=find_entry(c,"renamed.jpg");CHECK(bi!=SIZE_MAX);int f=bgl_reopen_selected(fd,c,bi);CHECK(f>=0);uint8_t actual[32];hash_fd(f,actual);close(f);CHECK(!memcmp(actual,hash_a,32)&&wc_fav_find(&db,sizeof a,actual)>=0);
    /* Replacement/removal identity: a different directory cannot reopen catalog entries. */
    int wrong=open(other,O_RDONLY|O_DIRECTORY|O_CLOEXEC);CHECK(wrong>=0&&bgl_reopen_selected(wrong,c,bi)<0);close(wrong);
    close(fd);free(c);free(v);
}
static void collection_test(const char*r){
    char current[1024],index[1024],dirpath[1024],old[1024],sample[1024];path(current,r,"vendor/tinkerglass/current");path(index,current,"index");
    const char idx[]="tinkerglass-index 1\nversion 0.5.0-dev-75583543\nid 0123abcd\nsdk 1.11.0\nmod core.settings 1.10.0 core\nmod core.display 1.2.0 core\nmod wallpaper_commander 0.2.2 mod\nmod background 4.8.0 mod\n";
    put(index,idx,sizeof idx-1);path(dirpath,current,"mods/wallpaper_commander/assets/wallpapers");path(sample,dirpath,"test.jpg");put(sample,"synthetic valid path",20);
    int root=open(current,O_RDONLY|O_DIRECTORY|O_CLOEXEC);CHECK(root>=0);int folder=bgl_open_collection(root);CHECK(folder>=0);struct bgl_catalog *c=calloc(1,sizeof *c);CHECK(c&&!bgl_catalog_read(folder,c)&&c->n==1);CHECK(verified_collection(root,folder,c));
    path(old,current,"old-wallpapers");CHECK(!rename(dirpath,old));CHECK(!mkdir(dirpath,0700));CHECK(!verified_collection(root,folder,c));CHECK(!rmdir(dirpath));CHECK(!symlink(old,dirpath));CHECK(bgl_open_collection(root)<0);CHECK(!unlink(dirpath));CHECK(!rename(old,dirpath));CHECK(verified_collection(root,folder,c));close(folder);close(root);free(c);
}
static struct bgl_view_meta worker(const char*path,int large,int convert,int expected_state,int expected_eligible,int decoded,unsigned w,unsigned h){
    int fd=open(path,O_RDONLY|O_CLOEXEC);CHECK(fd>=0);struct bgl_job j={.pipefd=-1,.inputfd=-1};CHECK(!bgl_job_start_ex(&j,fd,large,convert,"/proc/self/exe"));int rc=0;
    for(unsigned i=0;i<1800&&!rc;i++){rc=bgl_job_poll(&j);if(!rc)usleep(5000);}if(rc!=1){fprintf(stderr,"worker failure %s rc %d timedout=%d have=%zu need=%zu\n",path,rc,j.timed_out,j.have,j.need);}CHECK(rc==1);
    const uint8_t*m=(const uint8_t*)j.pixels+j.pixel_bytes;struct bgl_view_meta info=read_meta(m);if(info.state!=expected_state||info.decoded!=decoded||m[0]!=expected_eligible||info.w!=w||info.h!=h)fprintf(stderr,"metadata %s got state=%d decoded=%d eligible=%d %ux%u expected %d %d %d %ux%u\n",path,info.state,info.decoded,m[0],info.w,info.h,expected_state,decoded,expected_eligible,w,h);CHECK(info.state==expected_state&&info.decoded==decoded&&m[0]==expected_eligible&&info.w==w&&info.h==h);
    if(convert&&expected_state==BGL_META_NORMALIZED){CHECK(j.conversion==3);const uint8_t*hdr=m+BGL_PREVIEW_META;size_t n=bgl_job_le32(hdr);CHECK(j.need==j.pixel_bytes+BGL_PREVIEW_META+WC_CONVERT_HEADER+n&&bgl_jpeg_safe(hdr+WC_CONVERT_HEADER,n));}
    if(strstr(path,"jpeg-rotated.jpg")){uint32_t a=j.pixels[100*BGL_PREVIEW_W+330],b=j.pixels[100*BGL_PREVIEW_W+630],c=j.pixels[440*BGL_PREVIEW_W+330],d=j.pixels[440*BGL_PREVIEW_W+630];CHECK((a&255)>180&&((a>>16)&255)<80);CHECK(((b>>16)&255)>180&&(b&255)<80);CHECK(((c>>16)&255)>170&&((c>>8)&255)>170);CHECK(((d>>8)&255)>170&&((d>>16)&255)<80);}
    if(convert&&expected_state!=BGL_META_NORMALIZED)CHECK(j.conversion==0&&j.have==j.pixel_bytes+BGL_PREVIEW_META);bgl_job_reset(&j);return info;
}
static void worker_test(const char*s){char p[1024];
#define W(file,large,convert,state,eligible,decoded,w,h) do{path(p,s,file);worker(p,large,convert,state,eligible,decoded,w,h);}while(0)
 W("Alpine.jpg",0,0,BGL_META_READY,1,1,1920,1080);W("Alpine.jpg",1,1,BGL_META_READY,1,1,1920,1080);
 W("jpeg-420.jpg",0,0,BGL_META_CONVERTIBLE,0,1,1920,1080);W("jpeg-420.jpg",1,1,BGL_META_NORMALIZED,1,1,1920,1080);
 W("jpeg-progressive.jpg",1,1,BGL_META_NORMALIZED,1,1,1600,1200);W("jpeg-12mp.jpg",1,1,BGL_META_NORMALIZED,1,1,4000,3000);W("jpeg-rotated.jpg",1,1,BGL_META_NORMALIZED,1,1,320,240);
 W("jpeg-bad-exif.jpg",1,1,BGL_META_METADATA,0,0,320,240);W("jpeg-icc.jpg",1,1,BGL_META_NORMALIZED,1,1,320,240);W("jpeg-nonsrgb.jpg",1,1,BGL_META_METADATA,0,0,320,240);W("png-srgb.png",1,1,BGL_META_NORMALIZED,1,1,320,240);W("webp-srgb.webp",1,1,BGL_META_NORMALIZED,1,1,320,240);
 W("static.png",0,0,BGL_META_CONVERTIBLE,0,1,320,240);W("static.png",1,1,BGL_META_NORMALIZED,1,1,320,240);W("static.webp",1,1,BGL_META_NORMALIZED,1,1,320,240);W("static.bmp",1,1,BGL_META_NORMALIZED,1,1,320,240);W("large.bmp",1,1,BGL_META_NORMALIZED,1,1,1920,1080);W("exif.png",1,1,BGL_META_NORMALIZED,1,1,320,240);W("huge.png",0,0,BGL_META_SIZE,0,0,13000,10);W("animated.webp",0,0,BGL_META_INVALID,0,0,0,0);W("broken.png",0,0,BGL_META_INVALID,0,0,0,0);
#undef W
}
static void r5_flow_test(void){
 struct preview_view*v=calloc(1,sizeof *v);CHECK(v);v->view.n=20;v->selected=6;v->page=99;wc_locale=1;
 char item[96],page[96];gallery_counters(v,0,item,page);CHECK(!strcmp(item,"Item 7 de 20")&&!strcmp(page,"Página 2 de 4"));
 v->view.n=512;v->selected=511;gallery_counters(v,1,item,page);CHECK(!strcmp(item,"Item 512 de 512")&&!strcmp(page,"Página 86 de 86 (parcial)"));
 v->view.n=3;v->selected=1;gallery_counters(v,0,item,page);CHECK(!strcmp(item,"Item 2 de 3")&&!strcmp(page,"Página 1 de 1"));
 v->view.n=0;v->selected=6;gallery_counters(v,0,item,page);CHECK(!strcmp(item,"Item 0 de 0")&&!strcmp(page,"Página 0 de 0"));
 v->view.n=20;v->selected=6;CHECK(!gallery_can_apply(v,BGL_SD_HAS_ITEMS,TG_UI_OK));
 CHECK(wc_view_key(&v->view,&v->selected,TG_UI_OK)==WC_NAV_PREVIEW);v->large=1;reset_large(v);CHECK(!gallery_can_apply(v,BGL_SD_HAS_ITEMS,TG_UI_OK));
 v->large_state=1;v->eligible=1;CHECK(!gallery_can_apply(v,BGL_SD_HAS_ITEMS,TG_UI_OK)); /* decode alone is insufficient */
 v->preview_presented=1;CHECK(gallery_can_apply(v,BGL_SD_HAS_ITEMS,TG_UI_OK)); /* a single explicit press */
 CHECK(!gallery_can_apply(v,BGL_SD_HAS_ITEMS,TG_UI_RIGHT)&&!gallery_can_apply(v,BGL_SD_HAS_ITEMS,TG_UI_BACK)&&!gallery_can_apply(v,BGL_SD_HAS_ITEMS,TG_UI_UP));
 CHECK(!gallery_can_apply(v,BGL_SD_UNAVAILABLE,TG_UI_OK));v->options=1;CHECK(!gallery_can_apply(v,BGL_SD_HAS_ITEMS,TG_UI_OK));v->options=0;
 v->eligible=0;CHECK(!gallery_can_apply(v,BGL_SD_HAS_ITEMS,TG_UI_OK));v->eligible=1;
 v->confirm=1;CHECK(!gallery_can_apply(v,BGL_SD_HAS_ITEMS,TG_UI_OK));v->confirm=0;v->applied=1;CHECK(!gallery_can_apply(v,BGL_SD_HAS_ITEMS,TG_UI_OK));
 reset_large(v);CHECK(!gallery_can_apply(v,BGL_SD_HAS_ITEMS,TG_UI_OK));free(v);
}
static void shot(tg_ui*ui,const char*out,const char*name,const char*loc){char p[1024];CHECK(snprintf(p,sizeof p,"%s/%s-%s.ppm",out,name,loc)<(int)sizeof p);FILE*f=fopen(p,"wb");CHECK(f);fprintf(f,"P6\n1240 940\n255\n");uint32_t*pix=tg_ui_pixels(ui);for(int y=70;y<1010;y++)for(int x=340;x<1580;x++){uint32_t q=pix[(size_t)y*TG_UI_W+x];uint8_t rgb[3]={q>>16,q>>8,q};fwrite(rgb,1,3,f);}CHECK(!fclose(f));}
static void ui_test(const char*out,const char*samples){
    tg_ui*ui=tg_ui_open_canvas("gallery-feature-test");CHECK(ui);ui->popup=1;ui->pop_x=WC_X;ui->pop_y=WC_Y;ui->pop_w=WC_W;ui->pop_h=WC_H;
    struct bgl_catalog*c=calloc(1,sizeof *c);struct preview_view*v=calloc(1,sizeof *v);CHECK(c&&v);c->n=6;
    const char *files[]={"Alpine.jpg","Coast.jpg","Aurora.jpg","Dunes.jpg","Evening.jpg","Lake.jpg"};
    v->view.n=6;v->view.match[0]=1;v->view.match[1]=-1;v->view.match[2]=0;v->fav_ready=1;v->thumbs=calloc(PAGE*THPIX,4);v->big=calloc(BIGPIX,4);CHECK(v->thumbs&&v->big);
    uint8_t*image=malloc(INPUT_LIMIT);CHECK(image);size_t n=0;
    for(size_t i=0;i<c->n;i++){snprintf(c->item[i].name,sizeof c->item[i].name,"%s",files[i]);c->item[i].size=123;c->item[i].type=BGL_JPEG;v->view.index[i]=i;v->tile[i]=1;
        char p[1024];path(p,samples,files[i]);FILE*f=fopen(p,"rb");CHECK(f);n=fread(image,1,INPUT_LIMIT,f);CHECK(n>0&&feof(f)&&!ferror(f));fclose(f);struct metrics m;CHECK(!bgl_image_preview(image,n,v->thumbs+i*THPIX,BGL_THUMB_W,BGL_THUMB_H,&m));if(!i)CHECK(!bgl_image_preview(image,n,v->big,BGL_PREVIEW_W,BGL_PREVIEW_H,&m));}
    const char *themes[]={"Original","DJI","Tinkerglass"};for(int t=0;t<3;t++){
        const tg_style*style=NULL;const tg_palette*palette=theme_console(themes[t],t==2?0:1,&style);tg_ui_set_palette(ui,palette);tg_ui_set_style(ui,style);ui->pane_ok=0;
        for(int lang=0;lang<WC_LANG_COUNT;lang++){
            wc_locale=lang; struct preview_view maximal={0};maximal.view.n=512;maximal.selected=511;
            char ci[96],cp[96];gallery_counters(&maximal,1,ci,cp);
            CHECK(tg_ui_text_width(ui,TG_FONT_SMALL,ci)<=360&&tg_ui_text_width(ui,TG_FONT_SMALL,cp)<=360);

            wc_locale=lang;char loc[64];snprintf(loc,sizeof loc,"%s-%s",themes[t],wc_codes[lang]);
            wc_draw_hub(ui,0);CHECK(tg_ui_pane_more(ui)==0);shot(ui,out,"hub",loc);
            wc_draw_language(ui,lang,lang,NULL);CHECK(tg_ui_pane_more(ui)==0);shot(ui,out,"language",loc);
            wc_draw_awake(ui,0,0,NULL);CHECK(tg_ui_pane_more(ui)==0);shot(ui,out,"awake",loc);
            wc_draw_restore(ui,1,NULL);CHECK(tg_ui_pane_more(ui)==0);shot(ui,out,"restore",loc);
            about_draw_static(ui);int ax,aw,ay,ab;wc_about_layout(&ax,&aw,&ay,&ab);uint32_t*ap=tg_ui_pixels(ui);CHECK((ap[(size_t)(ay+3)*TG_UI_W+ax+3]>>24)==0);CHECK((ap[(size_t)(WC_Y+WC_H/2)*TG_UI_W+WC_X+12]>>24)==0);CHECK((ap[(size_t)(WC_Y+12)*TG_UI_W+WC_X+12]>>24)==0);CHECK((ap[(size_t)(ay+180)*TG_UI_W+ax+aw/2]>>24)>220);shot(ui,out,"about",loc);char pngraw[1024];snprintf(pngraw,sizeof pngraw,"%s/about-%s.bgra",out,loc);FILE*af=fopen(pngraw,"wb");CHECK(af);int awrite=1;for(int yy=WC_Y;yy<WC_Y+WC_H;yy++)if(fwrite(ap+(size_t)yy*TG_UI_W+WC_X,4,WC_W,af)!=WC_W)awrite=0;CHECK(awrite&&!fclose(af));
            v->options=0;v->large=0;v->only_favourites=0;draw_view(ui,BGL_SD_HAS_ITEMS,c,v,NULL);shot(ui,out,"gallery",loc);
            v->options=1;draw_view(ui,BGL_SD_HAS_ITEMS,c,v,NULL);CHECK(tg_ui_pane_more(ui)==0);shot(ui,out,"options",loc);
            v->options=0;v->large=1;v->large_state=1;v->eligible=1;v->large_meta=(struct bgl_view_meta){1920,1080,BGL_META_READY,1};draw_view(ui,BGL_SD_HAS_ITEMS,c,v,NULL);shot(ui,out,"preview",loc);
            v->large_meta=(struct bgl_view_meta){3840,2160,BGL_META_SIZE,0};v->large_state=-1;v->eligible=0;draw_view(ui,BGL_SD_HAS_ITEMS,c,v,NULL);shot(ui,out,"incompatible",loc);
            v->large=0;v->source=0;draw_view(ui,BGL_SD_PRESENT_UNMOUNTED,c,v,NULL);shot(ui,out,"unavailable",loc);
        }
    }
    const tg_style*style=NULL;tg_ui_set_palette(ui,theme_console("DJI",1,&style));tg_ui_set_style(ui,style);wc_locale=1;ui->pane_ok=0;
    c->n=20;v->view.n=20;v->selected=6;v->page=1;v->large=0;v->options=0;v->only_favourites=0;v->applied=0;v->eligible=0;v->large_state=0;
    for(size_t i=0;i<20;i++){v->view.index[i]=i;c->item[i].type=BGL_JPEG;snprintf(c->item[i].name,sizeof c->item[i].name,"%02zu - %s",i+1,files[i%6]);v->view.match[i]=-1;}
    draw_view(ui,BGL_SD_HAS_ITEMS,c,v,NULL);shot(ui,out,"r5-page-2-of-4","pt-BR");
    v->large=1;v->large_state=1;v->eligible=1;v->large_meta=(struct bgl_view_meta){1920,1080,BGL_META_READY,1};
    draw_view(ui,BGL_SD_HAS_ITEMS,c,v,NULL);shot(ui,out,"r5-one-OK-preview","pt-BR");
    v->large=0;v->view.n=0;v->selected=0;v->only_favourites=1;draw_view(ui,BGL_SD_HAS_ITEMS,c,v,NULL);shot(ui,out,"r5-empty-favorites","pt-BR");
    free(image);free(v->thumbs);free(v->big);free(v);free(c);ui->popup=0;tg_ui_close(ui);CHECK(1);
}
int main(int argc,char**argv){if(argc==4&&!strcmp(argv[1],"--preview-worker"))return bgl_worker_main(argv[2],argv[3]);if(argc!=4)return 2;setup(argv[1]);r5_flow_test();fav_test(argv[1]);view_test(argv[1]);collection_test(argv[1]);worker_test(argv[2]);ui_test(argv[3],argv[2]);printf("PASS %u gallery/favorites/worker/joystick/collection/UI checks\n",checks);return 0;}
