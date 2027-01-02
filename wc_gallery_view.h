/* Own-data favourites and deterministic gallery view. No write to source media.
 * A favourite identifies the original image bytes by SHA-256 + byte count, so
 * a rename or reinsertion is harmless and identical copies share the mark.
 * Unknown candidates are matched by size only until a bounded preview worker
 * verifies the digest. The UI never treats that hint as a confirmed favourite. */
#ifndef WC_GALLERY_VIEW_H
#define WC_GALLERY_VIEW_H
#include "wc_i18n.h"
#include "tg_ui.h"
#include <stdint.h>
#include <limits.h>
#include <sys/file.h>
#include <inttypes.h>
#define WC_FAV_FILE "wc-favorites-v1"
#define WC_FAV_LOCK ".wc-favorites.lock"
#define WC_FAV_MAX BGL_CATALOG_MAX
#define WC_FAV_RECORD 36u
#define WC_FAV_LIMIT (8u+WC_FAV_RECORD*WC_FAV_MAX)
struct wc_fav_record{uint32_t bytes;uint8_t digest[32];};
struct wc_favourites{size_t n;struct wc_fav_record item[WC_FAV_MAX];};
struct wc_fav_snapshot{int exists;struct stat st;};
static uint32_t wc_fav_u32(const uint8_t*p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static void wc_fav_put32(uint8_t*p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(v>>(i*8));}
static int wc_fav_record_order(const void*a,const void*b){const struct wc_fav_record*x=a,*y=b;return x->bytes==y->bytes?memcmp(x->digest,y->digest,32):x->bytes<y->bytes?-1:1;}
static int wc_fav_valid_digest(const uint8_t*d){unsigned any=0;for(unsigned i=0;i<32;i++)any|=d[i];return any!=0;}
static int wc_fav_parse(const uint8_t*b,size_t len,struct wc_favourites*out){
    memset(out,0,sizeof *out);
    if(!b||len<8||len>WC_FAV_LIMIT||memcmp(b,"WCF1",4))return -1;
    uint32_t n=wc_fav_u32(b+4);if(n>WC_FAV_MAX||len!=8u+n*WC_FAV_RECORD)return -1;
    for(unsigned i=0;i<n;i++){
        const uint8_t*p=b+8u+i*WC_FAV_RECORD;struct wc_fav_record*r=&out->item[i];
        r->bytes=wc_fav_u32(p);memcpy(r->digest,p+4,32);
        if(r->bytes<12||r->bytes>BGL_JPEG_LIMIT||!wc_fav_valid_digest(r->digest)||
           (i&&wc_fav_record_order(&out->item[i-1],r)>=0)){memset(out,0,sizeof *out);return -1;}
    }
    out->n=n;return 0;
}
static size_t wc_fav_serialize(const struct wc_favourites*d,uint8_t*b){
    memcpy(b,"WCF1",4);wc_fav_put32(b+4,(uint32_t)d->n);
    for(size_t i=0;i<d->n;i++){uint8_t*p=b+8u+i*WC_FAV_RECORD;wc_fav_put32(p,d->item[i].bytes);memcpy(p+4,d->item[i].digest,32);}
    return 8u+d->n*WC_FAV_RECORD;
}
static int wc_fav_find(const struct wc_favourites*d,off_t bytes,const uint8_t*digest){
    if(bytes<12||bytes>BGL_JPEG_LIMIT||!digest)return -1;
    for(size_t i=0;i<d->n;i++)if(d->item[i].bytes==(uint32_t)bytes&&!memcmp(d->item[i].digest,digest,32))return (int)i;
    return -1;
}
static int wc_fav_hint(const struct wc_favourites*d,off_t bytes){
    if(bytes<12||bytes>BGL_JPEG_LIMIT)return 0;for(size_t i=0;i<d->n;i++)if(d->item[i].bytes==(uint32_t)bytes)return 1;return 0;
}
static int wc_fav_read_dir(int dir,struct wc_favourites*d,struct wc_fav_snapshot*ss){
    memset(d,0,sizeof *d);memset(ss,0,sizeof *ss);
    int fd=openat(dir,WC_FAV_FILE,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return errno==ENOENT?0:-1;
    struct stat after,named;uint8_t b[WC_FAV_LIMIT];int ok=0;
    if(!fstat(fd,&ss->st)&&S_ISREG(ss->st.st_mode)&&ss->st.st_nlink==1&&ss->st.st_size>=8&&ss->st.st_size<=(off_t)sizeof b){
        size_t n=(size_t)ss->st.st_size;
        ok=!wc_exact_read(fd,(char*)b,n)&&!fstat(fd,&after)&&wc_same(&ss->st,&after)&&
           !fstatat(dir,WC_FAV_FILE,&named,AT_SYMLINK_NOFOLLOW)&&wc_same(&after,&named)&&!wc_fav_parse(b,n,d);
    }
    close(fd);if(!ok){memset(d,0,sizeof *d);return -1;}ss->exists=1;return 0;
}
static int wc_fav_revision(int dir,const struct wc_fav_snapshot*s){
    struct stat st;int r=fstatat(dir,WC_FAV_FILE,&st,AT_SYMLINK_NOFOLLOW);
    return s->exists?r==0&&wc_same(&s->st,&st):r<0&&errno==ENOENT;
}
static int wc_fav_load(struct wc_favourites*d){
    memset(d,0,sizeof *d);int dir=wc_pref_dir();if(dir<0)return WC_DIR;
    struct wc_fav_snapshot s;int rc=wc_fav_read_dir(dir,d,&s)?WC_INVALID:WC_OK;close(dir);return rc;
}
/* Own mod data only. Idempotent desired state, under a separate private lock.
 * An invalid existing database is preserved, never silently overwritten. */
static int wc_fav_set(off_t bytes,const uint8_t*digest,int want,struct wc_favourites*out){
    if(bytes<12||bytes>BGL_JPEG_LIMIT||!digest||!wc_fav_valid_digest(digest)||(want!=0&&want!=1))return WC_INVALID;
    int dir=wc_pref_dir();if(dir<0)return WC_DIR;
    int lock=openat(dir,WC_FAV_LOCK,O_RDONLY|O_CREAT|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC,0600);
    if(lock<0){close(dir);return WC_LOCK;}
    struct stat lk,named;int rc=WC_LOCK;
    if(fstat(lock,&lk)||!S_ISREG(lk.st_mode)||lk.st_nlink!=1||flock(lock,LOCK_EX|LOCK_NB)||
       fstatat(dir,WC_FAV_LOCK,&named,AT_SYMLINK_NOFOLLOW)||!wc_same(&lk,&named))goto done;
    struct wc_favourites current;struct wc_fav_snapshot ss,after;rc=WC_INVALID;
    if(wc_fav_read_dir(dir,&current,&ss))goto done;
    int at=wc_fav_find(&current,bytes,digest);
    if((at>=0)==want){*out=current;rc=WC_OK;goto done;}
    if(want){if(current.n==WC_FAV_MAX){rc=WC_WRITE;goto done;}struct wc_fav_record*r=&current.item[current.n++];r->bytes=(uint32_t)bytes;memcpy(r->digest,digest,32);}
    else{memmove(&current.item[at],&current.item[at+1],(current.n-(size_t)at-1)*sizeof current.item[0]);current.n--;}
    qsort(current.item,current.n,sizeof current.item[0],wc_fav_record_order);
    uint8_t b[WC_FAV_LIMIT];size_t n=wc_fav_serialize(&current,b);char tmp[64];
    int z=snprintf(tmp,sizeof tmp,".wc-favorites-%ld.tmp",(long)getpid());rc=WC_WRITE;if(z<=0||z>=(int)sizeof tmp)goto done;
    int fd=openat(dir,tmp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(fd<0)goto done;
    int ok=!wc_write_all(fd,(const char*)b,n)&&!fsync(fd);if(close(fd))ok=0;
    if(!ok){unlinkat(dir,tmp,0);goto done;}
    if(!wc_fav_revision(dir,&ss)){unlinkat(dir,tmp,0);rc=WC_CONFLICT;goto done;}
    if(ss.exists){if(renameat(dir,tmp,dir,WC_FAV_FILE)){unlinkat(dir,tmp,0);goto done;}}
    else{if(linkat(dir,tmp,dir,WC_FAV_FILE,0)){unlinkat(dir,tmp,0);rc=WC_CONFLICT;goto done;}if(unlinkat(dir,tmp,0)){rc=WC_VERIFY;goto done;}}
    rc=WC_VERIFY;
    struct wc_favourites check;if(fsync(dir)||wc_fav_read_dir(dir,&check,&after)||!after.exists||check.n!=current.n||
       memcmp(check.item,current.item,current.n*sizeof current.item[0]))goto done;
    *out=check;rc=WC_OK;
 done:close(lock);close(dir);return rc;
}
/* View position is always distinct from backing catalog index. Digest state is
 * keyed to original catalog index; sorting/filtering cannot misidentify a job. */
enum wc_sort {WC_SORT_NAME=0,WC_SORT_DATE=1};
struct wc_gallery_view{
    size_t n,index[BGL_CATALOG_MAX];
    int8_t match[BGL_CATALOG_MAX]; /* -1 non-favourite, 0 candidate, 1 confirmed */
    uint8_t known[BGL_CATALOG_MAX],digest[BGL_CATALOG_MAX][32];
};
static int wc_view_compare(const struct bgl_entry*x,const struct bgl_entry*y,int sort){
    if(sort==WC_SORT_DATE){if(x->mtime.tv_sec!=y->mtime.tv_sec)return x->mtime.tv_sec>y->mtime.tv_sec?-1:1;if(x->mtime.tv_nsec!=y->mtime.tv_nsec)return x->mtime.tv_nsec>y->mtime.tv_nsec?-1:1;}
    int c=strcasecmp(x->name,y->name);if(c)return c;c=strcmp(x->name,y->name);if(c)return c;return strcmp(x->folder,y->folder);
}
static void wc_view_refresh(struct wc_gallery_view*v,const struct bgl_catalog*cat,const struct wc_favourites*d,int ready){
    for(size_t i=0;i<cat->n;i++)v->match[i]=!ready?-1:v->known[i]?(wc_fav_find(d,cat->item[i].size,v->digest[i])>=0?1:-1):wc_fav_hint(d,cat->item[i].size)?0:-1;
}
static void wc_view_build(struct wc_gallery_view*v,const struct bgl_catalog*cat,int sort,int only){
    v->n=0;
    for(size_t i=0;i<cat->n;i++){
        if(only&&v->match[i]<0)continue;
        size_t j=v->n++;while(j&&wc_view_compare(&cat->item[i],&cat->item[v->index[j-1]],sort)<0){v->index[j]=v->index[j-1];j--;}
        v->index[j]=i;
    }
}
static size_t wc_view_find(const struct wc_gallery_view*v,size_t id){for(size_t i=0;i<v->n;i++)if(v->index[i]==id)return i;return 0;}
static size_t wc_view_id(const struct wc_gallery_view*v,size_t pos){return pos<v->n?v->index[pos]:SIZE_MAX;}
static void wc_view_digest(struct wc_gallery_view*v,const struct bgl_catalog*cat,const struct wc_favourites*d,int ready,size_t id,const uint8_t*digest){
    if(id>=cat->n)return;v->known[id]=1;if(digest)memcpy(v->digest[id],digest,32);else memset(v->digest[id],0,32);
    v->match[id]=ready&&digest&&wc_fav_find(d,cat->item[id].size,digest)>=0?1:-1;
}
static int bgl_open_collection(int selected){
    static const char *parts[]={"mods",WC_MOD_ID,"assets","wallpapers"};
    struct stat root,st;if(fstat(selected,&root)||!S_ISDIR(root.st_mode))return -1;
    int fd=dup(selected);if(fd<0)return -1;
    for(size_t i=0;i<sizeof parts/sizeof parts[0];i++){
        int next=openat(fd,parts[i],O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);int saved=errno;close(fd);fd=next;
        if(fd<0){errno=saved;return -1;}
        if(fstat(fd,&st)||!S_ISDIR(st.st_mode)||st.st_dev!=root.st_dev){close(fd);errno=EXDEV;return -1;}
    }return fd;
}
/* Joystick navigation: UP from the first row opens the options even with no
 * photos; all other movement is bounded to visible indices. */
enum wc_nav {WC_NAV_IDLE=0,WC_NAV_MOVED=1,WC_NAV_OPTIONS=2,WC_NAV_PREVIEW=3};
static enum wc_nav wc_view_key(const struct wc_gallery_view*v,size_t*position,int key){
    size_t old=*position;
    if(key==TG_UI_UP&&old<3)return WC_NAV_OPTIONS;
    if(!v->n)return WC_NAV_IDLE;
    if(old>=v->n){*position=0;return WC_NAV_MOVED;}
    if(key==TG_UI_LEFT&&old>0)--*position;
    if(key==TG_UI_RIGHT&&old+1<v->n)++*position;
    if(key==TG_UI_UP&&old>=3)*position-=3;
    if(key==TG_UI_DOWN&&old+3<v->n)*position+=3;
    if(key==TG_UI_OK)return WC_NAV_PREVIEW;
    return *position==old?WC_NAV_IDLE:WC_NAV_MOVED;
}
static int wc_options_key(int current,int key){return key==TG_UI_UP?(current+2)%3:key==TG_UI_DOWN?(current+1)%3:current;}
#endif
