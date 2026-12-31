/* Wallpaper Commander: bounded, no-overwrite transaction for Background 4.8.0.
 * First native test only a pinned demo JPEG; no hooks, firmware writes, or
 * deletion of existing personal wallpaper. Uses the original config lock.
 * Caller must verify exact core, schema, manual entry and user confirmation. */
#define _GNU_SOURCE 1
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#include "tgc.h"
#define BGL_SLOT "background_disconnect.jpg"
#define BGL_OWN "bgl-demo-owned.jpg"
#define BGL_PRIOR "bgl-previous-picture.txt"
#define BGL_CFG "background.conf"
#define BGL_MAX_CFG 8192
#define BGL_MAX_DEMO (4u*1024u*1024u)
enum bgl_apply_result {BGL_APPLIED=0,BGL_BUSY=-1,BGL_CUSTOM_EXISTS=-2,BGL_UNSUPPORTED=-3,BGL_IO_ERROR=-4,BGL_CONFLICT=-5,BGL_UNCERTAIN=-6};
struct bgl_cfg_snapshot {char raw[BGL_MAX_CFG];size_t len;int exists;struct stat st;char picture[96];int stored;};
static int bgl_all_write(int fd,const void *data,size_t len){
    const uint8_t *p=data;
    while(len){
        ssize_t n=write(fd,p,len);
        if(n<0&&errno==EINTR)continue;
        if(n<=0)return -1;
        p+=n;len-=(size_t)n;
    }
    return 0;
}
static int bgl_all_read(int fd,void *data,size_t len){
    uint8_t *p=data;
    while(len){
        ssize_t n=read(fd,p,len);
        if(n<0&&errno==EINTR)continue;
        if(n<=0)return -1;
        p+=n;len-=(size_t)n;
    }
    return 0;
}
static int bgl_same_inode(const struct stat *a,const struct stat *b){
    return S_ISREG(a->st_mode)&&S_ISREG(b->st_mode)&&a->st_dev==b->st_dev&&a->st_ino==b->st_ino;
}
static int bgl_same_revision(const struct stat *a,const struct stat *b){
    return bgl_same_inode(a,b)&&a->st_size==b->st_size&&a->st_mtim.tv_sec==b->st_mtim.tv_sec&&a->st_mtim.tv_nsec==b->st_mtim.tv_nsec;
}
static int bgl_picture_allowed(const char *v){
    static const char *opts[]={"tinkerglass","Aurora","Stars","Contours","My picture","DJI picture"};
    for(size_t i=0;i<sizeof opts/sizeof opts[0];i++)if(!strcmp(v,opts[i]))return 1;
    return 0;
}
static int bgl_snapshot_cfg(int cfg,struct bgl_cfg_snapshot *s){
    memset(s,0,sizeof *s);
    int fd=openat(cfg,BGL_CFG,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0&&errno!=ENOENT)return -1;
    if(fd>=0){
        s->exists=1;struct stat after;
        if(fstat(fd,&s->st)||!S_ISREG(s->st.st_mode)||s->st.st_size<0||s->st.st_size>=BGL_MAX_CFG){close(fd);return -1;}
        s->len=(size_t)s->st.st_size;
        int ok=!bgl_all_read(fd,s->raw,s->len)&&!fstat(fd,&after)&&bgl_same_revision(&s->st,&after);
        close(fd);if(!ok||memchr(s->raw,0,s->len))return -1;
    }
    s->raw[s->len]=0;
    strcpy(s->picture,"tinkerglass");
    int legacy_disabled=0;
    for(const char *p=s->raw;*p;){
        const char *nl=strchr(p,'\n');size_t n=nl?(size_t)(nl-p):strlen(p);
        if(n>=8&&!memcmp(p,"picture=",8)){
            if(s->stored++||n-8>=sizeof s->picture)return -1;
            memcpy(s->picture,p+8,n-8);s->picture[n-8]=0;
            if(!bgl_picture_allowed(s->picture))return -1;
        }
        if(n==9&&!memcmp(p,"enabled=0",9))legacy_disabled=1;
        p=nl?nl+1:p+n;
    }
    if(!s->stored&&legacy_disabled)strcpy(s->picture,"DJI picture");
    return 0;
}
static int bgl_file_equals(int dir,const char *name,const uint8_t *data,size_t len,struct stat *id){
    int fd=openat(dir,name,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return -1;
    struct stat a,b;
    if(fstat(fd,&a)||!S_ISREG(a.st_mode)||a.st_size<0||(uint64_t)a.st_size!=len){close(fd);return -1;}
    uint8_t block[8192];size_t pos=0;
    while(pos<len){
        size_t n=len-pos<sizeof block?len-pos:sizeof block;
        if(bgl_all_read(fd,block,n)||memcmp(block,data+pos,n)){close(fd);return -1;}
        pos+=n;
    }
    int ok=!fstat(fd,&b)&&bgl_same_revision(&a,&b);close(fd);
    if(!ok)return -1;
    if(id)*id=a;
    return 0;
}
static int bgl_new_file(int dir,const char *name,const void *data,size_t len){
    int fd=openat(dir,name,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
    if(fd<0)return -1;
    struct stat id,now;
    int have=!fstat(fd,&id);
    int ok=have&&!bgl_all_write(fd,data,len)&&!fchmod(fd,0644)&&!fsync(fd);
    if(close(fd))ok=0;
    if(!ok&&have&&!fstatat(dir,name,&now,AT_SYMLINK_NOFOLLOW)&&bgl_same_inode(&id,&now))unlinkat(dir,name,0);
    if(!ok)return -1;
    return fsync(dir);
}
/* Compare the exact old config identity under the official lock, then change
 * a single setting atomically. Nothing else is rewritten except adding the
 * missing newline if needed. No truncate of the installed config. */
static int bgl_cas_picture(int dir,const struct bgl_cfg_snapshot *s,const char *next){
    if(!bgl_picture_allowed(next))return BGL_UNSUPPORTED;
    struct stat cur;
    int found=fstatat(dir,BGL_CFG,&cur,AT_SYMLINK_NOFOLLOW)==0;
    if((found!=s->exists)||(found&&!bgl_same_revision(&cur,&s->st))||(!found&&errno!=ENOENT))return BGL_CONFLICT;
    char buf[BGL_MAX_CFG+128];size_t pos=0;
    int replaced=0;
    for(const char *p=s->raw;*p;){
        const char *nl=strchr(p,'\n');size_t len=nl?(size_t)(nl-p)+1:strlen(p);
        if(len>=8&&!memcmp(p,"picture=",8)){
            int n=snprintf(buf+pos,sizeof buf-pos,"picture=%s\n",next);
            if(n<0||(size_t)n>=sizeof buf-pos)return BGL_IO_ERROR;
            pos+=(size_t)n;replaced=1;
        }else{
            if(len>=sizeof buf-pos)return BGL_IO_ERROR;
            memcpy(buf+pos,p,len);pos+=len;
        }
        p+=len;
    }
    if(!replaced){
        if(pos&&buf[pos-1]!='\n')buf[pos++]='\n';
        int n=snprintf(buf+pos,sizeof buf-pos,"picture=%s\n",next);
        if(n<0||(size_t)n>=sizeof buf-pos)return BGL_IO_ERROR;
        pos+=(size_t)n;
    }
    if(pos>=BGL_MAX_CFG)return BGL_IO_ERROR;
    char tmp[80];snprintf(tmp,sizeof tmp,".bgl-config-%ld.tmp",(long)getpid());
    if(bgl_new_file(dir,tmp,buf,pos))return BGL_IO_ERROR;
    found=fstatat(dir,BGL_CFG,&cur,AT_SYMLINK_NOFOLLOW)==0;
    if((found!=s->exists)||(found&&!bgl_same_revision(&cur,&s->st))||(!found&&errno!=ENOENT)){
        unlinkat(dir,tmp,0);return BGL_CONFLICT;
    }
    if(found){
        if(renameat(dir,tmp,dir,BGL_CFG)){unlinkat(dir,tmp,0);return BGL_IO_ERROR;}
    }else{
        if(linkat(dir,tmp,dir,BGL_CFG,0)){unlinkat(dir,tmp,0);return BGL_CONFLICT;}
        unlinkat(dir,tmp,0);
    }
    if(fsync(dir))return BGL_UNCERTAIN;
    struct bgl_cfg_snapshot check;
    return !bgl_snapshot_cfg(dir,&check)&&check.stored==1&&!strcmp(check.picture,next)?BGL_APPLIED:BGL_UNCERTAIN;
}
static int bgl_lock_cfg(int cfg){
    int fd=openat(cfg,".lock",O_RDONLY|O_CREAT|O_NOFOLLOW|O_CLOEXEC,0644);
    if(fd<0)return -1;
    struct stat st;
    if(fstat(fd,&st)||!S_ISREG(st.st_mode)||flock(fd,LOCK_EX|LOCK_NB)){close(fd);return -1;}
    return fd;
}
/* The JPEG must already have been fully decoded and verified by caller.
 * Never replace the existing slot, even if its bytes happen to match.
 * A stable hardlink to our private copy proves ownership across reboot. */
static __attribute__((unused)) int bgl_apply_demo_tx(int cfg,int bg,int own,const uint8_t *jpeg,size_t len){
    if(!jpeg||len<12||len>BGL_MAX_DEMO||jpeg[0]!=0xff||jpeg[1]!=0xd8||jpeg[len-2]!=0xff||jpeg[len-1]!=0xd9)return BGL_UNSUPPORTED;
    int lock=bgl_lock_cfg(cfg);if(lock<0)return BGL_BUSY;
    int rc=BGL_IO_ERROR,linked=0;struct bgl_cfg_snapshot before;
    struct stat owned,slot;
    if(bgl_snapshot_cfg(cfg,&before))goto end;
    int has_slot=fstatat(bg,BGL_SLOT,&slot,AT_SYMLINK_NOFOLLOW)==0;
    if(!has_slot&&errno!=ENOENT)goto end;
    int owned_ok=bgl_file_equals(own,BGL_OWN,jpeg,len,&owned)==0;
    if(has_slot&&(!owned_ok||!bgl_same_inode(&owned,&slot))){rc=BGL_CUSTOM_EXISTS;goto end;}
    if(has_slot&&!before.stored){rc=BGL_CONFLICT;goto end;}
    /* Publishing a slot while an unset/legacy My picture is active could
       immediately display it; make the user's restore action explicit first. */
    if(!has_slot&&!strcmp(before.picture,"My picture")){rc=BGL_CONFLICT;goto end;}
    if(!owned_ok){
        if(bgl_new_file(own,BGL_OWN,jpeg,len)||bgl_file_equals(own,BGL_OWN,jpeg,len,&owned))goto end;
    }
    if(!has_slot){
        /* Keep the prior choice in our own folder; no existing backup overwritten. */
        const char *prior=before.picture;
        struct stat old;
        if(fstatat(own,BGL_PRIOR,&old,AT_SYMLINK_NOFOLLOW)){
            if(errno!=ENOENT||bgl_new_file(own,BGL_PRIOR,prior,strlen(prior)))goto end;
        }else if(bgl_file_equals(own,BGL_PRIOR,(const uint8_t*)prior,strlen(prior),NULL)){
            rc=BGL_CONFLICT;goto end;
        }
        if(linkat(own,BGL_OWN,bg,BGL_SLOT,0)){rc=errno==EEXIST?BGL_CUSTOM_EXISTS:BGL_IO_ERROR;goto end;}
        linked=1;
        if(fsync(bg))goto rollback;
    }
    if(bgl_file_equals(bg,BGL_SLOT,jpeg,len,&slot)||!bgl_same_inode(&owned,&slot)){rc=BGL_CONFLICT;goto rollback;}
    rc=bgl_cas_picture(cfg,&before,"My picture");
    if(rc==BGL_APPLIED){
        // A non-cooperating writer may replace the data slot independently.
        // Detect it and restore the choice, never overwrite that writer's file.
        if(bgl_file_equals(bg,BGL_SLOT,jpeg,len,&slot)||!bgl_same_inode(&owned,&slot)){
            struct bgl_cfg_snapshot now;
            const char *previous=!strcmp(before.picture,"My picture")?"DJI picture":before.picture;
            if(!bgl_snapshot_cfg(cfg,&now)&&!strcmp(now.picture,"My picture")&&bgl_cas_picture(cfg,&now,previous)==BGL_APPLIED)rc=BGL_CONFLICT;
            else rc=BGL_UNCERTAIN;
        }
        goto end;
    }
    if(rc==BGL_UNCERTAIN)goto end;
rollback:
    /* Undo only the link created in this transaction, only if the config
       has NOT selected My picture. Never touch a pre-existing slot. */
    if(linked){
        struct bgl_cfg_snapshot now;
        if(!bgl_snapshot_cfg(cfg,&now)&&strcmp(now.picture,"My picture")&&
           !fstatat(bg,BGL_SLOT,&slot,AT_SYMLINK_NOFOLLOW)&&bgl_same_inode(&slot,&owned)){
            if(unlinkat(bg,BGL_SLOT,0)||fsync(bg))rc=BGL_UNCERTAIN;
        }else rc=BGL_UNCERTAIN;
    }
end:
    close(lock);return rc;
}
/* Restore the DJI original through the same setting as Background 4.8.0.
 * Do not delete any custom files, ours or otherwise. */
static __attribute__((unused)) int bgl_restore_dji_tx(int cfg){
    int lock=bgl_lock_cfg(cfg);if(lock<0)return BGL_BUSY;
    struct bgl_cfg_snapshot before;int rc=BGL_IO_ERROR;
    if(!bgl_snapshot_cfg(cfg,&before))rc=bgl_cas_picture(cfg,&before,"DJI picture");
    close(lock);return rc;
}

