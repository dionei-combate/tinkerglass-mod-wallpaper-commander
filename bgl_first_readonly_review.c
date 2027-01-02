/* Wallpaper Commander: manual gallery. */
#define _GNU_SOURCE 1
#include "tg_ui.h"
#include "wc_i18n.h"
#include "wc_hub.h"
#include "wc_native_ui.h"
#include "bgl_sd_probe.c"
#include "bgl_catalog_posix.c"
#include "bgl_preview_worker.c"
#include "bgl_static_transaction.c"
#include "bgl_runtime_guard.c"
#include "bgl_gallery_transaction.c"
#include "wc_gallery_view.h"
#include <stdbool.h>
#define PW 1240
#define PH 940
#define PAGE 6
#define THPIX ((size_t)BGL_THUMB_W*BGL_THUMB_H)
#define BIGPIX ((size_t)BGL_PREVIEW_W*BGL_PREVIEW_H)
struct bgl_view_meta {uint32_t w,h;uint8_t state,decoded;};
struct preview_view {
    size_t page,selected,job_index,job_pos;
    int job_large,large,large_state;
    int eligible,confirm,applied,preview_presented;uint8_t approved[32];
    uint8_t *converted;size_t converted_n;uint8_t converted_hash[32];
    int tile[PAGE]; /* 0 not attempted, 1 ready, -1 invalid, -3 timed out */
    struct bgl_view_meta tile_meta[PAGE],large_meta;
    int options,option_selected,source,sort,only_favourites,fav_ready;
    struct wc_favourites favourites;
    struct wc_gallery_view view;
    uint32_t *thumbs,*big;
    struct bgl_job job;
};
static void reset_tiles(struct preview_view*v){memset(v->tile,0,sizeof v->tile);memset(v->tile_meta,0,sizeof v->tile_meta);}
static void reset_large(struct preview_view*v){memset(&v->large_meta,0,sizeof v->large_meta);v->large_state=v->eligible=v->confirm=v->applied=v->preview_presented=0;}
static size_t selected_id(const struct preview_view*v){return wc_view_id(&v->view,v->selected);}
static void rebuild_view(struct preview_view*v,const struct bgl_catalog*cat,size_t preserve){
    wc_view_refresh(&v->view,cat,&v->favourites,v->fav_ready);wc_view_build(&v->view,cat,v->sort,v->only_favourites);
    v->selected=wc_view_find(&v->view,preserve);v->page=v->selected/PAGE;reset_tiles(v);
}
static void clear_converted(struct preview_view *v){
    free(v->converted);v->converted=NULL;v->converted_n=0;memset(v->converted_hash,0,32);
}
static void caption(tg_ui *ui,int font,int x,int y,const char *s,uint32_t color,int maxw){
    char b[96];size_t n=strnlen(s,sizeof b-1);memcpy(b,s,n);b[n]=0;
    while(n&&tg_ui_text_width(ui,font,b)>maxw){
        b[--n]=0;while(n&&((unsigned char)b[n-1]&0xC0)==0x80)b[--n]=0;
        if(n&&(unsigned char)b[n-1]>=0xC0)b[--n]=0;
    }
    tg_ui_text(ui,font,x,y,b,color);
}
static void blit(uint32_t *dst,int x,int y,const uint32_t *src,unsigned w,unsigned h){
    if(!dst||!src||x<0||y<0||(unsigned)x+w>TG_UI_W||(unsigned)y+h>TG_UI_H)return;
    for(unsigned k=0;k<h;k++)memcpy(dst+(size_t)(y+k)*TG_UI_W+x,src+(size_t)k*w,(size_t)w*4);
}
static const char *type_label(enum bgl_type k){
    return k==BGL_JPEG?"JPG":wc_tr("gallery.type.photo");
}
static const char *err_label(int state){
    return state==-3?wc_tr("gallery.err.timeout"):state==-4?wc_tr("gallery.err.metadata"):wc_tr("gallery.err.file");
}
static const char *meta_label(int state){
    switch(state){case BGL_META_READY:return wc_tr("gallery.compat.ready");case BGL_META_NORMALIZED:return wc_tr("gallery.compat.adjusted");case BGL_META_CONVERTIBLE:return wc_tr("gallery.compat.convert");
    case BGL_META_METADATA:return wc_tr("gallery.err.metadata");case BGL_META_SIZE:return wc_tr("gallery.compat.size");default:return wc_tr("gallery.compat.no");}
}
static const char *source_label(const struct preview_view*v){return wc_tr(v->source?"gallery.source.collection":"gallery.source.sd");}
static void meta_text(char out[96],const struct bgl_view_meta*m){
    if(m->w&&m->h)snprintf(out,96,"%u x %u | %s",m->w,m->h,meta_label(m->state));
    else snprintf(out,96,"%s",meta_label(m->state));
}
/* Native pane; only the photo grid and preview are custom, because tg_ui has no
 * image-backed tile widget. Scale the validated existing preview in memory. */
