/* Read-only mount gate; candidate from Tinkerglass sysinfo.ts and N3 storage documentation.
 * A native caller supplies the independently verified removable partition's major:minor.
 * Do not create the path, mount any device, infer a card from its name, or use internal data.
 */
#define _GNU_SOURCE 1
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>
#define BGL_CARD_ROOT "/mnt/media_rw/sdcard0"
enum bgl_mount_result {
 BGL_MOUNT_ABSENT=0,BGL_MOUNT_OK=1,BGL_MOUNT_UNPROVEN=-1
};
/* Kernel text is expected to be decimal, not a signed or overflowing value. */
static int parse_uint_component(const char **pp,unsigned *v) {
    const char *p=*pp;
    if(*p<'0'||*p>'9')return 0;
    unsigned x=0;
    do {
        unsigned digit=(unsigned)(*p-'0');
        if(x>(UINT_MAX-digit)/10)return 0;
        x=x*10+digit;p++;
    }while(*p>='0'&&*p<='9');
    *pp=p;*v=x;return 1;
}
static int parse_device(const char *s,unsigned *a,unsigned *b) {
    if(!s||!a||!b)return 0;
    const char *p=s;unsigned x=0,y=0;
    if(!parse_uint_component(&p,&x)||*p!=':')return 0;
    p++;
    if(!parse_uint_component(&p,&y)||*p)return 0;
    *a=x;*b=y;return 1;
}
static int valid_fs(const char *s) {
    return !strcmp(s,"exfat")||!strcmp(s,"vfat")||!strcmp(s,"msdos");
}
/* Fixture-testable mountinfo parser. Fail closed if mountpoint duplicated or malformed.
 * Identical source strings alone are not evidence; major:minor and full volume root must agree. */
int bgl_mount_check(FILE *f,unsigned expected_major,unsigned expected_minor) {
    if(!f||!expected_major)return BGL_MOUNT_UNPROVEN;
    char line[8192];int seen=0,ok=0;unsigned lines=0;
    while(fgets(line,sizeof line,f)) {
        if(++lines>4096 || !strchr(line,'\n'))return BGL_MOUNT_UNPROVEN;
        char *save=NULL,*id=strtok_r(line," \n",&save);
        char *parent=strtok_r(NULL," \n",&save),*dev=strtok_r(NULL," \n",&save);
        char *root=strtok_r(NULL," \n",&save),*mount=strtok_r(NULL," \n",&save);
        char *opts=strtok_r(NULL," \n",&save);
        if(!id||!parent||!dev||!root||!mount||!opts)return BGL_MOUNT_UNPROVEN;
        if(strcmp(mount,BGL_CARD_ROOT))continue;
        if(++seen!=1)return BGL_MOUNT_UNPROVEN;
        char *field;
        do {field=strtok_r(NULL," \n",&save);}while(field&&strcmp(field,"-"));
        if(!field)return BGL_MOUNT_UNPROVEN;
        char *fs=strtok_r(NULL," \n",&save),*src=strtok_r(NULL," \n",&save);
        unsigned a=0,b=0;
        ok=fs&&src&&root&&parse_device(dev,&a,&b)&&a==expected_major&&b==expected_minor&&
            !strcmp(root,"/")&&valid_fs(fs);
    }
    if(ferror(f))return BGL_MOUNT_UNPROVEN;
    return seen?(ok?BGL_MOUNT_OK:BGL_MOUNT_UNPROVEN):BGL_MOUNT_ABSENT;
}
/* Matching mount record, then open verified directory with read-only flags. Repeat record check
 * after open to reject a removal/overmount race. A live descriptor still must be checked again
 * before the caller reads, and the device identity refreshed across reconnects. */
int bgl_open_card_root(unsigned expected_major,unsigned expected_minor,struct stat *identity) {
    if(!identity){errno=EINVAL;return -1;}
    FILE *f=fopen("/proc/self/mountinfo","re");
    if(!f)return -1;
    int r=bgl_mount_check(f,expected_major,expected_minor);fclose(f);
    if(r!=BGL_MOUNT_OK){errno=r==BGL_MOUNT_ABSENT?ENOMEDIUM:ESTALE;return -1;}
    int fd=open(BGL_CARD_ROOT,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(fd<0)return -1;
    if(fstat(fd,identity)<0||!S_ISDIR(identity->st_mode)||
       major(identity->st_dev)!=expected_major||minor(identity->st_dev)!=expected_minor){
        close(fd);errno=ESTALE;return -1;
    }
    f=fopen("/proc/self/mountinfo","re");
    if(!f){close(fd);return -1;}
    r=bgl_mount_check(f,expected_major,expected_minor);fclose(f);
    if(r!=BGL_MOUNT_OK){close(fd);errno=ESTALE;return -1;}
    return fd;
}
