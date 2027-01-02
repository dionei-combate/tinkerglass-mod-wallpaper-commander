/* SD state used by Wallpaper Commander (native probe candidate, offline only).
 * The mod must never change mount configuration or treat /mnt/media_rw/emulated as removable.
 * No directory is created, no block device opened, no file written. */
#define _GNU_SOURCE 1
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "bgl_mount_gate.c"
enum bgl_sd_state { BGL_SD_UNKNOWN, BGL_SD_ABSENT, BGL_SD_UNAVAILABLE, BGL_SD_READY,
                    BGL_SD_FOLDER_MISSING, BGL_SD_EMPTY, BGL_SD_HAS_ITEMS, BGL_SD_PRESENT_UNMOUNTED };
struct bgl_sd_probe { enum bgl_sd_state state;unsigned major,minor;const char*reason; };
static int read_attr(int base,const char *name,char *buf,size_t cap) {
    if(!buf||cap<2){errno=EINVAL;return -1;}
    int fd=openat(base,name,O_RDONLY|O_CLOEXEC);
    if(fd<0)return -1;
    size_t used=0;int rc=-1;
    for(;;){
        if(used==cap-1){errno=EOVERFLOW;break;}
        ssize_t n=read(fd,buf+used,cap-1-used);
        if(n<0&&errno==EINTR)continue;
        if(n<0)break;
        if(n==0){rc=0;break;}
        used+=(size_t)n;
    }
    int e=errno;close(fd);errno=e;
    if(rc<0||!used)return -1;
    buf[used]=0;
    while(used>0&&(buf[used-1]=='\n'||buf[used-1]=='\r'||buf[used-1]==' '))buf[--used]=0;
    if(memchr(buf,0,used)){errno=EINVAL;return -1;}
    return used>0?0:-1;
}
static int is_mmc_parent(const char *n) {
    if(strncmp(n,"mmcblk",6)||!n[6])return 0;
    for(const char *p=n+6;*p;p++)if(*p<'0'||*p>'9')return 0;
    return 1;
}
static int is_mmc_part(const char *n,const char *parent) {
    size_t l=strlen(parent);
    if(strncmp(n,parent,l)||n[l]!='p'||!n[l+1])return 0;
    for(const char *p=n+l+1;*p;p++)if(*p<'0'||*p>'9')return 0;
    return 1;
}
/* Supply a verified sysfs directory descriptor and seekable mountinfo stream.
 * Real modem/storage state belongs to this process, not a USB host. For fixture test only, these
 * arguments can designate an isolated fake sysfs tree and text; the production wrapper uses fixed paths. */
struct bgl_sd_probe bgl_probe_from(int sysfd,FILE *mounts) {
    struct bgl_sd_probe r={BGL_SD_UNKNOWN,0,0,"cannot read SD sysfs"};
    char parent[64]="",attr[160],type[32],text[64];
    int scan=openat(sysfd,".",O_RDONLY|O_DIRECTORY|O_CLOEXEC);
    if(scan<0)return r;
    DIR *d=fdopendir(scan);if(!d){close(scan);return r;}
    unsigned count=0,sd=0;int incomplete=0;struct dirent *entry;
    for(;;){
        errno=0;entry=readdir(d);
        if(!entry){if(errno)incomplete=1;break;}
        if(++count>512){incomplete=1;break;}
        if(!is_mmc_parent(entry->d_name))continue;
        if(strlen(entry->d_name)>=sizeof parent){incomplete=1;break;}
        snprintf(attr,sizeof attr,"%s/device/type",entry->d_name);
        if(read_attr(sysfd,attr,type,sizeof type)<0){incomplete=1;continue;}
        if(!strcmp(type,"SD")){++sd;snprintf(parent,sizeof parent,"%s",entry->d_name);}
    }
    closedir(d);
    if(incomplete||sd>1){r.reason=incomplete?"incomplete SD sysfs identity":"multiple SD parents";return r;}
    if(sd==0){r.state=BGL_SD_ABSENT;r.reason="no SD parent";return r;}
    r.state=BGL_SD_UNAVAILABLE;r.reason="cannot read this process mountinfo";
    if(!mounts)return r;
    scan=openat(sysfd,".",O_RDONLY|O_DIRECTORY|O_CLOEXEC);
    if(scan<0)return r;
    d=fdopendir(scan);if(!d){close(scan);return r;}
    count=0;unsigned matches=0,unproven=0;incomplete=0;const char*detail=NULL;
    for(;;) {
        errno=0;entry=readdir(d);
        if(!entry){if(errno)incomplete=1;break;}
        if(++count>512){incomplete=1;break;}
        if(!is_mmc_part(entry->d_name,parent)&&strcmp(entry->d_name,parent))continue;
        if(strlen(entry->d_name)>100){incomplete=1;break;}
        snprintf(attr,sizeof attr,"%s/dev",entry->d_name);
        unsigned a,b;
        if(read_attr(sysfd,attr,text,sizeof text)<0||!parse_device(text,&a,&b)){
            incomplete=1;continue;
        }
        if(fseek(mounts,0,SEEK_SET)<0){incomplete=1;break;}
        int gate=bgl_mount_check(mounts,a,b);if(gate==BGL_MOUNT_OK){matches++;r.major=a;r.minor=b;}else if(gate==BGL_MOUNT_UNPROVEN){unproven++;if(!detail||strcmp(bgl_mount_reason,"mount major/minor differs from SD"))detail=bgl_mount_reason;}
    }
    closedir(d);
    if(incomplete||matches!=1){if(!incomplete&&!matches&&!unproven){r.state=BGL_SD_PRESENT_UNMOUNTED;r.reason="SD identified; no safe external mount in this namespace";}else r.reason=incomplete?"incomplete SD partition identity":matches>1?"multiple matching partitions":detail?detail:"unproven removable mount";r.major=r.minor=0;return r;}
    r.state=BGL_SD_READY;r.reason="verified external SD mount";return r; /* metadata evidence only; caller must open and recheck root. */
}
struct bgl_sd_probe bgl_probe_card(void) {
    struct bgl_sd_probe r={BGL_SD_UNKNOWN,0,0,"cannot read SD sysfs"};
    int s=open("/sys/class/block",O_RDONLY|O_DIRECTORY|O_CLOEXEC);
    if(s<0)return r;
    FILE *m=fopen("/proc/self/mountinfo","re");
    r=bgl_probe_from(s,m);
    if(m)fclose(m);
    close(s);return r;
}