static void blit_scaled(uint32_t *dst,int x,int y,const uint32_t*src,unsigned sw,unsigned sh,unsigned w,unsigned h){
    if(!dst||!src||!w||!h||x<0||y<0||(unsigned)x+w>TG_UI_W||(unsigned)y+h>TG_UI_H)return;
    for(unsigned yy=0;yy<h;yy++)for(unsigned xx=0;xx<w;xx++)dst[(size_t)(y+yy)*TG_UI_W+x+xx]=src[(size_t)(yy*sh/h)*sw+xx*sw/w];
}
/* Position is in the currently sorted/filtered view, never raw catalog index.
 * Show an explicit zero position for mounted empty/filter-empty views. */
static void gallery_counters(const struct preview_view*v,int partial,char item[96],char page[96]){
    size_t n=v->view.n, pos=n&&v->selected<n?v->selected+1:0, pages=(n+PAGE-1)/PAGE, current=pos?(pos-1)/PAGE+1:0;
    snprintf(item,96,wc_tr("gallery.item"),pos,n);
    snprintf(page,96,wc_tr("gallery.page"),current,pages,partial?wc_tr("gallery.partial"):"");
}
/* Eligible decoded preview must have actually reached the display, and a new
 * intentional OK event is required. Native SDK excludes OK input auto-repeat.
 * Navigation/loading/favourites never calls the transaction. */
