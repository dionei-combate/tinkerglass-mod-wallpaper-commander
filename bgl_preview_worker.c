/* Static media worker: one child, bounded memory/time, no device control. */
#define _GNU_SOURCE 1
#include <dirent.h>
#include <stdio.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "wuffs-review/bgl_image_preview.c"
#include "bgl_jpeg_safe.h"
#define BGL_PREVIEW_META 43u
#define BGL_META_W 33u
#define BGL_META_H 37u
#define BGL_META_STATE 41u
#define BGL_META_DECODED 42u
enum bgl_meta_state {BGL_META_INVALID=0,BGL_META_PREVIEW_ONLY=1,BGL_META_READY=2,BGL_META_CONVERTIBLE=3,BGL_META_METADATA=4,BGL_META_SIZE=5,BGL_META_NORMALIZED=6};
#define WC_CONVERT_HEADER 36u
#ifdef WC_CONVERSION_ENABLED
#include "wc_static_conversion.h"
#endif

#define BGL_JOB_TIMEOUT_MS 4000
#define BGL_CONVERT_TIMEOUT_MS 8000
#define BGL_JOB_READ_BUDGET (512u*1024u)
#define BGL_JOB_INPUT_FD 3
#define BGL_JOB_OUTPUT_FD 4
#define BGL_JOB_RSS_KIB (64u*1024u)
struct bgl_job {
    pid_t pid;
    int pipefd, inputfd;
    unsigned w,h;
    size_t have, need, capacity;
    uint32_t *pixels;
    size_t pixel_bytes;
    int64_t deadline;
    int cancelled,timed_out,conversion,reaped,status,eof;
};
static int64_t bgl_now_ms(void) {
    struct timespec ts;
    if(clock_gettime(CLOCK_MONOTONIC,&ts))return -1;
    return (int64_t)ts.tv_sec*1000+ts.tv_nsec/1000000;
}
static int bgl_stat_eq(const struct stat *a,const struct stat *b) {
    return S_ISREG(a->st_mode)&&S_ISREG(b->st_mode)&&a->st_dev==b->st_dev&&a->st_ino==b->st_ino
        &&a->st_size==b->st_size&&a->st_mtim.tv_sec==b->st_mtim.tv_sec&&a->st_mtim.tv_nsec==b->st_mtim.tv_nsec;
}
static int bgl_close_inherited(void) {
    DIR *dir=opendir("/proc/self/fd");
    if(!dir)return -1;
    int dfd=dirfd(dir);
    struct dirent *e;
    while((e=readdir(dir))){
        char *end=NULL;long fd=strtol(e->d_name,&end,10);
        if(end&&*end==0&&fd>=5&&fd<=INT32_MAX&&fd!=dfd)close((int)fd);
    }
    closedir(dir);return 0;
}
static void bgl_meta_u32(uint8_t*p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(v>>(i*8));}
static void bgl_store_meta(uint8_t*meta,const uint8_t*digest,const struct metrics*m,int state,int decoded,int eligible){
    meta[0]=(uint8_t)eligible;memcpy(meta+1,digest,32);bgl_meta_u32(meta+BGL_META_W,m->w);bgl_meta_u32(meta+BGL_META_H,m->h);
    meta[BGL_META_STATE]=(uint8_t)state;meta[BGL_META_DECODED]=(uint8_t)decoded;
}
static int bgl_meta_dimensions_bad(const struct metrics*m,enum type kind){
#ifdef WC_CONVERSION_ENABLED
 if(kind==JPEG_STATIC)return m->w>WC_JPEG_MAX_DIM||m->h>WC_JPEG_MAX_DIM||(uint64_t)m->w*m->h>WC_JPEG_MAX_PIXELS;
#endif
 return m->w>BGL_SOURCE_MAX_DIM||m->h>BGL_SOURCE_MAX_DIM||(uint64_t)m->w*m->h>BGL_SOURCE_MAX_PIXELS;
}
static int bgl_worker_send(const uint8_t *p,size_t n){
    for(size_t off=0;off<n;){ssize_t z=write(BGL_JOB_OUTPUT_FD,p+off,n-off);if(z<0&&errno==EINTR)continue;if(z<=0)return 69;off+=(size_t)z;}return 0;
}
static int bgl_worker_reject(uint32_t *out,size_t outbytes,const uint8_t*digest,const struct metrics*m,int state){
    memset(out,0,outbytes);bgl_store_meta((uint8_t*)out+outbytes,digest,m,state,0,0);return bgl_worker_send((const uint8_t*)out,outbytes+BGL_PREVIEW_META);
}
static int bgl_worker_main(const char *mode,const char *expected_parent) {
    if(!mode||!expected_parent)return 64;
    char *end=NULL;long parent=strtol(expected_parent,&end,10);
    if(!end||*end||parent<=1||parent!=getppid())return 64;
    if(prctl(PR_SET_PDEATHSIG,SIGKILL,0,0,0)<0||parent!=getppid())return 65;
    if(bgl_close_inherited())return 65;
    /* Scudo reserves a very large virtual address range; RLIMIT_AS is not a
       usable physical-memory cap. The decoder enforces allocation sizes and
       the parent checks resident memory periodically. */
    unsigned w,h;
    int conversion=0;
#ifdef WC_CONVERSION_ENABLED
    if(!strcmp(mode,"convert")){conversion=1;w=BGL_PREVIEW_W;h=BGL_PREVIEW_H;}else
#endif
    if(!strcmp(mode,"thumb")){w=BGL_THUMB_W;h=BGL_THUMB_H;}
    else if(!strcmp(mode,"large")){w=BGL_PREVIEW_W;h=BGL_PREVIEW_H;}else return 64;
    struct rlimit cpu={conversion?4:2,conversion?5:3},core={0,0},fsize={0,0};
    if(setrlimit(RLIMIT_CPU,&cpu)||setrlimit(RLIMIT_CORE,&core)||setrlimit(RLIMIT_FSIZE,&fsize))return 66;
    struct stat before,after,outst;
    int flags=fcntl(BGL_JOB_INPUT_FD,F_GETFL);
    if(flags<0||(flags&O_ACCMODE)!=O_RDONLY||fstat(BGL_JOB_OUTPUT_FD,&outst)||!S_ISFIFO(outst.st_mode))return 67;
    if(fstat(BGL_JOB_INPUT_FD,&before)||!S_ISREG(before.st_mode)||before.st_size<12||before.st_size>INPUT_LIMIT)return 67;
    size_t n=(size_t)before.st_size,off=0,outbytes=(size_t)w*h*4;
    uint8_t sig[12];size_t head=0;
    while(head<sizeof sig){ssize_t got=read(BGL_JOB_INPUT_FD,sig+head,sizeof sig-head);if(got<0&&errno==EINTR)continue;if(got<=0)return 67;head+=(size_t)got;}
    static const uint8_t pngsig[]={137,80,78,71,13,10,26,10};
    if(!((sig[0]==255&&sig[1]==216)||!memcmp(sig,pngsig,8)||(sig[0]=='B'&&sig[1]=='M')||(!memcmp(sig,"RIFF",4)&&!memcmp(sig+8,"WEBP",4))))return 67;
    if(lseek(BGL_JOB_INPUT_FD,0,SEEK_SET)!=0)return 67;
    uint8_t *bytes=malloc(n);uint32_t *out=malloc(outbytes+BGL_PREVIEW_META);
    if(!bytes||!out){free(bytes);free(out);return 68;}
    int rc=69;
    while(off<n){
        ssize_t got=read(BGL_JOB_INPUT_FD,bytes+off,n-off);
        if(got<0&&errno==EINTR)continue;
        if(got<=0)goto done;
        off+=(size_t)got;
    }
    if(fstat(BGL_JOB_INPUT_FD,&after)||!bgl_stat_eq(&before,&after))goto done;
    struct metrics m={0};uint8_t source_hash[32];bgl_digest(bytes,n,source_hash);
    enum type kind=detect(bytes,n);if(kind==INVALID){rc=bgl_worker_reject(out,outbytes,source_hash,&m,BGL_META_INVALID);goto done;}
#ifdef WC_CONVERSION_ENABLED
    int orient=wc_metadata_orientation(bytes,n,kind);if(!orient){bgl_image_dimensions(bytes,n,&m);rc=bgl_worker_reject(out,outbytes,source_hash,&m,BGL_META_METADATA);goto done;}
    int direct=kind==JPEG_STATIC&&orient==1&&bgl_jpeg_safe(bytes,n);
    if(conversion&&!direct){
        uint32_t *frame=malloc((size_t)OW*OH*4);if(!frame){rc=68;goto done;}
        int dr=wc_decode_source(bytes,n,frame,OW,OH,&m,kind,orient);free(bytes);bytes=NULL;
        if(dr){free(frame);rc=bgl_worker_reject(out,outbytes,source_hash,&m,bgl_meta_dimensions_bad(&m,kind)?BGL_META_SIZE:BGL_META_INVALID);goto done;}
        struct metrics original=m;uint8_t *jpeg=malloc(OUTCAP);if(!jpeg){free(frame);rc=68;goto done;}
        size_t jpeg_n=0;int er=wc_encode(frame,jpeg,OUTCAP,92,&jpeg_n);if(er)er=wc_encode(frame,jpeg,OUTCAP,85,&jpeg_n);free(frame);
        if(er||!bgl_jpeg_safe(jpeg,jpeg_n)||bgl_image_preview(jpeg,jpeg_n,out,w,h,&m)||m.w!=OW||m.h!=OH){free(jpeg);rc=bgl_worker_reject(out,outbytes,source_hash,&original,BGL_META_PREVIEW_ONLY);goto done;}
        bgl_store_meta((uint8_t*)out+outbytes,source_hash,&original,BGL_META_NORMALIZED,1,1);
        uint8_t hdr[WC_CONVERT_HEADER];bgl_meta_u32(hdr,(uint32_t)jpeg_n);bgl_digest(jpeg,jpeg_n,hdr+4);
        rc=bgl_worker_send((const uint8_t*)out,outbytes+BGL_PREVIEW_META);if(!rc)rc=bgl_worker_send(hdr,sizeof hdr);if(!rc)rc=bgl_worker_send(jpeg,jpeg_n);free(jpeg);goto done;
    }
    int decode=wc_decode_source(bytes,n,out,w,h,&m,kind,orient);
#else
    (void)conversion;int decode=bgl_image_preview(bytes,n,out,w,h,&m);
#endif
    if(decode){rc=bgl_worker_reject(out,outbytes,source_hash,&m,bgl_meta_dimensions_bad(&m,kind)?BGL_META_SIZE:BGL_META_INVALID);goto done;}
    int eligible=(m.w==1920&&m.h==1080&&bgl_jpeg_safe(bytes,n));int state=eligible?BGL_META_READY:BGL_META_PREVIEW_ONLY;
#ifdef WC_CONVERSION_ENABLED
    if(!eligible)state=BGL_META_CONVERTIBLE;
#endif
    bgl_store_meta((uint8_t*)out+outbytes,source_hash,&m,state,1,eligible);rc=bgl_worker_send((const uint8_t*)out,outbytes+BGL_PREVIEW_META);
done:
    free(bytes);free(out);return rc;
}
static void bgl_job_reset(struct bgl_job *j) {
    if(j->pipefd>=0)close(j->pipefd);
    if(j->inputfd>=0)close(j->inputfd);
    free(j->pixels);
    *j=(struct bgl_job){.pipefd=-1,.inputfd=-1};
}
/* Caller transfers ownership of inputfd on success only. All child FDs are
 * explicit; child re-execs this binary with minimal environment, never UI. */
