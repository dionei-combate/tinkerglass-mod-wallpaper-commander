/* Wallpaper Commander, offline prototype. Read-only catalog on a caller-verified local card.
 * Does not discover mounts, use ADB, decode content, write files, or apply backgrounds.
 * The caller must independently verify removable source and current mount identity.
 */
#define _GNU_SOURCE 1
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#define BGL_CATALOG_MAX 512
#define BGL_SCAN_MAX 4096
#define BGL_NAME_MAX 255
#define BGL_JPEG_LIMIT (8U*1024U*1024U)
enum bgl_type { BGL_JPEG=1, BGL_STATIC_OTHER=3 };
struct bgl_entry {
    char name[BGL_NAME_MAX+1]; char folder[16]; dev_t folder_dev; ino_t folder_ino;
    dev_t dev;
    ino_t ino;
    off_t size;
    struct timespec mtime;
    enum bgl_type type;
};
struct bgl_catalog {
    dev_t dev;
    ino_t ino;
    size_t n;
    int partial;
    size_t rejected_size;
    struct bgl_entry item[BGL_CATALOG_MAX];
};
/* A display name is an exact single component. Invalid, hidden and control-character
 * entries are ignored, including names with ASCII escape/control sequences. */
static enum bgl_type file_type(const char *n) {
    if (!n || n[0]=='.' || n[0]==0) return 0;
    size_t len=strnlen(n,BGL_NAME_MAX+1);
    if (len==0 || len>BGL_NAME_MAX) return 0;
    for (size_t i=0;i<len;i++) {
        unsigned char c=(unsigned char)n[i];
        if (c<32 || c==127 || c=='/' || c=='\\' || c==':') return 0;
    }
    const char *e=strrchr(n,'.');
    if (!e) return 0;
    if (!strcasecmp(e,".jpg") || !strcasecmp(e,".jpeg")) return BGL_JPEG;
    if (!strcasecmp(e,".png") || !strcasecmp(e,".webp") || !strcasecmp(e,".bmp")) return BGL_STATIC_OTHER;
    return 0;
}
static int valid_file(const struct stat *st,dev_t dev,enum bgl_type type) {
    if(type!=BGL_JPEG&&type!=BGL_STATIC_OTHER)return 0;
    const uint64_t limit=BGL_JPEG_LIMIT;
    return S_ISREG(st->st_mode) && st->st_dev==dev &&
           st->st_size>0 && (uint64_t)st->st_size<=limit;
}
static int entry_order(const void *a,const void *b) {
    const struct bgl_entry *x=a,*y=b;
    int c=strcmp(x->folder,y->folder);if(c)return c;
    c=strcasecmp(x->name,y->name);
    return c?c:strcmp(x->name,y->name);
}
/* Exact DJI media folder names: 00MEDIA/01MEDIA and 000–999MEDIA. */
static int bgl_dcf_folder(const char *n){
    if(!n)return 0;size_t l=strlen(n);if(l!=7&&l!=8)return 0;
    size_t digits=l-5;for(size_t i=0;i<digits;i++)if(n[i]<'0'||n[i]>'9')return 0;
    return !strcmp(n+digits,"MEDIA");
}
static int bgl_open_child(int parent,const char *name,dev_t dev){
    int fd=openat(parent,name,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);if(fd<0)return -1;
    struct stat st;if(fstat(fd,&st)||!S_ISDIR(st.st_mode)||st.st_dev!=dev){close(fd);errno=EXDEV;return -1;}return fd;
}
/* Exact catalog-relative folders only: DCIM, numeric MEDIA, or DCIM/numeric MEDIA. */
static int bgl_valid_folder(const char *n){return n&&(!strcmp(n,"DCIM")||bgl_dcf_folder(n)||(!strncmp(n,"DCIM/",5)&&bgl_dcf_folder(n+5)));}
/* A verified card may contain DJI media folders at its root, in DCIM, or both. No
 * arbitrary directory recursion, root photos, links, foreign filesystems or card writes. */