static int gallery_can_apply(const struct preview_view*v,enum bgl_sd_state state,int key){
    return key==TG_UI_OK&&state==BGL_SD_HAS_ITEMS&&!v->options&&v->large&&v->large_state==1&&v->eligible&&v->preview_presented&&!v->applied&&!v->confirm&&v->selected<v->view.n;
}
static void draw_view(tg_ui *ui,enum bgl_sd_state state,const struct bgl_catalog *cat,const struct preview_view *v,const char *notice){
    if(v->options){
        const tg_ui_item items[]={
            {.label=wc_tr("gallery.source"),.value=source_label(v),.kind=TG_ITEM_CHOICE},
            {.label=wc_tr("gallery.sort"),.value=wc_tr(v->sort==WC_SORT_DATE?"gallery.sort.date":"gallery.sort.name"),.kind=TG_ITEM_CHOICE},
            {.label=wc_tr("gallery.filter"),.value=wc_tr(v->only_favourites?"gallery.filter.fav":"gallery.filter.all"),.kind=TG_ITEM_CHOICE},
            {.label=!v->fav_ready?wc_tr("gallery.fav.failed"):notice?notice:"",.kind=TG_ITEM_NOTE}};
        wc_native_pane(ui,wc_tr("gallery.options"),NULL,NULL,items,4,v->option_selected,wc_tr("gallery.option.controls"));return;
    }
    const char *label=state==BGL_SD_ABSENT?wc_tr("gallery.sd.absent"):state==BGL_SD_PRESENT_UNMOUNTED?wc_tr("gallery.sd.unmounted"):state==BGL_SD_UNAVAILABLE?wc_tr("gallery.sd.unavailable"):state==BGL_SD_FOLDER_MISSING?wc_tr(v->source?"gallery.collection.empty":"source.dcim_absent"):state==BGL_SD_EMPTY?wc_tr(v->source?"gallery.collection.empty":"gallery.empty"):state==BGL_SD_HAS_ITEMS?wc_tr(v->view.n?"gallery.select":"gallery.fav.empty"):wc_tr("gallery.sd.unknown");
    size_t id=selected_id(v);int large=state==BGL_SD_HAS_ITEMS&&cat&&v->large&&id<cat->n;
    const char *hint=large?(v->applied?wc_tr("action.gallery"):v->eligible?wc_tr("action.apply"):wc_tr("action.gallery")):state==BGL_SD_HAS_ITEMS&&v->view.n?wc_tr("action.open"):wc_tr("action.back");
    wc_native_pane(ui,wc_tr("menu.gallery"),NULL,NULL,NULL,0,-1,hint);
    uint32_t *px=tg_ui_pixels(ui);if(!px)return;
    int x,w,y,bottom;wc_native_content(ui,&x,&w,&y,&bottom);
    uint32_t text=tg_ui_color(ui,TG_PAL_TEXT),muted=tg_ui_color(ui,TG_PAL_MUTED),accent=tg_ui_color(ui,TG_PAL_ACCENT);
    uint32_t tile=tg_ui_color(ui,TG_PAL_TILE),selected=tg_ui_color(ui,TG_PAL_SELECTION),chip=tg_ui_color(ui,TG_PAL_CHIP),line=tg_ui_color(ui,TG_PAL_LINE);
    caption(ui,TG_FONT_SMALL,x,y,source_label(v),muted,large?w/3:w);
    if(large){char item[96],page[96];gallery_counters(v,cat&&cat->partial,item,page);caption(ui,TG_FONT_SMALL,x+w/3,y,item,accent,w/3);caption(ui,TG_FONT_SMALL,x+2*w/3,y,page,muted,w/3);}
    y+=38;
    if(large){
        char name[290];const struct bgl_entry*e=&cat->item[id];snprintf(name,sizeof name,"%s%s%s",e->folder,e->folder[0]?" / ":"",e->name);
        caption(ui,TG_FONT_BODY,x,y,name,text,w);y+=46;
        char meta[96];if(v->large_state){meta_text(meta,&v->large_meta);caption(ui,TG_FONT_SMALL,x,y,meta,v->eligible?accent:TG_UI_DOT_AMBER,w);}else caption(ui,TG_FONT_SMALL,x,y,wc_tr("gallery.loading_image"),muted,w);
        y+=43;int imagew=w-8,imageh=imagew*9/16;if(imageh>bottom-y-90){imageh=bottom-y-90;imagew=imageh*16/9;}
        int ix=x+(w-imagew)/2;int iy=y;tg_ui_rect(ui,ix,iy,imagew,imageh,12,tile);
        if(v->large_state==1&&v->big)blit_scaled(px,ix,iy,v->big,BGL_PREVIEW_W,BGL_PREVIEW_H,imagew,imageh);
        else caption(ui,TG_FONT_BODY,ix+18,iy+imageh/2-22,v->large_state<0?(v->large_meta.state?meta_label(v->large_meta.state):err_label(v->large_state)):wc_tr("gallery.loading_image"),muted,imagew-36);
        tg_ui_outline(ui,ix,iy,imagew,imageh,12,2,line);y=iy+imageh+12;
        if(v->large_state==1&&v->fav_ready&&!v->confirm)caption(ui,TG_FONT_SMALL,x,y,wc_tr(v->view.match[id]==1?"gallery.fav.remove":"gallery.fav.add"),accent,w);
        if(notice)caption(ui,TG_FONT_SMALL,x,bottom-36,notice,muted,w);else if(v->eligible&&!v->applied)caption(ui,TG_FONT_SMALL,x,bottom-36,wc_tr("action.bench"),muted,w);return;
    }
    caption(ui,TG_FONT_BODY,x,y,label,state==BGL_SD_HAS_ITEMS?text:muted,w);y+=47;
    if(state!=BGL_SD_HAS_ITEMS){
        if(!v->source&&state==BGL_SD_PRESENT_UNMOUNTED){caption(ui,TG_FONT_SMALL,x,y,wc_tr("gallery.sd.usb"),muted,w);y+=42;caption(ui,TG_FONT_SMALL,x,y,wc_tr("gallery.sd.collection"),text,w);}
        else if(!v->source&&state!=BGL_SD_ABSENT&&state!=BGL_SD_UNAVAILABLE&&state!=BGL_SD_UNKNOWN){caption(ui,TG_FONT_SMALL,x,y,wc_tr("source.dji_dcim"),muted,w);y+=36;caption(ui,TG_FONT_SMALL,x,y,wc_tr("source.readonly"),muted,w);y+=36;caption(ui,TG_FONT_SMALL,x,y,wc_tr("gallery.photos"),muted,w);}
        if(state==BGL_SD_EMPTY||state==BGL_SD_FOLDER_MISSING){char item[96],page[96];gallery_counters(v,0,item,page);caption(ui,TG_FONT_SMALL,x,y,item,muted,w/2);caption(ui,TG_FONT_SMALL,x+w/2,y,page,muted,w/2);}
        caption(ui,TG_FONT_SMALL,x,bottom-40,wc_tr("gallery.options_hint"),accent,w);return;
    }
    if(cat){
        char item[96],page[96];gallery_counters(v,cat->partial,item,page);
        caption(ui,TG_FONT_SMALL,x,y,item,accent,w/3);caption(ui,TG_FONT_SMALL,x+w/3,y,page,muted,w/3);caption(ui,TG_FONT_SMALL,x+2*w/3,y,wc_tr(v->only_favourites?"gallery.filter.fav":"gallery.filter.all"),accent,w/3);y+=40;
    }
    if(cat&&v->view.n){
        size_t start=v->page*PAGE;
        int tw=(w-28)/3,iw=tw-16,ih=iw*9/16,th=ih+57;for(size_t j=0;j<PAGE&&start+j<v->view.n;j++){
            size_t pos=start+j,i=wc_view_id(&v->view,pos);int tx=x+(int)(j%3)*(tw+14),ty=y+(int)(j/3)*(th+12);
            tg_ui_rect(ui,tx,ty,tw,th,18,pos==v->selected?selected:tile);tg_ui_outline(ui,tx,ty,tw,th,18,pos==v->selected?3:1,pos==v->selected?accent:line);
            if(v->tile[j]==1&&v->thumbs)blit_scaled(px,tx+8,ty+8,v->thumbs+j*THPIX,BGL_THUMB_W,BGL_THUMB_H,iw,ih);
            else{caption(ui,TG_FONT_BODY,tx+12,ty+24,type_label(cat->item[i].type),muted,tw-24);const char*st=v->tile[j]<0?(v->tile_meta[j].state?meta_label(v->tile_meta[j].state):err_label(v->tile[j])):wc_tr("gallery.loading");caption(ui,TG_FONT_SMALL,tx+12,ty+70,st,muted,tw-24);}
            caption(ui,TG_FONT_SMALL,tx+10,ty+ih+15,cat->item[i].name,text,tw-20);
            if(v->view.match[i]==1){int bw=tg_ui_text_width(ui,TG_FONT_SMALL,wc_tr("gallery.fav.marker"))+16;if(bw>tw-20)bw=tw-20;tg_ui_rect(ui,tx+8,ty+8,bw,34,17,chip);caption(ui,TG_FONT_SMALL,tx+16,ty+10,wc_tr("gallery.fav.marker"),accent,bw-12);}
            else if(v->only_favourites&&v->view.match[i]==0){tg_ui_rect(ui,tx+8,ty+8,tw-16,34,17,chip);caption(ui,TG_FONT_SMALL,tx+16,ty+10,wc_tr("gallery.fav.check"),muted,tw-30);}
        }
    }
    if(cat&&cat->rejected_size){char warning[96];snprintf(warning,sizeof warning,wc_tr("gallery.bad_size"),cat->rejected_size);caption(ui,TG_FONT_SMALL,x,bottom-72,warning,TG_UI_DOT_AMBER,w);}else if(notice)caption(ui,TG_FONT_SMALL,x,bottom-72,notice,muted,w);
    caption(ui,TG_FONT_SMALL,x,bottom-38,wc_tr("gallery.options_hint"),accent,w);
}
/* The private included collection is installed under this mod's immutable assets.
 * Open each exact component, no symlinks. Verify current runtime and directory
 * identity again before a preview or application, as for the removable card. */