static int bgl_job_start_ex(struct bgl_job *j,int inputfd,int large,int conversion,const char *self) {
#ifndef WC_CONVERSION_ENABLED
    if(conversion)return -1;
#endif
    if(!j||j->pid||j->pixels||inputfd<0||!self)return -1;
    int64_t now=bgl_now_ms();if(now<0)return -1;
    unsigned w=large?BGL_PREVIEW_W:BGL_THUMB_W,h=large?BGL_PREVIEW_H:BGL_THUMB_H;
    size_t bytes=(size_t)w*h*4;
    size_t prefix=bytes+BGL_PREVIEW_META;
    size_t capacity=prefix+(conversion?WC_CONVERT_HEADER+4u*1024u*1024u:0);
    uint32_t *out=malloc(capacity);if(!out)return -1;
    int pp[2]={-1,-1},fi=-1,fo=-1,rc=-1;
    posix_spawn_file_actions_t a;int actions=0;pid_t pid=0;
    if(pipe2(pp,O_CLOEXEC)<0)goto done;
    fi=fcntl(inputfd,F_DUPFD_CLOEXEC,5);fo=fcntl(pp[1],F_DUPFD_CLOEXEC,5);
    if(fi<0||fo<0)goto done;
    int fl=fcntl(pp[0],F_GETFL);
    if(fl<0||fcntl(pp[0],F_SETFL,fl|O_NONBLOCK)<0)goto done;
    if(posix_spawn_file_actions_init(&a))goto done;
    actions=1;
    if(posix_spawn_file_actions_adddup2(&a,fi,BGL_JOB_INPUT_FD)||
       posix_spawn_file_actions_adddup2(&a,fo,BGL_JOB_OUTPUT_FD)||
       posix_spawn_file_actions_addclose(&a,fi)||posix_spawn_file_actions_addclose(&a,fo))goto done;
    char parent[32];snprintf(parent,sizeof parent,"%ld",(long)getpid());
    char *argv[]={(char*)self,(char*)"--preview-worker",(char*)(conversion?"convert":large?"large":"thumb"),parent,NULL};
    char *env[]={(char*)"TG_LAUNCHED_BY=menu",NULL};
    if(posix_spawn(&pid,self,&a,NULL,argv,env))goto done;
    *j=(struct bgl_job){.pid=pid,.pipefd=pp[0],.inputfd=inputfd,.w=w,.h=h,.need=prefix,.capacity=capacity,.pixel_bytes=bytes,.pixels=out,.deadline=now+(conversion?BGL_CONVERT_TIMEOUT_MS:BGL_JOB_TIMEOUT_MS),.conversion=conversion};
    pp[0]=-1;out=NULL;rc=0;
done:
    if(actions)posix_spawn_file_actions_destroy(&a);
    if(fi>=0)close(fi);
    if(fo>=0)close(fo);
    if(pp[0]>=0)close(pp[0]);
    if(pp[1]>=0)close(pp[1]);
    free(out);return rc;
}
static __attribute__((unused)) int bgl_job_start(struct bgl_job *j,int inputfd,int large,const char *self){
    return bgl_job_start_ex(j,inputfd,large,0,self);
}
static void bgl_job_cancel(struct bgl_job *j) {
    if(!j||!j->pid)return;
    if(!j->cancelled){if(!j->reaped)kill(j->pid,SIGKILL);j->cancelled=1;}
}
/* Read only this owned child process's RSS, never the card or other apps. */
static int bgl_job_rss_ok(pid_t pid){
    char path[64],line[128];snprintf(path,sizeof path,"/proc/%ld/status",(long)pid);
    FILE *f=fopen(path,"re");
    if(!f)return 0;
    int ok=0;
    while(fgets(line,sizeof line,f)){
        if(!strncmp(line,"VmRSS:",6)){unsigned long rss=0;ok=sscanf(line+6,"%lu",&rss)==1&&rss<=BGL_JOB_RSS_KIB;break;}
        if(!strncmp(line,"State:",6)&&strchr(line,'Z')){ok=1;break;}
    }
    fclose(f);return ok;
}
/* No blocking data reads on the UI thread: bounded drain, WNOHANG and timeout.
 * Returns 0 pending, 1 completed, -1 failed/cancelled. */
