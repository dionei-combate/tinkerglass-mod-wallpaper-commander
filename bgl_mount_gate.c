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
#define BGL_CARD_ROOT "/mnt/media_rw/sdcard0" /* historical canonical alias */
#define BGL_CARD_PREFIX "/mnt/media_rw/"
#define BGL_MOUNT_PATH_MAX 128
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
static int valid_card_mount_path(const char *p){
    if(strncmp(p,BGL_CARD_PREFIX,sizeof(BGL_CARD_PREFIX)-1))return 0;
    const char *name=p+sizeof(BGL_CARD_PREFIX)-1;size_t n=strlen(name);
    if(!n||n>64||!strcmp(name,"emulated")||!strcmp(name,"self")||!strcmp(name,"obb"))return 0;
    for(size_t i=0;i<n;i++){
        unsigned char c=name[i];
        if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'))return 0;
    }
    return 1;
}
static const char *bgl_mount_reason="not checked";
static int bgl_mount_find(FILE *f,unsigned expected_major,unsigned expected_minor,char path[BGL_MOUNT_PATH_MAX]){
    bgl_mount_reason="malformed mountinfo";if(path)path[0]=0;
    if(!f||!expected_major)return BGL_MOUNT_UNPROVEN;
    char line[8192],candidate[BGL_MOUNT_PATH_MAX]="";int seen=0,ok=0;unsigned lines=0;
    while(fgets(line,sizeof line,f)) {
        if(++lines>4096 || !strchr(line,'\n'))return BGL_MOUNT_UNPROVEN;
        char *save=NULL,*id=strtok_r(line," \n",&save);
        char *parent=strtok_r(NULL," \n",&save),*dev=strtok_r(NULL," \n",&save);
        char *root=strtok_r(NULL," \n",&save),*mount=strtok_r(NULL," \n",&save);
        char *opts=strtok_r(NULL," \n",&save);
        if(!id||!parent||!dev||!root||!mount||!opts)return BGL_MOUNT_UNPROVEN;
        if(!valid_card_mount_path(mount))continue;
        if(++seen!=1){bgl_mount_reason="ambiguous media_rw roots";return BGL_MOUNT_UNPROVEN;}
        char *field;
        do {field=strtok_r(NULL," \n",&save);}while(field&&strcmp(field,"-"));
        if(!field)return BGL_MOUNT_UNPROVEN;
        char *fs=strtok_r(NULL," \n",&save),*src=strtok_r(NULL," \n",&save);
        unsigned a=0,b=0;
        if(!fs||!src||!parse_device(dev,&a,&b)){bgl_mount_reason="malformed removable mount";return BGL_MOUNT_UNPROVEN;}
        if(a!=expected_major||b!=expected_minor)bgl_mount_reason="mount major/minor differs from SD";
        else if(strcmp(root,"/"))bgl_mount_reason="not whole card root";
        else if(!valid_fs(fs))bgl_mount_reason="unsupported filesystem";
        else {ok=1;bgl_mount_reason="verified card mount";snprintf(candidate,sizeof candidate,"%s",mount);}
    }
    if(ferror(f)){bgl_mount_reason="mountinfo read failed";return BGL_MOUNT_UNPROVEN;}
    if(!seen)bgl_mount_reason="no safe external mount in this namespace";
    if(seen&&ok&&path)snprintf(path,BGL_MOUNT_PATH_MAX,"%s",candidate);
    return seen?(ok?BGL_MOUNT_OK:BGL_MOUNT_UNPROVEN):BGL_MOUNT_ABSENT;
}
int bgl_mount_check(FILE *f,unsigned expected_major,unsigned expected_minor){
    return bgl_mount_find(f,expected_major,expected_minor,NULL);
}
/* Matching mount record, then open verified directory with read-only flags. Repeat record check
 * after open to reject a removal/overmount race. A live descriptor still must be checked again
 * before the caller reads, and the device identity refreshed across reconnects. */
int bgl_open_card_root(unsigned expected_major,unsigned expected_minor,struct stat *identity) {
    if(!identity){errno=EINVAL;return -1;}
    FILE *f=fopen("/proc/self/mountinfo","re");
    if(!f)return -1;
    char path[BGL_MOUNT_PATH_MAX],again[BGL_MOUNT_PATH_MAX];
    int r=bgl_mount_find(f,expected_major,expected_minor,path);fclose(f);
    if(r!=BGL_MOUNT_OK){errno=r==BGL_MOUNT_ABSENT?ENOMEDIUM:ESTALE;return -1;}
    int fd=open(path,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(fd<0)return -1;
    if(fstat(fd,identity)<0||!S_ISDIR(identity->st_mode)||
       major(identity->st_dev)!=expected_major||minor(identity->st_dev)!=expected_minor){
        close(fd);errno=ESTALE;return -1;
    }
    f=fopen("/proc/self/mountinfo","re");
    if(!f){close(fd);return -1;}
    r=bgl_mount_find(f,expected_major,expected_minor,again);fclose(f);
    if(r!=BGL_MOUNT_OK||strcmp(path,again)){close(fd);errno=ESTALE;return -1;}
    return fd;
}
