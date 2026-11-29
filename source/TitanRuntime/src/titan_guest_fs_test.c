#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include "titan_guest_fs.h"
#include "titan_platform_imports.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

typedef int (TITAN_GUEST_ABI *GuestOpen)(const char *, int, ...);
typedef ssize_t (TITAN_GUEST_ABI *GuestRead)(int, void *, size_t);
typedef ssize_t (TITAN_GUEST_ABI *GuestWrite)(int, const void *, size_t);
typedef int (TITAN_GUEST_ABI *GuestClose)(int);
typedef off_t (TITAN_GUEST_ABI *GuestSeek)(int, off_t, int);
typedef int (TITAN_GUEST_ABI *GuestAccess)(const char *, int);
typedef ssize_t (TITAN_GUEST_ABI *GuestPread)(int, void *, size_t, off_t);
typedef ssize_t (TITAN_GUEST_ABI *GuestPwrite)(int, const void *, size_t, off_t);
typedef int (TITAN_GUEST_ABI *GuestDup)(int);
typedef int (TITAN_GUEST_ABI *GuestDup2)(int, int);
typedef int (TITAN_GUEST_ABI *GuestFdOp)(int);
typedef int (TITAN_GUEST_ABI *GuestFchmod)(int, mode_t);
typedef int (TITAN_GUEST_ABI *GuestStat)(const char *, TitanAndroidStat32 *);
typedef int (TITAN_GUEST_ABI *GuestFstat)(int, TitanAndroidStat32 *);

