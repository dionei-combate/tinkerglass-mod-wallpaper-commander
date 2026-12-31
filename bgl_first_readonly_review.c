/* Wallpaper Commander: manual gallery. */
#define _GNU_SOURCE 1
#include "tg_ui.h"
#include "wc_i18n.h"
#include "wc_hub.h"
#include "bgl_sd_probe.c"
#include "bgl_catalog_posix.c"
#include "bgl_preview_worker.c"
#include "bgl_static_transaction.c"
#include "bgl_runtime_guard.c"
#include "bgl_gallery_transaction.c"
#include <stdbool.h>
#define PW 1240
#define PH 940
#define PAGE 6
#define THPIX ((size_t)BGL_THUMB_W*BGL_THUMB_H)
#define BIGPIX ((size_t)BGL_PREVIEW_W*BGL_PREVIEW_H)
struct preview_view {
    size_t page,selected,job_index;
    int job_large,large,large_state;
    int eligible,confirm,applied;uint8_t approved[32];
    uint8_t *converted;size_t converted_n;uint8_t converted_hash[32];
    int tile[PAGE]; /* 0 not attempted, 1 ready, -1 invalid, -3 timed out */
    uint32_t *thumbs,*big;
    struct bgl_job job;
};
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
static void draw_view(tg_ui *ui,enum bgl_sd_state state,const struct bgl_catalog *cat,const struct preview_view *v,const char *notice){
    uint32_t *px=tg_ui_pixels(ui);if(!px)return;
    memset(px,0,(size_t)TG_UI_W*TG_UI_H*4);
    uint32_t text=tg_ui_color(ui,TG_PAL_TEXT),muted=tg_ui_color(ui,TG_PAL_MUTED),accent=tg_ui_color(ui,TG_PAL_ACCENT);
    uint32_t card=tg_ui_color(ui,TG_PAL_CARD)|0xff000000u,tile=tg_ui_color(ui,TG_PAL_TILE)|0xff000000u;
    tg_ui_rect(ui,340,70,PW,PH,tg_ui_corner(ui,40),card);
    tg_ui_outline(ui,340,70,PW,PH,tg_ui_corner(ui,40),2,tg_ui_color(ui,TG_PAL_CARD_EDGE));
    tg_ui_text(ui,TG_FONT_TITLE,390,112,wc_tr("menu.gallery"),text);
    tg_ui_text(ui,TG_FONT_SMALL,390,171,"Wallpaper Commander",muted);
    tg_ui_text(ui,TG_FONT_SMALL,1215,120,"COMBATE FPV",accent);
    const char *label=state==BGL_SD_ABSENT?wc_tr("gallery.sd.absent"):state==BGL_SD_UNAVAILABLE?wc_tr("gallery.sd.unavailable"):state==BGL_SD_FOLDER_MISSING?wc_tr("source.dcim_absent"):state==BGL_SD_EMPTY?wc_tr("gallery.empty"):state==BGL_SD_HAS_ITEMS?wc_tr("gallery.select"):wc_tr("gallery.sd.unknown");
    if(!v->large||state!=BGL_SD_HAS_ITEMS)caption(ui,TG_FONT_BODY,390,233,label,accent,1140);
    if(state!=BGL_SD_HAS_ITEMS&&state!=BGL_SD_ABSENT&&state!=BGL_SD_UNAVAILABLE&&state!=BGL_SD_UNKNOWN){
        tg_ui_text(ui,TG_FONT_BODY,390,345,wc_tr("source.dji_dcim"),text);
        tg_ui_text(ui,TG_FONT_SMALL,390,410,wc_tr("source.readonly"),muted);
        tg_ui_text(ui,TG_FONT_SMALL,390,480,wc_tr("gallery.photos"),muted);
        tg_ui_text(ui,TG_FONT_SMALL,390,535,wc_tr("gallery.compatible"),muted);
    }
    if(state==BGL_SD_HAS_ITEMS&&cat&&v->large&&v->selected<cat->n){
        char selected_name[280];const struct bgl_entry*entry=&cat->item[v->selected];snprintf(selected_name,sizeof selected_name,"%s%s%s",entry->folder,entry->folder[0]?" / ":"",entry->name);caption(ui,TG_FONT_BODY,390,280,selected_name,text,1140);
        tg_ui_rect(ui,478,330,964,544,tg_ui_corner(ui,8),tile);
        if(v->large_state==1&&v->big)blit(px,480,332,v->big,BGL_PREVIEW_W,BGL_PREVIEW_H);
        else caption(ui,TG_FONT_BODY,520,565,v->large_state<0?err_label(v->large_state):wc_tr("gallery.loading_image"),muted,880);
        tg_ui_text(ui,TG_FONT_SMALL,390,946,v->applied?wc_tr("action.gallery"):v->eligible?(v->confirm?wc_tr("action.confirm"):wc_tr("action.apply")):wc_tr("action.gallery"),muted);
    }else{
        if(state==BGL_SD_HAS_ITEMS&&cat){
            size_t start=v->page*PAGE;char heading[80];
            snprintf(heading,sizeof heading,wc_tr("gallery.page"),cat->n,v->page+1,(cat->n+PAGE-1)/PAGE,cat->partial?wc_tr("gallery.partial"):"");
            tg_ui_text(ui,TG_FONT_SMALL,390,277,heading,muted);
            for(size_t j=0;j<PAGE&&start+j<cat->n;j++){
                size_t i=start+j;int x=390+(int)(j%3)*384,y=320+(int)(j/3)*278;
                tg_ui_rect(ui,x,y,364,258,tg_ui_corner(ui,18),tile);
                if(i==v->selected)tg_ui_outline(ui,x,y,364,258,tg_ui_corner(ui,18),4,accent);
                if(v->tile[j]==1&&v->thumbs)blit(px,x+12,y+12,v->thumbs+j*THPIX,BGL_THUMB_W,BGL_THUMB_H);
                else{
                    caption(ui,TG_FONT_TITLE,x+22,y+62,type_label(cat->item[i].type),muted,320);
                    const char *hint=v->tile[j]<0?err_label(v->tile[j]):wc_tr("gallery.loading");
                    caption(ui,TG_FONT_SMALL,x+22,y+122,hint,muted,320);
                }
                char item_name[280];snprintf(item_name,sizeof item_name,"%s%s%s",cat->item[i].folder,cat->item[i].folder[0]?" / ":"",cat->item[i].name);caption(ui,TG_FONT_SMALL,x+12,y+211,item_name,text,340);
            }
        }
        const char*foot=state==BGL_SD_HAS_ITEMS?wc_tr("action.open"):wc_tr("action.back");
        tg_ui_text(ui,TG_FONT_SMALL,390,946,foot,muted);
    }
    if(cat&&cat->rejected_size&&!v->large&&(state==BGL_SD_HAS_ITEMS||state==BGL_SD_EMPTY)){
        char warning[96];snprintf(warning,sizeof warning,wc_tr("gallery.bad_size"),cat->rejected_size);
        caption(ui,TG_FONT_SMALL,390,900,warning,accent,1140);
    }else if(notice)caption(ui,TG_FONT_SMALL,390,900,notice,muted,1140);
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
static int valid_job_file(struct preview_view *v,int dir,const struct bgl_catalog *cat){
    struct stat a,b;int check=bgl_reopen_selected(dir,cat,v->job_index);
    if(check<0)return 0;
    int ok=!fstat(check,&a)&&!fstat(v->job.inputfd,&b)&&bgl_stat_eq(&a,&b);
    close(check);return ok;
}
static int start_job(struct preview_view *v,int dir,const struct bgl_catalog *cat,size_t index,int large){
    if(index>=cat->n||(cat->item[index].type!=BGL_JPEG&&cat->item[index].type!=BGL_STATIC_OTHER))return -1;
    int fd=bgl_reopen_selected(dir,cat,index);
    if(fd<0)return -1;
    int convert=0;
#ifdef WC_CONVERSION_ENABLED
    if(large&&cat->item[index].type==BGL_STATIC_OTHER){
        struct bgl_runtime rt;
        if(bgl_open_runtime(&rt)==0){convert=1;bgl_runtime_close(&rt);}
    }
#endif
    if(bgl_job_start_ex(&v->job,fd,large,convert,"/proc/self/exe")<0){close(fd);return -1;}
    v->job_index=index;v->job_large=large;return 0;
}
/* Read the exact approved bytes from the still verified card, then commit
 * using a freshly gated Tinkerglass runtime. No decode in the UI process. */
static int apply_selected(const struct bgl_sd_probe *probe,int root,int dir,const struct bgl_catalog *cat,const struct preview_view *v){
    if(!v->eligible||!v->confirm||v->selected>=cat->n||(cat->item[v->selected].type!=BGL_JPEG&&(!v->converted||cat->item[v->selected].type!=BGL_STATIC_OTHER))||!verified_card(probe,root,dir,cat))return BGL_CONFLICT;
    int fd=bgl_reopen_selected(dir,cat,v->selected);if(fd<0)return BGL_CONFLICT;
    struct stat a,b;uint8_t *bytes=NULL;int rc=BGL_CONFLICT;size_t n=0;
    if(fstat(fd,&a)||!S_ISREG(a.st_mode)||a.st_size<12||a.st_size>BGL_MAX_DEMO)goto end;
    n=(size_t)a.st_size;bytes=malloc(n);if(!bytes){rc=BGL_IO_ERROR;goto end;}
    if(bgl_all_read(fd,bytes,n)||fstat(fd,&b)||!bgl_stat_eq(&a,&b)||!verified_card(probe,root,dir,cat))goto end;
    uint8_t digest[32];bgl_digest(bytes,n,digest);
    if(memcmp(digest,v->approved,32))goto end;
    const uint8_t *apply=bytes,*apply_digest=v->approved;size_t apply_n=n;
    if(v->converted){
#ifndef WC_CONVERSION_ENABLED
        goto end;
#else
        if(cat->item[v->selected].type!=BGL_STATIC_OTHER||v->converted_n>BGL_MAX_DEMO||!bgl_jpeg_safe(v->converted,v->converted_n))goto end;
        bgl_digest(v->converted,v->converted_n,digest);
        if(memcmp(digest,v->converted_hash,32))goto end;
        apply=v->converted;apply_n=v->converted_n;apply_digest=v->converted_hash;
#endif
    }else if(!bgl_jpeg_safe(bytes,n))goto end;
    int fresh=bgl_reopen_selected(dir,cat,v->selected);
    if(fresh<0)goto end;
    struct stat c;int still=!fstat(fresh,&c)&&bgl_stat_eq(&b,&c);close(fresh);if(!still)goto end;
    struct bgl_runtime rt;rc=BGL_UNSUPPORTED;
    if(!bgl_open_runtime(&rt)){
        if(verified_card(probe,root,dir,cat))rc=bgl_apply_gallery_tx(rt.cfg,rt.bg,rt.own,apply,apply_n,apply_digest);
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
    memset(cat,0,sizeof *cat);free(v->thumbs);free(v->big);v->thumbs=v->big=NULL;clear_converted(v);
    v->page=v->selected=0;v->large=v->large_state=v->eligible=v->confirm=v->applied=0;memset(v->tile,0,sizeof v->tile);
    *probe=bgl_probe_card();if(probe->state!=BGL_SD_READY)return probe->state;
    *root=bgl_open_card_root(probe->major,probe->minor,id);if(*root<0)return BGL_SD_UNAVAILABLE;
    *dir=bgl_open_gallery_dir(*root,id->st_dev,id->st_ino);
    if(*dir<0){
        if(errno!=ENOENT)return BGL_SD_UNAVAILABLE;
        return BGL_SD_FOLDER_MISSING;
    }
    if(bgl_catalog_read(*dir,cat)<0)return BGL_SD_UNAVAILABLE;
    if(!cat->n)return BGL_SD_EMPTY;
    v->thumbs=calloc(PAGE*THPIX,4);v->big=calloc(BIGPIX,4);return v->thumbs&&v->big?BGL_SD_HAS_ITEMS:BGL_SD_UNAVAILABLE;
}
int wc_gallery_main(int argc,char **argv){
    const char *by=getenv("TG_LAUNCHED_BY");
    if(!by||strcmp(by,"menu"))return 2;
    if(argc==4&&!strcmp(argv[1],"--preview-worker"))return bgl_worker_main(argv[2],argv[3]);
    if(argc!=1)return 2;
    struct bgl_sd_probe probe={0};
    enum bgl_sd_state state=BGL_SD_UNKNOWN;
    struct bgl_catalog *cat=calloc(1,sizeof *cat);
    int root=-1,dir=-1;struct stat id;
    struct preview_view v={.job={.pipefd=-1,.inputfd=-1},.job_index=SIZE_MAX};
    if(!cat)return 3;
    state=open_gallery(&probe,&root,&dir,&id,cat,&v);
    tg_ui *ui=tg_ui_open_popup_at("wallpaper-commander-gallery",340,70,PW,PH);
    if(!ui){if(dir>=0)close(dir);if(root>=0)close(root);free(v.thumbs);free(v.big);free(cat);return 4;}
    const char *notice=NULL;
    int dirty=1;
    int64_t next_card_check=bgl_now_ms()+1000;
    for(;;){
        if(dirty){draw_view(ui,state,cat,&v,notice);if(tg_ui_present(ui)<0)break;dirty=0;}
        int key=wc_hub_key(ui,v.job.pid?80:200);
        if(key==TG_UI_EXIT)break;
        if(!v.job.pid&&(state==BGL_SD_ABSENT||state==BGL_SD_UNAVAILABLE||state==BGL_SD_UNKNOWN)){
            if(key==TG_UI_BACK)break;
            int64_t now=bgl_now_ms();if(now>=next_card_check){
                enum bgl_sd_state before=state;
                state=open_gallery(&probe,&root,&dir,&id,cat,&v);next_card_check=now+1000;
                if(state!=before){dirty=1;notice=NULL;}
            }continue;
        }
        if(key==TG_UI_BACK){
            if(!v.large)break;
            bgl_job_cancel(&v.job);v.large=0;v.large_state=0;v.eligible=0;v.confirm=0;v.applied=0;clear_converted(&v);dirty=1;notice=NULL;
        }
if(state==BGL_SD_HAS_ITEMS){
            int64_t now=bgl_now_ms();
            if(now<0||now>=next_card_check){
                if(!verified_card(&probe,root,dir,cat)){
                    state=BGL_SD_UNAVAILABLE;bgl_job_cancel(&v.job);v.large=0;v.eligible=0;v.confirm=0;clear_converted(&v);
                    memset(v.tile,0,sizeof v.tile);dirty=1;
                }
                next_card_check=now+1000;
            }
        }
        if(state==BGL_SD_HAS_ITEMS&&v.large&&v.large_state==1&&v.eligible&&!v.applied&&key==TG_UI_OK){
            if(!v.confirm){v.confirm=1;notice=wc_tr("action.bench");dirty=1;}
            else{
                draw_view(ui,state,cat,&v,wc_tr("restore.working"));if(tg_ui_present(ui)<0)break;
                int rc=apply_selected(&probe,root,dir,cat,&v);notice=apply_status(rc);
                v.confirm=0;v.eligible=0;v.applied=1;clear_converted(&v);dirty=1;
            }
        }
        if(state==BGL_SD_HAS_ITEMS&&!v.large){
            size_t old=v.selected;
            if(key==TG_UI_LEFT&&v.selected>0)v.selected--;
            if(key==TG_UI_RIGHT&&v.selected+1<cat->n)v.selected++;
            if(key==TG_UI_UP&&v.selected>=3)v.selected-=3;
            if(key==TG_UI_DOWN&&v.selected+3<cat->n)v.selected+=3;
            if(v.selected!=old){dirty=1;notice=NULL;}
            if(v.page!=v.selected/PAGE){
                bgl_job_cancel(&v.job);v.page=v.selected/PAGE;memset(v.tile,0,sizeof v.tile);dirty=1;
            }
            if(key==TG_UI_OK){
                bgl_job_cancel(&v.job);v.large=1;v.large_state=0;v.eligible=0;v.confirm=0;v.applied=0;clear_converted(&v);notice=wc_tr("gallery.loading");dirty=1;
            }
        }
        if(v.job.pid){
            int result=bgl_job_poll(&v.job);
            if(result){
                int active=state==BGL_SD_HAS_ITEMS&&(!v.job.cancelled||v.job.timed_out);
                int good=active&&result==1&&verified_card(&probe,root,dir,cat)&&valid_job_file(&v,dir,cat);
                int value=result==1&&good?1:v.job.timed_out?-3:result==-4?-4:-1;
                if(active&&v.job_large&&v.large&&v.selected==v.job_index){
                    if(value==1){
                        memcpy(v.big,v.job.pixels,BIGPIX*4);
                        const uint8_t *meta=(const uint8_t*)v.job.pixels+v.job.pixel_bytes;
                        v.eligible=(meta[0]==1&&cat->item[v.selected].type==BGL_JPEG);
                        memcpy(v.approved,meta+1,32);
                        notice=v.eligible?NULL:wc_tr("gallery.preview_only");
#ifdef WC_CONVERSION_ENABLED
                        if(v.job.conversion==2&&cat->item[v.selected].type==BGL_STATIC_OTHER&&meta[0]==1){
                            const uint8_t *hdr=meta+BGL_PREVIEW_META;
                            size_t n=bgl_job_le32(hdr);
                            const uint8_t *jpeg=hdr+WC_CONVERT_HEADER;
                            uint8_t digest[32];
                            if(n>=24&&n<=BGL_MAX_DEMO&&v.job.need==v.job.pixel_bytes+BGL_PREVIEW_META+WC_CONVERT_HEADER+n&&bgl_jpeg_safe(jpeg,n)){
                                bgl_digest(jpeg,n,digest);
                                if(!memcmp(digest,hdr+4,32)){
                                    clear_converted(&v);
                                    v.converted=malloc(n);
                                    if(v.converted){memcpy(v.converted,jpeg,n);v.converted_n=n;memcpy(v.converted_hash,digest,32);v.eligible=1;notice=wc_tr("gallery.converted");}
                                }
                            }
                            if(!v.eligible){clear_converted(&v);value=-1;notice=wc_tr("gallery.convert_failed");}
                        }
#endif
                    }
                    if(value==-4)notice=wc_tr("gallery.orientation");
                    v.large_state=value;dirty=1;
                }else if(active&&!v.job_large&&!v.large&&v.job_index/PAGE==v.page){
                    size_t slot=v.job_index%PAGE;
                    if(value==1)memcpy(v.thumbs+slot*THPIX,v.job.pixels,THPIX*4);
                    v.tile[slot]=value;dirty=1;
                }
                bgl_job_reset(&v.job);
            }
        }
        if(state==BGL_SD_HAS_ITEMS&&!v.job.pid){
            if(v.large&&v.large_state==0){
                if(start_job(&v,dir,cat,v.selected,1)){v.large_state=-1;dirty=1;}
            }else if(!v.large){
                size_t first=v.page*PAGE,slot=v.selected%PAGE;
                /* First selected tile, then visible page. No decode off page. */
                for(size_t n=0;n<PAGE;n++){
                    size_t j=(slot+n)%PAGE,index=first+j;
                    if(index>=cat->n||v.tile[j])continue;
                    if(start_job(&v,dir,cat,index,0)){v.tile[j]=-1;dirty=1;}
                    break;
                }
            }
        }
    }
    bgl_job_cancel(&v.job);
    if(v.job.pid&&!v.job.reaped){int status;waitpid(v.job.pid,&status,WNOHANG);}
    bgl_job_reset(&v.job);
    tg_ui_close(ui);clear_converted(&v);free(v.thumbs);free(v.big);
    if(dir>=0)close(dir);
    if(root>=0)close(root);
    free(cat);return 0;
}



