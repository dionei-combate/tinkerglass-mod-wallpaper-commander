#define _GNU_SOURCE 1
#include "bgl_sd_probe.c"
#include "bgl_catalog_posix.c"
#include <assert.h>
static unsigned checks;
#define C(x) do{++checks;if(!(x)){fprintf(stderr,"FAIL %d: %s (%s)\n",__LINE__,#x,strerror(errno));return 1;}}while(0)
static int put(int d,const char *n,const char *data){int f=openat(d,n,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);if(f<0)return -1;int rc=write(f,data,strlen(data))==(ssize_t)strlen(data)?0:-1;close(f);return rc;}
static size_t find(struct bgl_catalog*c,const char *folder,const char*name){for(size_t i=0;i<c->n;i++)if(!strcmp(c->item[i].folder,folder)&&!strcmp(c->item[i].name,name))return i;return SIZE_MAX;}
static FILE* mount_fixture(const char *s){FILE*f=tmpfile();if(f){fputs(s,f);rewind(f);}return f;}
int main(int argc,char**argv){if(argc!=2)return 2;int r=open(argv[1],O_RDONLY|O_DIRECTORY|O_CLOEXEC);C(r>=0);struct stat id;C(!fstat(r,&id));
 struct bgl_catalog*c=calloc(1,sizeof *c);C(c);C(bgl_open_gallery_dir(r,id.st_dev,id.st_ino)<0&&errno==ENOENT);C(!mkdirat(r,"00MEDIA",0700));int d=bgl_open_gallery_dir(r,id.st_dev,id.st_ino);C(d>=0);C(!bgl_catalog_read_sd(d,c)&&c->n==0);
 C(!put(r,"root.jpg","not a DJI media folder"));C(!put(r,"00MEDIA/duplicate.jpg","first"));C(!mkdirat(r,"01MEDIA",0700));C(!put(r,"01MEDIA/duplicate.jpg","second"));C(!mkdirat(r,"DCIM",0700));C(!mkdirat(r,"DCIM/100MEDIA",0700));C(!mkdirat(r,"DCIM/999MEDIA",0700));C(!mkdirat(r,"DCIM/02MEDIA",0700));C(!mkdirat(r,"100MEDIA",0700));C(!put(r,"DCIM/100MEDIA/third.jpg","third"));C(!put(r,"DCIM/999MEDIA/fourth.png","fourth"));C(!put(r,"DCIM/02MEDIA/fifth.webp","fifth"));C(!put(r,"DCIM/direct.jpg","sixth"));C(!put(r,"100MEDIA/seventh.bmp","seventh"));
 C(!mkdirat(r,"0000MEDIA",0700));C(!put(r,"0000MEDIA/excluded.jpg","exclude"));C(!mkdirat(r,"ABMEDIA",0700));C(!put(r,"ABMEDIA/excluded.jpg","exclude"));C(!mkdirat(r,"DCIM/private",0700));C(!put(r,"DCIM/private/excluded.jpg","exclude"));C(!mkdirat(r,"00MEDIA/01MEDIA",0700));C(!put(r,"00MEDIA/01MEDIA/excluded.jpg","exclude"));C(!symlinkat("00MEDIA",r,"03MEDIA"));C(!symlinkat("../00MEDIA",r,"DCIM/04MEDIA"));C(!symlinkat("duplicate.jpg",r,"00MEDIA/excluded.jpg"));
 C(!bgl_catalog_read_sd(d,c)&&c->n==7);C(find(c,"00MEDIA","duplicate.jpg")!=SIZE_MAX&&find(c,"01MEDIA","duplicate.jpg")!=SIZE_MAX);C(find(c,"DCIM/100MEDIA","third.jpg")!=SIZE_MAX&&find(c,"DCIM/999MEDIA","fourth.png")!=SIZE_MAX&&find(c,"DCIM/02MEDIA","fifth.webp")!=SIZE_MAX&&find(c,"DCIM","direct.jpg")!=SIZE_MAX&&find(c,"100MEDIA","seventh.bmp")!=SIZE_MAX);
 for(size_t i=0;i<c->n;i++){int f=bgl_reopen_selected(d,c,i);C(f>=0);C((fcntl(f,F_GETFL)&O_ACCMODE)==O_RDONLY);close(f);C(strcmp(c->item[i].name,"excluded.jpg")&&strcmp(c->item[i].name,"root.jpg"));}
 size_t k=find(c,"DCIM/100MEDIA","third.jpg");C(k!=SIZE_MAX);C(!renameat(r,"DCIM",r,"oldDCIM"));C(!symlinkat("oldDCIM",r,"DCIM"));C(bgl_reopen_selected(d,c,k)<0);C(!unlinkat(r,"DCIM",0));C(!mkdirat(r,"DCIM",0700));C(!mkdirat(r,"DCIM/100MEDIA",0700));C(!put(r,"DCIM/100MEDIA/third.jpg","third"));C(bgl_reopen_selected(d,c,k)<0);C(bgl_open_gallery_dir(r,id.st_dev,id.st_ino+1)<0);C(!bgl_dcf_folder("xMEDIA")&&!bgl_dcf_folder("9MEDIA")&&!bgl_dcf_folder("0000MEDIA")&&!bgl_dcf_folder("99media")&&bgl_dcf_folder("00MEDIA")&&bgl_dcf_folder("01MEDIA")&&bgl_dcf_folder("100MEDIA"));
 C(!mkdirat(r,"sys",0700));C(!mkdirat(r,"sys/mmcblk1",0700));C(!mkdirat(r,"sys/mmcblk1/device",0700));C(!put(r,"sys/mmcblk1/device/type","SD\n"));C(!put(r,"sys/mmcblk1/dev","179:0\n"));C(!mkdirat(r,"sys/mmcblk1p1",0700));C(!put(r,"sys/mmcblk1p1/dev","179:1\n"));int sys=openat(r,"sys",O_RDONLY|O_DIRECTORY);C(sys>=0);
 FILE*f=mount_fixture("10 5 179:1 / /other rw - exfat /dev/mmcblk1p1 rw\n");C(f);C(bgl_probe_from(sys,f).state==BGL_SD_PRESENT_UNMOUNTED);fclose(f);
 f=mount_fixture("10 5 179:1 / /mnt/media_rw/sdcard0 rw - exfat /dev/mmcblk1p1 rw\n");C(f);struct bgl_sd_probe p=bgl_probe_from(sys,f);C(p.state==BGL_SD_READY&&p.major==179&&p.minor==1);fclose(f);
 f=mount_fixture("10 5 179:2 / /mnt/media_rw/sdcard0 rw - exfat /dev/mmcblk2p1 rw\n");C(f);C(bgl_probe_from(sys,f).state==BGL_SD_UNAVAILABLE);fclose(f);
 f=mount_fixture("10 5 179:1 / /mnt/media_rw/sdcard0 rw - exfat /dev/mmcblk1p1 rw\n11 5 179:1 / /mnt/media_rw/sdcard0 rw - exfat /dev/mmcblk1p1 rw\n");C(f);C(bgl_probe_from(sys,f).state==BGL_SD_UNAVAILABLE);fclose(f);
 const struct {const char *rows;enum bgl_sd_state want;} alias[]={
 {"10 5 179:1 / /mnt/media_rw/ABCD-1234 rw - exfat /dev/mmcblk1p1 rw\n",BGL_SD_READY},
 {"10 5 179:1 / /mnt/media_rw/sdcard1 rw - vfat /dev/mmcblk1p1 rw\n",BGL_SD_READY},
 {"10 5 179:1 / /mnt/media_rw/external_SD rw - msdos /dev/mmcblk1p1 rw\n11 5 179:7 / /mnt/media_rw/emulated rw - ext4 /dev/mmcblk0p27 rw\n",BGL_SD_READY},
 {"10 5 179:1 / /mnt/media_rw/emulated rw - exfat /dev/mmcblk1p1 rw\n",BGL_SD_PRESENT_UNMOUNTED},
 {"10 5 179:1 / /mnt/media_rw/self rw - exfat /dev/mmcblk1p1 rw\n",BGL_SD_PRESENT_UNMOUNTED},
 {"10 5 179:1 / /mnt/media_rw/ABCD-1234/private rw - exfat /dev/mmcblk1p1 rw\n",BGL_SD_PRESENT_UNMOUNTED},
 {"10 5 179:1 / /mnt/media_rw/../sdcard0 rw - exfat /dev/mmcblk1p1 rw\n",BGL_SD_PRESENT_UNMOUNTED},
 {"10 5 179:1 / /storage/ABCD-1234 rw - exfat /dev/mmcblk1p1 rw\n",BGL_SD_PRESENT_UNMOUNTED},
 {"10 5 179:1 /DCIM /mnt/media_rw/ABCD-1234 rw - exfat /dev/mmcblk1p1 rw\n",BGL_SD_UNAVAILABLE},
 {"10 5 179:1 / /mnt/media_rw/ABCD-1234 rw - fuse /dev/mmcblk1p1 rw\n",BGL_SD_UNAVAILABLE},
 {"10 5 179:7 / /mnt/media_rw/ABCD-1234 rw - exfat /dev/mmcblk0p27 rw\n",BGL_SD_UNAVAILABLE},
 {"10 5 179:1 / /mnt/media_rw/ABCD-1234 rw - exfat /dev/mmcblk1p1 rw\n11 5 179:1 / /mnt/media_rw/sdcard0 rw - exfat /dev/mmcblk1p1 rw\n",BGL_SD_UNAVAILABLE}
 };
 for(unsigned i=0;i<sizeof alias/sizeof alias[0];i++){f=mount_fixture(alias[i].rows);C(f);p=bgl_probe_from(sys,f);C(p.state==alias[i].want);if(p.state==BGL_SD_READY){C(p.major==179&&p.minor==1);}fclose(f);}
 char path[BGL_MOUNT_PATH_MAX];f=mount_fixture(alias[0].rows);C(f);C(bgl_mount_find(f,179,1,path)==BGL_MOUNT_OK&&!strcmp(path,"/mnt/media_rw/ABCD-1234"));fclose(f);
 close(sys);close(d);close(r);free(c);printf("PASS %u checks: exact DJI root/DCIM folders, duplicate names, symlink/identity/no writes, empty/late mount and invalid mount.\n",checks);return 0;}
