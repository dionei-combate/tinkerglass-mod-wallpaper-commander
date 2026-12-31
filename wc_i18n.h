/* Wallpaper Commander locale: exact SDK-owned directory; fail-closed read/write. */
#ifndef WC_I18N_H
#define WC_I18N_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <sys/syscall.h>
#include <errno.h>
#include "tgc.h"
#include "tg_contract.h"
#define WC_MOD_ID "wallpaper_commander"
#define WC_LANG_FILE "wc-language-v1"
#define WC_LANG_LOCK ".wc-language.lock"
static const char *const wc_codes[]={"en-US","pt-BR","es","fr"};
struct wc_phrase { const char *key; const char *v[4]; };
#include "wc_i18n_catalog.h"
struct wc_snapshot {int exists,locale;struct stat st;};
enum wc_result {WC_OK=0,WC_INVALID=-1,WC_DIR=-2,WC_LOCK=-3,WC_CONFLICT=-4,WC_WRITE=-5,WC_VERIFY=-6};
extern int wc_locale,wc_initial_valid,wc_initial_error;
extern struct wc_snapshot wc_initial;
static int wc_code_index(const char *s){for(int i=0;i<4;i++)if(!strcmp(s,wc_codes[i]))return i;return -1;}
static int wc_same(const struct stat*a,const struct stat*b){
 return a->st_dev==b->st_dev&&a->st_ino==b->st_ino&&a->st_mode==b->st_mode&&a->st_size==b->st_size&&
 a->st_nlink==b->st_nlink&&a->st_mtim.tv_sec==b->st_mtim.tv_sec&&a->st_mtim.tv_nsec==b->st_mtim.tv_nsec&&
 a->st_ctim.tv_sec==b->st_ctim.tv_sec&&a->st_ctim.tv_nsec==b->st_ctim.tv_nsec;
}
static int wc_pref_dir(void){
 const char *d=getenv("TG_DATA_DIR"),*id=getenv("TG_MOD_ID"),*by=getenv("TG_LAUNCHED_BY");
 if(!d||!id||strcmp(id,WC_MOD_ID)||!by||strcmp(by,"menu"))return -1;
 char expected[TGC_PATH_MAX],curr[TGC_PATH_MAX],canon[TGC_PATH_MAX];
 tgc_join(expected,sizeof expected,TG_PATH_DATA,WC_MOD_ID);
 tgc_join(curr,sizeof curr,TG_PATH_DATA_ROOT,"current");
 if(strcmp(d,expected)||strcmp(curr,tgc_current_dir()))return -1;
 /* Require literal canonical path, so parent directory symlinks cannot redirect writes. */
 char *resolved=realpath(expected,NULL);
 if(!resolved)return -1;
 int ok=!strcmp(resolved,expected)&&strlen(resolved)<sizeof canon;
 free(resolved);if(!ok)return -1;
 int fd=open(expected,O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);
 if(fd<0)return -1;
 struct stat a,b;if(fstat(fd,&a)||lstat(expected,&b)||!S_ISDIR(b.st_mode)||a.st_dev!=b.st_dev||a.st_ino!=b.st_ino){close(fd);return -1;}
 return fd;
}
static int wc_exact_read(int fd,char*b,size_t n){
 size_t done=0;while(done<n){ssize_t r=read(fd,b+done,n-done);if(r<0&&errno==EINTR)continue;if(r<=0)return -1;done+=(size_t)r;}return 0;
}
static int wc_read_at(int dir,struct wc_snapshot*s){
 memset(s,0,sizeof *s);int fd=openat(dir,WC_LANG_FILE,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
 if(fd<0)return errno==ENOENT?0:-1;
 struct stat after,named;char b[16]={0};int ok=0;
 if(!fstat(fd,&s->st)&&S_ISREG(s->st.st_mode)&&s->st.st_nlink==1&&s->st.st_size>=2&&s->st.st_size<(off_t)sizeof b){
  size_t n=(size_t)s->st.st_size;
  ok=!wc_exact_read(fd,b,n)&&!fstat(fd,&after)&&wc_same(&s->st,&after)&&
   !fstatat(dir,WC_LANG_FILE,&named,AT_SYMLINK_NOFOLLOW)&&wc_same(&after,&named)&&
   b[n-1]=='\n'&&!memchr(b,0,n);
  if(ok){b[n-1]=0;s->locale=wc_code_index(b);ok=s->locale>=0;}
 }
 close(fd);
 if(!ok)return -1;
 s->exists=1;return 0;
}
static int wc_read_pref(void){
 int dir=wc_pref_dir();wc_initial_valid=0;wc_initial_error=WC_DIR;
 if(dir<0)return 0;
 wc_initial_valid=!wc_read_at(dir,&wc_initial);wc_initial_error=wc_initial_valid?WC_OK:WC_INVALID;close(dir);
 return wc_initial_valid?wc_initial.locale:0;
}
static int wc_current_locale(void){if(wc_locale<0)wc_locale=wc_read_pref();return wc_locale;}
static __attribute__((unused)) const char *wc_tr(const char *key){
 int i=wc_current_locale();
 for(size_t k=0;k<sizeof wc_phrases/sizeof wc_phrases[0];k++)if(!strcmp(wc_phrases[k].key,key)){
 const char *v=wc_phrases[k].v[i];return v&&*v?v:wc_phrases[k].v[0];}
 return key;
}
static int wc_snapshot_same(const struct wc_snapshot*a,const struct wc_snapshot*b){return a->exists==b->exists&&a->locale==b->locale&&(!a->exists||wc_same(&a->st,&b->st));}
static int wc_write_all(int fd,const char*b,size_t len){
 size_t done=0;while(done<len){ssize_t n=write(fd,b+done,len-done);if(n<0&&errno==EINTR)continue;if(n<=0)return -1;done+=(size_t)n;}return 0;
}
static __attribute__((unused)) const char *wc_write_message(int rc){switch(rc){case WC_OK:return "language.saved";case WC_DIR:return "language.dir_error";case WC_INVALID:return "language.invalid_pref";case WC_LOCK:return "language.busy";case WC_CONFLICT:return "language.conflict";case WC_VERIFY:return "language.verify_error";default:return "language.error";}}
static int wc_install_new(int dir,const char *tmp){
#ifdef SYS_renameat2
 if(syscall(SYS_renameat2,dir,tmp,dir,WC_LANG_FILE,1u)==0)return 0; /* RENAME_NOREPLACE */
 if(errno!=ENOSYS&&errno!=EINVAL&&errno!=EOPNOTSUPP&&errno!=EPERM)return -1;
#endif
 /* Legacy kernel/FS fallback never overwrites the destination. */
 if(linkat(dir,tmp,dir,WC_LANG_FILE,0))return -1;
 return unlinkat(dir,tmp,0);
}
static __attribute__((unused)) int wc_write_pref(int idx){
 if(idx<0||idx>=4)return WC_INVALID;
 (void)wc_current_locale();if(!wc_initial_valid)return wc_initial_error;
 int dir=wc_pref_dir();if(dir<0)return WC_DIR;
 int lock=openat(dir,WC_LANG_LOCK,O_RDONLY|O_CREAT|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC,0600);
 if(lock<0){close(dir);return WC_LOCK;}
 struct stat lk,named;
 if(fstat(lock,&lk)||!S_ISREG(lk.st_mode)||lk.st_nlink!=1||flock(lock,LOCK_EX|LOCK_NB)||
 fstatat(dir,WC_LANG_LOCK,&named,AT_SYMLINK_NOFOLLOW)||!wc_same(&lk,&named)){close(lock);close(dir);return WC_LOCK;}
 struct wc_snapshot current,check;int rc=WC_CONFLICT;
 if(wc_read_at(dir,&current)||!wc_snapshot_same(&wc_initial,&current))goto end;
 if(current.exists&&current.locale==idx){rc=WC_OK;goto end;}
 rc=WC_WRITE;
 char tmp[64],value[16];int size=snprintf(tmp,sizeof tmp,".wc-language-%ld.tmp",(long)getpid()),n=snprintf(value,sizeof value,"%s\n",wc_codes[idx]);
 if(size<=0||size>=(int)sizeof tmp||n<=0||n>=(int)sizeof value)goto end;
 int fd=openat(dir,tmp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(fd<0)goto end;
 int ok=!wc_write_all(fd,value,(size_t)n)&&!fsync(fd);if(close(fd))ok=0;
 if(!ok){unlinkat(dir,tmp,0);goto end;}
 if(wc_read_at(dir,&check)||!wc_snapshot_same(&current,&check)){rc=WC_CONFLICT;unlinkat(dir,tmp,0);goto end;}
 if(current.exists){if(renameat(dir,tmp,dir,WC_LANG_FILE)){unlinkat(dir,tmp,0);goto end;}}
 else if(wc_install_new(dir,tmp)){unlinkat(dir,tmp,0);goto end;}
 rc=WC_VERIFY;
 if(fsync(dir)||wc_read_at(dir,&check)||!check.exists||check.locale!=idx)goto end;
 wc_initial=check;wc_initial_valid=1;wc_locale=idx;rc=0;
end:close(lock);close(dir);return rc;
}
#endif