int main(void) {
    char root[]="/tmp/titan-fs-root-XXXXXX";
    char outside[]="/tmp/titan-fs-out-XXXXXX";
    if(!mkdtemp(root)||!mkdtemp(outside)) return 1;
    char path[512], outside_file[512], linkpath[512], final_link[512];
    snprintf(path,sizeof(path),"%s/data",root);
    if(mkdir(path,0700)!=0) return 2;
    snprintf(outside_file,sizeof(outside_file),"%s/secret",outside);
    int raw=open(outside_file,O_CREAT|O_WRONLY,0600);
    if(raw<0||write(raw,"secret",6)!=6) return 3;
    close(raw);
    snprintf(final_link,sizeof(final_link),"%s/final-escape",root);
    if(symlink(outside_file,final_link)!=0) return 19;
    snprintf(linkpath,sizeof(linkpath),"%s/escape",root);
    if(symlink(outside,linkpath)!=0) return 4;
    if(titan_guest_fs_init(root)!=0) return 5;

    size_t n=0; DynLibFunction *symbols=titan_platform_base_symbols(&n);
    if(n < 18) return 6;
    GuestOpen op=NULL; GuestRead rd=NULL; GuestWrite wr=NULL;
    GuestClose cl=NULL; GuestSeek sk=NULL; GuestAccess ac=NULL;
    GuestPread pr=NULL; GuestPwrite pw=NULL; GuestDup du=NULL; GuestDup2 du2=NULL; GuestFdOp fdsync=NULL; GuestFchmod fchmod_guest=NULL; GuestStat stat_guest=NULL; GuestFstat fstat_guest=NULL;
    for(size_t i=0;i<n;i++){
        if(!strcmp(symbols[i].symbol,"open")) op=(GuestOpen)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"read")) rd=(GuestRead)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"write")) wr=(GuestWrite)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"close")) cl=(GuestClose)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"lseek")) sk=(GuestSeek)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"access")) ac=(GuestAccess)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"pread64")) pr=(GuestPread)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"pwrite64")) pw=(GuestPwrite)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"dup")) du=(GuestDup)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"dup2")) du2=(GuestDup2)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"fdatasync")) fdsync=(GuestFdOp)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"fchmod")) fchmod_guest=(GuestFchmod)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"stat")) stat_guest=(GuestStat)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"fstat")) fstat_guest=(GuestFstat)symbols[i].func;
    }
    if(!op||!rd||!wr||!cl||!sk||!ac||!pr||!pw||!du||!du2||!fdsync||!fchmod_guest||!stat_guest||!fstat_guest) return 7;
    int fd=op("/data/save.bin",O_CREAT|O_RDWR|O_TRUNC,(mode_t)0600);
    if(fd<3||titan_guest_fs_virtual_fd_count()!=1) return 8;
    if(fchmod_guest(fd,0600)!=0) return 32;
    TitanAndroidStat32 guest_st;
    memset(&guest_st,0xA5,sizeof(guest_st));
    if(fstat_guest(fd,&guest_st)!=0 || guest_st.st_size!=0 || (guest_st.st_mode & 0777)!=0600) return 35;
    if(stat_guest("/data/save.bin",&guest_st)!=0 || guest_st.st_size!=0 || (guest_st.st_mode & 0777)!=0600) return 36;
    if(guest_st.st_ino==0 || guest_st.st_dev==0) return 37;
    errno=0;
    if(stat_guest("../secret",&guest_st)==0 || errno!=EACCES) return 38;
    errno=0;
    if(stat_guest("/final-escape",&guest_st)==0 || errno!=ELOOP) return 39;
    errno=0;
    if(fstat_guest(-1,&guest_st)==0 || errno!=EBADF) return 40;
    errno=0;
    if(fstat_guest(fd,NULL)==0 || errno!=EFAULT) return 41;
    if(fdsync(fd)!=0) return 33;
    errno=0;
    if(fchmod_guest(-1,0600)==0 || errno!=EBADF) return 34;
    ssize_t wrote=wr(fd,"hello",5);
    if(wrote!=5){fprintf(stderr,"guest write=%ld errno=%d\\n",(long)wrote,errno);return 9;}
    off_t pos=sk(fd,0,SEEK_SET);
    if(pos!=0){fprintf(stderr,"guest lseek=%lld errno=%d\\n",(long long)pos,errno);return 9;}
    char buf[8]={0};
    if(rd(fd,buf,5)!=5||strcmp(buf,"hello")!=0) return 10;
    if(pw(fd,"X",1,1)!=1) return 22;
    memset(buf,0,sizeof(buf));
    if(pr(fd,buf,5,0)!=5||strcmp(buf,"hXllo")!=0) return 23;
    if(sk(fd,0,SEEK_CUR)!=5) return 24; /* positional I/O must not move the shared offset */
    int duplicate=du(fd);
    if(duplicate<3 || titan_guest_fs_virtual_fd_count()!=2) return 25;
    if(sk(fd,0,SEEK_SET)!=0) return 26;
    memset(buf,0,sizeof(buf));
    if(rd(duplicate,buf,1)!=1 || buf[0]!='h' || sk(fd,0,SEEK_CUR)!=1) return 27;
    int replacement_fd=op("/data/replace.bin",O_CREAT|O_RDWR|O_TRUNC,(mode_t)0600);
    if(replacement_fd<3 || du2(duplicate,replacement_fd)!=replacement_fd) return 28;
    if(cl(duplicate)!=0) return 29;
    memset(buf,0,sizeof(buf));
    if(rd(replacement_fd,buf,1)!=1 || buf[0]!='X') return 30;
    if(cl(fd)!=0 || cl(replacement_fd)!=0) return 31;
    if(ac("/data/save.bin",F_OK)!=0 || ac("/data/save.bin",R_OK)!=0) return 15;
    errno=0;
    if(ac("/final-escape",F_OK)==0 || errno!=ELOOP) {
        fprintf(stderr,"final symlink access was not rejected: errno=%d\\n",errno);
        return 20;
    }
    errno=0;
    if(ac("/data/not-present",F_OK)==0 || errno!=ENOENT) return 16;
    errno=0;
    if(ac("../secret",F_OK)==0 || errno!=EACCES) return 17;
    errno=0;
    if(ac("/escape/secret",F_OK)==0 || !(errno==ELOOP||errno==ENOTDIR)) return 18;
    errno=0;
    if(op("../secret",O_RDONLY)>=0||errno!=EACCES) return 12;
    errno=0;
    if(op("/escape/secret",O_RDONLY)>=0||!(errno==ELOOP||errno==ENOTDIR)) return 13;
    errno=0;
    if(op("/final-escape",O_RDONLY)>=0||errno!=ELOOP) return 21;
    if(titan_guest_fs_virtual_fd_count()!=0) return 14;
    titan_guest_fs_shutdown();
    unlink(outside_file); rmdir(outside); unlink(linkpath); unlink(final_link);
    snprintf(path,sizeof(path),"%s/data/save.bin",root); unlink(path);
    snprintf(path,sizeof(path),"%s/data/replace.bin",root); unlink(path);
    snprintf(path,sizeof(path),"%s/data",root); rmdir(path); rmdir(root);
    puts("Titan guest filesystem sandbox/virtual-FD test: PASS");
    return 0;
}
