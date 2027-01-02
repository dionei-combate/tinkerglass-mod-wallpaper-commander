#define _GNU_SOURCE 1
#include "wc_hub.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
int wc_program_main(int argc,char**argv);
static int called,ret;
int wc_gallery_main(int argc,char**argv){called=argc==4?6:1;assert((argc==1)||(argc==4&&!strcmp(argv[1],"--preview-worker")));return ret;}
int wc_action_main(int argc,char**argv){assert(argc==2);called=!strcmp(argv[1],"--restore-dji")?2:!strcmp(argv[1],"--about")?5:0;assert(called);return ret;}
int wc_awake_main(int argc,char**argv){(void)argv;assert(argc==1);called=3;return ret;}
int wc_language_main(int argc,char**argv){(void)argv;assert(argc==1);called=4;return ret;}
int main(void){char *args[]={"wallpaper_commander",NULL,"thumb","123",NULL};const char*flags[]={"--gallery","--restore-dji","--awake","--language","--about"};assert(!setenv("TG_LAUNCHED_BY","request",1));for(int i=0;i<5;i++){args[1]=(char*)flags[i];called=0;assert(wc_program_main(2,args)==2&&called==0);}assert(!setenv("TG_LAUNCHED_BY","menu",1));for(int i=0;i<5;i++){args[1]=(char*)flags[i];called=0;ret=0;assert(wc_program_main(2,args)==0&&called==i+1);called=0;assert(wc_program_main(3,args)==2&&called==0);}args[1]="--gallery";ret=WC_APPLIED_EXIT;assert(!wc_program_main(2,args));args[1]="--restore-dji";assert(!wc_program_main(2,args));args[1]="--preview-worker";ret=0;called=0;assert(!wc_program_main(4,args)&&called==6);args[1]="--unknown";called=0;assert(wc_program_main(2,args)==2&&called==0);puts("PASS native route dispatch for five action entries, origin gate (request rejected), worker and successful exit code");return 0;}
