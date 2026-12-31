/* Host/unit-testable gallery transaction. Never modifies SD. Each owned
 * image has a permanent private hardlink; at most eight gallery copies.
 * An interrupted/contended exchange leaves all content reachable and blocks
 * further exchanges until manually reviewed. Restore DJI remains available. */
#include <dirent.h>
#include <sys/syscall.h>
#include "bgl_jpeg_safe.h"
#define BGL_GALLERY_PREFIX "bgl-gallery-"
#define BGL_GALLERY_STAGE ".bgl-gallery-swap"
#define BGL_GALLERY_MAX 8
#define BGL_GALLERY_PATH 88
#ifdef BGL_TX_TEST
static int bgl_test_exchange_fail;
static int bgl_test_exchange_count;
static int bgl_test_config_fail;
#endif
static int bgl_exchange(int a,const char *x,int b,const char *y){
#ifdef BGL_TX_TEST
    ++bgl_test_exchange_count;
    if(bgl_test_exchange_fail){errno=ENOSYS;return -1;}
#endif
#ifdef SYS_renameat2
    return (int)syscall(SYS_renameat2,a,x,b,y,2u); /* RENAME_EXCHANGE */
#else
    (void)a;(void)x;(void)b;(void)y;errno=ENOSYS;return -1;
#endif
}
static int bgl_gallery_name(const char *name){
    const size_t pfx=sizeof BGL_GALLERY_PREFIX-1;
    if(strlen(name)!=pfx+64+4||memcmp(name,BGL_GALLERY_PREFIX,pfx)||strcmp(name+pfx+64,".jpg"))return 0;
    for(size_t i=pfx;i<pfx+64;i++)if(!((name[i]>='0'&&name[i]<='9')||(name[i]>='a'&&name[i]<='f')))return 0;
    return 1;
}
static void bgl_gallery_key(const uint8_t sha[32],char out[BGL_GALLERY_PATH]){
    size_t n=sizeof BGL_GALLERY_PREFIX-1;memcpy(out,BGL_GALLERY_PREFIX,n);
    for(size_t i=0;i<32;i++)snprintf(out+n+i*2,3,"%02x",sha[i]);
    memcpy(out+n+64,".jpg",5);
}
static int bgl_gallery_scan(int own,const struct stat *needle,int *count){
    *count=0;int found=0;struct stat m;
    if(needle&&!fstatat(own,BGL_OWN,&m,AT_SYMLINK_NOFOLLOW)&&bgl_same_inode(&m,needle))found=1;
    int fd=openat(own,".",O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(fd<0)return -1;
    DIR*d=fdopendir(fd);if(!d){close(fd);return -1;}
    struct dirent *e;unsigned scanned=0;errno=0;
    while((e=readdir(d))!=NULL){
        if(++scanned>256){closedir(d);return -1;}
        if(!bgl_gallery_name(e->d_name))continue;
        if(++*count>BGL_GALLERY_MAX||fstatat(own,e->d_name,&m,AT_SYMLINK_NOFOLLOW)||!S_ISREG(m.st_mode)||m.st_size<12||m.st_size>BGL_MAX_DEMO){closedir(d);return -1;}
        if(needle&&bgl_same_inode(&m,needle))found=1;
        errno=0;
    }
    int ok=errno==0;closedir(d);return ok?found:-1;
}
static int bgl_identity(int dir,const char *name,const struct stat *wanted){
    struct stat s;return !fstatat(dir,name,&s,AT_SYMLINK_NOFOLLOW)&&bgl_same_inode(&s,wanted);
}
/* Caller has re-read the SD file with original mount, catalog identity and
 * the digest of the exact successfully decoded worker bytes. Check digest
 * again here so validation cannot accidentally become disconnected. */
static int bgl_apply_gallery_tx(int cfg,int bg,int own,const uint8_t *jpeg,size_t len,const uint8_t approved[32]){
    uint8_t sha[32];if(!approved||!bgl_jpeg_safe(jpeg,len))return BGL_UNSUPPORTED;
    bgl_digest(jpeg,len,sha);if(memcmp(sha,approved,32))return BGL_CONFLICT;
    int lock=bgl_lock_cfg(cfg);if(lock<0)return BGL_BUSY;
    int rc=BGL_IO_ERROR,changed=0,staged=0;struct bgl_cfg_snapshot before;
    struct stat old,newid,temp,cur,cfgdir,bgdir,owndir;
    char key[BGL_GALLERY_PATH];bgl_gallery_key(sha,key);
    if(fstat(cfg,&cfgdir)||fstat(bg,&bgdir)||fstat(own,&owndir)||bgdir.st_dev!=owndir.st_dev||
       (bgdir.st_ino==owndir.st_ino)||(cfgdir.st_dev==bgdir.st_dev&&cfgdir.st_ino==bgdir.st_ino)||
       (cfgdir.st_dev==owndir.st_dev&&cfgdir.st_ino==owndir.st_ino))goto end;
    if(bgl_snapshot_cfg(cfg,&before))goto end;
    if(!fstatat(own,BGL_GALLERY_STAGE,&temp,AT_SYMLINK_NOFOLLOW)||errno!=ENOENT){rc=BGL_UNCERTAIN;goto end;}
    int has=fstatat(bg,BGL_SLOT,&old,AT_SYMLINK_NOFOLLOW)==0;
    if(!has&&errno!=ENOENT)goto end;
    if(!has&&!strcmp(before.picture,"My picture")){rc=BGL_CONFLICT;goto end;}
    int count=0,owned=bgl_gallery_scan(own,has?&old:NULL,&count);
    if(owned<0)goto end;
    if(has&&!owned){rc=BGL_CUSTOM_EXISTS;goto end;}
    if(has&&!before.stored){rc=BGL_CONFLICT;goto end;}
    if(!has){
        if(fstatat(own,BGL_PRIOR,&temp,AT_SYMLINK_NOFOLLOW)){
            if(errno!=ENOENT||bgl_new_file(own,BGL_PRIOR,before.picture,strlen(before.picture)))goto end;
        }else if(!S_ISREG(temp.st_mode)){rc=BGL_CONFLICT;goto end;}
    }
    int exists=fstatat(own,key,&temp,AT_SYMLINK_NOFOLLOW)==0;
    if(!exists&&errno!=ENOENT)goto end;
    if(!exists){if(count>=BGL_GALLERY_MAX){rc=BGL_UNSUPPORTED;goto end;}if(bgl_new_file(own,key,jpeg,len))goto end;}
    if(bgl_file_equals(own,key,jpeg,len,&newid))goto end;
    if(has&&(bgl_same_inode(&old,&newid)||!bgl_file_equals(bg,BGL_SLOT,jpeg,len,NULL))){
        if(!bgl_identity(bg,BGL_SLOT,&old)){rc=BGL_CONFLICT;goto end;}
        rc=bgl_cas_picture(cfg,&before,"My picture");goto end;
    }
    if(has){
        if(linkat(own,key,own,BGL_GALLERY_STAGE,0))goto end;
        staged=1;
        if(fsync(own)||!bgl_identity(bg,BGL_SLOT,&old)||!bgl_identity(own,BGL_GALLERY_STAGE,&newid)){rc=BGL_CONFLICT;goto cleanup;}
        if(bgl_exchange(own,BGL_GALLERY_STAGE,bg,BGL_SLOT)){rc=errno==ENOSYS||errno==EINVAL||errno==EOPNOTSUPP||errno==EXDEV?BGL_UNSUPPORTED:BGL_IO_ERROR;goto cleanup;}
        changed=1;
        if(!bgl_identity(own,BGL_GALLERY_STAGE,&old)||!bgl_identity(bg,BGL_SLOT,&newid)){
            /* A non-cooperating writer displaced an unexpected object. Do
             * not destroy it. Exchange back only while identities observed
             * immediately after exchange remain present. */
            if(!fstatat(own,BGL_GALLERY_STAGE,&cur,AT_SYMLINK_NOFOLLOW)&&bgl_identity(bg,BGL_SLOT,&newid)&&
               bgl_identity(own,BGL_GALLERY_STAGE,&cur)&&!bgl_exchange(own,BGL_GALLERY_STAGE,bg,BGL_SLOT)&&
               bgl_identity(bg,BGL_SLOT,&cur)&&bgl_identity(own,BGL_GALLERY_STAGE,&newid)){
                changed=0;rc=BGL_CONFLICT;goto cleanup;
            }
            rc=BGL_UNCERTAIN;goto end;
        }
    }else{
        if(linkat(own,key,bg,BGL_SLOT,0)){rc=errno==EEXIST?BGL_CUSTOM_EXISTS:BGL_IO_ERROR;goto end;}
        changed=1;
    }
    if(fsync(own)||fsync(bg)||bgl_file_equals(bg,BGL_SLOT,jpeg,len,&cur)||!bgl_same_inode(&cur,&newid)){rc=BGL_CONFLICT;goto rollback;}
    #ifdef BGL_TX_TEST
    if(bgl_test_config_fail)rc=BGL_IO_ERROR;else
#endif
    rc=bgl_cas_picture(cfg,&before,"My picture");
    if(rc==BGL_UNCERTAIN)goto end;
    if(rc!=BGL_APPLIED)goto rollback;
    if(!bgl_identity(bg,BGL_SLOT,&newid)){rc=BGL_UNCERTAIN;goto end;}
    /* Old stage is still backed by a permanent private owner entry. */
    if(staged){
        int copies=0;if(!bgl_identity(own,BGL_GALLERY_STAGE,&old)||bgl_gallery_scan(own,&old,&copies)!=1){rc=BGL_UNCERTAIN;goto end;}
        if(unlinkat(own,BGL_GALLERY_STAGE,0)||fsync(own)){rc=BGL_UNCERTAIN;goto end;}
    }
    goto end;
rollback:
    if(changed){
        if(!bgl_identity(bg,BGL_SLOT,&newid)){rc=BGL_UNCERTAIN;goto end;}
        if(has){
            if(!bgl_identity(own,BGL_GALLERY_STAGE,&old)||bgl_exchange(own,BGL_GALLERY_STAGE,bg,BGL_SLOT)||
               !bgl_identity(bg,BGL_SLOT,&old)||!bgl_identity(own,BGL_GALLERY_STAGE,&newid)){rc=BGL_UNCERTAIN;goto end;}
        }else if(unlinkat(bg,BGL_SLOT,0)){rc=BGL_UNCERTAIN;goto end;}
        changed=0;
        if(fsync(bg)||fsync(own)){rc=BGL_UNCERTAIN;goto end;}
    }
cleanup:
    if(staged){
        if(changed||!bgl_identity(own,BGL_GALLERY_STAGE,&newid)||unlinkat(own,BGL_GALLERY_STAGE,0)||fsync(own))rc=BGL_UNCERTAIN;
    }
end:
    close(lock);return rc;
}