int bgl_open_gallery_dir(int rootfd,dev_t verified_dev,ino_t verified_ino){
    struct stat root;if(fstat(rootfd,&root)||!S_ISDIR(root.st_mode)||root.st_dev!=verified_dev||root.st_ino!=verified_ino){errno=ESTALE;return -1;}
    int dcim=bgl_open_child(rootfd,"DCIM",verified_dev);if(dcim>=0){close(dcim);return openat(rootfd,".",O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);}
    if(errno!=ENOENT&&errno!=ENOTDIR&&errno!=ELOOP&&errno!=EXDEV)return -1;
    int scan=openat(rootfd,".",O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);if(scan<0)return -1;
    DIR*d=fdopendir(scan);if(!d){close(scan);return -1;}unsigned count=0;int found=0,saved=ENOENT;
    for(;;){errno=0;struct dirent*e=readdir(d);if(!e){if(errno)saved=errno;break;}if(++count>BGL_SCAN_MAX){saved=EOVERFLOW;break;}
        if(!bgl_dcf_folder(e->d_name))continue;
        int child=bgl_open_child(rootfd,e->d_name,verified_dev);if(child>=0){close(child);found=1;break;}
        if(errno!=ENOENT&&errno!=ENOTDIR&&errno!=ELOOP&&errno!=EXDEV){saved=errno;break;}
    }closedir(d);if(!found){errno=saved;return -1;}return openat(rootfd,".",O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
}
static int bgl_scan_photos(int dirfd,const char *folder,struct bgl_catalog *cat,size_t *examined,int allow_children,int allow_photos){
    struct stat base;if(fstat(dirfd,&base)||!S_ISDIR(base.st_mode)||base.st_dev!=cat->dev)return -1;
    int scanfd=openat(dirfd,".",O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);if(scanfd<0)return -1;
    DIR *d=fdopendir(scanfd);if(!d){close(scanfd);return -1;}
    int rc=0;
    for(;;){
        errno=0;struct dirent *e=readdir(d);if(!e){if(errno)rc=-1;break;}
        if(++*examined>BGL_SCAN_MAX){cat->partial=1;break;}
        if(allow_children&&(bgl_dcf_folder(e->d_name)||(allow_children==2&&!strcmp(e->d_name,"DCIM")))){
            int child=bgl_open_child(dirfd,e->d_name,base.st_dev);
            if(child<0){if(errno==ENOENT||errno==ENOTDIR||errno==ELOOP||errno==EXDEV){cat->partial=1;continue;}rc=-1;break;}
            struct stat ch;if(fstat(child,&ch)||!S_ISDIR(ch.st_mode)||ch.st_dev!=base.st_dev){close(child);cat->partial=1;continue;}
            char sub[16];int sn=snprintf(sub,sizeof sub,"%s%s%s",folder?folder:"",folder?"/":"",e->d_name);
            if(sn<0||sn>=(int)sizeof sub||!bgl_valid_folder(sub)){close(child);rc=-1;break;}
            rc=bgl_scan_photos(child,sub,cat,examined,allow_children==2&&!strcmp(e->d_name,"DCIM")?1:0,1);close(child);if(rc<0||cat->n>=BGL_CATALOG_MAX||*examined>BGL_SCAN_MAX)break;
            continue;
        }
        if(!allow_photos)continue;
        enum bgl_type k=file_type(e->d_name);if(!k)continue;
        struct stat st;if(fstatat(dirfd,e->d_name,&st,AT_SYMLINK_NOFOLLOW)<0){if(errno==ENOENT){cat->partial=1;continue;}rc=-1;break;}
        if(!valid_file(&st,base.st_dev,k)){if(S_ISREG(st.st_mode)&&st.st_dev==base.st_dev)cat->rejected_size++;continue;}
        if(cat->n==BGL_CATALOG_MAX){cat->partial=1;break;}
        struct bgl_entry*v=&cat->item[cat->n++];memcpy(v->name,e->d_name,strlen(e->d_name)+1);
        if(folder&&*folder){if(!bgl_valid_folder(folder)){rc=-1;break;}snprintf(v->folder,sizeof v->folder,"%s",folder);}
        v->folder_dev=base.st_dev;v->folder_ino=base.st_ino;v->dev=st.st_dev;v->ino=st.st_ino;v->size=st.st_size;v->mtime=st.st_mtim;v->type=k;
    }
    int saved=errno;closedir(d);errno=saved;return rc;
}
static int bgl_catalog_read_mode(int dirfd,struct bgl_catalog*cat,int sd){
    struct stat base;if(!cat){errno=EINVAL;return -1;}memset(cat,0,sizeof *cat);
    if(fstat(dirfd,&base)||!S_ISDIR(base.st_mode)){errno=ENOTDIR;return -1;}
    cat->dev=base.st_dev;cat->ino=base.st_ino;size_t examined=0;
    if(bgl_scan_photos(dirfd,NULL,cat,&examined,sd?2:1,!sd)<0){memset(cat,0,sizeof *cat);return -1;}
    if(cat->n==BGL_CATALOG_MAX)cat->partial=1;
    qsort(cat->item,cat->n,sizeof cat->item[0],entry_order);return 0;
}
int bgl_catalog_read(int fd,struct bgl_catalog*cat){return bgl_catalog_read_mode(fd,cat,0);}
int bgl_catalog_read_sd(int fd,struct bgl_catalog*cat){return bgl_catalog_read_mode(fd,cat,1);}
/* After confirmation, open a single unchanged item READ ONLY; caller validates content
 * via bounded full decoder and independently revalidates mount before use. Only supported static image types are cataloged. Check metadata again after reading, before apply. */
int bgl_reopen_selected(int dirfd,const struct bgl_catalog *cat,size_t index) {
    if(!cat||index>=cat->n||index>=BGL_CATALOG_MAX){errno=EINVAL;return -1;}
    struct stat d,st;
    if(fstat(dirfd,&d)<0||!S_ISDIR(d.st_mode)||d.st_dev!=cat->dev||d.st_ino!=cat->ino){
        errno=ESTALE;return -1;
    }
    const struct bgl_entry *e=&cat->item[index];
    if(file_type(e->name)!=e->type){errno=EINVAL;return -1;}
    int sourcefd=dirfd;
    if(e->folder[0]){
        if(!bgl_valid_folder(e->folder)){errno=EINVAL;return -1;}
        if(!strncmp(e->folder,"DCIM/",5)){
            int dcim=bgl_open_child(dirfd,"DCIM",cat->dev);if(dcim<0)return -1;
            sourcefd=bgl_open_child(dcim,e->folder+5,cat->dev);int saved=errno;close(dcim);errno=saved;
        }else sourcefd=bgl_open_child(dirfd,e->folder,cat->dev);
        if(sourcefd<0)return -1;
        struct stat child;if(fstat(sourcefd,&child)||!S_ISDIR(child.st_mode)||child.st_dev!=e->folder_dev||child.st_ino!=e->folder_ino){close(sourcefd);errno=ESTALE;return -1;}
    }
    int fd=openat(sourcefd,e->name,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);if(sourcefd!=dirfd)close(sourcefd);
    if(fd<0)return -1;
    if(fstat(fd,&st)<0||!valid_file(&st,cat->dev,e->type)||
        st.st_dev!=e->dev||st.st_ino!=e->ino||st.st_size!=e->size||
        st.st_mtim.tv_sec!=e->mtime.tv_sec||st.st_mtim.tv_nsec!=e->mtime.tv_nsec) {
        close(fd);errno=ESTALE;return -1;
    }
    return fd;
}