static uint32_t bgl_job_le32(const uint8_t*p){
    return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
static int bgl_job_poll(struct bgl_job *j) {
    if(!j||!j->pid)return -1;
    int64_t now=bgl_now_ms();
    if(!j->cancelled&&(now<0||now>=j->deadline)){j->timed_out=1;bgl_job_cancel(j);}
    if(!j->cancelled&&!j->reaped&&!bgl_job_rss_ok(j->pid)){j->timed_out=1;bgl_job_cancel(j);}
    size_t budget=BGL_JOB_READ_BUDGET;
    while(!j->cancelled&&!j->eof&&budget){
        if(j->conversion==1&&j->have==j->need){
            const uint8_t*meta=(const uint8_t*)j->pixels+j->pixel_bytes;
            if(meta[0]==1&&meta[BGL_META_STATE]==BGL_META_NORMALIZED&&meta[BGL_META_DECODED]==1){j->need+=WC_CONVERT_HEADER;j->conversion=2;}
            else j->conversion=0;
        }
        if(j->conversion==2&&j->have==j->need){
            const uint8_t*hdr=(const uint8_t*)j->pixels+j->pixel_bytes+BGL_PREVIEW_META;
            uint32_t len=bgl_job_le32(hdr);
            if(len<24||len>4u*1024u*1024u||len>j->capacity-j->need){bgl_job_cancel(j);break;}
            j->need+=len;j->conversion=3;
        }
        uint8_t extra;
        size_t remain=j->need-j->have;
        size_t ask=remain<budget?remain:budget;
        ssize_t n=read(j->pipefd,remain?(uint8_t*)j->pixels+j->have:&extra,remain?ask:1);
        if(n<0&&errno==EINTR)break;
        if(n<0&&(errno==EAGAIN||errno==EWOULDBLOCK))break;
        if(n<0){bgl_job_cancel(j);break;}
        if(!n){j->eof=1;break;}
        if(!remain){bgl_job_cancel(j);break;}
        j->have+=(size_t)n;budget-=(size_t)n;
    }
    if(!j->reaped){
        pid_t res=waitpid(j->pid,&j->status,WNOHANG);
        if(res==0||(res<0&&errno==EINTR))return 0;
        if(res<0){j->pid=0;return -1;}
        j->reaped=1;
    }
    if(j->cancelled||!WIFEXITED(j->status)){j->pid=0;return -1;}
    if(WEXITSTATUS(j->status)!=0){
        int code=WEXITSTATUS(j->status);j->pid=0;
        return code==71?-4:-1;
    }
    if(!j->eof)return 0;
    j->pid=0;
    return j->have==j->need&&j->conversion!=1&&j->conversion!=2?1:-1;
}
