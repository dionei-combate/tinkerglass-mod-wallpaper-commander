/* Wallpaper Commander: optional QoL 0.3.0 integration. No idle-manager hooks,
 * startup jobs, register writes, power calls, or unrelated QoL settings. */
#ifndef BGL_AWAKE_H
#define BGL_AWAKE_H
#include "bgl_static_transaction.c"
#include "tg_contract.h"
#include "wc_runtime_1500.h"
#define BGL_QOL_CFG "qol.conf"
#define BGL_AWAKE_KEY "stay_awake="
static int awake_schema_ok(void){
    tgc_cfg_field f;
    return tgc_cfg_field_get("qol","stay_awake",&f)==1&&!strcmp(f.type,"bool")&&f.live&&!strcmp(f.def,"0");
}
static int awake_gate(void){
    char expected[TGC_PATH_MAX],cfg[TGC_PATH_MAX];
    int dir=wc_open_verified_index("qol",BGL_QOL_VERSION,expected);
    if(dir<0)return -1;
    if(!awake_schema_ok()||!wc_current_matches(dir)){close(dir);return -1;}
    tgc_path(cfg,sizeof cfg,TG_PATH_CONFIG);
    int fd=wc_open_owned_dir(cfg);
    if(fd>=0&&!wc_current_matches(dir)){close(fd);fd=-1;}
    close(dir);return fd;
}
struct awake_snapshot {char raw[BGL_MAX_CFG];size_t len;int exists,state,stored;struct stat st;};
static int awake_snapshot(int cfg,struct awake_snapshot *s){
    memset(s,0,sizeof *s);
    int fd=openat(cfg,BGL_QOL_CFG,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return errno==ENOENT?0:-1;
    s->exists=1;struct stat after;
    if(fstat(fd,&s->st)||!S_ISREG(s->st.st_mode)||s->st.st_size<0||s->st.st_size>=BGL_MAX_CFG){close(fd);return -1;}
    s->len=(size_t)s->st.st_size;
    int ok=!bgl_all_read(fd,s->raw,s->len)&&!fstat(fd,&after)&&bgl_same_revision(&s->st,&after);
    close(fd);if(!ok||memchr(s->raw,0,s->len))return -1;
    s->raw[s->len]=0;
    for(const char *p=s->raw;*p;){
        const char *nl=strchr(p,'\n');size_t n=nl?(size_t)(nl-p):strlen(p);
        const size_t k=sizeof(BGL_AWAKE_KEY)-1;
        if(n>=k&&!memcmp(p,BGL_AWAKE_KEY,k)){
            if(s->stored++||n!=k+1||(p[k]!='0'&&p[k]!='1'))return -1;
            s->state=p[k]=='1';
        }
        p=nl?nl+1:p+n;
    }
    return 0;
}
static int awake_same(int cfg,const struct awake_snapshot *s){
    struct stat cur;int f=fstatat(cfg,BGL_QOL_CFG,&cur,AT_SYMLINK_NOFOLLOW)==0;
    return (f&&s->exists&&bgl_same_revision(&cur,&s->st))||(!f&&!s->exists&&errno==ENOENT);
}
/* Only the single exact QoL key, under its official config lock. Never alter
 * the FCC setting, warning filters, other flags, or any user file. */
static int awake_set(int cfg,int expected,int want){
    if((expected!=0&&expected!=1)||(want!=0&&want!=1)||want==expected)return BGL_UNSUPPORTED;
    int lock=bgl_lock_cfg(cfg);if(lock<0)return BGL_BUSY;
    struct awake_snapshot s;int rc=BGL_IO_ERROR;
    if(awake_snapshot(cfg,&s))goto end;
    if(s.state!=expected){rc=BGL_CONFLICT;goto end;}
    char out[BGL_MAX_CFG];size_t pos=0;int changed=0;
    for(const char *p=s.raw;*p;){
        const char *nl=strchr(p,'\n');size_t n=nl?(size_t)(nl-p)+1:strlen(p);
        size_t k=sizeof(BGL_AWAKE_KEY)-1;
        if(n>=k&&!memcmp(p,BGL_AWAKE_KEY,k)){
            if(pos+n>=sizeof out)goto end;
            memcpy(out+pos,p,n);out[pos+k]=(char)('0'+want);pos+=n;changed=1;
        }else{if(pos+n>=sizeof out)goto end;memcpy(out+pos,p,n);pos+=n;}
        p+=n;
    }
    if(!changed){
        if(pos&&out[pos-1]!='\n'){if(pos+1>=sizeof out)goto end;out[pos++]='\n';}
        int n=snprintf(out+pos,sizeof out-pos,BGL_AWAKE_KEY "%d\n",want);
        if(n<0||(size_t)n>=sizeof out-pos)goto end;pos+=(size_t)n;
    }
    if(!awake_same(cfg,&s)){rc=BGL_CONFLICT;goto end;}
    char tmp[80];snprintf(tmp,sizeof tmp,".bgl-awake-%ld.tmp",(long)getpid());
    if(bgl_new_file(cfg,tmp,out,pos))goto end;
    if(!awake_same(cfg,&s)){unlinkat(cfg,tmp,0);rc=BGL_CONFLICT;goto end;}
    if(s.exists){if(renameat(cfg,tmp,cfg,BGL_QOL_CFG)){unlinkat(cfg,tmp,0);goto end;}}
    else{if(linkat(cfg,tmp,cfg,BGL_QOL_CFG,0)){unlinkat(cfg,tmp,0);rc=BGL_CONFLICT;goto end;}if(unlinkat(cfg,tmp,0)){rc=BGL_UNCERTAIN;goto end;}}
    if(fsync(cfg)){rc=BGL_UNCERTAIN;goto end;}
    struct awake_snapshot check;
    rc=!awake_snapshot(cfg,&check)&&check.state==want&&check.stored==1?BGL_APPLIED:BGL_UNCERTAIN;
end:
    close(lock);return rc;
}
#endif