static int verified_collection(int root,int dir,const struct bgl_catalog*cat){
    char expected[TGC_PATH_MAX];int current=wc_open_verified_index("background",BGL_BG_VERSION,expected);if(current<0)return 0;
    struct stat a,b,c;int ok=!fstat(root,&a)&&!fstat(current,&b)&&wc_same_dir(&a,&b)&&wc_current_matches(current);
    int fd=ok?bgl_open_collection(current):-1;close(current);if(fd<0)return 0;
    ok=!fstat(fd,&b)&&!fstat(dir,&c)&&wc_same_dir(&b,&c)&&b.st_dev==cat->dev&&b.st_ino==cat->ino;close(fd);return ok;
}
static int verified_card(const struct bgl_sd_probe *old,int root,int dir,const struct bgl_catalog *cat){
    struct bgl_sd_probe fresh=bgl_probe_card();
    if(fresh.state!=BGL_SD_READY||fresh.major!=old->major||fresh.minor!=old->minor)return 0;
    struct stat id,prev,d;
    if(fstat(root,&prev))return 0;
    int r=bgl_open_card_root(fresh.major,fresh.minor,&id);
    if(r<0)return 0;
    int ok=id.st_dev==prev.st_dev&&id.st_ino==prev.st_ino;
    int f=ok?bgl_open_gallery_dir(r,id.st_dev,id.st_ino):-1;
    close(r);
    if(f<0)return 0;
    ok=!fstat(f,&d)&&d.st_dev==cat->dev&&d.st_ino==cat->ino;
    close(f);
    struct stat olddir;
    return ok&&!fstat(dir,&olddir)&&olddir.st_dev==cat->dev&&olddir.st_ino==cat->ino;
}
static int verified_source(const struct preview_view*v,const struct bgl_sd_probe*p,int root,int dir,const struct bgl_catalog*cat){
    return v->source?verified_collection(root,dir,cat):verified_card(p,root,dir,cat);
}
static int valid_job_file(struct preview_view *v,int dir,const struct bgl_catalog *cat){
    struct stat a,b;int check=bgl_reopen_selected(dir,cat,v->job_index);
    if(check<0)return 0;
    int ok=!fstat(check,&a)&&!fstat(v->job.inputfd,&b)&&bgl_stat_eq(&a,&b);
    close(check);return ok;
}
static int start_job(struct preview_view *v,int dir,const struct bgl_catalog *cat,size_t pos,int large){
    size_t index=wc_view_id(&v->view,pos);
    if(index>=cat->n||(cat->item[index].type!=BGL_JPEG&&cat->item[index].type!=BGL_STATIC_OTHER))return -1;
    int fd=bgl_reopen_selected(dir,cat,index);
    if(fd<0)return -1;
    int convert=0;
#ifdef WC_CONVERSION_ENABLED
    if(large){
        struct bgl_runtime rt;
        if(bgl_open_runtime(&rt)==0){convert=1;bgl_runtime_close(&rt);}
    }
#endif
    if(bgl_job_start_ex(&v->job,fd,large,convert,"/proc/self/exe")<0){close(fd);return -1;}
    v->job_index=index;v->job_pos=pos;v->job_large=large;return 0;
}
/* Read the exact approved bytes from the still verified card, then commit
 * using a freshly gated Tinkerglass runtime. No decode in the UI process. */
