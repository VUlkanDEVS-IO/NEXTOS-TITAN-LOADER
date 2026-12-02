#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include "titan_guest_fs.h"
#include "titan_platform_imports.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <sys/eventfd.h>
#include <sys/epoll.h>
#include <sys/timerfd.h>
#include <sys/inotify.h>
#include <sys/utsname.h>
#include <sys/socket.h>
#include <sys/random.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <netdb.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <arpa/inet.h>
#include <sys/un.h>
#include <unistd.h>
#include <time.h>
#include <sys/uio.h>
#ifndef IOV_MAX
#define IOV_MAX 1024
#endif

typedef int (TITAN_GUEST_ABI *GuestOpen)(const char *, int, ...);
typedef int (TITAN_GUEST_ABI *GuestOpenAt)(int, const char *, int, ...);
typedef int (TITAN_GUEST_ABI *GuestOpenAtNoMode)(int, const char *, int);
typedef ssize_t (TITAN_GUEST_ABI *GuestRead)(int, void *, size_t);
typedef ssize_t (TITAN_GUEST_ABI *GuestWrite)(int, const void *, size_t);
typedef ssize_t (TITAN_GUEST_ABI *GuestReadv)(int, const struct iovec *, int);
typedef ssize_t (TITAN_GUEST_ABI *GuestWritev)(int, const struct iovec *, int);
typedef int (TITAN_GUEST_ABI *GuestClose)(int);
typedef int (TITAN_GUEST_ABI *GuestPipe)(int [2]);
typedef int (TITAN_GUEST_ABI *GuestPipe2)(int [2], int);
typedef int (TITAN_GUEST_ABI *GuestPoll)(struct pollfd *, uint32_t, int);
typedef int (TITAN_GUEST_ABI *GuestSocketpair)(int, int, int, int [2]);
typedef int (TITAN_GUEST_ABI *GuestMemfdCreate)(const char *, unsigned int);
typedef int (TITAN_GUEST_ABI *GuestEventfd)(unsigned int, int);
typedef int (TITAN_GUEST_ABI *GuestEpollCreate)(int);
typedef int (TITAN_GUEST_ABI *GuestEpollCreate1)(int);
typedef int (TITAN_GUEST_ABI *GuestEpollCtl)(int, int, int, struct epoll_event *);
typedef int (TITAN_GUEST_ABI *GuestEpollWait)(int, struct epoll_event *, int, int);
typedef int (TITAN_GUEST_ABI *GuestTimerfdCreate)(int, int);
typedef int (TITAN_GUEST_ABI *GuestTimerfdSettime)(int, int, const struct itimerspec *, struct itimerspec *);
typedef int (TITAN_GUEST_ABI *GuestTimerfdGettime)(int, struct itimerspec *);
typedef int (TITAN_GUEST_ABI *GuestInotifyInit)(void);
typedef int (TITAN_GUEST_ABI *GuestInotifyInit1)(int);
typedef int (TITAN_GUEST_ABI *GuestInotifyAddWatch)(int, const char *, uint32_t);
typedef int (TITAN_GUEST_ABI *GuestInotifyRmWatch)(int, int);
typedef int (TITAN_GUEST_ABI *GuestMlock)(const void *, size_t);
typedef int (TITAN_GUEST_ABI *GuestMincore)(void *, size_t, unsigned char *);
typedef void *(TITAN_GUEST_ABI *GuestMremap)(void *, size_t, size_t, int, ...);
typedef void *(TITAN_GUEST_ABI *GuestMmap)(void *, size_t, int, int, int, int32_t);
typedef void *(TITAN_GUEST_ABI *GuestMmap64)(void *, size_t, int, int, int, int64_t);
typedef void *(TITAN_GUEST_ABI *GuestMmap2)(void *, size_t, int, int, int, uint32_t);
typedef int (TITAN_GUEST_ABI *GuestMunmap)(void *, size_t);
typedef int (TITAN_GUEST_ABI *GuestMprotect)(void *, size_t, int);
typedef int (TITAN_GUEST_ABI *GuestMsync)(void *, size_t, int);
typedef int (TITAN_GUEST_ABI *GuestMadvise)(void *, size_t, int);
typedef int (TITAN_GUEST_ABI *GuestSocket)(int, int, int);
typedef int (TITAN_GUEST_ABI *GuestBind)(int, const struct sockaddr *, socklen_t);
typedef int (TITAN_GUEST_ABI *GuestConnect)(int, const struct sockaddr *, socklen_t);
typedef ssize_t (TITAN_GUEST_ABI *GuestSend)(int, const void *, size_t, int);
typedef ssize_t (TITAN_GUEST_ABI *GuestRecv)(int, void *, size_t, int);
typedef ssize_t (TITAN_GUEST_ABI *GuestSendto)(int, const void *, size_t, int, const struct sockaddr *, socklen_t);
typedef ssize_t (TITAN_GUEST_ABI *GuestSendmsg)(int, const struct msghdr *, int);
typedef ssize_t (TITAN_GUEST_ABI *GuestRecvmsg)(int, struct msghdr *, int);
typedef ssize_t (TITAN_GUEST_ABI *GuestRecvfrom)(int, void *, size_t, int, struct sockaddr *, socklen_t *);
typedef int (TITAN_GUEST_ABI *GuestListen)(int, int);
typedef int (TITAN_GUEST_ABI *GuestAccept)(int, struct sockaddr *, socklen_t *);
typedef int (TITAN_GUEST_ABI *GuestAccept4)(int, struct sockaddr *, socklen_t *, int);
typedef int (TITAN_GUEST_ABI *GuestSocketName)(int, struct sockaddr *, socklen_t *);
typedef int (TITAN_GUEST_ABI *GuestSetSockOpt)(int, int, int, const void *, socklen_t);
typedef int (TITAN_GUEST_ABI *GuestGetSockOpt)(int, int, int, void *, socklen_t *);
typedef int (TITAN_GUEST_ABI *GuestShutdown)(int, int);
typedef int (TITAN_GUEST_ABI *GuestGetAddrInfo)(const char *, const char *, const struct addrinfo *, struct addrinfo **);
typedef void (TITAN_GUEST_ABI *GuestFreeAddrInfo)(struct addrinfo *);
typedef int (TITAN_GUEST_ABI *GuestGetNameInfo)(const struct sockaddr *, socklen_t, char *, socklen_t, char *, socklen_t, int);
typedef const char *(TITAN_GUEST_ABI *GuestGaiStrerror)(int);
typedef ssize_t (TITAN_GUEST_ABI *GuestGetRandom)(void *, size_t, unsigned int);
typedef long (TITAN_GUEST_ABI *GuestSysconf)(int);
typedef int (TITAN_GUEST_ABI *GuestGetpagesize)(void);
typedef int (TITAN_GUEST_ABI *GuestUname)(struct utsname *);
typedef int (TITAN_GUEST_ABI *GuestGetHostname)(char *, size_t);
typedef int (TITAN_GUEST_ABI *GuestGetIfAddrs)(struct ifaddrs **);
typedef void (TITAN_GUEST_ABI *GuestFreeIfAddrs)(struct ifaddrs *);
typedef unsigned int (TITAN_GUEST_ABI *GuestIfNameToIndex)(const char *);
typedef char *(TITAN_GUEST_ABI *GuestIfIndexToName)(unsigned int, char *);
typedef int (TITAN_GUEST_ABI *GuestInetPton)(int, const char *, void *);
typedef const char *(TITAN_GUEST_ABI *GuestInetNtop)(int, const void *, char *, socklen_t);
typedef int (TITAN_GUEST_ABI *GuestFcntl)(int, int, ...);
typedef off_t (TITAN_GUEST_ABI *GuestSeek)(int, off_t, int);
typedef int (TITAN_GUEST_ABI *GuestAccess)(const char *, int);
typedef int (TITAN_GUEST_ABI *GuestFaccessat)(int, const char *, int, int);
typedef ssize_t (TITAN_GUEST_ABI *GuestReadlink)(const char *, char *, size_t);
typedef ssize_t (TITAN_GUEST_ABI *GuestReadlinkat)(int, const char *, char *, size_t);
typedef int (TITAN_GUEST_ABI *GuestSymlink)(const char *, const char *);
typedef int (TITAN_GUEST_ABI *GuestSymlinkat)(const char *, int, const char *);
typedef ssize_t (TITAN_GUEST_ABI *GuestPread)(int, void *, size_t, off_t);
typedef ssize_t (TITAN_GUEST_ABI *GuestPwrite)(int, const void *, size_t, off_t);
typedef int (TITAN_GUEST_ABI *GuestDup)(int);
typedef int (TITAN_GUEST_ABI *GuestDup2)(int, int);
typedef int (TITAN_GUEST_ABI *GuestFdOp)(int);
typedef int (TITAN_GUEST_ABI *GuestFlock)(int, int);
typedef int (TITAN_GUEST_ABI *GuestIoctl)(int, unsigned long, ...);
typedef int (TITAN_GUEST_ABI *GuestIsatty)(int);
typedef int (TITAN_GUEST_ABI *GuestFchmod)(int, mode_t);
typedef int (TITAN_GUEST_ABI *GuestChmod)(const char *, mode_t);
typedef int (TITAN_GUEST_ABI *GuestFchmodat)(int, const char *, mode_t, int);
typedef int (TITAN_GUEST_ABI *GuestStat)(const char *, TitanAndroidStat32 *);
typedef int (TITAN_GUEST_ABI *GuestFstatat)(int, const char *, TitanAndroidStat32 *, int);
typedef int (TITAN_GUEST_ABI *GuestFstat)(int, TitanAndroidStat32 *);
typedef int (TITAN_GUEST_ABI *GuestTruncate)(const char *, off_t);
typedef int (TITAN_GUEST_ABI *GuestTruncate64)(const char *, int64_t);
typedef int (TITAN_GUEST_ABI *GuestFtruncate)(int, off_t);
typedef int (TITAN_GUEST_ABI *GuestFtruncate64)(int, int64_t);
typedef int (TITAN_GUEST_ABI *GuestPathOp)(const char *);
typedef int (TITAN_GUEST_ABI *GuestMkdir)(const char *, mode_t);
typedef int (TITAN_GUEST_ABI *GuestRename)(const char *, const char *);
typedef int (TITAN_GUEST_ABI *GuestMkdirat)(int, const char *, mode_t);
typedef int (TITAN_GUEST_ABI *GuestUnlinkat)(int, const char *, int);
typedef int (TITAN_GUEST_ABI *GuestRenameat)(int, const char *, int, const char *);
typedef int (TITAN_GUEST_ABI *GuestLink)(const char *, const char *);
typedef int (TITAN_GUEST_ABI *GuestLinkat)(int, const char *, int, const char *, int);
typedef int (TITAN_GUEST_ABI *GuestRenameat2)(int, const char *, int, const char *, unsigned int);
typedef void *(TITAN_GUEST_ABI *GuestOpendir)(const char *);
typedef TitanAndroidDirent32 *(TITAN_GUEST_ABI *GuestReaddir)(void *);
typedef int (TITAN_GUEST_ABI *GuestClosedir)(void *);
typedef long (TITAN_GUEST_ABI *GuestTelldir)(void *);
typedef void (TITAN_GUEST_ABI *GuestSeekdir)(void *, long);
typedef void (TITAN_GUEST_ABI *GuestRewinddir)(void *);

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
    GuestOpen op=NULL; GuestOpenAt openat_guest=NULL, openat64_guest=NULL; GuestOpenAtNoMode openat_2_guest=NULL; GuestRead rd=NULL; GuestWrite wr=NULL; GuestReadv rdv=NULL; GuestWritev wrv=NULL;
    GuestClose cl=NULL; GuestPipe pipe_guest=NULL; GuestPipe2 pipe2_guest=NULL; GuestPoll poll_guest=NULL; GuestSocketpair socketpair_guest=NULL; GuestMemfdCreate memfd_create_guest=NULL; GuestEpollCreate epoll_create_guest=NULL; GuestEpollCreate1 epoll_create1_guest=NULL; GuestEpollCtl epoll_ctl_guest=NULL; GuestEpollWait epoll_wait_guest=NULL; GuestTimerfdCreate timerfd_create_guest=NULL; GuestTimerfdSettime timerfd_settime_guest=NULL; GuestTimerfdGettime timerfd_gettime_guest=NULL; GuestInotifyInit inotify_init_guest=NULL; GuestInotifyInit1 inotify_init1_guest=NULL; GuestInotifyAddWatch inotify_add_watch_guest=NULL; GuestInotifyRmWatch inotify_rm_watch_guest=NULL; GuestMlock mlock_guest=NULL; GuestMlock munlock_guest=NULL; GuestMincore mincore_guest=NULL; GuestMremap mremap_guest=NULL; GuestMmap mmap_guest=NULL; GuestMmap64 mmap64_guest=NULL; GuestMmap2 mmap2_guest=NULL; GuestMunmap munmap_guest=NULL; GuestMprotect mprotect_guest=NULL; GuestMsync msync_guest=NULL; GuestMadvise madvise_guest=NULL; GuestEventfd eventfd_guest=NULL; GuestSocket socket_guest=NULL; GuestBind bind_guest=NULL; GuestConnect connect_guest=NULL; GuestSend send_guest=NULL; GuestRecv recv_guest=NULL; GuestSendto sendto_guest=NULL; GuestRecvfrom recvfrom_guest=NULL; GuestSendmsg sendmsg_guest=NULL; GuestRecvmsg recvmsg_guest=NULL; GuestListen listen_guest=NULL; GuestAccept accept_guest=NULL; GuestAccept4 accept4_guest=NULL; GuestSocketName getsockname_guest=NULL; GuestSocketName getpeername_guest=NULL; GuestSetSockOpt setsockopt_guest=NULL; GuestGetSockOpt getsockopt_guest=NULL; GuestShutdown shutdown_guest=NULL; GuestGetAddrInfo getaddrinfo_guest=NULL; GuestFreeAddrInfo freeaddrinfo_guest=NULL; GuestGetNameInfo getnameinfo_guest=NULL; GuestGaiStrerror gai_strerror_guest=NULL; GuestGetRandom getrandom_guest=NULL; GuestSysconf sysconf_guest=NULL; GuestGetpagesize getpagesize_guest=NULL; GuestUname uname_guest=NULL; GuestGetHostname gethostname_guest=NULL; GuestGetIfAddrs getifaddrs_guest=NULL; GuestFreeIfAddrs freeifaddrs_guest=NULL; GuestIfNameToIndex if_nametoindex_guest=NULL; GuestIfIndexToName if_indextoname_guest=NULL; GuestInetPton inet_pton_guest=NULL; GuestInetNtop inet_ntop_guest=NULL; GuestFaccessat faccessat_guest=NULL; GuestReadlink readlink_guest=NULL; GuestReadlinkat readlinkat_guest=NULL; GuestSymlink symlink_guest=NULL; GuestSymlinkat symlinkat_guest=NULL; GuestFcntl fcntl_guest=NULL; GuestSeek sk=NULL; GuestAccess ac=NULL;
    GuestPread pr=NULL; GuestPwrite pw=NULL; GuestDup du=NULL; GuestDup2 du2=NULL; GuestFdOp fdsync=NULL; GuestFdOp fsync_guest=NULL; GuestFlock flock_guest=NULL; GuestIoctl ioctl_guest=NULL; GuestIsatty isatty_guest=NULL; GuestFchmod fchmod_guest=NULL; GuestChmod chmod_guest=NULL; GuestFchmodat fchmodat_guest=NULL; GuestStat stat_guest=NULL; GuestFstatat fstatat_guest=NULL; GuestFstat fstat_guest=NULL; GuestTruncate truncate_guest=NULL; GuestTruncate64 truncate64_guest=NULL; GuestFtruncate ftruncate_guest=NULL; GuestFtruncate64 ftruncate64_guest=NULL; GuestPathOp unlink_guest=NULL; GuestPathOp rmdir_guest=NULL; GuestMkdir mkdir_guest=NULL; GuestRename rename_guest=NULL; GuestMkdirat mkdirat_guest=NULL; GuestUnlinkat unlinkat_guest=NULL; GuestRenameat renameat_guest=NULL; GuestLink link_guest=NULL; GuestLinkat linkat_guest=NULL; GuestRenameat2 renameat2_guest=NULL; GuestOpendir dir_open=NULL; GuestReaddir dir_read=NULL; GuestClosedir dir_close=NULL; GuestTelldir dir_tell=NULL; GuestSeekdir dir_seek=NULL; GuestRewinddir dir_rewind=NULL;
    for(size_t i=0;i<n;i++){
        if(!strcmp(symbols[i].symbol,"open")) op=(GuestOpen)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"openat")) openat_guest=(GuestOpenAt)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"openat64")) openat64_guest=(GuestOpenAt)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"__openat_2")) openat_2_guest=(GuestOpenAtNoMode)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"read")) rd=(GuestRead)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"write")) wr=(GuestWrite)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"readv")) rdv=(GuestReadv)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"writev")) wrv=(GuestWritev)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"close")) cl=(GuestClose)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"pipe")) pipe_guest=(GuestPipe)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"pipe2")) pipe2_guest=(GuestPipe2)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"poll")) poll_guest=(GuestPoll)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"socketpair")) socketpair_guest=(GuestSocketpair)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"memfd_create")) memfd_create_guest=(GuestMemfdCreate)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"epoll_create")) epoll_create_guest=(GuestEpollCreate)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"epoll_create1")) epoll_create1_guest=(GuestEpollCreate1)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"epoll_ctl")) epoll_ctl_guest=(GuestEpollCtl)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"epoll_wait")) epoll_wait_guest=(GuestEpollWait)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"timerfd_create")) timerfd_create_guest=(GuestTimerfdCreate)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"timerfd_settime")) timerfd_settime_guest=(GuestTimerfdSettime)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"timerfd_gettime")) timerfd_gettime_guest=(GuestTimerfdGettime)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"mlock")) mlock_guest=(GuestMlock)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"munlock")) munlock_guest=(GuestMlock)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"mincore")) mincore_guest=(GuestMincore)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"mremap")) mremap_guest=(GuestMremap)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"mmap")) mmap_guest=(GuestMmap)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"mmap64")) mmap64_guest=(GuestMmap64)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"mmap2")) mmap2_guest=(GuestMmap2)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"munmap")) munmap_guest=(GuestMunmap)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"mprotect")) mprotect_guest=(GuestMprotect)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"msync")) msync_guest=(GuestMsync)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"madvise")) madvise_guest=(GuestMadvise)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"inotify_init")) inotify_init_guest=(GuestInotifyInit)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"inotify_init1")) inotify_init1_guest=(GuestInotifyInit1)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"inotify_add_watch")) inotify_add_watch_guest=(GuestInotifyAddWatch)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"inotify_rm_watch")) inotify_rm_watch_guest=(GuestInotifyRmWatch)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"eventfd")) eventfd_guest=(GuestEventfd)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"socket")) socket_guest=(GuestSocket)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"bind")) bind_guest=(GuestBind)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"connect")) connect_guest=(GuestConnect)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"send")) send_guest=(GuestSend)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"recv")) recv_guest=(GuestRecv)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"sendto")) sendto_guest=(GuestSendto)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"recvfrom")) recvfrom_guest=(GuestRecvfrom)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"sendmsg")) sendmsg_guest=(GuestSendmsg)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"recvmsg")) recvmsg_guest=(GuestRecvmsg)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"listen")) listen_guest=(GuestListen)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"accept")) accept_guest=(GuestAccept)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"accept4")) accept4_guest=(GuestAccept4)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"getsockname")) getsockname_guest=(GuestSocketName)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"getpeername")) getpeername_guest=(GuestSocketName)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"setsockopt")) setsockopt_guest=(GuestSetSockOpt)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"getsockopt")) getsockopt_guest=(GuestGetSockOpt)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"shutdown")) shutdown_guest=(GuestShutdown)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"getaddrinfo")) getaddrinfo_guest=(GuestGetAddrInfo)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"freeaddrinfo")) freeaddrinfo_guest=(GuestFreeAddrInfo)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"getnameinfo")) getnameinfo_guest=(GuestGetNameInfo)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"gai_strerror")) gai_strerror_guest=(GuestGaiStrerror)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"getrandom")) getrandom_guest=(GuestGetRandom)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"sysconf")) sysconf_guest=(GuestSysconf)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"getpagesize")) getpagesize_guest=(GuestGetpagesize)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"uname")) uname_guest=(GuestUname)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"gethostname")) gethostname_guest=(GuestGetHostname)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"getifaddrs")) getifaddrs_guest=(GuestGetIfAddrs)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"freeifaddrs")) freeifaddrs_guest=(GuestFreeIfAddrs)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"if_nametoindex")) if_nametoindex_guest=(GuestIfNameToIndex)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"if_indextoname")) if_indextoname_guest=(GuestIfIndexToName)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"inet_pton")) inet_pton_guest=(GuestInetPton)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"inet_ntop")) inet_ntop_guest=(GuestInetNtop)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"fcntl")) fcntl_guest=(GuestFcntl)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"lseek")) sk=(GuestSeek)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"access")) ac=(GuestAccess)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"faccessat")) faccessat_guest=(GuestFaccessat)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"readlink")) readlink_guest=(GuestReadlink)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"readlinkat")) readlinkat_guest=(GuestReadlinkat)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"symlink")) symlink_guest=(GuestSymlink)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"symlinkat")) symlinkat_guest=(GuestSymlinkat)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"pread64")) pr=(GuestPread)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"pwrite64")) pw=(GuestPwrite)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"dup")) du=(GuestDup)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"dup2")) du2=(GuestDup2)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"fdatasync")) fdsync=(GuestFdOp)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"fsync")) fsync_guest=(GuestFdOp)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"flock")) flock_guest=(GuestFlock)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"ioctl")) ioctl_guest=(GuestIoctl)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"isatty")) isatty_guest=(GuestIsatty)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"fchmod")) fchmod_guest=(GuestFchmod)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"chmod")) chmod_guest=(GuestChmod)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"fchmodat")) fchmodat_guest=(GuestFchmodat)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"stat")) stat_guest=(GuestStat)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"fstatat")) fstatat_guest=(GuestFstatat)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"fstat")) fstat_guest=(GuestFstat)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"truncate")) truncate_guest=(GuestTruncate)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"truncate64")) truncate64_guest=(GuestTruncate64)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"ftruncate")) ftruncate_guest=(GuestFtruncate)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"ftruncate64")) ftruncate64_guest=(GuestFtruncate64)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"unlink")) unlink_guest=(GuestPathOp)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"rmdir")) rmdir_guest=(GuestPathOp)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"mkdir")) mkdir_guest=(GuestMkdir)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"rename")) rename_guest=(GuestRename)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"mkdirat")) mkdirat_guest=(GuestMkdirat)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"unlinkat")) unlinkat_guest=(GuestUnlinkat)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"renameat")) renameat_guest=(GuestRenameat)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"link")) link_guest=(GuestLink)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"linkat")) linkat_guest=(GuestLinkat)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"renameat2")) renameat2_guest=(GuestRenameat2)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"opendir")) dir_open=(GuestOpendir)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"readdir")) dir_read=(GuestReaddir)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"closedir")) dir_close=(GuestClosedir)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"telldir")) dir_tell=(GuestTelldir)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"seekdir")) dir_seek=(GuestSeekdir)symbols[i].func;
        if(!strcmp(symbols[i].symbol,"rewinddir")) dir_rewind=(GuestRewinddir)symbols[i].func;
    }
    if(!op||!openat_guest||!openat64_guest||!openat_2_guest||!rd||!wr||!rdv||!wrv||!cl||!pipe_guest||!pipe2_guest||!poll_guest||!socketpair_guest||!memfd_create_guest||!epoll_create_guest||!epoll_create1_guest||!epoll_ctl_guest||!epoll_wait_guest||!timerfd_create_guest||!timerfd_settime_guest||!timerfd_gettime_guest||!inotify_init_guest||!inotify_init1_guest||!inotify_add_watch_guest||!inotify_rm_watch_guest||!mlock_guest||!munlock_guest||!mincore_guest||!mremap_guest||!mmap_guest||!mmap64_guest||!mmap2_guest||!munmap_guest||!mprotect_guest||!msync_guest||!madvise_guest||!eventfd_guest||!socket_guest||!bind_guest||!connect_guest||!send_guest||!recv_guest||!sendto_guest||!recvfrom_guest||!sendmsg_guest||!recvmsg_guest||!listen_guest||!accept_guest||!accept4_guest||!getsockname_guest||!getpeername_guest||!setsockopt_guest||!getsockopt_guest||!shutdown_guest||!getaddrinfo_guest||!freeaddrinfo_guest||!getnameinfo_guest||!gai_strerror_guest||!getrandom_guest||!sysconf_guest||!getpagesize_guest||!uname_guest||!gethostname_guest||!getifaddrs_guest||!freeifaddrs_guest||!if_nametoindex_guest||!if_indextoname_guest||!inet_pton_guest||!inet_ntop_guest||!faccessat_guest||!readlink_guest||!readlinkat_guest||!symlink_guest||!symlinkat_guest||!fcntl_guest||!sk||!ac||!pr||!pw||!du||!du2||!fdsync||!fsync_guest||!flock_guest||!ioctl_guest||!fchmod_guest||!chmod_guest||!fchmodat_guest||!stat_guest||!fstatat_guest||!fstat_guest||!truncate_guest||!truncate64_guest||!ftruncate_guest||!ftruncate64_guest||!unlink_guest||!rmdir_guest||!mkdir_guest||!rename_guest||!mkdirat_guest||!unlinkat_guest||!renameat_guest||!link_guest||!linkat_guest||!renameat2_guest||!dir_open||!dir_read||!dir_close||!dir_tell||!dir_seek||!dir_rewind) return 7;
    TitanAndroidStat32 guest_st;
    {
        int openat_dirfd = op("/data", O_RDONLY | O_DIRECTORY);
        if (openat_dirfd < 3) return 200;
        int openat_fd = openat_guest(openat_dirfd, "openat.bin",
                                     O_CREAT | O_RDWR | O_TRUNC, (mode_t)0600);
        if (openat_fd < 3 || wr(openat_fd, "OPENAT", 6) != 6) return 201;
        if (cl(openat_fd) != 0) return 202;

        int openat64_fd = openat64_guest(openat_dirfd, "openat.bin", O_RDONLY);
        char openat_buffer[8] = {0};
        if (openat64_fd < 3 || rd(openat64_fd, openat_buffer, 6) != 6 ||
            memcmp(openat_buffer, "OPENAT", 6) != 0) return 203;
        if (cl(openat64_fd) != 0) return 204;

        int openat_nomode_fd = openat_2_guest(openat_dirfd, "openat.bin", O_RDONLY);
        if (openat_nomode_fd < 3 || cl(openat_nomode_fd) != 0) return 205;
        errno = 0;
        if (openat_2_guest(openat_dirfd, "must-not-create", O_CREAT | O_WRONLY) != -1 ||
            errno != EINVAL) return 206;
        errno = 0;
        if (openat_guest(openat_dirfd, "../secret", O_RDONLY) != -1 || errno != EACCES)
            return 207;
        errno = 0;
        if (openat_guest(0, "openat.bin", O_RDONLY) != -1 || errno != EBADF)
            return 208;
        /* Absolute guest paths remain rooted at the sandbox, independent of dirfd. */
        int absolute_fd = openat_guest(-1, "/data/openat.bin", O_RDONLY);
        if (absolute_fd < 3 || cl(absolute_fd) != 0) return 209;
        if (cl(openat_dirfd) != 0) return 210;
    }
    int fd=op("/data/save.bin",O_CREAT|O_RDWR|O_TRUNC,(mode_t)0600);
    if(fd<3||titan_guest_fs_virtual_fd_count()!=1) return 8;
    if(fchmod_guest(fd,0600)!=0) return 32;
    if (chmod_guest("/data/save.bin", 0640) != 0) return 104;
    if (stat_guest("/data/save.bin", &guest_st) != 0 || (guest_st.st_mode & 0777) != 0640) return 105;
    if (chmod_guest("/data/save.bin", 0600) != 0) return 106;
    if (fchmodat_guest(AT_FDCWD, "/data/save.bin", 0640, 0) != 0) return 121;
    if (stat_guest("/data/save.bin", &guest_st) != 0 || (guest_st.st_mode & 0777) != 0640) return 122;
    if (fchmodat_guest(AT_FDCWD, "/data/save.bin", 0600, 0) != 0) return 123;
    errno = 0;
    if (fchmodat_guest(0, "/data/save.bin", 0600, 0) != -1 || errno != EBADF) return 124;
    errno = 0;
    if (fchmodat_guest(AT_FDCWD, "/data/save.bin", 0600, AT_SYMLINK_NOFOLLOW) != -1 || errno != EINVAL) return 125;
    errno = 0;
    int fchmodat_escape_result = fchmodat_guest(AT_FDCWD, "../outside", 0600, 0);
    if (fchmodat_escape_result != -1 || errno != EACCES)
        return 150 + (errno & 0x7f) + (fchmodat_escape_result == 0 ? 64 : 0);
    errno = 0;
    if (fchmodat_guest(AT_FDCWD, "/final-escape", 0600, 0) != -1 || errno != ELOOP) return 127;
    errno = 0;
    if (chmod_guest("/final-escape", 0600) == 0 || errno != ELOOP) return 107;
    errno = 0;
    if (chmod_guest("../outside", 0600) == 0 || errno != EACCES) return 108;
    errno = 0;
    if (chmod_guest("/data/save.bin", 010000) == 0 || errno != EINVAL) return 109;
    int status_flags = fcntl_guest(fd, F_GETFL);
    if (status_flags < 0 || (status_flags & O_ACCMODE) != O_RDWR) return 65;
    /* Standard guest FDs map directly to process stdin/stdout/stderr. */
    if (fcntl_guest(1, F_GETFL) < 0 || fcntl_guest(2, F_GETFD) < 0) return 166;
    int standard_copy = fcntl_guest(1, F_DUPFD, 3);
    if (standard_copy < 3 || fcntl_guest(standard_copy, F_GETFL) < 0) return 167;
    if (cl(standard_copy) != 0) return 168;
    int standard_dup = du(1);
    if (standard_dup < 3) return 170;
    errno = 0;
    off_t standard_position = sk(standard_dup, 0, SEEK_CUR);
    if (standard_position == (off_t)-1 && errno == EBADF) return 171;
    if (cl(standard_dup) != 0) return 172;
    int standard_dup2_target = op("/data/stdio-dup2.bin", O_CREAT | O_RDWR | O_TRUNC, (mode_t)0600);
    if (standard_dup2_target < 3 || du2(1, standard_dup2_target) != standard_dup2_target) return 173;
    errno = 0;
    standard_position = sk(standard_dup2_target, 0, SEEK_CUR);
    if (standard_position == (off_t)-1 && errno == EBADF) return 174;
    if (cl(standard_dup2_target) != 0) return 175;
    char standard_probe = 0;
    errno = 0;
    ssize_t standard_pread_result = pr(1, &standard_probe, 0, 0);
    if (standard_pread_result == -1 && errno == EBADF) return 176;
    errno = 0;
    ssize_t standard_pwrite_result = pw(1, "", 0, 0);
    if (standard_pwrite_result == -1 && errno == EBADF) return 177;
    errno = 0;
    int standard_fsync_result = fsync_guest(1);
    if (standard_fsync_result == -1 && errno == EBADF) return 178;
    errno = 0;
    int standard_fdatasync_result = fdsync(1);
    if (standard_fdatasync_result == -1 && errno == EBADF) return 179;
    long runtime_page_size = sysconf(_SC_PAGESIZE);
    if (runtime_page_size <= 0) return 363;
    size_t runtime_page = (size_t)runtime_page_size;
    void *anonymous_mapping = mmap_guest(NULL, runtime_page,
            PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (anonymous_mapping == MAP_FAILED) return 364;
    memcpy(anonymous_mapping, "anonymous", 9);
    if (memcmp(anonymous_mapping, "anonymous", 9) != 0 ||
        mprotect_guest(anonymous_mapping, runtime_page,
                       PROT_READ | PROT_WRITE) != 0 ||
        madvise_guest(anonymous_mapping, runtime_page, MADV_NORMAL) != 0)
        return 365;
    if (munmap_guest(anonymous_mapping, runtime_page) != 0) return 366;

    void *remap_source = mmap_guest(NULL, runtime_page,
            PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (remap_source == MAP_FAILED) return 383;
    memcpy(remap_source, "remap-data", 10);
    void *remap_grown = mremap_guest(remap_source, runtime_page,
            runtime_page * 2, MREMAP_MAYMOVE);
    if (remap_grown == MAP_FAILED ||
        memcmp(remap_grown, "remap-data", 10) != 0) return 384;
    if (mlock_guest(remap_grown, runtime_page) != 0) return 392;
    unsigned char residency_vector[1] = {0};
    if (mincore_guest(remap_grown, runtime_page, residency_vector) != 0 ||
        !(residency_vector[0] & 1u)) return 393;
    if (munlock_guest(remap_grown, runtime_page) != 0) return 394;
    errno = 0;
    if (mincore_guest(remap_grown, runtime_page, NULL) != -1 ||
        errno != EFAULT) return 395;
    errno = 0;
    if (mincore_guest((char *)remap_grown + 1, runtime_page,
                      residency_vector) != -1 || errno != EINVAL) return 396;
    if (munmap_guest(remap_grown, runtime_page * 2) != 0) return 385;

    void *fixed_source = mmap_guest(NULL, runtime_page,
            PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    void *fixed_target = mmap_guest(NULL, runtime_page,
            PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (fixed_source == MAP_FAILED || fixed_target == MAP_FAILED) return 386;
    memcpy(fixed_source, "fixed-map", 9);
    void *fixed_result = mremap_guest(fixed_source, runtime_page,
            runtime_page, MREMAP_MAYMOVE | MREMAP_FIXED, fixed_target);
    if (fixed_result != fixed_target ||
        memcmp(fixed_result, "fixed-map", 9) != 0) return 387;
    if (munmap_guest(fixed_result, runtime_page) != 0) return 388;

    errno = 0;
    if (mremap_guest(NULL, runtime_page, runtime_page,
                     MREMAP_FIXED, fixed_target) != MAP_FAILED ||
        errno != EINVAL) return 389;
    errno = 0;
    if (mremap_guest(NULL, runtime_page, runtime_page,
                     0x40000000, NULL) != MAP_FAILED || errno != EINVAL)
        return 390;
    errno = 0;
    if (mremap_guest(NULL, runtime_page, runtime_page,
                     MREMAP_MAYMOVE | MREMAP_FIXED, NULL) != MAP_FAILED ||
        errno != EFAULT) return 391;

    int mapping_file = op("/data/mmap-file.bin",
            O_CREAT | O_RDWR | O_TRUNC, (mode_t)0600);
    if (mapping_file < 3 ||
        ftruncate_guest(mapping_file, (off_t)(runtime_page * 2)) != 0 ||
        pw(mapping_file, "mapped", 6, 0) != 6 ||
        pw(mapping_file, "second", 6, (off_t)runtime_page) != 6) return 367;
    void *shared_mapping = mmap_guest(NULL, runtime_page,
            PROT_READ | PROT_WRITE, MAP_SHARED, mapping_file, 0);
    if (shared_mapping == MAP_FAILED ||
        memcmp(shared_mapping, "mapped", 6) != 0) return 368;
    ((char *)shared_mapping)[0] = 'M';
    if (msync_guest(shared_mapping, runtime_page, MS_SYNC) != 0 ||
        mprotect_guest(shared_mapping, runtime_page, PROT_READ) != 0 ||
        mprotect_guest(shared_mapping, runtime_page,
                       PROT_READ | PROT_WRITE) != 0) return 369;
    char mapping_readback[2] = {0};
    if (pr(mapping_file, mapping_readback, 1, 0) != 1 ||
        mapping_readback[0] != 'M') return 370;
    if (munmap_guest(shared_mapping, runtime_page) != 0) return 371;

    void *offset64_mapping = mmap64_guest(NULL, runtime_page,
            PROT_READ, MAP_PRIVATE, mapping_file, (int64_t)runtime_page);
    if (offset64_mapping == MAP_FAILED ||
        memcmp(offset64_mapping, "second", 6) != 0) return 372;
    if (munmap_guest(offset64_mapping, runtime_page) != 0) return 373;
    void *page_offset_mapping = mmap2_guest(NULL, runtime_page,
            PROT_READ, MAP_PRIVATE, mapping_file, 1);
    if (page_offset_mapping == MAP_FAILED ||
        memcmp(page_offset_mapping, "second", 6) != 0) return 374;
    if (munmap_guest(page_offset_mapping, runtime_page) != 0) return 375;
    if (cl(mapping_file) != 0) return 376;
    errno = 0;
    if (mmap_guest(NULL, runtime_page, PROT_READ, MAP_PRIVATE,
                   -1, 0) != MAP_FAILED || errno != EBADF) return 377;
    errno = 0;
    int memfd_guest = memfd_create_guest("titan-dex-cache",
            MFD_CLOEXEC | MFD_ALLOW_SEALING);
    int memfd_supported = memfd_guest >= 3;
    if (!memfd_supported && errno == ENOSYS) {
        /* qemu-user on the CI ARMHF runner does not currently translate
         * memfd_create; the native host test below exercises full semantics. */
        fprintf(stderr, "memfd_create: SKIP ARMHF emulation (ENOSYS)\\n");
    } else if (!memfd_supported) {
        fprintf(stderr, "memfd_create failed fd=%d errno=%d\\n", memfd_guest, errno);
        return 83;
    }
    if (memfd_supported) {
        int memfd_descriptor_flags = fcntl_guest(memfd_guest, F_GETFD);
        if (memfd_descriptor_flags < 0 ||
            !(memfd_descriptor_flags & FD_CLOEXEC)) {
            fprintf(stderr, "memfd CLOEXEC check failed flags=%d errno=%d\\n",
                    memfd_descriptor_flags, errno);
            return 84;
        }
        if (wr(memfd_guest, "cache", 5) != 5 ||
            sk(memfd_guest, 0, SEEK_SET) != 0) return 354;
        char memfd_data[6] = {0};
        if (rd(memfd_guest, memfd_data, 5) != 5 ||
            strcmp(memfd_data, "cache") != 0) return 355;
#ifdef F_GET_SEALS
        if (fcntl_guest(memfd_guest, F_GET_SEALS) != 0) return 356;
#endif
#ifdef F_ADD_SEALS
        if (fcntl_guest(memfd_guest, F_ADD_SEALS, F_SEAL_SHRINK) != 0) return 357;
#endif
#ifdef F_GET_SEALS
        if (!(fcntl_guest(memfd_guest, F_GET_SEALS) & F_SEAL_SHRINK)) return 358;
#endif
        errno = 0;
        if (ftruncate_guest(memfd_guest, 1) != -1 || errno != EPERM) return 359;
        if (cl(memfd_guest) != 0) return 360;
    }
    errno = 0;
    if (memfd_create_guest("bad-flags", 0x40000000u) != -1 ||
        errno != EINVAL) return 361;
    if (memfd_supported) {
        errno = 0;
        if (memfd_create_guest(NULL, 0) != -1 || errno != EFAULT) return 362;
    }
    int notify_fd = inotify_init1_guest(IN_NONBLOCK | IN_CLOEXEC);
    if (notify_fd < 3 ||
        !(fcntl_guest(notify_fd, F_GETFL) & O_NONBLOCK) ||
        !(fcntl_guest(notify_fd, F_GETFD) & FD_CLOEXEC)) return 340;
    int watch_descriptor = inotify_add_watch_guest(notify_fd, "/data",
            IN_CREATE | IN_CLOSE_WRITE | IN_DONT_FOLLOW);
    if (watch_descriptor < 0) return 341;
    const char *watched_name = "inotify-created.bin";
    int watched_file = op("/data/inotify-created.bin",
            O_CREAT | O_WRONLY | O_TRUNC, (mode_t)0600);
    if (watched_file < 3 || wr(watched_file, "watch", 5) != 5 ||
        cl(watched_file) != 0) return 342;
    union {
        struct inotify_event alignment;
        char bytes[512];
    } notification_buffer;
    memset(&notification_buffer, 0, sizeof(notification_buffer));
    ssize_t notification_size = rd(notify_fd, notification_buffer.bytes,
                                   sizeof(notification_buffer.bytes));
    if (notification_size <= 0) return 343;
    int saw_create = 0;
    for (ssize_t notification_offset = 0;
         notification_offset + (ssize_t)sizeof(struct inotify_event) <= notification_size;) {
        struct inotify_event *notification =
            (struct inotify_event *)(notification_buffer.bytes + notification_offset);
        size_t notification_record_size =
            sizeof(struct inotify_event) + (size_t)notification->len;
        if (notification_record_size == 0 ||
            notification_offset + (ssize_t)notification_record_size > notification_size)
            return 344;
        if ((notification->mask & IN_CREATE) && notification->len > 0 &&
            strcmp(notification->name, watched_name) == 0) saw_create = 1;
        notification_offset += (ssize_t)notification_record_size;
    }
    if (!saw_create) return 345;
    if (inotify_rm_watch_guest(notify_fd, watch_descriptor) != 0) return 346;
    errno = 0;
    if (inotify_add_watch_guest(notify_fd, "../outside", IN_CREATE) != -1 ||
        errno != EACCES) return 347;
    errno = 0;
    if (inotify_add_watch_guest(-1, "/data", IN_CREATE) != -1 ||
        errno != EBADF) return 348;
    errno = 0;
    if (inotify_add_watch_guest(notify_fd, NULL, IN_CREATE) != -1 ||
        errno != EFAULT) return 349;
    errno = 0;
    if (inotify_init1_guest(0x40000000) != -1 || errno != EINVAL) return 350;
    if (cl(notify_fd) != 0) return 351;
    int notify_legacy_fd = inotify_init_guest();
    if (notify_legacy_fd < 3 || cl(notify_legacy_fd) != 0) return 352;
    int guest_timer = timerfd_create_guest(CLOCK_MONOTONIC,
            TFD_NONBLOCK | TFD_CLOEXEC);
    if (guest_timer < 3 ||
        !(fcntl_guest(guest_timer, F_GETFL) & O_NONBLOCK) ||
        !(fcntl_guest(guest_timer, F_GETFD) & FD_CLOEXEC)) return 332;
    struct itimerspec timer_initial;
    memset(&timer_initial, 0, sizeof(timer_initial));
    struct itimerspec timer_current;
    memset(&timer_current, 0, sizeof(timer_current));
    if (timerfd_gettime_guest(guest_timer, &timer_current) != 0 ||
        timer_current.it_value.tv_sec != 0 ||
        timer_current.it_value.tv_nsec != 0) return 333;
    timer_initial.it_value.tv_nsec = 100000000;
    if (timerfd_settime_guest(guest_timer, 0, &timer_initial, NULL) != 0)
        return 334;
    if (timerfd_gettime_guest(guest_timer, &timer_current) != 0 ||
        (timer_current.it_value.tv_sec == 0 &&
         timer_current.it_value.tv_nsec == 0)) return 335;
    struct timespec timer_pause = {0, 150000000};
    nanosleep(&timer_pause, NULL);
    uint64_t timer_expirations = 0;
    if (rd(guest_timer, &timer_expirations, sizeof(timer_expirations)) !=
        (ssize_t)sizeof(timer_expirations) || timer_expirations < 1) return 336;
    errno = 0;
    if (timerfd_settime_guest(guest_timer, 0, NULL, NULL) != -1 ||
        errno != EFAULT) return 337;
    errno = 0;
    if (timerfd_settime_guest(guest_timer, 0x4000, &timer_initial, NULL) != -1 ||
        errno != EINVAL) return 338;
    if (cl(guest_timer) != 0) return 339;
    int epoll_instance = epoll_create1_guest(EPOLL_CLOEXEC);
    if (epoll_instance < 3 || !(fcntl_guest(epoll_instance, F_GETFD) & FD_CLOEXEC))
        return 316;
    int epoll_pipe[2] = {-1, -1};
    if (pipe_guest(epoll_pipe) != 0) return 317;
    struct epoll_event registered_event;
    memset(&registered_event, 0, sizeof(registered_event));
    registered_event.events = EPOLLIN;
    registered_event.data.u64 = 0x544954414eULL;
    if (epoll_ctl_guest(epoll_instance, EPOLL_CTL_ADD, epoll_pipe[0],
                        &registered_event) != 0) return 318;
    if (wr(epoll_pipe[1], "epoll", 5) != 5) return 319;
    struct epoll_event ready_events[2];
    memset(ready_events, 0, sizeof(ready_events));
    int ready_count = epoll_wait_guest(epoll_instance, ready_events, 2, 100);
    if (ready_count != 1 || !(ready_events[0].events & EPOLLIN) ||
        ready_events[0].data.u64 != 0x544954414eULL) return 320;
    char epoll_buffer[8] = {0};
    if (rd(epoll_pipe[0], epoll_buffer, 5) != 5 ||
        memcmp(epoll_buffer, "epoll", 5) != 0) return 321;
    if (epoll_wait_guest(epoll_instance, ready_events, 2, 0) != 0) return 322;
    if (epoll_ctl_guest(epoll_instance, EPOLL_CTL_DEL, epoll_pipe[0], NULL) != 0)
        return 323;
    errno = 0;
    if (epoll_ctl_guest(epoll_instance, 99, epoll_pipe[0], &registered_event) != -1 ||
        errno != EINVAL) return 324;
    errno = 0;
    if (epoll_ctl_guest(epoll_instance, EPOLL_CTL_ADD, -1, &registered_event) != -1 ||
        errno != EBADF) return 325;
    errno = 0;
    if (epoll_wait_guest(epoll_instance, NULL, 1, 0) != -1 ||
        errno != EFAULT) return 326;
    errno = 0;
    if (epoll_wait_guest(epoll_instance, ready_events, 0, 0) != -1 ||
        errno != EINVAL) return 327;
    errno = 0;
    if (epoll_wait_guest(-1, ready_events, 2, 0) != -1 ||
        errno != EBADF) return 328;
    if (cl(epoll_pipe[0]) != 0 || cl(epoll_pipe[1]) != 0 ||
        cl(epoll_instance) != 0) return 329;
    errno = 0;
    if (epoll_create_guest(0) != -1 || errno != EINVAL) return 330;
    errno = 0;
    if (epoll_create1_guest(0x40000000) != -1 || errno != EINVAL) return 331;
    int event_counter = eventfd_guest(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (event_counter < 3 ||
        !(fcntl_guest(event_counter, F_GETFL) & O_NONBLOCK) ||
        !(fcntl_guest(event_counter, F_GETFD) & FD_CLOEXEC)) return 305;
    uint64_t event_value = 0;
    errno = 0;
    if (rd(event_counter, &event_value, sizeof(event_value)) != -1 ||
        (errno != EAGAIN && errno != EWOULDBLOCK)) return 306;
    event_value = 5;
    if (wr(event_counter, &event_value, sizeof(event_value)) !=
        (ssize_t)sizeof(event_value)) return 307;
    event_value = 0;
    if (rd(event_counter, &event_value, sizeof(event_value)) !=
        (ssize_t)sizeof(event_value) || event_value != 5) return 308;
    if (cl(event_counter) != 0) return 309;
    int semaphore_event = eventfd_guest(2, EFD_SEMAPHORE | EFD_NONBLOCK);
    if (semaphore_event < 3) return 310;
    event_value = 0;
    if (rd(semaphore_event, &event_value, sizeof(event_value)) !=
        (ssize_t)sizeof(event_value) || event_value != 1) return 311;
    if (rd(semaphore_event, &event_value, sizeof(event_value)) !=
        (ssize_t)sizeof(event_value) || event_value != 1) return 312;
    errno = 0;
    if (rd(semaphore_event, &event_value, sizeof(event_value)) != -1 ||
        (errno != EAGAIN && errno != EWOULDBLOCK)) return 313;
    if (cl(semaphore_event) != 0) return 314;
    errno = 0;
    if (eventfd_guest(0, 0x40000000) != -1 || errno != EINVAL) return 315;
    int pipe_fds[2] = {-1, -1};
    if (pipe_guest(pipe_fds) != 0 || pipe_fds[0] < 3 || pipe_fds[1] < 3 || pipe_fds[0] == pipe_fds[1]) return 180;
    if (wr(pipe_fds[1], "pipe", 4) != 4) return 181;
    char pipe_buffer[5] = {0};
    if (rd(pipe_fds[0], pipe_buffer, 4) != 4 || strcmp(pipe_buffer, "pipe") != 0) return 182;
    if (cl(pipe_fds[0]) != 0 || cl(pipe_fds[1]) != 0) return 183;
    int ioctl_pipe[2] = {-1, -1};
    if (pipe_guest(ioctl_pipe) != 0) return 287;
    if (wr(ioctl_pipe[1], "ready", 5) != 5) return 288;
    int available_bytes = 0;
    if (ioctl_guest(ioctl_pipe[0], FIONREAD, &available_bytes) != 0 ||
        available_bytes != 5) return 289;
    char ioctl_buffer[8] = {0};
    if (rd(ioctl_pipe[0], ioctl_buffer, 5) != 5 ||
        memcmp(ioctl_buffer, "ready", 5) != 0) return 290;
    int ioctl_nonblock = 1;
    if (ioctl_guest(ioctl_pipe[0], FIONBIO, &ioctl_nonblock) != 0) return 291;
    errno = 0;
    if (rd(ioctl_pipe[0], ioctl_buffer, 1) != -1 ||
        (errno != EAGAIN && errno != EWOULDBLOCK)) return 292;
    errno = 0;
    if (ioctl_guest(ioctl_pipe[0], 0x7fffffffUL, &available_bytes) != -1 ||
        errno != ENOTTY) return 293;
    errno = 0;
    if (ioctl_guest(ioctl_pipe[0], FIONREAD, NULL) != -1 || errno != EFAULT) return 294;
    errno = 0;
    if (ioctl_guest(-1, FIONREAD, &available_bytes) != -1 || errno != EBADF) return 295;
    if (cl(ioctl_pipe[0]) != 0 || cl(ioctl_pipe[1]) != 0) return 296;
    int nonblock_pipe[2] = {-1, -1};
    if (pipe2_guest(nonblock_pipe, O_NONBLOCK | O_CLOEXEC) != 0) return 184;
    if (!(fcntl_guest(nonblock_pipe[0], F_GETFL) & O_NONBLOCK)) return 185;
    if (!(fcntl_guest(nonblock_pipe[0], F_GETFD) & FD_CLOEXEC)) return 186;
    errno = 0;
    if (rd(nonblock_pipe[0], pipe_buffer, 1) != -1 ||
        (errno != EAGAIN && errno != EWOULDBLOCK)) return 187;
    if (cl(nonblock_pipe[0]) != 0 || cl(nonblock_pipe[1]) != 0) return 188;
    errno = 0;
    if (pipe_guest(NULL) != -1 || errno != EFAULT) return 189;
    errno = 0;
    if (pipe2_guest(pipe_fds, 0x40000000) != -1 || errno != EINVAL) return 190;
    int poll_pipe[2] = {-1, -1};
    if (pipe_guest(poll_pipe) != 0) return 191;
    struct pollfd poll_entry = {poll_pipe[0], POLLIN, 0};
    if (poll_guest(&poll_entry, 1, 0) != 0 || poll_entry.revents != 0) return 192;
    if (wr(poll_pipe[1], "p", 1) != 1) return 193;
    poll_entry.revents = 0;
    if (poll_guest(&poll_entry, 1, 100) != 1 || !(poll_entry.revents & POLLIN)) return 194;
    struct pollfd invalid_poll_entry = {0x7fffffff, POLLIN, 0};
    if (poll_guest(&invalid_poll_entry, 1, -1) != 1 ||
        !(invalid_poll_entry.revents & POLLNVAL)) return 195;
    struct pollfd ignored_poll_entry = {-1, POLLIN, 0};
    if (poll_guest(&ignored_poll_entry, 1, 0) != 0 ||
        ignored_poll_entry.revents != 0) return 196;
    errno = 0;
    if (poll_guest(NULL, 1, 0) != -1 || errno != EFAULT) return 197;
    if (cl(poll_pipe[0]) != 0 || cl(poll_pipe[1]) != 0) return 198;
    int unix_pair[2] = {-1, -1};
    if (socketpair_guest(AF_UNIX, SOCK_STREAM, 0, unix_pair) != 0 ||
        unix_pair[0] < 3 || unix_pair[1] < 3 || unix_pair[0] == unix_pair[1]) return 199;
    if (wr(unix_pair[0], "ipc", 3) != 3) return 200;
    memset(pipe_buffer, 0, sizeof(pipe_buffer));
    if (rd(unix_pair[1], pipe_buffer, 3) != 3 || memcmp(pipe_buffer, "ipc", 3) != 0) return 201;
    if (send_guest(unix_pair[0], "send", 4, 0) != 4) return 221;
    memset(pipe_buffer, 0, sizeof(pipe_buffer));
    if (recv_guest(unix_pair[1], pipe_buffer, 4, 0) != 4 ||
        memcmp(pipe_buffer, "send", 4) != 0) return 222;
    if (cl(unix_pair[0]) != 0 || cl(unix_pair[1]) != 0) return 202;
    int datagram_pair[2] = {-1, -1};
    if (socketpair_guest(AF_UNIX, SOCK_DGRAM, 0, datagram_pair) != 0) return 223;
    errno = 0;
    if (recv_guest(datagram_pair[1], pipe_buffer, 1, MSG_DONTWAIT) != -1 ||
        (errno != EAGAIN && errno != EWOULDBLOCK)) return 224;
    if (sendto_guest(datagram_pair[0], "dgram", 5, 0, NULL, 0) != 5) return 225;
    memset(pipe_buffer, 0, sizeof(pipe_buffer));
    if (recvfrom_guest(datagram_pair[1], pipe_buffer, 5, 0, NULL, NULL) != 5 ||
        memcmp(pipe_buffer, "dgram", 5) != 0) return 226;
    errno = 0;
    if (send_guest(-1, "", 0, 0) != -1 || errno != EBADF) return 227;
    errno = 0;
    if (sendto_guest(datagram_pair[0], "x", 1, 0, NULL, 1) != -1 ||
        errno != EFAULT) return 228;
    errno = 0;
    if (recvfrom_guest(datagram_pair[1], pipe_buffer, 1, 0, (struct sockaddr *)pipe_buffer, NULL) != -1 ||
        errno != EFAULT) return 229;
    if (cl(datagram_pair[0]) != 0 || cl(datagram_pair[1]) != 0) return 230;
    int message_pair[2] = {-1, -1};
    if (socketpair_guest(AF_UNIX, SOCK_DGRAM, 0, message_pair) != 0) return 297;
    struct iovec message_write_iov[2] = {
        {(void *)"msg", 3}, {(void *)"vec", 3}
    };
    struct msghdr outgoing_message;
    memset(&outgoing_message, 0, sizeof(outgoing_message));
    outgoing_message.msg_iov = message_write_iov;
    outgoing_message.msg_iovlen = 2;
    if (sendmsg_guest(message_pair[0], &outgoing_message, 0) != 6) return 298;
    char message_left[4] = {0}, message_right[4] = {0};
    struct iovec message_read_iov[2] = {
        {message_left, 3}, {message_right, 3}
    };
    struct msghdr incoming_message;
    memset(&incoming_message, 0, sizeof(incoming_message));
    incoming_message.msg_iov = message_read_iov;
    incoming_message.msg_iovlen = 2;
    if (recvmsg_guest(message_pair[1], &incoming_message, 0) != 6 ||
        memcmp(message_left, "msg", 3) != 0 ||
        memcmp(message_right, "vec", 3) != 0) return 299;
    errno = 0;
    if (recvmsg_guest(message_pair[1], &incoming_message, MSG_DONTWAIT) != -1 ||
        (errno != EAGAIN && errno != EWOULDBLOCK)) return 300;
    errno = 0;
    if (sendmsg_guest(message_pair[0], NULL, 0) != -1 || errno != EFAULT) return 301;
    errno = 0;
    if (recvmsg_guest(message_pair[1], NULL, 0) != -1 || errno != EFAULT) return 302;
    errno = 0;
    if (sendmsg_guest(-1, &outgoing_message, 0) != -1 || errno != EBADF) return 303;
    if (cl(message_pair[0]) != 0 || cl(message_pair[1]) != 0) return 304;
    int nonblock_pair[2] = {-1, -1};
    if (socketpair_guest(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC,
                         0, nonblock_pair) != 0) return 203;
    if (!(fcntl_guest(nonblock_pair[0], F_GETFL) & O_NONBLOCK) ||
        !(fcntl_guest(nonblock_pair[0], F_GETFD) & FD_CLOEXEC)) return 204;
    errno = 0;
    if (rd(nonblock_pair[0], pipe_buffer, 1) != -1 ||
        (errno != EAGAIN && errno != EWOULDBLOCK)) return 205;
    if (cl(nonblock_pair[0]) != 0 || cl(nonblock_pair[1]) != 0) return 206;
    errno = 0;
    if (socketpair_guest(AF_INET, SOCK_STREAM, 0, unix_pair) != -1 ||
        errno != EAFNOSUPPORT) return 207;
    errno = 0;
    if (socketpair_guest(AF_UNIX, 0, 0, unix_pair) != -1 || errno != EINVAL) return 208;
    errno = 0;
    if (socketpair_guest(AF_UNIX, SOCK_STREAM, 0, NULL) != -1 || errno != EFAULT) return 209;
    int network_socket = socket_guest(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (network_socket < 3) return 210;
    if (!(fcntl_guest(network_socket, F_GETFL) & O_NONBLOCK) ||
        !(fcntl_guest(network_socket, F_GETFD) & FD_CLOEXEC)) return 211;
    if (cl(network_socket) != 0) return 212;
    errno = 0;
    if (socket_guest(AF_UNSPEC, SOCK_STREAM, 0) != -1 || errno != EAFNOSUPPORT) return 213;
    int udp_receiver = socket_guest(AF_INET, SOCK_DGRAM, 0);
    int udp_sender = socket_guest(AF_INET, SOCK_DGRAM, 0);
    if (udp_receiver < 3 || udp_sender < 3) return 214;
    struct sockaddr_in loopback_address;
    memset(&loopback_address, 0, sizeof(loopback_address));
    loopback_address.sin_family = AF_INET;
    loopback_address.sin_port = htons(0);
    loopback_address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind_guest(udp_receiver, (const struct sockaddr *)&loopback_address,
                   sizeof(loopback_address)) != 0) return 215;
    loopback_address.sin_port = htons(9);
    if (connect_guest(udp_sender, (const struct sockaddr *)&loopback_address,
                      sizeof(loopback_address)) != 0) return 216;
    errno = 0;
    if (bind_guest(-1, (const struct sockaddr *)&loopback_address,
                   sizeof(loopback_address)) != -1 || errno != EBADF) return 217;
    errno = 0;
    if (connect_guest(udp_sender, NULL, sizeof(loopback_address)) != -1 ||
        errno != EFAULT) return 218;
    struct sockaddr_un pathname_address;
    memset(&pathname_address, 0, sizeof(pathname_address));
    pathname_address.sun_family = AF_UNIX;
    snprintf(pathname_address.sun_path, sizeof(pathname_address.sun_path),
             "/tmp/guest-socket-escape");
    errno = 0;
    if (connect_guest(udp_sender, (const struct sockaddr *)&pathname_address,
                      (socklen_t)(offsetof(struct sockaddr_un, sun_path) +
                                  strlen(pathname_address.sun_path) + 1)) != -1 ||
        errno != EOPNOTSUPP) return 219;
    if (cl(udp_receiver) != 0 || cl(udp_sender) != 0) return 220;
    struct addrinfo resolver_hints;
    memset(&resolver_hints, 0, sizeof(resolver_hints));
    resolver_hints.ai_family = AF_INET;
    resolver_hints.ai_socktype = SOCK_STREAM;
    struct addrinfo *resolver_result = NULL;
    int resolver_status = getaddrinfo_guest("localhost", "80",
                                             &resolver_hints, &resolver_result);
    if (resolver_status != 0 || !resolver_result || !resolver_result->ai_addr)
        return 254;
    char numeric_host[64] = {0}, numeric_service[32] = {0};
    if (getnameinfo_guest(resolver_result->ai_addr,
            (socklen_t)resolver_result->ai_addrlen,
            numeric_host, sizeof(numeric_host), numeric_service,
            sizeof(numeric_service), NI_NUMERICHOST | NI_NUMERICSERV) != 0)
        return 255;
    if (strcmp(numeric_host, "127.0.0.1") != 0 ||
        strcmp(numeric_service, "80") != 0) return 256;
    freeaddrinfo_guest(resolver_result);
    if (!gai_strerror_guest(EAI_NONAME)) return 257;
    struct in_addr parsed_ipv4;
    if (inet_pton_guest(AF_INET, "127.0.0.1", &parsed_ipv4) != 1 ||
        parsed_ipv4.s_addr != htonl(INADDR_LOOPBACK)) return 258;
    char ipv4_text[INET_ADDRSTRLEN] = {0};
    if (!inet_ntop_guest(AF_INET, &parsed_ipv4, ipv4_text, sizeof(ipv4_text)) ||
        strcmp(ipv4_text, "127.0.0.1") != 0) return 259;
    if (inet_pton_guest(AF_INET, "not-an-address", &parsed_ipv4) != 0) return 260;
    struct in6_addr parsed_ipv6;
    if (inet_pton_guest(AF_INET6, "::1", &parsed_ipv6) != 1 ||
        !IN6_IS_ADDR_LOOPBACK(&parsed_ipv6)) return 261;
    char ipv6_text[INET6_ADDRSTRLEN] = {0};
    if (!inet_ntop_guest(AF_INET6, &parsed_ipv6, ipv6_text, sizeof(ipv6_text)) ||
        strcmp(ipv6_text, "::1") != 0) return 262;
    errno = 0;
    if (inet_pton_guest(AF_UNSPEC, "x", &parsed_ipv4) != -1 ||
        errno != EAFNOSUPPORT) return 263;
    struct ifaddrs *interfaces = NULL;
    if (getifaddrs_guest(&interfaces) != 0 || !interfaces) return 264;
    int found_loopback = 0;
    for (struct ifaddrs *interface = interfaces; interface; interface = interface->ifa_next)
        if (interface->ifa_name && strcmp(interface->ifa_name, "lo") == 0)
            found_loopback = 1;
    freeifaddrs_guest(interfaces);
    if (!found_loopback) return 265;
    unsigned int loopback_index = if_nametoindex_guest("lo");
    char loopback_name[IF_NAMESIZE] = {0};
    if (loopback_index == 0 ||
        !if_indextoname_guest(loopback_index, loopback_name) ||
        strcmp(loopback_name, "lo") != 0) return 266;
    errno = 0;
    if (getifaddrs_guest(NULL) != -1 || errno != EFAULT) return 267;
    errno = 0;
    if (if_nametoindex_guest(NULL) != 0 || errno != EFAULT) return 268;
    long guest_page_size = sysconf_guest(_SC_PAGESIZE);
    if (guest_page_size <= 0 || guest_page_size != getpagesize_guest())
        return 380;
    long guest_open_max = sysconf_guest(_SC_OPEN_MAX);
    if (guest_open_max <= 0) return 381;
    errno = 0;
    long unsupported_sysconf = sysconf_guest(-123456);
    if (unsupported_sysconf != -1) return 382;
    struct utsname system_identity;
    memset(&system_identity, 0, sizeof(system_identity));
    if (uname_guest(&system_identity) != 0 || !system_identity.sysname[0] ||
        !system_identity.release[0] || !system_identity.machine[0]) return 269;
    char hostname_buffer[256] = {0};
    if (gethostname_guest(hostname_buffer, sizeof(hostname_buffer)) != 0 ||
        !hostname_buffer[0] ||
        !memchr(hostname_buffer, '\0', sizeof(hostname_buffer))) return 270;
    errno = 0;
    if (uname_guest(NULL) != -1 || errno != EFAULT) return 271;
    errno = 0;
    if (gethostname_guest(NULL, sizeof(hostname_buffer)) != -1 ||
        errno != EFAULT) return 272;
    unsigned char random_bytes[32];
    memset(random_bytes, 0, sizeof(random_bytes));
    ssize_t random_count = getrandom_guest(random_bytes, sizeof(random_bytes), 0);
    if (random_count != (ssize_t)sizeof(random_bytes)) return 273;
    int nonzero_random = 0;
    for (size_t random_i = 0; random_i < sizeof(random_bytes); ++random_i)
        if (random_bytes[random_i] != 0) { nonzero_random = 1; break; }
    if (!nonzero_random) return 274;
    if (getrandom_guest(NULL, 0, 0) != 0) return 275;
    errno = 0;
    if (getrandom_guest(NULL, 1, 0) != -1 || errno != EFAULT) return 276;
    errno = 0;
    if (getrandom_guest(random_bytes, sizeof(random_bytes), 0x80000000u) != -1 ||
        errno != EINVAL) return 277;
    int tcp_server = socket_guest(AF_INET, SOCK_STREAM, 0);
    if (tcp_server < 3) return 231;
    struct sockaddr_in server_address;
    memset(&server_address, 0, sizeof(server_address));
    server_address.sin_family = AF_INET;
    server_address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    server_address.sin_port = htons(0);
    if (bind_guest(tcp_server, (const struct sockaddr *)&server_address,
                   sizeof(server_address)) != 0) return 232;
    struct sockaddr_in actual_server_address;
    socklen_t actual_server_length = sizeof(actual_server_address);
    if (getsockname_guest(tcp_server, (struct sockaddr *)&actual_server_address,
                          &actual_server_length) != 0 ||
        actual_server_address.sin_family != AF_INET ||
        actual_server_address.sin_port == 0) return 233;
    if (listen_guest(tcp_server, 2) != 0) return 234;
    int tcp_client = socket_guest(AF_INET, SOCK_STREAM, 0);
    if (tcp_client < 3 ||
        connect_guest(tcp_client, (const struct sockaddr *)&actual_server_address,
                      sizeof(actual_server_address)) != 0) return 235;
    struct sockaddr_in peer_address;
    socklen_t peer_length = sizeof(peer_address);
    if (getpeername_guest(tcp_client, (struct sockaddr *)&peer_address,
                          &peer_length) != 0 ||
        peer_address.sin_port != actual_server_address.sin_port) return 236;
    struct sockaddr_in accepted_address;
    socklen_t accepted_length = sizeof(accepted_address);
    int tcp_accepted = accept4_guest(tcp_server,
            (struct sockaddr *)&accepted_address, &accepted_length,
            SOCK_NONBLOCK | SOCK_CLOEXEC);
    if (tcp_accepted < 3) return 237;
    if (!(fcntl_guest(tcp_accepted, F_GETFL) & O_NONBLOCK) ||
        !(fcntl_guest(tcp_accepted, F_GETFD) & FD_CLOEXEC)) return 238;
    if (fcntl_guest(tcp_accepted, F_SETFL, 0) != 0) return 244;
    int keepalive = 1, keepalive_result = 0;
    if (setsockopt_guest(tcp_client, SOL_SOCKET, SO_KEEPALIVE,
                         &keepalive, sizeof(keepalive)) != 0) return 245;
    socklen_t option_length = sizeof(keepalive_result);
    if (getsockopt_guest(tcp_client, SOL_SOCKET, SO_KEEPALIVE,
                         &keepalive_result, &option_length) != 0 ||
        keepalive_result != 1) return 246;
    int nodelay = 1, nodelay_result = 0;
    if (setsockopt_guest(tcp_client, IPPROTO_TCP, TCP_NODELAY,
                         &nodelay, sizeof(nodelay)) != 0) return 247;
    option_length = sizeof(nodelay_result);
    if (getsockopt_guest(tcp_client, IPPROTO_TCP, TCP_NODELAY,
                         &nodelay_result, &option_length) != 0 ||
        nodelay_result != 1) return 248;
    errno = 0;
    if (getsockopt_guest(tcp_client, SOL_SOCKET, SO_KEEPALIVE,
                         &keepalive_result, NULL) != -1 || errno != EFAULT) return 249;
    if (send_guest(tcp_client, "tcp", 3, 0) != 3) return 239;
    memset(pipe_buffer, 0, sizeof(pipe_buffer));
    if (recv_guest(tcp_accepted, pipe_buffer, 3, 0) != 3 ||
        memcmp(pipe_buffer, "tcp", 3) != 0) return 240;
    if (shutdown_guest(tcp_client, SHUT_WR) != 0) return 250;
    if (recv_guest(tcp_accepted, pipe_buffer, 1, 0) != 0) return 251;
    errno = 0;
    if (shutdown_guest(-1, SHUT_WR) != -1 || errno != EBADF) return 252;
    errno = 0;
    if (setsockopt_guest(-1, SOL_SOCKET, SO_KEEPALIVE,
                         &keepalive, sizeof(keepalive)) != -1 ||
        errno != EBADF) return 253;
    errno = 0;
    if (accept4_guest(-1, NULL, NULL, 0) != -1 || errno != EBADF) return 241;
    errno = 0;
    if (listen_guest(-1, 1) != -1 || errno != EBADF) return 242;
    if (cl(tcp_accepted) != 0 || cl(tcp_client) != 0 || cl(tcp_server) != 0) return 243;
    if (fcntl_guest(fd, F_SETFL, O_APPEND) != 0) return 66;
    status_flags = fcntl_guest(fd, F_GETFL);
    if (status_flags < 0 || !(status_flags & O_APPEND)) return 67;
    if (fcntl_guest(fd, F_SETFL, 0) != 0) return 68;
    int fcntl_copy = fcntl_guest(fd, F_DUPFD, fd + 5);
    if (fcntl_copy < fd + 5 || titan_guest_fs_virtual_fd_count() != 2) return 69;
    if (cl(fcntl_copy) != 0 || titan_guest_fs_virtual_fd_count() != 1) return 70;
    errno = 0;
    if (fcntl_guest(-1, F_GETFL) != -1 || errno != EBADF) return 71;
    errno = 0;
    if (fcntl_guest(fd, -12345) != -1 || errno != EINVAL) return 72;
    int descriptor_flags = fcntl_guest(fd, F_GETFD);
    if (descriptor_flags < 0 || !(descriptor_flags & FD_CLOEXEC)) return 73;
    if (fcntl_guest(fd, F_SETFD, 0) != 0) return 74;
    if (fcntl_guest(fd, F_GETFD) != 0) return 75;
    if (fcntl_guest(fd, F_SETFD, FD_CLOEXEC) != 0) return 76;
    errno = 0;
    if (fcntl_guest(fd, F_SETFD, ~FD_CLOEXEC) != -1 || errno != EINVAL) return 77;
#ifdef F_DUPFD_CLOEXEC
    int cloexec_copy = fcntl_guest(fd, F_DUPFD_CLOEXEC, fd + 7);
    if (cloexec_copy < fd + 7 || titan_guest_fs_virtual_fd_count() != 2) return 78;
    if (!(fcntl_guest(cloexec_copy, F_GETFD) & FD_CLOEXEC)) return 79;
    if (cl(cloexec_copy) != 0 || titan_guest_fs_virtual_fd_count() != 1) return 80;
#endif
    memset(&guest_st,0xA5,sizeof(guest_st));
    if(fstat_guest(fd,&guest_st)!=0 || guest_st.st_size!=0 || (guest_st.st_mode & 0777)!=0600) return 35;
    if (fstat_guest(1, &guest_st) != 0 || guest_st.st_mode == 0) return 169;
    if(stat_guest("/data/save.bin",&guest_st)!=0 || guest_st.st_size!=0 || (guest_st.st_mode & 0777)!=0600) return 36;
    if (fstatat_guest(AT_FDCWD, "/data/save.bin", &guest_st, 0) != 0 ||
        guest_st.st_size != 0 || (guest_st.st_mode & 0777) != 0600) return 128;
    if (fstatat_guest(AT_FDCWD, "/data/save.bin", &guest_st, AT_SYMLINK_NOFOLLOW) != 0) return 129;
    errno = 0;
    if (fstatat_guest(0, "/data/save.bin", &guest_st, 0) != -1 || errno != EBADF) return 130;
    errno = 0;
    if (fstatat_guest(AT_FDCWD, "/data/save.bin", &guest_st, AT_EMPTY_PATH) != -1 || errno != EINVAL) return 131;
    errno = 0;
    if (fstatat_guest(AT_FDCWD, "../secret", &guest_st, 0) != -1 || errno != EACCES) return 132;
    errno = 0;
    if (fstatat_guest(AT_FDCWD, "/final-escape", &guest_st, 0) != -1 || errno != ELOOP) return 133;
    if (truncate_guest("/data/save.bin", 4) != 0) return 81;
    if (fstat_guest(fd, &guest_st) != 0 || guest_st.st_size != 4) return 82;
    if (truncate64_guest("/data/save.bin", 0) != 0) return 83;
    if (fstat_guest(fd, &guest_st) != 0 || guest_st.st_size != 0) return 84;
    errno = 0;
    int ftruncate_result = ftruncate_guest(fd, 6);
    if (ftruncate_result != 0) return 100 + (errno & 0x7f);
    if (fstat_guest(fd, &guest_st) != 0 || guest_st.st_size != 6) return 98;
    if (ftruncate64_guest(fd, 0x80000010LL) != 0) return 99;
    if (fstat_guest(fd, &guest_st) != 0 || guest_st.st_size != 0x80000010LL) return 100;
    errno = 0;
    if (ftruncate64_guest(fd, -1) == 0 || errno != EINVAL) return 101;
    errno = 0;
    if (ftruncate64_guest(-1, 0) == 0 || errno != EBADF) return 102;
    if (ftruncate_guest(fd, 0) != 0) return 103;
    errno = 0;
    if (truncate64_guest("/data/save.bin", -1) == 0 || errno != EINVAL) return 85;
    errno = 0;
    if (truncate_guest("../secret", 0) == 0 || errno != EACCES) return 86;
    errno = 0;
    if (truncate_guest("/final-escape", 0) == 0 || errno != ELOOP) return 87;
    if(guest_st.st_ino==0 || guest_st.st_dev==0) return 37;
    errno=0;
    if(stat_guest("../secret",&guest_st)==0 || errno!=EACCES) return 38;
    errno=0;
    if(stat_guest("/final-escape",&guest_st)==0 || errno!=ELOOP) return 39;
    errno=0;
    if(fstat_guest(-1,&guest_st)==0 || errno!=EBADF) return 40;
    errno=0;
    if(fstat_guest(fd,NULL)==0 || errno!=EFAULT) return 41;
    void *dir = dir_open("/data");
    if (!dir) { fprintf(stderr,"opendir failed errno=%d\\n",errno); return 42; }
    errno = 0;
    long start_cookie = dir_tell(dir);
    if (start_cookie < 0) return 56;
    TitanAndroidDirent32 *first_entry = dir_read(dir);
    if (!first_entry) return 57;
    char first_name[256];
    snprintf(first_name, sizeof(first_name), "%s", first_entry->d_name);
    errno = 0;
    long after_first_cookie = dir_tell(dir);
    if (after_first_cookie == -1L && errno != 0) { fprintf(stderr, "telldir after readdir failed errno=%d\\n", errno); return 58; }
    dir_rewind(dir);
    long rewound_cookie = dir_tell(dir);
    if (rewound_cookie != start_cookie) return 59;
    first_entry = dir_read(dir);
    if (!first_entry || strcmp(first_entry->d_name, first_name) != 0) return 60;
    dir_seek(dir, after_first_cookie);
    long sought_cookie = dir_tell(dir);
    if (sought_cookie != after_first_cookie) return 61;
    dir_rewind(dir); /* Restore the stream before the original full enumeration test. */
    int saw_save = 0;
    TitanAndroidDirent32 *entry = NULL;
    for (int i=0; i<64; ++i) {
        errno = 0;
        entry = dir_read(dir);
        if (!entry) {
            if (errno != 0) return 43;
            break;
        }
        if (entry->d_reclen < offsetof(TitanAndroidDirent32,d_name) + strlen(entry->d_name) + 1 || entry->d_name[255] != '\0') return 44;
        if (!strcmp(entry->d_name,"save.bin")) saw_save = 1;
    }
    if (!saw_save) return 45;
    void *stale_dir = dir;
    if (dir_close(dir) != 0) return 46;
    errno = 0;
    if (dir_read(stale_dir) != NULL || errno != EBADF) return 47;
    errno = 0;
    if (dir_tell(stale_dir) != -1L || errno != EBADF) return 62;
    errno = 0;
    dir_rewind(stale_dir);
    if (errno != EBADF) return 63;
    errno = 0;
    dir_seek(stale_dir, 0L);
    if (errno != EBADF) return 64;
    errno = 0;
    if (dir_close(stale_dir) == 0 || errno != EBADF) return 48;
    void *root_dir = dir_open("/");
    if (!root_dir) return 49;
    errno = 0;
    if (dir_read(stale_dir) != NULL || errno != EBADF) return 54;
    if (dir_close(root_dir) != 0) return 50;
    void *trailing_dir = dir_open("/data/");
    if (!trailing_dir || dir_close(trailing_dir) != 0) return 55;
    errno = 0;
    if (dir_open("../secret") != NULL || errno != EACCES) return 51;
    errno = 0;
    if (dir_open("/final-escape") != NULL || !(errno==ENOTDIR || errno==ELOOP)) return 52;
    errno = 0;
    if (dir_read((void *)(uintptr_t)0x1234) != NULL || errno != EBADF) return 53;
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
    int lock_fd_a = op("/data/lock.bin", O_CREAT | O_RDWR | O_TRUNC, (mode_t)0600);
    int lock_fd_b = op("/data/lock.bin", O_RDWR, (mode_t)0600);
    if (lock_fd_a < 3 || lock_fd_b < 3) return 278;
    if (flock_guest(lock_fd_a, LOCK_EX | LOCK_NB) != 0) return 279;
    errno = 0;
    if (flock_guest(lock_fd_b, LOCK_EX | LOCK_NB) != -1 ||
        (errno != EWOULDBLOCK && errno != EAGAIN)) return 280;
    if (flock_guest(lock_fd_a, LOCK_UN) != 0) return 281;
    if (flock_guest(lock_fd_b, LOCK_EX | LOCK_NB) != 0) return 282;
    if (flock_guest(lock_fd_b, LOCK_UN) != 0) return 283;
    errno = 0;
    if (flock_guest(lock_fd_a, 0x40000000) != -1 || errno != EINVAL) return 284;
    errno = 0;
    if (flock_guest(-1, LOCK_EX) != -1 || errno != EBADF) return 285;
    if (cl(lock_fd_a) != 0 || cl(lock_fd_b) != 0) return 286;
    int vector_fd = op("/data/vectors.bin", O_CREAT | O_RDWR | O_TRUNC, (mode_t)0600);
    if (vector_fd < 3) return 154;
    struct iovec write_vectors[2] = {{(void *)"vec", 3}, {(void *)"tor", 3}};
    if (wrv(vector_fd, write_vectors, 2) != 6) return 155;
    if (sk(vector_fd, 0, SEEK_SET) != 0) return 156;
    char vector_left[4] = {0}, vector_right[4] = {0};
    struct iovec read_vectors[2] = {{vector_left, 3}, {vector_right, 3}};
    if (rdv(vector_fd, read_vectors, 2) != 6 ||
        strcmp(vector_left, "vec") != 0 || strcmp(vector_right, "tor") != 0) return 157;
    errno = 0;
    if (rdv(-1, read_vectors, 2) != -1 || errno != EBADF) return 158;
    errno = 0;
    if (rdv(vector_fd, read_vectors, -1) != -1 || errno != EINVAL) return 160;
    errno = 0;
    if (wrv(vector_fd, write_vectors, IOV_MAX + 1) != -1 || errno != EINVAL) return 161;
    errno = 0;
    if (rdv(vector_fd, NULL, 1) != -1 || errno != EFAULT) return 162;
    if (wrv(vector_fd, NULL, 0) != 0) return 163;
    errno = 0;
    if (isatty_guest(vector_fd) != 0 || errno != ENOTTY) return 164;
    errno = 0;
    if (isatty_guest(-1) != 0 || errno != EBADF) return 165;
    if (cl(vector_fd) != 0) return 159;
    if(ac("/data/save.bin",F_OK)!=0 || ac("/data/save.bin",R_OK)!=0) return 15;
    char link_target[512] = {0};
    if (symlink_guest("data/save.bin", "/guest-link") != 0) return 115;
    memset(link_target, 0, sizeof(link_target));
    ssize_t created_link_length = readlink_guest("/guest-link", link_target, sizeof(link_target));
    if (created_link_length != (ssize_t)strlen("data/save.bin") ||
        memcmp(link_target, "data/save.bin", (size_t)created_link_length) != 0) return 116;
    if (symlinkat_guest("data/save.bin", AT_FDCWD, "/guest-link-at") != 0) return 117;
    errno = 0;
    if (symlink_guest("target", "../outside-link") != -1 || errno != EACCES) return 118;
    errno = 0;
    if (symlinkat_guest("target", 0, "/bad-dirfd-link") != -1 || errno != EBADF) return 119;
    errno = 0;
    if (symlink_guest("target", "/guest-link") != -1 || errno != EEXIST) return 120;
    ssize_t link_length = readlink_guest("/final-escape", link_target, sizeof(link_target));
    if (link_length != (ssize_t)strlen(outside_file) ||
        memcmp(link_target, outside_file, (size_t)link_length) != 0) return 110;
    memset(link_target, 0, sizeof(link_target));
    link_length = readlinkat_guest(AT_FDCWD, "/final-escape", link_target, sizeof(link_target));
    if (link_length != (ssize_t)strlen(outside_file) ||
        memcmp(link_target, outside_file, (size_t)link_length) != 0) return 111;
    errno = 0;
    if (readlinkat_guest(0, "/final-escape", link_target, sizeof(link_target)) != -1 || errno != EBADF) return 112;
    errno = 0;
    if (readlink_guest("../secret", link_target, sizeof(link_target)) != -1 || errno != EACCES) return 113;
    errno = 0;
    if (readlink_guest("/data/save.bin", link_target, sizeof(link_target)) != -1 || errno != EINVAL) return 114;
    if (faccessat_guest(AT_FDCWD, "/data/save.bin", F_OK, 0) != 0) return 104;
    if (faccessat_guest(AT_FDCWD, "/data/save.bin", R_OK, 0) != 0) return 105;
    errno = 0;
    if (faccessat_guest(AT_FDCWD, "../secret", F_OK, 0) == 0 || errno != EACCES) return 106;
    errno = 0;
    if (faccessat_guest(AT_FDCWD, "/final-escape", F_OK, 0) == 0 || errno != ELOOP) return 107;
    errno = 0;
    if (faccessat_guest(AT_FDCWD, "/data/save.bin", F_OK, AT_EACCESS) == 0 || errno != EINVAL) return 108;
    errno = 0;
    if (faccessat_guest(0, "/data/save.bin", F_OK, 0) == 0 || errno != EBADF) return 109;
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
    if (mkdir_guest("/data/ops", 0700) != 0) return 88;
    int ops_fd = op("/data/ops/source.bin", O_CREAT | O_WRONLY | O_TRUNC, (mode_t)0600);
    if (ops_fd < 3 || wr(ops_fd, "ops", 3) != 3 || cl(ops_fd) != 0) return 89;
    if (rename_guest("/data/ops/source.bin", "/data/ops/renamed.bin") != 0) return 90;
    if (ac("/data/ops/source.bin", F_OK) == 0 || errno != ENOENT) return 91;
    if (ac("/data/ops/renamed.bin", F_OK) != 0) return 92;
    if (unlink_guest("/data/ops/renamed.bin") != 0) return 93;
    if (rmdir_guest("/data/ops") != 0) return 94;
    if (mkdirat_guest(AT_FDCWD, "/data/ops-at", 0700) != 0) return 134;
    int at_fd = op("/data/ops-at/old.bin", O_CREAT | O_WRONLY | O_TRUNC, (mode_t)0600);
    if (at_fd < 3 || wr(at_fd, "at", 2) != 2 || cl(at_fd) != 0) return 135;
    if (renameat_guest(AT_FDCWD, "/data/ops-at/old.bin", AT_FDCWD, "/data/ops-at/new.bin") != 0) return 136;
    if (ac("/data/ops-at/new.bin", F_OK) != 0) return 137;
    if (link_guest("/data/save.bin", "/data/save-hardlink") != 0) return 145;
    TitanAndroidStat32 link_stat;
    if (stat_guest("/data/save-hardlink", &link_stat) != 0) return 146;
    if (linkat_guest(AT_FDCWD, "/data/save.bin", AT_FDCWD, "/data/save-hardlink-at", 0) != 0) return 147;
    errno = 0;
    if (linkat_guest(AT_FDCWD, "/data/save.bin", AT_FDCWD, "/data/no-follow", AT_SYMLINK_FOLLOW) != -1 || errno != EINVAL) return 148;
    errno = 0;
    if (linkat_guest(0, "/data/save.bin", AT_FDCWD, "/data/bad-link", 0) != -1 || errno != EBADF) return 149;
    errno = 0;
    if (link_guest("../secret", "/data/escape-link") != -1 || errno != EACCES) return 150;
    errno = 0;
    if (renameat2_guest(AT_FDCWD, "/data/ops-at/new.bin", AT_FDCWD, "/data/ops-at/final.bin", 1) != -1 || errno != EINVAL) return 151;
    if (renameat2_guest(AT_FDCWD, "/data/ops-at/new.bin", AT_FDCWD, "/data/ops-at/final.bin", 0) != 0) return 152;
    if (renameat2_guest(AT_FDCWD, "/data/ops-at/final.bin", AT_FDCWD, "/data/ops-at/new.bin", 0) != 0) return 153;
    if (unlinkat_guest(AT_FDCWD, "/data/ops-at/new.bin", 0) != 0) return 138;
    if (unlinkat_guest(AT_FDCWD, "/data/ops-at", AT_REMOVEDIR) != 0) return 139;
    errno = 0;
    if (mkdirat_guest(0, "/data/bad", 0700) != -1 || errno != EBADF) return 140;
    errno = 0;
    if (unlinkat_guest(AT_FDCWD, "/data/save.bin", AT_REMOVEDIR) != -1 || errno != ENOTDIR) return 141;
    errno = 0;
    if (unlinkat_guest(AT_FDCWD, "/data/save.bin", AT_REMOVEDIR | 0x4000) != -1 || errno != EINVAL) return 142;
    errno = 0;
    if (renameat_guest(0, "/data/save.bin", AT_FDCWD, "/data/x") != -1 || errno != EBADF) return 143;
    errno = 0;
    if (unlinkat_guest(AT_FDCWD, "../escape", 0) != -1 || errno != EACCES) return 144;
    errno = 0;
    if (mkdir_guest("../escape", 0700) == 0 || errno != EACCES) return 95;
    errno = 0;
    if (unlink_guest("/final-escape") != 0) { fprintf(stderr, "unlink final symlink failed errno=%d\\n", errno); return 96; }
    if(titan_guest_fs_virtual_fd_count()!=0) return 14;
    titan_guest_fs_shutdown();
    unlink(outside_file); rmdir(outside); unlink(linkpath); unlink(final_link);
    snprintf(path,sizeof(path),"%s/data/openat.bin",root); unlink(path);
    snprintf(path,sizeof(path),"%s/data/save.bin",root); unlink(path);
    snprintf(path,sizeof(path),"%s/data/replace.bin",root); unlink(path);
    snprintf(path,sizeof(path),"%s/data/save-hardlink",root); unlink(path);
    snprintf(path,sizeof(path),"%s/data/save-hardlink-at",root); unlink(path);
    snprintf(path,sizeof(path),"%s/data",root); rmdir(path); rmdir(root);
    puts("Titan guest filesystem sandbox/virtual-FD test: PASS");
    return 0;
}