static int apply_selected(const struct bgl_sd_probe *probe,int root,int dir,const struct bgl_catalog *cat,const struct preview_view *v){
    size_t id=selected_id(v);
    if(!v->eligible||!v->confirm||!v->preview_presented||id>=cat->n||(cat->item[id].type!=BGL_JPEG&&cat->item[id].type!=BGL_STATIC_OTHER)||(!v->converted&&cat->item[id].type!=BGL_JPEG)||!verified_source(v,probe,root,dir,cat))return BGL_CONFLICT;
    int fd=bgl_reopen_selected(dir,cat,id);if(fd<0)return BGL_CONFLICT;
    struct stat a,b;uint8_t *bytes=NULL;int rc=BGL_CONFLICT;size_t n=0;
    if(fstat(fd,&a)||!S_ISREG(a.st_mode)||a.st_size<12||a.st_size>INPUT_LIMIT)goto end;
    n=(size_t)a.st_size;bytes=malloc(n);if(!bytes){rc=BGL_IO_ERROR;goto end;}
    if(bgl_all_read(fd,bytes,n)||fstat(fd,&b)||!bgl_stat_eq(&a,&b)||!verified_source(v,probe,root,dir,cat))goto end;
    uint8_t digest[32];bgl_digest(bytes,n,digest);
    if(memcmp(digest,v->approved,32))goto end;
    const uint8_t *apply=bytes,*apply_digest=v->approved;size_t apply_n=n;
    if(v->converted){
#ifndef WC_CONVERSION_ENABLED
        goto end;
#else
        if(v->converted_n>BGL_MAX_DEMO||!bgl_jpeg_safe(v->converted,v->converted_n))goto end;
        bgl_digest(v->converted,v->converted_n,digest);
        if(memcmp(digest,v->converted_hash,32))goto end;
        apply=v->converted;apply_n=v->converted_n;apply_digest=v->converted_hash;
#endif
    }else if(!bgl_jpeg_safe(bytes,n))goto end;
    int fresh=bgl_reopen_selected(dir,cat,id);
    if(fresh<0)goto end;
    struct stat c;int still=!fstat(fresh,&c)&&bgl_stat_eq(&b,&c);close(fresh);if(!still)goto end;
    struct bgl_runtime rt;rc=BGL_UNSUPPORTED;
    if(!bgl_open_runtime(&rt)){
        if(verified_source(v,probe,root,dir,cat))rc=bgl_apply_gallery_tx(rt.cfg,rt.bg,rt.own,apply,apply_n,apply_digest);
        else rc=BGL_CONFLICT;
        bgl_runtime_close(&rt);
    }
end:
    close(fd);free(bytes);return rc;
}
static const char *apply_status(int r){
    switch(r){
    case BGL_APPLIED:return wc_tr("status.applied");
    case BGL_BUSY:return wc_tr("status.busy");
    case BGL_CUSTOM_EXISTS:return wc_tr("status.custom");
    case BGL_UNSUPPORTED:return wc_tr("status.unsupported");
    case BGL_CONFLICT:return wc_tr("gallery.card_changed");
    case BGL_UNCERTAIN:return wc_tr("status.uncertain");
    default:return wc_tr("status.failed");
    }
}
static enum bgl_sd_state open_gallery(struct bgl_sd_probe*probe,int*root,int*dir,struct stat*id,struct bgl_catalog*cat,struct preview_view*v){
    if(*dir>=0)close(*dir);if(*root>=0)close(*root);*dir=*root=-1;
    memset(cat,0,sizeof *cat);memset(&v->view,0,sizeof v->view);free(v->thumbs);free(v->big);v->thumbs=v->big=NULL;clear_converted(v);
    v->page=v->selected=0;v->large=0;reset_large(v);reset_tiles(v);
    v->fav_ready=wc_fav_load(&v->favourites)==WC_OK;
    if(v->source){
        char expected[TGC_PATH_MAX];*root=wc_open_verified_index("background",BGL_BG_VERSION,expected);if(*root<0)return BGL_SD_UNAVAILABLE;
        *dir=bgl_open_collection(*root);if(*dir<0)return errno==ENOENT?BGL_SD_FOLDER_MISSING:BGL_SD_UNAVAILABLE;
    }else{
        static enum bgl_sd_state last_state=BGL_SD_UNKNOWN;static const char*last_reason=NULL;static int last_open_error=-1;
        *probe=bgl_probe_card();
        if(last_state!=probe->state||last_reason!=probe->reason){tgc_log('I',"wallpaper_commander","SD probe state %d: %s (device %u:%u)",probe->state,probe->reason?probe->reason:"unknown",probe->major,probe->minor);last_state=probe->state;last_reason=probe->reason;}
        if(probe->state!=BGL_SD_READY)return probe->state;
        *root=bgl_open_card_root(probe->major,probe->minor,id);
        if(*root<0){int e=errno;if(last_open_error!=e){tgc_log('W',"wallpaper_commander","SD verified but mount open/revalidation failed: errno %d (%s)",e,strerror(e));last_open_error=e;}return BGL_SD_UNAVAILABLE;}
        if(last_open_error!=0){char fdpath[48],actual[BGL_MOUNT_PATH_MAX];snprintf(fdpath,sizeof fdpath,"/proc/self/fd/%d",*root);ssize_t n=readlink(fdpath,actual,sizeof actual-1);if(n>=0){actual[n]=0;tgc_log('I',"wallpaper_commander","SD opened verified mount %s",actual);}last_open_error=0;}
        *dir=bgl_open_gallery_dir(*root,id->st_dev,id->st_ino);
        if(*dir<0)return errno==ENOENT?BGL_SD_FOLDER_MISSING:BGL_SD_UNAVAILABLE;
    }
    if((v->source?bgl_catalog_read(*dir,cat):bgl_catalog_read_sd(*dir,cat))<0)return BGL_SD_UNAVAILABLE;
    if(!cat->n)return BGL_SD_EMPTY;
    rebuild_view(v,cat,SIZE_MAX);
    v->thumbs=calloc(PAGE*THPIX,4);v->big=calloc(BIGPIX,4);return v->thumbs&&v->big?BGL_SD_HAS_ITEMS:BGL_SD_UNAVAILABLE;
}
static struct bgl_view_meta read_meta(const uint8_t*m){
    struct bgl_view_meta z={bgl_job_le32(m+BGL_META_W),bgl_job_le32(m+BGL_META_H),m[BGL_META_STATE],m[BGL_META_DECODED]};
    if(z.state>BGL_META_NORMALIZED||z.decoded>1||m[0]>1)return (struct bgl_view_meta){0};return z;
}
int wc_gallery_main(int argc,char **argv){
    const char *by=getenv("TG_LAUNCHED_BY");
    if(!by||strcmp(by,"menu"))return 2;
    if(argc==4&&!strcmp(argv[1],"--preview-worker"))return bgl_worker_main(argv[2],argv[3]);
    if(argc!=1)return 2;
    struct bgl_sd_probe probe={0};enum bgl_sd_state state=BGL_SD_UNKNOWN;
    struct bgl_catalog *cat=calloc(1,sizeof *cat);struct preview_view *pv=calloc(1,sizeof *pv);
    if(!cat||!pv){free(cat);free(pv);return 3;}
    struct preview_view*v=pv;v->job=(struct bgl_job){.pipefd=-1,.inputfd=-1};v->job_index=SIZE_MAX;v->job_pos=SIZE_MAX;
    int root=-1,dir=-1;struct stat id;
    state=open_gallery(&probe,&root,&dir,&id,cat,v);
    tg_ui *ui=tg_ui_open_popup_at("wallpaper-commander-gallery",340,70,PW,PH);
    if(!ui){if(dir>=0)close(dir);if(root>=0)close(root);free(v->thumbs);free(v->big);free(cat);free(v);return 4;}
    tg_ui_key_sounds(ui);const char *notice=NULL;int dirty=1,applied_exit=0;int64_t next_check=bgl_now_ms()+1000;
    for(;;){
        if(dirty){draw_view(ui,state,cat,v,notice);if(tg_ui_present(ui)<0)break;v->preview_presented=state==BGL_SD_HAS_ITEMS&&v->large&&v->large_state==1&&v->eligible&&!v->options&&!v->applied;dirty=0;}
        int key=wc_hub_key(ui,v->job.pid?80:200);if(key==TG_UI_EXIT)break;
        if(v->options){
            if(key==TG_UI_BACK){v->options=0;notice=NULL;dirty=1;}
            else if(key==TG_UI_UP||key==TG_UI_DOWN){v->option_selected=wc_options_key(v->option_selected,key);dirty=1;}
            else if(key==TG_UI_OK||key==TG_UI_LEFT||key==TG_UI_RIGHT){
                bgl_job_cancel(&v->job);size_t before=selected_id(v);notice=NULL;
                if(v->option_selected==0){v->source=!v->source;state=open_gallery(&probe,&root,&dir,&id,cat,v);next_check=bgl_now_ms()+1000;}
                else if(v->option_selected==1){v->sort=v->sort==WC_SORT_NAME?WC_SORT_DATE:WC_SORT_NAME;rebuild_view(v,cat,before);}
                else if(v->fav_ready){v->only_favourites=!v->only_favourites;rebuild_view(v,cat,before);}
                else notice=wc_tr("gallery.fav.failed");dirty=1;
            }
        }else if(!v->large&&wc_view_key(&v->view,&(size_t){v->selected},key)==WC_NAV_OPTIONS){
            bgl_job_cancel(&v->job);v->options=1;v->option_selected=0;notice=NULL;dirty=1;
        }else if(key==TG_UI_BACK){
            if(!v->large)break;
            size_t before=selected_id(v);bgl_job_cancel(&v->job);v->large=0;reset_large(v);clear_converted(v);rebuild_view(v,cat,before);dirty=1;notice=NULL;
        }else if(!v->options&&!v->large&&state==BGL_SD_HAS_ITEMS&&v->view.n){
            enum wc_nav nav=wc_view_key(&v->view,&v->selected,key);
            if(nav==WC_NAV_MOVED){dirty=1;notice=NULL;}
            if(v->page!=v->selected/PAGE){bgl_job_cancel(&v->job);v->page=v->selected/PAGE;reset_tiles(v);dirty=1;}
            if(nav==WC_NAV_PREVIEW){bgl_job_cancel(&v->job);v->large=1;reset_large(v);clear_converted(v);notice=wc_tr("gallery.loading");dirty=1;}
        }
        int64_t now=bgl_now_ms();
        if(state==BGL_SD_HAS_ITEMS&&(now<0||now>=next_check)){
            if(!verified_source(v,&probe,root,dir,cat)){
                state=BGL_SD_UNAVAILABLE;bgl_job_cancel(&v->job);v->large=0;reset_large(v);clear_converted(v);reset_tiles(v);dirty=1;
            }next_check=now+1000;
        }
        if(!v->job.pid&&!v->source&&!v->options&&(state==BGL_SD_ABSENT||state==BGL_SD_UNAVAILABLE||state==BGL_SD_UNKNOWN||state==BGL_SD_PRESENT_UNMOUNTED||state==BGL_SD_EMPTY||state==BGL_SD_FOLDER_MISSING)&&now>=next_check){
            enum bgl_sd_state before=state;state=open_gallery(&probe,&root,&dir,&id,cat,v);next_check=now+1000;if(state!=before){dirty=1;notice=NULL;}
        }
        size_t selected=selected_id(v);
        if(state==BGL_SD_HAS_ITEMS&&!v->options&&v->large&&v->large_state==1&&!v->confirm&&key==TG_UI_RIGHT&&selected<cat->n&&v->fav_ready&&v->view.known[selected]){
            int want=v->view.match[selected]!=1;
            if(!verified_source(v,&probe,root,dir,cat))notice=wc_tr("gallery.card_changed");
            else {int fd=bgl_reopen_selected(dir,cat,selected);if(fd<0)notice=wc_tr("gallery.card_changed");else{
                close(fd);int rc=wc_fav_set(cat->item[selected].size,v->view.digest[selected],want,&v->favourites);
                if(rc==WC_OK){wc_view_refresh(&v->view,cat,&v->favourites,1);notice=wc_tr(want?"gallery.fav.saved":"gallery.fav.removed");}
                else notice=wc_tr("gallery.fav.failed");
            }}dirty=1;
        }
        if(gallery_can_apply(v,state,key)){
                v->confirm=1; /* explicit single OK on presented eligible preview */
                /* No active popup while Background's own live watcher calls Reload on DJI UI thread. */
                tg_ui_hide(ui);tg_ui_close(ui);ui=NULL;
                int rc=apply_selected(&probe,root,dir,cat,v);
                tgc_log(rc==BGL_APPLIED?'I':'W',"wallpaper_commander","gallery commit result %d; official Background owns visual refresh",rc);
                if(rc==BGL_APPLIED){applied_exit=1;break;}
                notice=apply_status(rc);v->confirm=0;v->eligible=0;v->applied=1;v->preview_presented=0;clear_converted(v);dirty=1;
                ui=tg_ui_open_popup_at("wallpaper-commander-gallery",WC_X,WC_Y,WC_W,WC_H);if(!ui)break;tg_ui_key_sounds(ui);
        }
        if(v->job.pid){
            int result=bgl_job_poll(&v->job);
            if(result){
                int active=state==BGL_SD_HAS_ITEMS&&!v->options&&(!v->job.cancelled||v->job.timed_out);
                int good=active&&result==1&&verified_source(v,&probe,root,dir,cat)&&valid_job_file(v,dir,cat);
                const uint8_t*meta=good?(const uint8_t*)v->job.pixels+v->job.pixel_bytes:NULL;
                struct bgl_view_meta info=meta?read_meta(meta):(struct bgl_view_meta){0};
                int value=good&&info.decoded?1:v->job.timed_out?-3:result==-4?-4:-1;size_t jobid=v->job_index;
                if(active&&good&&jobid<cat->n){wc_view_digest(&v->view,cat,&v->favourites,v->fav_ready,jobid,info.decoded?meta+1:NULL);}
                if(active&&v->job_large&&v->large&&selected_id(v)==jobid){
                    v->large_meta=info;v->eligible=0;
                    if(value==1){
                        memcpy(v->big,v->job.pixels,BIGPIX*4);
                        v->eligible=(meta[0]==1&&info.state==BGL_META_READY&&cat->item[jobid].type==BGL_JPEG);
                        memcpy(v->approved,meta+1,32);notice=v->eligible?NULL:wc_tr("gallery.preview_only");
#ifdef WC_CONVERSION_ENABLED
                        if(v->job.conversion==3&&meta[0]==1&&info.state==BGL_META_NORMALIZED){
                            const uint8_t *hdr=meta+BGL_PREVIEW_META;size_t n=bgl_job_le32(hdr);const uint8_t *jpeg=hdr+WC_CONVERT_HEADER;uint8_t digest[32];
                            if(n>=24&&n<=BGL_MAX_DEMO&&v->job.need==v->job.pixel_bytes+BGL_PREVIEW_META+WC_CONVERT_HEADER+n&&bgl_jpeg_safe(jpeg,n)){
                                bgl_digest(jpeg,n,digest);if(!memcmp(digest,hdr+4,32)){
                                    clear_converted(v);v->converted=malloc(n);if(v->converted){memcpy(v->converted,jpeg,n);v->converted_n=n;memcpy(v->converted_hash,digest,32);v->eligible=1;notice=wc_tr("gallery.converted");}
                                }
                            }
                            if(!v->eligible){clear_converted(v);value=-1;notice=wc_tr("gallery.convert_failed");}
                        }
#endif
                    }else notice=NULL;
                    if(info.state==BGL_META_METADATA||value==-4)notice=wc_tr("gallery.orientation");v->large_state=value;dirty=1;
                }else if(active&&!v->job_large&&!v->large&&v->job_pos/PAGE==v->page&&wc_view_id(&v->view,v->job_pos)==jobid){
                    size_t slot=v->job_pos%PAGE;if(value==1)memcpy(v->thumbs+slot*THPIX,v->job.pixels,THPIX*4);
                    v->tile[slot]=value;v->tile_meta[slot]=info;dirty=1;
                    /* A size hint is never a confirmed favourite. Remove the
                     * unmatched candidate from filtered view before accepting another key. */
                    if(v->only_favourites&&jobid<cat->n&&v->view.match[jobid]<0)rebuild_view(v,cat,selected_id(v));
                }
                bgl_job_reset(&v->job);
            }
        }
        if(state==BGL_SD_HAS_ITEMS&&!v->options&&!v->job.pid&&v->view.n){
            if(v->large&&v->large_state==0){if(start_job(v,dir,cat,v->selected,1)){v->large_state=-1;dirty=1;}}
            else if(!v->large){size_t first=v->page*PAGE,slot=v->selected%PAGE;
                for(size_t n=0;n<PAGE;n++){size_t j=(slot+n)%PAGE,pos=first+j;if(pos>=v->view.n||v->tile[j])continue;
                    if(start_job(v,dir,cat,pos,0)){v->tile[j]=-1;size_t bad=wc_view_id(&v->view,pos);wc_view_digest(&v->view,cat,&v->favourites,v->fav_ready,bad,NULL);if(v->only_favourites)rebuild_view(v,cat,selected_id(v));dirty=1;}break;}
            }
        }
    }
    bgl_job_cancel(&v->job);if(v->job.pid&&!v->job.reaped){int status;waitpid(v->job.pid,&status,WNOHANG);}bgl_job_reset(&v->job);
    if(ui)tg_ui_close(ui);clear_converted(v);free(v->thumbs);free(v->big);if(dir>=0)close(dir);if(root>=0)close(root);free(cat);free(v);return applied_exit?WC_APPLIED_EXIT:0;
}
