#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include "titan_guest_fs.h"
#include "titan_platform_imports.h"

#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <limits.h>
#include <netinet/in.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <poll.h>
#include <dirent.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/inotify.h>
#include <sys/socket.h>
#include <sys/eventfd.h>
#include <sys/epoll.h>
#include <sys/timerfd.h>
#include <sys/random.h>
#include <sys/un.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/utsname.h>
#include <sys/uio.h>
#include <unistd.h>

static ssize_t TITAN_GUEST_ABI guest_read(int fd, void *buffer, size_t count);
static ssize_t TITAN_GUEST_ABI guest_write(int fd, const void *buffer, size_t count);
static int TITAN_GUEST_ABI guest_close(int fd);
static off_t TITAN_GUEST_ABI guest_lseek(int fd, off_t offset, int whence);
static int guest_openat_impl(int guest_dirfd, const char *path, int flags, mode_t mode);


#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif
#ifndef O_NOFOLLOW
#error "Titan guest filesystem requires O_NOFOLLOW for sandbox safety"
#endif
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
#ifndef IOV_MAX
#define IOV_MAX 1024
#endif

#define TITAN_GUEST_FD_BASE 3
#define TITAN_GUEST_FD_CAPACITY 256

#define TITAN_GUEST_DIR_CAPACITY 32
#define TITAN_GUEST_DIR_TOKEN_BASE ((uintptr_t)0x54490000u)

typedef struct TitanGuestDirSlot {
    DIR *host_dir;
    TitanAndroidDirent32 entry;
    uint16_t generation;
} TitanGuestDirSlot;

static TitanGuestDirSlot g_guest_dirs[TITAN_GUEST_DIR_CAPACITY];
static int g_root_fd = -1;
static int g_guest_fds[TITAN_GUEST_FD_CAPACITY];
static atomic_flag g_fd_lock = ATOMIC_FLAG_INIT;

/* Forward declarations used by the epoll wrappers defined before the
 * descriptor-table helpers. */
static int guest_host_fd_locked(int guest_fd);
static int duplicate_guest_fd(int guest_fd);

static void fd_lock(void) {
    while (atomic_flag_test_and_set_explicit(&g_fd_lock, memory_order_acquire)) {}
}
static void fd_unlock(void) {
    atomic_flag_clear_explicit(&g_fd_lock, memory_order_release);
}

int titan_guest_fs_init(const char *root_directory) {
    struct stat st;
    int fd;
    if (!root_directory || !root_directory[0]) { errno = EINVAL; return -1; }
    fd = open(root_directory, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0) return -1;
    if (fstat(fd, &st) != 0 || !S_ISDIR(st.st_mode)) {
        int saved = errno ? errno : ENOTDIR;
        close(fd);
        errno = saved;
        return -1;
    }
    fd_lock();
    if (g_root_fd >= 0) {
        fd_unlock();
        close(fd);
        errno = EBUSY;
        return -1;
    }
    for (size_t i = 0; i < TITAN_GUEST_FD_CAPACITY; ++i) g_guest_fds[i] = -1;
    g_root_fd = fd;
    fd_unlock();
    return 0;
}

void titan_guest_fs_shutdown(void) {
    fd_lock();
    for (size_t i = 0; i < TITAN_GUEST_DIR_CAPACITY; ++i) {
        if (g_guest_dirs[i].host_dir) closedir(g_guest_dirs[i].host_dir);
        g_guest_dirs[i].host_dir = NULL;
        memset(&g_guest_dirs[i].entry, 0, sizeof(g_guest_dirs[i].entry));
    }
    for (size_t i = 0; i < TITAN_GUEST_FD_CAPACITY; ++i) {
        if (g_guest_fds[i] >= 0) close(g_guest_fds[i]);
        g_guest_fds[i] = -1;
    }
    if (g_root_fd >= 0) close(g_root_fd);
    g_root_fd = -1;
    fd_unlock();
}

int titan_guest_fs_is_ready(void) {
    int ready;
    fd_lock(); ready = g_root_fd >= 0; fd_unlock();
    return ready;
}

size_t titan_guest_fs_virtual_fd_count(void) {
    size_t count = 0;
    fd_lock();
    for (size_t i = 0; i < TITAN_GUEST_FD_CAPACITY; ++i)
        if (g_guest_fds[i] >= 0) ++count;
    fd_unlock();
    return count;
}

/* Resolve only the parent directory. Every traversed component is opened as
 * a directory with O_NOFOLLOW, so symlinks cannot redirect outside the root.
 * Absolute Android paths are treated as root-relative paths. Dot components
 * and parent traversal are rejected instead of normalized. */
static int resolve_parent(const char *path, int *parent_out,
                          char leaf[PATH_MAX]) {
    char copy[PATH_MAX];
    char *save = NULL, *part, *next;
    int current = -1;
    size_t length;
    if (!path || !parent_out || !leaf) { errno = EINVAL; return -1; }
    length = strnlen(path, sizeof(copy));
    if (length == 0 || length >= sizeof(copy)) { errno = length ? ENAMETOOLONG : EINVAL; return -1; }
    if (path[length - 1] == '/') { errno = EINVAL; return -1; }
    memcpy(copy, path, length + 1);
    fd_lock();
    if (g_root_fd < 0) { fd_unlock(); errno = ENODEV; return -1; }
    current = dup(g_root_fd);
    fd_unlock();
    if (current < 0) return -1;

    part = strtok_r(copy, "/", &save);
    if (!part) { close(current); errno = EINVAL; return -1; }
    for (;;) {
        next = strtok_r(NULL, "/", &save);
        if (!strcmp(part, ".") || !strcmp(part, "..")) {
            close(current); errno = EACCES; return -1;
        }
        if (!next) {
            size_t n = strlen(part);
            if (n == 0 || n >= PATH_MAX) { close(current); errno = ENAMETOOLONG; return -1; }
            memcpy(leaf, part, n + 1);
            *parent_out = current;
            return 0;
        }
        int child = openat(current, part,
                           O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        if (child < 0) { int saved_errno = errno; close(current); errno = saved_errno; return -1; }
        close(current);
        current = child;
        part = next;
    }
}

static int allocate_guest_fd(int host_fd) {
    int result = -1;
    fd_lock();
    if (g_root_fd < 0) {
        errno = ENODEV;
    } else {
        for (size_t i = 0; i < TITAN_GUEST_FD_CAPACITY; ++i) {
            if (g_guest_fds[i] < 0) {
                g_guest_fds[i] = host_fd;
                result = TITAN_GUEST_FD_BASE + (int)i;
                break;
            }
        }
        if (result < 0) errno = EMFILE;
    }
    fd_unlock();
    if (result < 0) close(host_fd);
    return result;
}

/* Allocate both ends together so failed pair creation cannot leak one FD. */
static int allocate_guest_fd_pair(int host_fds[2], int guest_fds[2]) {
    int slots[2] = {-1, -1};
    int found = 0, result = -1, saved_errno = 0;
    fd_lock();
    if (g_root_fd < 0) {
        errno = ENODEV;
    } else {
        for (int i = 0; i < TITAN_GUEST_FD_CAPACITY && found < 2; ++i)
            if (g_guest_fds[i] < 0) slots[found++] = i;
        if (found == 2) {
            g_guest_fds[slots[0]] = host_fds[0];
            g_guest_fds[slots[1]] = host_fds[1];
            guest_fds[0] = TITAN_GUEST_FD_BASE + slots[0];
            guest_fds[1] = TITAN_GUEST_FD_BASE + slots[1];
            host_fds[0] = host_fds[1] = -1;
            result = 0;
        } else {
            errno = EMFILE;
        }
    }
    if (result != 0) saved_errno = errno;
    fd_unlock();
    if (host_fds[0] >= 0) close(host_fds[0]);
    if (host_fds[1] >= 0) close(host_fds[1]);
    if (result != 0) errno = saved_errno;
    return result;
}

static int guest_pipe2(int guest_fds[2], int flags) {
    int host_fds[2] = {-1, -1};
    if (!guest_fds) { errno = EFAULT; return -1; }
    if (flags & ~(O_CLOEXEC | O_NONBLOCK)) { errno = EINVAL; return -1; }
    if (pipe2(host_fds, flags) != 0) return -1;
    return allocate_guest_fd_pair(host_fds, guest_fds);
}
static int TITAN_GUEST_ABI guest_pipe(int guest_fds[2]) {
    return guest_pipe2(guest_fds, 0);
}
static int TITAN_GUEST_ABI guest_pipe2_export(int guest_fds[2], int flags) {
    return guest_pipe2(guest_fds, flags);
}
static int TITAN_GUEST_ABI guest_epoll_create(int size) {
    int host_fd;
    if (size <= 0) { errno = EINVAL; return -1; }
    host_fd = epoll_create(size);
    if (host_fd < 0) return -1;
    return allocate_guest_fd(host_fd);
}
static int TITAN_GUEST_ABI guest_epoll_create1(int flags) {
    int host_fd;
    if (flags & ~EPOLL_CLOEXEC) { errno = EINVAL; return -1; }
    host_fd = epoll_create1(flags);
    if (host_fd < 0) return -1;
    return allocate_guest_fd(host_fd);
}

static int TITAN_GUEST_ABI guest_epoll_ctl(int epfd, int operation, int fd,
                                            struct epoll_event *event) {
    int host_epfd, host_fd = -1, result;
    if (operation != EPOLL_CTL_ADD && operation != EPOLL_CTL_MOD &&
        operation != EPOLL_CTL_DEL) { errno = EINVAL; return -1; }
    if (operation != EPOLL_CTL_DEL && !event) { errno = EFAULT; return -1; }
    fd_lock();
    host_epfd = guest_host_fd_locked(epfd);
    if (host_epfd < 0) {
        fd_unlock();
        errno = EBADF;
        return -1;
    }
    host_fd = (fd >= 0 && fd <= 2) ? fd : guest_host_fd_locked(fd);
    if (host_fd < 0) {
        fd_unlock();
        errno = EBADF;
        return -1;
    }
    result = epoll_ctl(host_epfd, operation, host_fd, event);
    fd_unlock();
    return result;
}

static int TITAN_GUEST_ABI guest_epoll_wait(int epfd,
        struct epoll_event *events, int maxevents, int timeout) {
    int host_epfd, result, saved_errno;
    if (!events) { errno = EFAULT; return -1; }
    if (maxevents <= 0 || timeout < -1) { errno = EINVAL; return -1; }
    host_epfd = duplicate_guest_fd(epfd);
    if (host_epfd < 0) return -1;
    result = epoll_wait(host_epfd, events, maxevents, timeout);
    saved_errno = errno;
    close(host_epfd);
    errno = saved_errno;
    return result;
}

static int TITAN_GUEST_ABI guest_timerfd_create(int clock_id, int flags) {
    int host_fd;
    if (flags & ~(TFD_CLOEXEC | TFD_NONBLOCK)) { errno = EINVAL; return -1; }
    host_fd = timerfd_create(clock_id, flags);
    if (host_fd < 0) return -1;
    return allocate_guest_fd(host_fd);
}

static int TITAN_GUEST_ABI guest_timerfd_settime(int fd, int flags,
        const struct itimerspec *new_value, struct itimerspec *old_value) {
    int host_fd, result, saved_errno;
    if (!new_value) { errno = EFAULT; return -1; }
    if (flags & ~(TFD_TIMER_ABSTIME | TFD_TIMER_CANCEL_ON_SET)) {
        errno = EINVAL; return -1;
    }
    host_fd = duplicate_guest_fd(fd);
    if (host_fd < 0) return -1;
    result = timerfd_settime(host_fd, flags, new_value, old_value);
    saved_errno = errno;
    close(host_fd);
    errno = saved_errno;
    return result;
}

static int TITAN_GUEST_ABI guest_timerfd_gettime(int fd,
                                                  struct itimerspec *current) {
    int host_fd, result, saved_errno;
    if (!current) { errno = EFAULT; return -1; }
    host_fd = duplicate_guest_fd(fd);
    if (host_fd < 0) return -1;
    result = timerfd_gettime(host_fd, current);
    saved_errno = errno;
    close(host_fd);
    errno = saved_errno;
    return result;
}

static int TITAN_GUEST_ABI guest_memfd_create(const char *name,
                                                     unsigned int flags) {
    int host_fd;
    if (flags & ~(MFD_CLOEXEC | MFD_ALLOW_SEALING)) {
        errno = EINVAL;
        return -1;
    }
    host_fd = memfd_create(name, flags);
    if (host_fd < 0) return -1;
    return allocate_guest_fd(host_fd);
}

static int TITAN_GUEST_ABI guest_eventfd(unsigned int initial_value,
                                               int flags) {
    int host_fd;
    if (flags & ~(EFD_CLOEXEC | EFD_NONBLOCK | EFD_SEMAPHORE)) {
        errno = EINVAL;
        return -1;
    }
    host_fd = eventfd(initial_value, flags);
    if (host_fd < 0) return -1;
    return allocate_guest_fd(host_fd);
}

static int TITAN_GUEST_ABI guest_socket(int domain, int type, int protocol) {
    int host_fd;
    if (domain != AF_UNIX && domain != AF_INET && domain != AF_INET6) {
        errno = EAFNOSUPPORT;
        return -1;
    }
    host_fd = socket(domain, type, protocol);
    if (host_fd < 0) return -1;
    return allocate_guest_fd(host_fd);
}

static int TITAN_GUEST_ABI guest_socketpair(int domain, int type, int protocol,
                                             int guest_fds[2]) {
    int host_fds[2] = {-1, -1};
    int base_type = type & ~(SOCK_CLOEXEC | SOCK_NONBLOCK);
    if (!guest_fds) { errno = EFAULT; return -1; }
    if (domain != AF_UNIX) { errno = EAFNOSUPPORT; return -1; }
    if (base_type != SOCK_STREAM && base_type != SOCK_DGRAM &&
        base_type != SOCK_SEQPACKET) { errno = EINVAL; return -1; }
    if (socketpair(domain, type, protocol, host_fds) != 0) return -1;
    return allocate_guest_fd_pair(host_fds, guest_fds);
}

static int guest_host_fd_locked(int guest_fd) {
    int index = guest_fd - TITAN_GUEST_FD_BASE;
    if (index < 0 || index >= TITAN_GUEST_FD_CAPACITY ||
        g_guest_fds[index] < 0) return -1;
    return g_guest_fds[index];
}

/* Duplicate a translated socket FD so blocking connect never holds the
 * global guest-FD table lock and concurrent close cannot recycle the handle. */
static int duplicate_guest_fd(int guest_fd) {
    int host_fd, copy;
    fd_lock();
    host_fd = (guest_fd >= 0 && guest_fd <= 2) ? guest_fd :
              guest_host_fd_locked(guest_fd);
    if (host_fd < 0) {
        fd_unlock();
        errno = EBADF;
        return -1;
    }
    copy = dup(host_fd);
    fd_unlock();
    return copy;
}

int titan_guest_fs_adopt_host_fd(int host_fd) {
    if (host_fd < 0) { errno = EBADF; return -1; }
    return allocate_guest_fd(host_fd);
}

int titan_guest_fs_duplicate_host_fd(int guest_fd) {
    return duplicate_guest_fd(guest_fd);
}

int titan_guest_fs_openat_guest(int guest_dirfd, const char *path, int flags,
                                unsigned int mode) {
    return guest_openat_impl(guest_dirfd, path, flags, (mode_t)mode);
}
long titan_guest_fs_read_guest(int guest_fd, void *buffer, size_t count) {
    return (long)guest_read(guest_fd, buffer, count);
}
long titan_guest_fs_write_guest(int guest_fd, const void *buffer, size_t count) {
    return (long)guest_write(guest_fd, buffer, count);
}
long long titan_guest_fs_lseek_guest(int guest_fd, long long offset, int whence) {
    return (long long)guest_lseek(guest_fd, (off_t)offset, whence);
}
int titan_guest_fs_close_guest(int guest_fd) {
    return guest_close(guest_fd);
}

static int TITAN_GUEST_ABI guest_inotify_init1(int flags) {
    int host_fd;
    if (flags & ~(IN_CLOEXEC | IN_NONBLOCK)) { errno = EINVAL; return -1; }
    host_fd = inotify_init1(flags);
    if (host_fd < 0) return -1;
    return allocate_guest_fd(host_fd);
}
static int TITAN_GUEST_ABI guest_inotify_init(void) {
    return guest_inotify_init1(0);
}

static int TITAN_GUEST_ABI guest_inotify_add_watch(int fd,
        const char *guest_path, uint32_t mask) {
    char leaf[PATH_MAX], proc_path[64];
    int parent = -1, pinned_fd = -1, notify_fd = -1;
    int result = -1, saved_errno = 0;
    struct stat target_stat;

    if (!guest_path) { errno = EFAULT; return -1; }
    if (resolve_parent(guest_path, &parent, leaf) != 0) return -1;
    pinned_fd = openat(parent, leaf, O_PATH | O_NOFOLLOW | O_CLOEXEC);
    saved_errno = errno;
    close(parent);
    if (pinned_fd < 0) { errno = saved_errno; return -1; }
    if (fstat(pinned_fd, &target_stat) != 0) {
        saved_errno = errno;
        close(pinned_fd);
        errno = saved_errno;
        return -1;
    }
    if (S_ISLNK(target_stat.st_mode)) {
        close(pinned_fd);
        errno = ELOOP;
        return -1;
    }
    int written = snprintf(proc_path, sizeof(proc_path),
                           "/proc/self/fd/%d", pinned_fd);
    if (written < 0 || (size_t)written >= sizeof(proc_path)) {
        close(pinned_fd);
        errno = ENAMETOOLONG;
        return -1;
    }
    notify_fd = duplicate_guest_fd(fd);
    if (notify_fd >= 0) {
        /* We pinned a non-symlink object beneath the sandbox; the host procfd
         * path refers to that exact object, not a guest-controlled pathname. */
        /* IN_DONT_FOLLOW is redundant after pinning and would apply to the
         * procfd magic link instead of the already-validated guest object. */
        result = inotify_add_watch(notify_fd, proc_path,
                                   mask & ~((uint32_t)IN_DONT_FOLLOW));
        saved_errno = errno;
    } else {
        saved_errno = errno;
    }
    if (notify_fd >= 0) close(notify_fd);
    close(pinned_fd);
    errno = saved_errno;
    return result;
}

static int TITAN_GUEST_ABI guest_inotify_rm_watch(int fd, int watch_descriptor) {
    int notify_fd, result, saved_errno;
    notify_fd = duplicate_guest_fd(fd);
    if (notify_fd < 0) return -1;
    result = inotify_rm_watch(notify_fd, watch_descriptor);
    saved_errno = errno;
    close(notify_fd);
    errno = saved_errno;
    return result;
}

static int TITAN_GUEST_ABI guest_mlock(const void *address, size_t length) {
    return mlock(address, length);
}
static int TITAN_GUEST_ABI guest_munlock(const void *address, size_t length) {
    return munlock(address, length);
}
static int TITAN_GUEST_ABI guest_mincore(void *address, size_t length,
                                         unsigned char *vector) {
    if (!vector && length != 0) { errno = EFAULT; return -1; }
    return mincore(address, length, vector);
}

static void *TITAN_GUEST_ABI guest_mremap(void *old_address,
        size_t old_size, size_t new_size, int flags, ...) {
    int allowed = MREMAP_MAYMOVE | MREMAP_FIXED;
    if (flags & ~allowed) { errno = EINVAL; return MAP_FAILED; }
    if ((flags & MREMAP_FIXED) && !(flags & MREMAP_MAYMOVE)) {
        errno = EINVAL;
        return MAP_FAILED;
    }
    if (flags & MREMAP_FIXED) {
        void *new_address;
        va_list ap;
        va_start(ap, flags);
        new_address = va_arg(ap, void *);
        va_end(ap);
        if (!new_address) { errno = EFAULT; return MAP_FAILED; }
        return mremap(old_address, old_size, new_size, flags, new_address);
    }
    return mremap(old_address, old_size, new_size, flags);
}

static void *TITAN_GUEST_ABI guest_mmap_common(void *address, size_t length,
        int protection, int flags, int fd, int64_t offset, int page_offset) {
    int host_fd = -1, saved_errno;
    void *result;
    int anonymous_mapping = 0;
#ifdef MAP_ANONYMOUS
    anonymous_mapping = (flags & MAP_ANONYMOUS) != 0;
#elif defined(MAP_ANON)
    anonymous_mapping = (flags & MAP_ANON) != 0;
#endif
    if (page_offset) {
        if (offset < 0 || offset > (INT64_MAX >> 12)) {
            errno = EOVERFLOW;
            return MAP_FAILED;
        }
        offset <<= 12;
    }
    if (!anonymous_mapping) {
        host_fd = duplicate_guest_fd(fd);
        if (host_fd < 0) return MAP_FAILED;
    }
    result = mmap(address, length, protection, flags,
                  anonymous_mapping ? -1 : host_fd, (off_t)offset);
    saved_errno = errno;
    if (host_fd >= 0) close(host_fd);
    errno = saved_errno;
    return result;
}
static void *TITAN_GUEST_ABI guest_mmap(void *address, size_t length,
        int protection, int flags, int fd, int32_t offset) {
    return guest_mmap_common(address, length, protection, flags, fd,
                             (int64_t)offset, 0);
}
static void *TITAN_GUEST_ABI guest_mmap64(void *address, size_t length,
        int protection, int flags, int fd, int64_t offset) {
    return guest_mmap_common(address, length, protection, flags, fd,
                             offset, 0);
}
static void *TITAN_GUEST_ABI guest_mmap2(void *address, size_t length,
        int protection, int flags, int fd, uint32_t page_offset) {
    return guest_mmap_common(address, length, protection, flags, fd,
                             (int64_t)page_offset, 1);
}
static int TITAN_GUEST_ABI guest_munmap(void *address, size_t length) {
    return munmap(address, length);
}
static int TITAN_GUEST_ABI guest_mprotect(void *address, size_t length,
                                          int protection) {
    return mprotect(address, length, protection);
}
static int TITAN_GUEST_ABI guest_msync(void *address, size_t length, int flags) {
    return msync(address, length, flags);
}
static int TITAN_GUEST_ABI guest_madvise(void *address, size_t length, int advice) {
    return madvise(address, length, advice);
}

static int validate_guest_sockaddr(const struct sockaddr *address,
                                   socklen_t address_length) {
    if (!address) { errno = EFAULT; return -1; }
    if (address_length < sizeof(sa_family_t)) { errno = EINVAL; return -1; }
    switch (address->sa_family) {
        case AF_INET:
            if (address_length < sizeof(struct sockaddr_in)) {
                errno = EINVAL; return -1;
            }
            return 0;
        case AF_INET6:
            if (address_length < sizeof(struct sockaddr_in6)) {
                errno = EINVAL; return -1;
            }
            return 0;
        case AF_UNIX: {
            const struct sockaddr_un *un = (const struct sockaddr_un *)address;
            socklen_t minimum = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1);
            if (address_length < minimum || address_length > sizeof(*un)) {
                errno = EINVAL; return -1;
            }
            /* Pathname sockets would cross the guest filesystem boundary.
             * Abstract AF_UNIX names do not resolve through the host filesystem. */
            if (un->sun_path[0] != '\0') { errno = EOPNOTSUPP; return -1; }
            return 0;
        }
        default:
            errno = EAFNOSUPPORT;
            return -1;
    }
}

static int TITAN_GUEST_ABI guest_bind(int fd, const struct sockaddr *address,
                                      socklen_t address_length) {
    int host_fd, result, saved_errno;
    if (validate_guest_sockaddr(address, address_length) != 0) return -1;
    host_fd = duplicate_guest_fd(fd);
    if (host_fd < 0) return -1;
    result = bind(host_fd, address, address_length);
    saved_errno = errno;
    close(host_fd);
    errno = saved_errno;
    return result;
}

static int TITAN_GUEST_ABI guest_connect(int fd, const struct sockaddr *address,
                                         socklen_t address_length) {
    int host_fd, result, saved_errno;
    if (validate_guest_sockaddr(address, address_length) != 0) return -1;
    host_fd = duplicate_guest_fd(fd);
    if (host_fd < 0) return -1;
    result = connect(host_fd, address, address_length);
    saved_errno = errno;
    close(host_fd);
    errno = saved_errno;
    return result;
}

static ssize_t TITAN_GUEST_ABI guest_sendmsg(int fd,
        const struct msghdr *message, int flags) {
    int host_fd, saved_errno;
    ssize_t result;
    if (!message) { errno = EFAULT; return -1; }
    host_fd = duplicate_guest_fd(fd);
    if (host_fd < 0) return -1;
    result = sendmsg(host_fd, message, flags);
    saved_errno = errno;
    close(host_fd);
    errno = saved_errno;
    return result;
}

static ssize_t TITAN_GUEST_ABI guest_recvmsg(int fd,
        struct msghdr *message, int flags) {
    int host_fd, saved_errno;
    ssize_t result;
    if (!message) { errno = EFAULT; return -1; }
    host_fd = duplicate_guest_fd(fd);
    if (host_fd < 0) return -1;
    result = recvmsg(host_fd, message, flags);
    saved_errno = errno;
    close(host_fd);
    errno = saved_errno;
    return result;
}

static int TITAN_GUEST_ABI guest_listen(int fd, int backlog) {
    int host_fd, result, saved_errno;
    host_fd = duplicate_guest_fd(fd);
    if (host_fd < 0) return -1;
    result = listen(host_fd, backlog);
    saved_errno = errno;
    close(host_fd);
    errno = saved_errno;
    return result;
}

static int TITAN_GUEST_ABI guest_accept4(int fd, struct sockaddr *address,
        socklen_t *address_length, int flags) {
    int host_fd, accepted_fd, saved_errno;
    if (flags & ~(SOCK_CLOEXEC | SOCK_NONBLOCK)) { errno = EINVAL; return -1; }
    if (address && !address_length) { errno = EFAULT; return -1; }
    host_fd = duplicate_guest_fd(fd);
    if (host_fd < 0) return -1;
    accepted_fd = accept4(host_fd, address, address_length, flags);
    saved_errno = errno;
    close(host_fd);
    errno = saved_errno;
    if (accepted_fd < 0) return -1;
    return allocate_guest_fd(accepted_fd);
}

static int TITAN_GUEST_ABI guest_accept(int fd, struct sockaddr *address,
        socklen_t *address_length) {
    return guest_accept4(fd, address, address_length, 0);
}

static int guest_socket_name(int fd, struct sockaddr *address,
                             socklen_t *address_length, int peer) {
    int host_fd, result, saved_errno;
    if (!address || !address_length) { errno = EFAULT; return -1; }
    host_fd = duplicate_guest_fd(fd);
    if (host_fd < 0) return -1;
    result = peer ? getpeername(host_fd, address, address_length) :
                    getsockname(host_fd, address, address_length);
    saved_errno = errno;
    close(host_fd);
    errno = saved_errno;
    return result;
}
static int TITAN_GUEST_ABI guest_getsockname(int fd, struct sockaddr *address,
                                             socklen_t *address_length) {
    return guest_socket_name(fd, address, address_length, 0);
}
static int TITAN_GUEST_ABI guest_getpeername(int fd, struct sockaddr *address,
                                             socklen_t *address_length) {
    return guest_socket_name(fd, address, address_length, 1);
}

static ssize_t TITAN_GUEST_ABI guest_getrandom(void *buffer, size_t length,
                                                    unsigned int flags) {
    if (!buffer && length != 0) { errno = EFAULT; return -1; }
    if (flags & ~(GRND_NONBLOCK | GRND_RANDOM)) { errno = EINVAL; return -1; }
    return getrandom(buffer, length, flags);
}

static long TITAN_GUEST_ABI guest_sysconf(int name) {
    return sysconf(name);
}
static int TITAN_GUEST_ABI guest_getpagesize(void) {
    return getpagesize();
}

static int TITAN_GUEST_ABI guest_uname(struct utsname *information) {
    if (!information) { errno = EFAULT; return -1; }
    return uname(information);
}
static int TITAN_GUEST_ABI guest_gethostname(char *name, size_t length) {
    if (!name && length != 0) { errno = EFAULT; return -1; }
    return gethostname(name, length);
}

static int TITAN_GUEST_ABI guest_getifaddrs(struct ifaddrs **interfaces) {
    if (!interfaces) { errno = EFAULT; return -1; }
    return getifaddrs(interfaces);
}
static void TITAN_GUEST_ABI guest_freeifaddrs(struct ifaddrs *interfaces) {
    if (interfaces) freeifaddrs(interfaces);
}
static unsigned int TITAN_GUEST_ABI guest_if_nametoindex(const char *name) {
    if (!name) { errno = EFAULT; return 0; }
    return if_nametoindex(name);
}
static char *TITAN_GUEST_ABI guest_if_indextoname(unsigned int index,
                                                   char *name) {
    if (!name) { errno = EFAULT; return NULL; }
    return if_indextoname(index, name);
}

static int TITAN_GUEST_ABI guest_inet_pton(int family, const char *source,
                                             void *destination) {
    if (!source || !destination) { errno = EFAULT; return -1; }
    return inet_pton(family, source, destination);
}
static const char *TITAN_GUEST_ABI guest_inet_ntop(int family,
        const void *source, char *destination, socklen_t destination_length) {
    if (!source || !destination) { errno = EFAULT; return NULL; }
    return inet_ntop(family, source, destination, destination_length);
}

/* Name-service helpers use the host resolver while preserving Bionic's
 * addrinfo layout on the 32-bit ARM target. Returned lists must be released
 * through the matching guest freeaddrinfo export below. */
static int TITAN_GUEST_ABI guest_getaddrinfo(const char *node,
        const char *service, const struct addrinfo *hints,
        struct addrinfo **result) {
    return getaddrinfo(node, service, hints, result);
}
static void TITAN_GUEST_ABI guest_freeaddrinfo(struct addrinfo *result) {
    freeaddrinfo(result);
}
static int TITAN_GUEST_ABI guest_getnameinfo(const struct sockaddr *address,
        socklen_t address_length, char *host, socklen_t host_length,
        char *service, socklen_t service_length, int flags) {
    return getnameinfo(address, address_length, host, host_length,
                       service, service_length, flags);
}
static const char *TITAN_GUEST_ABI guest_gai_strerror(int error_code) {
    return gai_strerror(error_code);
}

static int TITAN_GUEST_ABI guest_setsockopt(int fd, int level, int option,
        const void *value, socklen_t value_length) {
    int host_fd, result, saved_errno;
    host_fd = duplicate_guest_fd(fd);
    if (host_fd < 0) return -1;
    result = setsockopt(host_fd, level, option, value, value_length);
    saved_errno = errno;
    close(host_fd);
    errno = saved_errno;
    return result;
}

static int TITAN_GUEST_ABI guest_getsockopt(int fd, int level, int option,
        void *value, socklen_t *value_length) {
    int host_fd, result, saved_errno;
    if (!value_length) { errno = EFAULT; return -1; }
    host_fd = duplicate_guest_fd(fd);
    if (host_fd < 0) return -1;
    result = getsockopt(host_fd, level, option, value, value_length);
    saved_errno = errno;
    close(host_fd);
    errno = saved_errno;
    return result;
}

static int TITAN_GUEST_ABI guest_shutdown(int fd, int how) {
    int host_fd, result, saved_errno;
    host_fd = duplicate_guest_fd(fd);
    if (host_fd < 0) return -1;
    result = shutdown(host_fd, how);
    saved_errno = errno;
    close(host_fd);
    errno = saved_errno;
    return result;
}

static ssize_t TITAN_GUEST_ABI guest_send(int fd, const void *buffer,
                                                size_t length, int flags) {
    int host_fd, saved_errno;
    ssize_t result;
    host_fd = duplicate_guest_fd(fd);
    if (host_fd < 0) return -1;
    result = send(host_fd, buffer, length, flags);
    saved_errno = errno;
    close(host_fd);
    errno = saved_errno;
    return result;
}

static ssize_t TITAN_GUEST_ABI guest_recv(int fd, void *buffer,
                                           size_t length, int flags) {
    int host_fd, saved_errno;
    ssize_t result;
    host_fd = duplicate_guest_fd(fd);
    if (host_fd < 0) return -1;
    result = recv(host_fd, buffer, length, flags);
    saved_errno = errno;
    close(host_fd);
    errno = saved_errno;
    return result;
}

static ssize_t TITAN_GUEST_ABI guest_sendto(int fd, const void *buffer,
        size_t length, int flags, const struct sockaddr *destination,
        socklen_t destination_length) {
    int host_fd, saved_errno;
    ssize_t result;
    if (!destination && destination_length != 0) { errno = EFAULT; return -1; }
    if (destination && validate_guest_sockaddr(destination, destination_length) != 0)
        return -1;
    host_fd = duplicate_guest_fd(fd);
    if (host_fd < 0) return -1;
    result = sendto(host_fd, buffer, length, flags, destination, destination_length);
    saved_errno = errno;
    close(host_fd);
    errno = saved_errno;
    return result;
}

static ssize_t TITAN_GUEST_ABI guest_recvfrom(int fd, void *buffer,
        size_t length, int flags, struct sockaddr *source,
        socklen_t *source_length) {
    int host_fd, saved_errno;
    ssize_t result;
    if (source && !source_length) { errno = EFAULT; return -1; }
    host_fd = duplicate_guest_fd(fd);
    if (host_fd < 0) return -1;
    result = recvfrom(host_fd, buffer, length, flags, source, source_length);
    saved_errno = errno;
    close(host_fd);
    errno = saved_errno;
    return result;
}

static int resolve_parent_at(int guest_dirfd, const char *path,
                             int *parent_out, char leaf[PATH_MAX]) {
    if (guest_dirfd == AT_FDCWD || (path && path[0] == '/'))
        return resolve_parent(path, parent_out, leaf);
    char copy[PATH_MAX];
    char *save = NULL, *part, *next;
    size_t length;
    if (!path || !parent_out || !leaf) { errno = EINVAL; return -1; }
    length = strnlen(path, sizeof(copy));
    if (length == 0 || length >= sizeof(copy)) {
        errno = length ? ENAMETOOLONG : EINVAL;
        return -1;
    }
    if (path[length - 1u] == '/') { errno = EINVAL; return -1; }
    memcpy(copy, path, length + 1u);
    int current = duplicate_guest_fd(guest_dirfd);
    if (current < 0) return -1;
    part = strtok_r(copy, "/", &save);
    if (!part) { close(current); errno = EINVAL; return -1; }
    for (;;) {
        next = strtok_r(NULL, "/", &save);
        if (!strcmp(part, ".") || !strcmp(part, "..")) {
            close(current); errno = EACCES; return -1;
        }
        if (!next) {
            size_t n = strlen(part);
            if (n == 0 || n >= PATH_MAX) {
                close(current); errno = ENAMETOOLONG; return -1;
            }
            memcpy(leaf, part, n + 1u);
            *parent_out = current;
            return 0;
        }
        int child = openat(current, part,
                           O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        if (child < 0) {
            int saved_errno = errno;
            close(current);
            errno = saved_errno;
            return -1;
        }
        close(current);
        current = child;
        part = next;
    }
}

static int guest_openat_impl(int guest_dirfd, const char *path, int flags,
                             mode_t mode) {
    char leaf[PATH_MAX];
    int parent = -1, host_fd, saved_errno;
    if (resolve_parent_at(guest_dirfd, path, &parent, leaf) != 0) return -1;
#ifdef O_TMPFILE
    if ((flags & O_TMPFILE) == O_TMPFILE) {
        close(parent); errno = EOPNOTSUPP; return -1;
    }
#endif
    host_fd = openat(parent, leaf, flags | O_NOFOLLOW | O_CLOEXEC, mode);
    saved_errno = errno;
    close(parent);
    errno = saved_errno;
    if (host_fd < 0) return -1;
    return allocate_guest_fd(host_fd);
}

static int TITAN_GUEST_ABI guest_open_impl(const char *path, int flags,
                                           mode_t mode) {
    return guest_openat_impl(AT_FDCWD, path, flags, mode);
}
static int TITAN_GUEST_ABI guest_open(const char *path, int flags, ...) {
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list ap; va_start(ap, flags); mode = va_arg(ap, mode_t); va_end(ap);
    }
    return guest_open_impl(path, flags, mode);
}
static int TITAN_GUEST_ABI guest_open64(const char *path, int flags, ...) {
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list ap; va_start(ap, flags); mode = (mode_t)va_arg(ap, int); va_end(ap);
    }
    return guest_open_impl(path, flags, mode);
}
static int TITAN_GUEST_ABI guest_openat(int guest_dirfd, const char *path,
                                                int flags, ...) {
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        mode = va_arg(ap, mode_t);
        va_end(ap);
    }
    return guest_openat_impl(guest_dirfd, path, flags, mode);
}
static int TITAN_GUEST_ABI guest_openat64(int guest_dirfd, const char *path,
                                          int flags, ...) {
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        mode = va_arg(ap, mode_t);
        va_end(ap);
    }
    return guest_openat_impl(guest_dirfd, path, flags, mode);
}
static int TITAN_GUEST_ABI guest_openat_2(int guest_dirfd, const char *path,
                                          int flags) {
    if (flags & O_CREAT) { errno = EINVAL; return -1; }
    return guest_openat_impl(guest_dirfd, path, flags, 0);
}

static int TITAN_GUEST_ABI guest_open_2(const char *path, int flags) {
    if (flags & O_CREAT) { errno = EINVAL; return -1; }
    return guest_open_impl(path, flags, 0);
}
static ssize_t TITAN_GUEST_ABI guest_read(int fd, void *buffer, size_t count) {
    ssize_t result;
    if (fd >= 0 && fd <= 2) return read(fd, buffer, count);
    fd_lock();
    int host_fd = guest_host_fd_locked(fd);
    if (host_fd < 0) { fd_unlock(); errno = EBADF; return -1; }
    result = read(host_fd, buffer, count);
    fd_unlock();
    return result;
}
static ssize_t TITAN_GUEST_ABI guest_write(int fd, const void *buffer, size_t count) {
    ssize_t result;
    if (fd >= 0 && fd <= 2) return write(fd, buffer, count);
    fd_lock();
    int host_fd = guest_host_fd_locked(fd);
    if (host_fd < 0) { fd_unlock(); errno = EBADF; return -1; }
    result = write(host_fd, buffer, count);
    fd_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_dup(int fd) {
    int copy;
    fd_lock();
    int host_fd = (fd >= 0 && fd <= 2) ? fd : guest_host_fd_locked(fd);
    if (host_fd < 0) { fd_unlock(); errno = EBADF; return -1; }
    copy = dup(host_fd);
    fd_unlock();
    if (copy < 0) return -1;
    return allocate_guest_fd(copy);
}

/* dup2 is restricted to the virtual guest-FD range. */
static int TITAN_GUEST_ABI guest_dup2(int old_fd, int new_fd) {
    int old_host, replacement, index;
    if (new_fd < TITAN_GUEST_FD_BASE || new_fd >= TITAN_GUEST_FD_BASE + TITAN_GUEST_FD_CAPACITY) { errno = EBADF; return -1; }
    fd_lock();
    old_host = (old_fd >= 0 && old_fd <= 2) ? old_fd : guest_host_fd_locked(old_fd);
    if (old_host < 0) { fd_unlock(); errno = EBADF; return -1; }
    if (old_fd == new_fd) { fd_unlock(); return new_fd; }
    replacement = dup(old_host);
    if (replacement < 0) { fd_unlock(); return -1; }
    index = new_fd - TITAN_GUEST_FD_BASE;
    if (g_guest_fds[index] >= 0) close(g_guest_fds[index]);
    g_guest_fds[index] = replacement;
    fd_unlock();
    return new_fd;
}

static int TITAN_GUEST_ABI guest_close(int fd) {
    int host_fd, result;
    if (fd >= 0 && fd <= 2) { errno = EBADF; return -1; }
    fd_lock();
    int index = fd - TITAN_GUEST_FD_BASE;
    if (index < 0 || index >= TITAN_GUEST_FD_CAPACITY ||
        g_guest_fds[index] < 0) { fd_unlock(); errno = EBADF; return -1; }
    host_fd = g_guest_fds[index];
    g_guest_fds[index] = -1;
    result = close(host_fd);
    fd_unlock();
    return result;
}
static off_t TITAN_GUEST_ABI guest_lseek(int fd, off_t offset, int whence) {
    off_t result;
    fd_lock();
    int host_fd = (fd >= 0 && fd <= 2) ? fd : guest_host_fd_locked(fd);
    if (host_fd < 0) { fd_unlock(); errno = EBADF; return (off_t)-1; }
    result = lseek(host_fd, offset, whence);
    fd_unlock();
    return result;
}
static ssize_t TITAN_GUEST_ABI guest_pread(int fd, void *buffer,
                                                    size_t count, off_t offset) {
    ssize_t result;
    fd_lock();
    int host_fd = (fd >= 0 && fd <= 2) ? fd : guest_host_fd_locked(fd);
    if (host_fd < 0) { fd_unlock(); errno = EBADF; return -1; }
    result = pread(host_fd, buffer, count, offset);
    fd_unlock();
    return result;
}
static ssize_t TITAN_GUEST_ABI guest_pwrite(int fd, const void *buffer,
                                             size_t count, off_t offset) {
    ssize_t result;
    fd_lock();
    int host_fd = (fd >= 0 && fd <= 2) ? fd : guest_host_fd_locked(fd);
    if (host_fd < 0) { fd_unlock(); errno = EBADF; return -1; }
    result = pwrite(host_fd, buffer, count, offset);
    fd_unlock();
    return result;
}

/* Limited fcntl surface for virtual descriptors. Only file-status flags
 * and duplication are exposed; host descriptor numbers never cross the ABI. */
static int TITAN_GUEST_ABI guest_fcntl(int fd, int command, ...) {
    int argument = 0;
    if (command == F_SETFL || command == F_SETFD || command == F_DUPFD
#ifdef F_DUPFD_CLOEXEC
        || command == F_DUPFD_CLOEXEC
#endif
#ifdef F_ADD_SEALS
        || command == F_ADD_SEALS
#endif
       ) {
        va_list ap;
        va_start(ap, command);
        argument = va_arg(ap, int);
        va_end(ap);
    }
    fd_lock();
    /* Guest standard descriptors are already the process standard FDs. */
    int host_fd = (fd >= 0 && fd <= 2) ? fd : guest_host_fd_locked(fd);
    if (host_fd < 0) { fd_unlock(); errno = EBADF; return -1; }
    int result = -1;
    if (command == F_GETFL || command == F_GETFD
#ifdef F_GET_SEALS
        || command == F_GET_SEALS
#endif
       ) {
        result = fcntl(host_fd, command);
#ifdef F_ADD_SEALS
    } else if (command == F_ADD_SEALS) {
        result = fcntl(host_fd, command, argument);
#endif
    } else if (command == F_SETFL) {
        int current = fcntl(host_fd, F_GETFL);
        if (current >= 0) {
            int mutable_flags = 0;
#ifdef O_APPEND
            mutable_flags |= O_APPEND;
#endif
#ifdef O_NONBLOCK
            mutable_flags |= O_NONBLOCK;
#endif
#ifdef O_ASYNC
            mutable_flags |= O_ASYNC;
#endif
#ifdef O_DIRECT
            mutable_flags |= O_DIRECT;
#endif
            if (argument & ~mutable_flags) {
                errno = EINVAL;
            } else {
                result = fcntl(host_fd, F_SETFL,
                               (current & ~mutable_flags) | (argument & mutable_flags));
            }
        }
    } else if (command == F_SETFD) {
        if (argument & ~FD_CLOEXEC) errno = EINVAL;
        else result = fcntl(host_fd, F_SETFD, argument);
    } else if (command == F_DUPFD
#ifdef F_DUPFD_CLOEXEC
               || command == F_DUPFD_CLOEXEC
#endif
              ) {
        int minimum = argument < TITAN_GUEST_FD_BASE ? TITAN_GUEST_FD_BASE : argument;
        if (minimum >= TITAN_GUEST_FD_BASE + TITAN_GUEST_FD_CAPACITY) {
            errno = EINVAL;
        } else {
            int copy;
#ifdef F_DUPFD_CLOEXEC
            if (command == F_DUPFD_CLOEXEC)
                copy = fcntl(host_fd, F_DUPFD_CLOEXEC, 0);
            else
#endif
                copy = dup(host_fd);
            if (copy >= 0) {
                int first = minimum - TITAN_GUEST_FD_BASE;
                for (int i = first; i < TITAN_GUEST_FD_CAPACITY; ++i) {
                    if (g_guest_fds[i] < 0) {
                        g_guest_fds[i] = copy;
                        result = TITAN_GUEST_FD_BASE + i;
                        copy = -1;
                        break;
                    }
                }
                if (copy >= 0) { close(copy); errno = EMFILE; }
            }
        }
    } else {
        errno = EINVAL;
    }
    fd_unlock();
    return result;
}

/* Translate Android guest poll descriptors into a temporary host list.
 * Duplicate virtual host FDs before waiting so concurrent guest close calls
 * cannot recycle the descriptor being watched. */
static int TITAN_GUEST_ABI guest_poll(struct pollfd *guest_fds,
                                     uint32_t nfds, int timeout) {
    struct pollfd *host_fds = NULL;
    int *duplicates = NULL;
    uint8_t *invalid = NULL;
    int result = -1;
    int saved_errno = 0;
    int has_invalid = 0;
    size_t count = (size_t)nfds;

    if (nfds > 0 && !guest_fds) { errno = EFAULT; return -1; }
    if (nfds != 0 && sizeof(struct pollfd) > SIZE_MAX / count) {
        errno = EINVAL; return -1;
    }
    host_fds = calloc(count ? count : 1, sizeof(*host_fds));
    duplicates = malloc((count ? count : 1) * sizeof(*duplicates));
    invalid = calloc(count ? count : 1, sizeof(*invalid));
    if (!host_fds || !duplicates || !invalid) {
        saved_errno = errno ? errno : ENOMEM;
        free(host_fds); free(duplicates); free(invalid);
        errno = saved_errno;
        return -1;
    }
    for (size_t i = 0; i < count; ++i) {
        host_fds[i].fd = -1;
        host_fds[i].events = guest_fds[i].events;
        host_fds[i].revents = 0;
        duplicates[i] = -1;
    }

    fd_lock();
    for (size_t i = 0; i < count; ++i) {
        int guest_fd = guest_fds[i].fd;
        if (guest_fd < 0) {
            host_fds[i].fd = -1;
        } else if (guest_fd <= 2) {
            host_fds[i].fd = guest_fd;
        } else {
            int host_fd = guest_host_fd_locked(guest_fd);
            if (host_fd < 0) {
                invalid[i] = 1;
                host_fds[i].fd = -1;
            } else {
                int copy = dup(host_fd);
                if (copy < 0) {
                    saved_errno = errno;
                    break;
                }
                duplicates[i] = copy;
                host_fds[i].fd = copy;
            }
        }
    }
    fd_unlock();

    if (saved_errno == 0) {
        for (size_t i = 0; i < count; ++i)
            if (invalid[i]) { has_invalid = 1; break; }
        /* POLLNVAL is immediately reportable, even for an infinite timeout. */
        result = poll(host_fds, (nfds_t)nfds, has_invalid ? 0 : timeout);
        if (result >= 0) {
            int invalid_count = 0;
            for (size_t i = 0; i < count; ++i) {
                if (invalid[i]) {
                    guest_fds[i].revents = POLLNVAL;
                    ++invalid_count;
                } else {
                    guest_fds[i].revents = host_fds[i].revents;
                }
            }
            result += invalid_count;
        } else {
            saved_errno = errno;
        }
    }
    for (size_t i = 0; i < count; ++i)
        if (duplicates[i] >= 0) close(duplicates[i]);
    free(host_fds);
    free(duplicates);
    free(invalid);
    if (saved_errno != 0) { errno = saved_errno; return -1; }
    return result;
}

/* Linux/Bionic cap the vector count at IOV_MAX. Validate the scalar ABI
 * arguments here; the kernel still validates each user buffer and its range. */
static int guest_validate_iov(const struct iovec *iov, int iovcnt) {
    if (iovcnt < 0 || iovcnt > IOV_MAX) { errno = EINVAL; return -1; }
    if (iovcnt > 0 && !iov) { errno = EFAULT; return -1; }
    return 0;
}

/* Vector I/O is confined to virtual guest descriptors; host FDs never cross the ABI. */
static ssize_t TITAN_GUEST_ABI guest_readv(int fd, const struct iovec *iov, int iovcnt) {
    ssize_t result;
    if (guest_validate_iov(iov, iovcnt) != 0) return -1;
    if (fd >= 0 && fd <= 2) return readv(fd, iov, iovcnt);
    fd_lock();
    int host_fd = guest_host_fd_locked(fd);
    if (host_fd < 0) { fd_unlock(); errno = EBADF; return -1; }
    result = readv(host_fd, iov, iovcnt);
    fd_unlock();
    return result;
}
static ssize_t TITAN_GUEST_ABI guest_writev(int fd, const struct iovec *iov, int iovcnt) {
    ssize_t result;
    if (guest_validate_iov(iov, iovcnt) != 0) return -1;
    if (fd >= 0 && fd <= 2) return writev(fd, iov, iovcnt);
    fd_lock();
    int host_fd = guest_host_fd_locked(fd);
    if (host_fd < 0) { fd_unlock(); errno = EBADF; return -1; }
    result = writev(host_fd, iov, iovcnt);
    fd_unlock();
    return result;
}

/* Only expose the two pointer-based socket/pipe ioctls needed by
 * Android native libraries. Arbitrary host ioctls remain unavailable. */
static int TITAN_GUEST_ABI guest_ioctl(int fd, unsigned long request, ...) {
    void *argument;
    int host_fd, result, saved_errno;
    if (
#ifdef FIONREAD
        request != (unsigned long)FIONREAD
#else
        1
#endif
#if defined(FIONREAD) && defined(FIONBIO)
        &&
#endif
#ifdef FIONBIO
        request != (unsigned long)FIONBIO
#endif
       ) {
        errno = ENOTTY;
        return -1;
    }
    va_list ap;
    va_start(ap, request);
    argument = va_arg(ap, void *);
    va_end(ap);
    if (!argument) { errno = EFAULT; return -1; }
    host_fd = duplicate_guest_fd(fd);
    if (host_fd < 0) return -1;
    result = ioctl(host_fd, request, argument);
    saved_errno = errno;
    close(host_fd);
    errno = saved_errno;
    return result;
}

static int TITAN_GUEST_ABI guest_flock(int fd, int operation) {
    const int allowed = LOCK_SH | LOCK_EX | LOCK_NB | LOCK_UN;
    int host_fd, result, saved_errno;
    if (operation & ~allowed) { errno = EINVAL; return -1; }
    host_fd = duplicate_guest_fd(fd);
    if (host_fd < 0) return -1;
    result = flock(host_fd, operation);
    saved_errno = errno;
    close(host_fd);
    errno = saved_errno;
    return result;
}

static int TITAN_GUEST_ABI guest_fsync(int fd) {
    int result;
    fd_lock();
    int host_fd = (fd >= 0 && fd <= 2) ? fd : guest_host_fd_locked(fd);
    if (host_fd < 0) { fd_unlock(); errno = EBADF; return -1; }
    result = fsync(host_fd);
    fd_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_fdatasync(int fd) {
    int result;
    fd_lock();
    int host_fd = (fd >= 0 && fd <= 2) ? fd : guest_host_fd_locked(fd);
    if (host_fd < 0) { fd_unlock(); errno = EBADF; return -1; }
    result = fdatasync(host_fd);
    fd_unlock();
    return result;
}

/* Preserve guest descriptor translation for terminal detection. */
static int TITAN_GUEST_ABI guest_isatty(int fd) {
    int result;
    if (fd >= 0 && fd <= 2) return isatty(fd);
    fd_lock();
    int host_fd = guest_host_fd_locked(fd);
    if (host_fd < 0) { fd_unlock(); errno = EBADF; return 0; }
    result = isatty(host_fd);
    fd_unlock();
    return result;
}

/* Path chmod pins the final non-symlink object before changing mode. */
static int TITAN_GUEST_ABI guest_chmod(const char *path, mode_t mode) {
    char leaf[PATH_MAX];
    int parent = -1, target = -1, result = -1, saved_errno;
    if (mode & ~(mode_t)07777) { errno = EINVAL; return -1; }
    if (resolve_parent(path, &parent, leaf) != 0) return -1;
    target = openat(parent, leaf, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (target >= 0) result = fchmod(target, mode & 0777);
    saved_errno = errno;
    if (target >= 0) close(target);
    close(parent);
    errno = saved_errno;
    return result;
}

/* Android fchmodat is deliberately limited to AT_FDCWD and flags=0. */
static int TITAN_GUEST_ABI guest_fchmodat(int dirfd, const char *path,
                                           mode_t mode, int flags) {
    if (dirfd != AT_FDCWD) { errno = EBADF; return -1; }
    if (flags != 0) { errno = EINVAL; return -1; }
    return guest_chmod(path, mode);
}

static int TITAN_GUEST_ABI guest_fchmod(int fd, mode_t mode) {
    int result;
    if (mode & ~07777) { errno = EINVAL; return -1; }
    fd_lock();
    int host_fd = guest_host_fd_locked(fd);
    if (host_fd < 0) { fd_unlock(); errno = EBADF; return -1; }
    result = fchmod(host_fd, mode & 0777);
    fd_unlock();
    return result;
}


/* Android Bionic LP32 ARM stat ABI (from bionic/libc/include/sys/stat.h).
 * Do not pass the host libc struct stat across the guest boundary. */
static void copy_android_stat32(TitanAndroidStat32 *out, const struct stat *in) {
    memset(out, 0, sizeof(*out));
    out->st_dev = (uint64_t)in->st_dev;
    out->__st_ino = (uint32_t)in->st_ino;
    out->st_mode = (uint32_t)in->st_mode;
    out->st_nlink = (uint32_t)in->st_nlink;
    out->st_uid = (uint32_t)in->st_uid;
    out->st_gid = (uint32_t)in->st_gid;
    out->st_rdev = (uint64_t)in->st_rdev;
    out->st_size = (int64_t)in->st_size;
    out->st_blksize = (uint32_t)in->st_blksize;
    out->st_blocks = (uint64_t)in->st_blocks;
    out->st_atim.tv_sec = (int32_t)in->st_atim.tv_sec;
    out->st_atim.tv_nsec = (int32_t)in->st_atim.tv_nsec;
    out->st_mtim.tv_sec = (int32_t)in->st_mtim.tv_sec;
    out->st_mtim.tv_nsec = (int32_t)in->st_mtim.tv_nsec;
    out->st_ctim.tv_sec = (int32_t)in->st_ctim.tv_sec;
    out->st_ctim.tv_nsec = (int32_t)in->st_ctim.tv_nsec;
    out->st_ino = (uint64_t)in->st_ino;
}

static int stat_guest_path(const char *path, TitanAndroidStat32 *out, int nofollow) {
    char leaf[PATH_MAX];
    int parent = -1, result, saved_errno;
    struct stat host_stat;
    if (!out) { errno = EFAULT; return -1; }
    if (resolve_parent(path, &parent, leaf) != 0) return -1;
    /* The sandbox rejects final symlinks rather than following a link that
     * could escape the root. lstat shares this policy intentionally. */
    (void)nofollow;
    result = fstatat(parent, leaf, &host_stat, AT_SYMLINK_NOFOLLOW);
    saved_errno = errno;
    close(parent);
    if (result == 0 && S_ISLNK(host_stat.st_mode)) {
        result = -1;
        saved_errno = ELOOP;
    }
    if (result == 0) copy_android_stat32(out, &host_stat);
    errno = saved_errno;
    return result;
}

static int TITAN_GUEST_ABI guest_stat(const char *path, TitanAndroidStat32 *out) {
    return stat_guest_path(path, out, 1);
}
static int TITAN_GUEST_ABI guest_lstat(const char *path, TitanAndroidStat32 *out) {
    return stat_guest_path(path, out, 1);
}
/* fstatat exposes only sandbox-relative AT_FDCWD lookups. Final symlinks
 * are rejected by stat_guest_path for both flag modes to preserve confinement. */
static int TITAN_GUEST_ABI guest_fstatat(int dirfd, const char *path,
                                          TitanAndroidStat32 *out, int flags) {
    if (dirfd != AT_FDCWD) { errno = EBADF; return -1; }
    if (flags != 0 && flags != AT_SYMLINK_NOFOLLOW) { errno = EINVAL; return -1; }
    return stat_guest_path(path, out, 1);
}

static int TITAN_GUEST_ABI guest_fstat(int fd, TitanAndroidStat32 *out) {
    int result;
    struct stat host_stat;
    if (!out) { errno = EFAULT; return -1; }
    fd_lock();
    /* Guest stdin/stdout/stderr are valid process descriptors too. */
    int host_fd = (fd >= 0 && fd <= 2) ? fd : guest_host_fd_locked(fd);
    if (host_fd < 0) { fd_unlock(); errno = EBADF; return -1; }
    result = fstat(host_fd, &host_stat);
    fd_unlock();
    if (result == 0) copy_android_stat32(out, &host_stat);
    return result;
}


static int open_guest_directory(const char *path) {
    char leaf[PATH_MAX], normalized[PATH_MAX];
    int parent = -1, fd, saved_errno;
    size_t length;
    if (!path) { errno = EFAULT; return -1; }
    length = strnlen(path, sizeof(normalized));
    if (length == 0 || length >= sizeof(normalized)) {
        errno = length ? ENAMETOOLONG : EINVAL;
        return -1;
    }
    memcpy(normalized, path, length + 1);
    while (length > 1 && normalized[length - 1] == '/') normalized[--length] = '\0';
    if (!strcmp(normalized, "/") || !strcmp(normalized, ".")) {
        fd_lock();
        if (g_root_fd < 0) { fd_unlock(); errno = ENODEV; return -1; }
        fd = openat(g_root_fd, ".", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        fd_unlock();
        return fd;
    }
    if (resolve_parent(normalized, &parent, leaf) != 0) return -1;
    fd = openat(parent, leaf, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    saved_errno = errno;
    close(parent);
    errno = saved_errno;
    return fd;
}

static void *TITAN_GUEST_ABI guest_opendir(const char *path) {
    int fd = open_guest_directory(path);
    DIR *stream;
    if (fd < 0) return NULL;
    stream = fdopendir(fd);
    if (!stream) { int saved = errno; close(fd); errno = saved; return NULL; }
    fd_lock();
    if (g_root_fd < 0) {
        fd_unlock();
        closedir(stream);
        errno = ENODEV;
        return NULL;
    }
    for (size_t i = 0; i < TITAN_GUEST_DIR_CAPACITY; ++i) {
        if (!g_guest_dirs[i].host_dir) {
            memset(&g_guest_dirs[i].entry, 0, sizeof(g_guest_dirs[i].entry));
            g_guest_dirs[i].generation = (uint16_t)(g_guest_dirs[i].generation % 2047u + 1u);
            g_guest_dirs[i].host_dir = stream;
            uintptr_t token = TITAN_GUEST_DIR_TOKEN_BASE |
                              ((uintptr_t)g_guest_dirs[i].generation << 5) |
                              (uintptr_t)(i + 1);
            fd_unlock();
            return (void *)token;
        }
    }
    fd_unlock();
    closedir(stream);
    errno = EMFILE;
    return NULL;
}

static int guest_dir_index(void *guest_dir, uint16_t *generation) {
    uintptr_t token = (uintptr_t)guest_dir;
    uintptr_t low = token & 0xffffu;
    uintptr_t index = low & 0x1fu;
    uintptr_t gen = low >> 5;
    if ((token & ~(uintptr_t)0xffffu) != TITAN_GUEST_DIR_TOKEN_BASE ||
        index == 0 || index > TITAN_GUEST_DIR_CAPACITY || gen == 0) return -1;
    if (generation) *generation = (uint16_t)gen;
    return (int)index - 1;
}

static TitanAndroidDirent32 *TITAN_GUEST_ABI guest_readdir(void *guest_dir) {
    uint16_t generation = 0;
    int index = guest_dir_index(guest_dir, &generation);
    struct dirent *host_entry;
    TitanGuestDirSlot *slot;
    int saved_errno;
    if (index < 0) { errno = EBADF; return NULL; }
    fd_lock();
    slot = &g_guest_dirs[index];
    if (!slot->host_dir || slot->generation != generation) { fd_unlock(); errno = EBADF; return NULL; }
    errno = 0;
    host_entry = readdir(slot->host_dir);
    saved_errno = errno;
    if (!host_entry) {
        fd_unlock();
        errno = saved_errno;
        return NULL;
    }
    memset(&slot->entry, 0, sizeof(slot->entry));
    slot->entry.d_ino = (uint64_t)host_entry->d_ino;
    slot->entry.d_off = (int64_t)host_entry->d_off;
    slot->entry.d_reclen = (uint16_t)host_entry->d_reclen;
    slot->entry.d_type = host_entry->d_type;
    memcpy(slot->entry.d_name, host_entry->d_name,
           strnlen(host_entry->d_name, sizeof(slot->entry.d_name) - 1));
    fd_unlock();
    return &slot->entry;
}

static long TITAN_GUEST_ABI guest_telldir(void *guest_dir) {
    uint16_t generation = 0;
    int index = guest_dir_index(guest_dir, &generation);
    long position;
    if (index < 0) { errno = EBADF; return -1L; }
    fd_lock();
    if (!g_guest_dirs[index].host_dir || g_guest_dirs[index].generation != generation) {
        fd_unlock(); errno = EBADF; return -1L;
    }
    position = telldir(g_guest_dirs[index].host_dir);
    fd_unlock();
    return position;
}

static void TITAN_GUEST_ABI guest_seekdir(void *guest_dir, long position) {
    uint16_t generation = 0;
    int index = guest_dir_index(guest_dir, &generation);
    if (index < 0) { errno = EBADF; return; }
    fd_lock();
    if (!g_guest_dirs[index].host_dir || g_guest_dirs[index].generation != generation) {
        fd_unlock(); errno = EBADF; return;
    }
    seekdir(g_guest_dirs[index].host_dir, position);
    fd_unlock();
}

static void TITAN_GUEST_ABI guest_rewinddir(void *guest_dir) {
    uint16_t generation = 0;
    int index = guest_dir_index(guest_dir, &generation);
    if (index < 0) { errno = EBADF; return; }
    fd_lock();
    if (!g_guest_dirs[index].host_dir || g_guest_dirs[index].generation != generation) {
        fd_unlock(); errno = EBADF; return;
    }
    rewinddir(g_guest_dirs[index].host_dir);
    memset(&g_guest_dirs[index].entry, 0, sizeof(g_guest_dirs[index].entry));
    fd_unlock();
}

static int TITAN_GUEST_ABI guest_closedir(void *guest_dir) {
    uint16_t generation = 0;
    int index = guest_dir_index(guest_dir, &generation);
    DIR *stream;
    int result;
    if (index < 0) { errno = EBADF; return -1; }
    fd_lock();
    if (!g_guest_dirs[index].host_dir || g_guest_dirs[index].generation != generation) { fd_unlock(); errno = EBADF; return -1; }
    stream = g_guest_dirs[index].host_dir;
    g_guest_dirs[index].host_dir = NULL;
    memset(&g_guest_dirs[index].entry, 0, sizeof(g_guest_dirs[index].entry));
    result = closedir(stream);
    fd_unlock();
    return result;
}

static int TITAN_GUEST_ABI guest_ftruncate(int fd, off_t length) {
    int result;
    fd_lock();
    int host_fd = guest_host_fd_locked(fd);
    if (host_fd < 0) { fd_unlock(); errno = EBADF; return -1; }
    result = ftruncate(host_fd, length);
    fd_unlock();
    return result;
}

static int TITAN_GUEST_ABI guest_ftruncate64(int fd, int64_t length) {
    if (length < 0) { errno = EINVAL; return -1; }
    return guest_ftruncate(fd, (off_t)length);
}

static int truncate_guest_path(const char *path, int64_t length) {
    char leaf[PATH_MAX];
    int parent = -1, target = -1, result = -1, saved_errno;
    if (length < 0) { errno = EINVAL; return -1; }
    if (resolve_parent(path, &parent, leaf) != 0) return -1;
    target = openat(parent, leaf, O_WRONLY | O_NOFOLLOW | O_CLOEXEC);
    if (target >= 0) result = ftruncate(target, (off_t)length);
    saved_errno = errno;
    if (target >= 0) close(target);
    close(parent);
    errno = saved_errno;
    return result;
}

static int TITAN_GUEST_ABI guest_truncate(const char *path, off_t length) {
    return truncate_guest_path(path, (int64_t)length);
}
static int TITAN_GUEST_ABI guest_truncate64(const char *path, int64_t length) {
    return truncate_guest_path(path, length);
}

static int TITAN_GUEST_ABI guest_unlink(const char *path) {
    char leaf[PATH_MAX]; int parent, result, saved_errno;
    if (resolve_parent(path, &parent, leaf) != 0) return -1;
    result = unlinkat(parent, leaf, 0); saved_errno = errno; close(parent); errno = saved_errno;
    return result;
}
static int TITAN_GUEST_ABI guest_rmdir(const char *path) {
    char leaf[PATH_MAX]; int parent, result, saved_errno;
    if (resolve_parent(path, &parent, leaf) != 0) return -1;
    result = unlinkat(parent, leaf, AT_REMOVEDIR); saved_errno = errno; close(parent); errno = saved_errno;
    return result;
}
static int TITAN_GUEST_ABI guest_mkdir(const char *path, mode_t mode) {
    char leaf[PATH_MAX]; int parent, result, saved_errno;
    if (resolve_parent(path, &parent, leaf) != 0) return -1;
    result = mkdirat(parent, leaf, mode & 0777); saved_errno = errno; close(parent); errno = saved_errno;
    return result;
}
static int TITAN_GUEST_ABI guest_access(const char *path, int mode) {
    char leaf[PATH_MAX];
    int parent = -1, target = -1, result = -1, saved_errno;
    struct stat st;
    if (mode & ~(R_OK | W_OK | X_OK | F_OK)) { errno = EINVAL; return -1; }
    if (resolve_parent(path, &parent, leaf) != 0) return -1;

#if defined(O_PATH) && defined(AT_EMPTY_PATH) && defined(SYS_faccessat2)
    /*
     * Pin the final object before checking permissions. O_NOFOLLOW makes a
     * final symlink an object we can identify and reject; faccessat2 with
     * AT_EMPTY_PATH then checks that pinned descriptor, avoiding a
     * check-then-follow race that could escape the sandbox.
     */
    target = openat(parent, leaf, O_PATH | O_NOFOLLOW | O_CLOEXEC);
    if (target < 0) {
        result = -1;
    } else if (fstat(target, &st) != 0) {
        result = -1;
    } else if (S_ISLNK(st.st_mode)) {
        errno = ELOOP;
        result = -1;
    } else {
        result = (int)syscall(SYS_faccessat2, target, "", mode, AT_EMPTY_PATH);
        if (result != 0 && (errno == ENOSYS || errno == EINVAL)) {
            char pinned_path[64];
            int length = snprintf(pinned_path, sizeof(pinned_path),
                                  "/proc/self/fd/%d", target);
            if (length > 0 && (size_t)length < sizeof(pinned_path))
                result = faccessat(AT_FDCWD, pinned_path, mode, 0);
        }
    }
#else
    /*
     * Older cross toolchains may not expose SYS_faccessat2. Check the
     * already-pinned, non-symlink object through procfs rather than
     * resolving the guest pathname a second time. If procfs is unavailable,
     * faccessat fails closed.
     */
    (void)st;
    target = openat(parent, leaf, O_PATH | O_NOFOLLOW | O_CLOEXEC);
    if (target < 0) {
        result = -1;
    } else if (fstat(target, &st) != 0) {
        result = -1;
    } else if (S_ISLNK(st.st_mode)) {
        errno = ELOOP;
        result = -1;
    } else {
        char pinned_path[64];
        int length = snprintf(pinned_path, sizeof(pinned_path),
                              "/proc/self/fd/%d", target);
        if (length <= 0 || (size_t)length >= sizeof(pinned_path)) {
            errno = EOVERFLOW;
            result = -1;
        } else {
            result = faccessat(AT_FDCWD, pinned_path, mode, 0);
        }
    }
#endif
    saved_errno = errno;
    if (target >= 0) close(target);
    close(parent);
    errno = saved_errno;
    return result;
}


/* Guest faccessat accepts only AT_FDCWD: host directory descriptors are
 * never exposed through the guest ABI. Paths still resolve beneath sandbox. */
static int TITAN_GUEST_ABI guest_faccessat(int dirfd, const char *path,
                                             int mode, int flags) {
    if (dirfd != AT_FDCWD) { errno = EBADF; return -1; }
    if (flags != 0) { errno = EINVAL; return -1; }
    return guest_access(path, mode);
}

/* readlink returns the link payload without following it. The link itself
 * must be the final component of a sandbox-resolved path. */
static ssize_t readlink_guest_path(const char *path, char *buffer, size_t size) {
    char leaf[PATH_MAX];
    int parent = -1, saved_errno;
    ssize_t result;
    if (!buffer && size != 0) { errno = EFAULT; return -1; }
    if (resolve_parent(path, &parent, leaf) != 0) return -1;
    result = readlinkat(parent, leaf, buffer, size);
    saved_errno = errno;
    close(parent);
    errno = saved_errno;
    return result;
}

static ssize_t TITAN_GUEST_ABI guest_readlink(const char *path, char *buffer,
                                               size_t size) {
    return readlink_guest_path(path, buffer, size);
}

static ssize_t TITAN_GUEST_ABI guest_readlinkat(int dirfd, const char *path,
                                                 char *buffer, size_t size) {
    if (dirfd != AT_FDCWD) { errno = EBADF; return -1; }
    return readlink_guest_path(path, buffer, size);
}

/* Create a symbolic link at a sandbox-resolved destination. The target is
 * stored verbatim; guest path traversal never follows symlink components. */
static int symlink_guest_path(const char *target, const char *linkpath) {
    char leaf[PATH_MAX];
    int parent = -1, result, saved_errno;
    if (!target || !linkpath) { errno = EFAULT; return -1; }
    if (resolve_parent(linkpath, &parent, leaf) != 0) return -1;
    result = symlinkat(target, parent, leaf);
    saved_errno = errno;
    close(parent);
    errno = saved_errno;
    return result;
}

static int TITAN_GUEST_ABI guest_symlink(const char *target,
                                          const char *linkpath) {
    return symlink_guest_path(target, linkpath);
}

static int TITAN_GUEST_ABI guest_symlinkat(const char *target, int dirfd,
                                            const char *linkpath) {
    if (dirfd != AT_FDCWD) { errno = EBADF; return -1; }
    return symlink_guest_path(target, linkpath);
}

static int TITAN_GUEST_ABI guest_rename(const char *old_path, const char *new_path) {
    char old_leaf[PATH_MAX], new_leaf[PATH_MAX];
    int old_parent, new_parent, result, saved_errno;
    if (resolve_parent(old_path, &old_parent, old_leaf) != 0) return -1;
    if (resolve_parent(new_path, &new_parent, new_leaf) != 0) {
        saved_errno = errno; close(old_parent); errno = saved_errno; return -1;
    }
    result = renameat(old_parent, old_leaf, new_parent, new_leaf);
    saved_errno = errno; close(old_parent); close(new_parent); errno = saved_errno;
    return result;
}

/* *at filesystem calls accept only AT_FDCWD; guest directory FDs are not
 * host descriptors. All paths still pass through sandbox resolution. */
static int TITAN_GUEST_ABI guest_mkdirat(int dirfd, const char *path, mode_t mode) {
    if (dirfd != AT_FDCWD) { errno = EBADF; return -1; }
    return guest_mkdir(path, mode);
}

static int TITAN_GUEST_ABI guest_unlinkat(int dirfd, const char *path, int flags) {
    char leaf[PATH_MAX];
    int parent, result, saved_errno;
    if (dirfd != AT_FDCWD) { errno = EBADF; return -1; }
    if (flags != 0 && flags != AT_REMOVEDIR) { errno = EINVAL; return -1; }
    if (resolve_parent(path, &parent, leaf) != 0) return -1;
    result = unlinkat(parent, leaf, flags);
    saved_errno = errno; close(parent); errno = saved_errno;
    return result;
}

static int TITAN_GUEST_ABI guest_renameat(int old_dirfd, const char *old_path,
                                           int new_dirfd, const char *new_path) {
    if (old_dirfd != AT_FDCWD || new_dirfd != AT_FDCWD) {
        errno = EBADF; return -1;
    }
    return guest_rename(old_path, new_path);
}

/* Hard links are created only between two sandbox-resolved final entries.
 * linkat flags are deliberately restricted to zero: no symlink following. */
static int guest_link_paths(const char *old_path, const char *new_path) {
    char old_leaf[PATH_MAX], new_leaf[PATH_MAX];
    int old_parent = -1, new_parent = -1, result, saved_errno;
    if (resolve_parent(old_path, &old_parent, old_leaf) != 0) return -1;
    if (resolve_parent(new_path, &new_parent, new_leaf) != 0) {
        saved_errno = errno; close(old_parent); errno = saved_errno; return -1;
    }
    result = linkat(old_parent, old_leaf, new_parent, new_leaf, 0);
    saved_errno = errno;
    close(old_parent); close(new_parent);
    errno = saved_errno;
    return result;
}
static int TITAN_GUEST_ABI guest_link(const char *old_path, const char *new_path) {
    return guest_link_paths(old_path, new_path);
}
static int TITAN_GUEST_ABI guest_linkat(int old_dirfd, const char *old_path,
                                         int new_dirfd, const char *new_path,
                                         int flags) {
    if (old_dirfd != AT_FDCWD || new_dirfd != AT_FDCWD) {
        errno = EBADF; return -1;
    }
    if (flags != 0) { errno = EINVAL; return -1; }
    return guest_link_paths(old_path, new_path);
}
static int TITAN_GUEST_ABI guest_renameat2(int old_dirfd, const char *old_path,
                                            int new_dirfd, const char *new_path,
                                            unsigned int flags) {
    if (flags != 0) { errno = EINVAL; return -1; }
    return guest_renameat(old_dirfd, old_path, new_dirfd, new_path);
}

size_t titan_guest_fs_append_symbols(DynLibFunction *symbols, size_t capacity,
                                     size_t offset) {
    static DynLibFunction entries[] = {
        { (char *)"open", (uintptr_t)&guest_open },
        { (char *)"open64", (uintptr_t)&guest_open64 },
        { (char *)"__open_2", (uintptr_t)&guest_open_2 },
        { (char *)"openat", (uintptr_t)&guest_openat },
        { (char *)"openat64", (uintptr_t)&guest_openat64 },
        { (char *)"__openat_2", (uintptr_t)&guest_openat_2 },
        { (char *)"read", (uintptr_t)&guest_read },
        { (char *)"write", (uintptr_t)&guest_write },
        { (char *)"readv", (uintptr_t)&guest_readv },
        { (char *)"writev", (uintptr_t)&guest_writev },
        { (char *)"poll", (uintptr_t)&guest_poll },
        { (char *)"pipe", (uintptr_t)&guest_pipe },
        { (char *)"pipe2", (uintptr_t)&guest_pipe2_export },
        { (char *)"epoll_create", (uintptr_t)&guest_epoll_create },
        { (char *)"epoll_create1", (uintptr_t)&guest_epoll_create1 },
        { (char *)"epoll_ctl", (uintptr_t)&guest_epoll_ctl },
        { (char *)"epoll_wait", (uintptr_t)&guest_epoll_wait },
        { (char *)"inotify_init", (uintptr_t)&guest_inotify_init },
        { (char *)"inotify_init1", (uintptr_t)&guest_inotify_init1 },
        { (char *)"inotify_add_watch", (uintptr_t)&guest_inotify_add_watch },
        { (char *)"inotify_rm_watch", (uintptr_t)&guest_inotify_rm_watch },
        { (char *)"timerfd_create", (uintptr_t)&guest_timerfd_create },
        { (char *)"timerfd_settime", (uintptr_t)&guest_timerfd_settime },
        { (char *)"timerfd_gettime", (uintptr_t)&guest_timerfd_gettime },
        { (char *)"memfd_create", (uintptr_t)&guest_memfd_create },
        { (char *)"eventfd", (uintptr_t)&guest_eventfd },
        { (char *)"eventfd2", (uintptr_t)&guest_eventfd },
        { (char *)"socket", (uintptr_t)&guest_socket },
        { (char *)"bind", (uintptr_t)&guest_bind },
        { (char *)"connect", (uintptr_t)&guest_connect },
        { (char *)"send", (uintptr_t)&guest_send },
        { (char *)"sendmsg", (uintptr_t)&guest_sendmsg },
        { (char *)"recvmsg", (uintptr_t)&guest_recvmsg },
        { (char *)"recv", (uintptr_t)&guest_recv },
        { (char *)"sendto", (uintptr_t)&guest_sendto },
        { (char *)"recvfrom", (uintptr_t)&guest_recvfrom },
        { (char *)"listen", (uintptr_t)&guest_listen },
        { (char *)"accept", (uintptr_t)&guest_accept },
        { (char *)"accept4", (uintptr_t)&guest_accept4 },
        { (char *)"getsockname", (uintptr_t)&guest_getsockname },
        { (char *)"getpeername", (uintptr_t)&guest_getpeername },
        { (char *)"setsockopt", (uintptr_t)&guest_setsockopt },
        { (char *)"getsockopt", (uintptr_t)&guest_getsockopt },
        { (char *)"shutdown", (uintptr_t)&guest_shutdown },
        { (char *)"getrandom", (uintptr_t)&guest_getrandom },
        { (char *)"sysconf", (uintptr_t)&guest_sysconf },
        { (char *)"getpagesize", (uintptr_t)&guest_getpagesize },
        { (char *)"uname", (uintptr_t)&guest_uname },
        { (char *)"gethostname", (uintptr_t)&guest_gethostname },
        { (char *)"mremap", (uintptr_t)&guest_mremap },
        { (char *)"mlock", (uintptr_t)&guest_mlock },
        { (char *)"munlock", (uintptr_t)&guest_munlock },
        { (char *)"mincore", (uintptr_t)&guest_mincore },
        { (char *)"mmap", (uintptr_t)&guest_mmap },
        { (char *)"mmap64", (uintptr_t)&guest_mmap64 },
        { (char *)"mmap2", (uintptr_t)&guest_mmap2 },
        { (char *)"munmap", (uintptr_t)&guest_munmap },
        { (char *)"mprotect", (uintptr_t)&guest_mprotect },
        { (char *)"msync", (uintptr_t)&guest_msync },
        { (char *)"madvise", (uintptr_t)&guest_madvise },
        { (char *)"getifaddrs", (uintptr_t)&guest_getifaddrs },
        { (char *)"freeifaddrs", (uintptr_t)&guest_freeifaddrs },
        { (char *)"if_nametoindex", (uintptr_t)&guest_if_nametoindex },
        { (char *)"if_indextoname", (uintptr_t)&guest_if_indextoname },
        { (char *)"inet_pton", (uintptr_t)&guest_inet_pton },
        { (char *)"inet_ntop", (uintptr_t)&guest_inet_ntop },
        { (char *)"getaddrinfo", (uintptr_t)&guest_getaddrinfo },
        { (char *)"freeaddrinfo", (uintptr_t)&guest_freeaddrinfo },
        { (char *)"getnameinfo", (uintptr_t)&guest_getnameinfo },
        { (char *)"gai_strerror", (uintptr_t)&guest_gai_strerror },
        { (char *)"socketpair", (uintptr_t)&guest_socketpair },
        { (char *)"close", (uintptr_t)&guest_close },
        { (char *)"fcntl", (uintptr_t)&guest_fcntl },
        { (char *)"dup", (uintptr_t)&guest_dup },
        { (char *)"dup2", (uintptr_t)&guest_dup2 },
        { (char *)"lseek", (uintptr_t)&guest_lseek },
        { (char *)"lseek64", (uintptr_t)&guest_lseek },
        { (char *)"pread", (uintptr_t)&guest_pread },
        { (char *)"pread64", (uintptr_t)&guest_pread },
        { (char *)"pwrite", (uintptr_t)&guest_pwrite },
        { (char *)"pwrite64", (uintptr_t)&guest_pwrite },
        { (char *)"fsync", (uintptr_t)&guest_fsync },
        { (char *)"ioctl", (uintptr_t)&guest_ioctl },
        { (char *)"flock", (uintptr_t)&guest_flock },
        { (char *)"ftruncate", (uintptr_t)&guest_ftruncate },
        { (char *)"ftruncate64", (uintptr_t)&guest_ftruncate64 },
        { (char *)"truncate", (uintptr_t)&guest_truncate },
        { (char *)"truncate64", (uintptr_t)&guest_truncate64 },
        { (char *)"fdatasync", (uintptr_t)&guest_fdatasync },
        { (char *)"isatty", (uintptr_t)&guest_isatty },
        { (char *)"fchmod", (uintptr_t)&guest_fchmod },
        { (char *)"chmod", (uintptr_t)&guest_chmod },
        { (char *)"fchmodat", (uintptr_t)&guest_fchmodat },
        { (char *)"opendir", (uintptr_t)&guest_opendir },
        { (char *)"readdir", (uintptr_t)&guest_readdir },
        { (char *)"readdir64", (uintptr_t)&guest_readdir },
        { (char *)"closedir", (uintptr_t)&guest_closedir },
        { (char *)"rewinddir", (uintptr_t)&guest_rewinddir },
        { (char *)"telldir", (uintptr_t)&guest_telldir },
        { (char *)"seekdir", (uintptr_t)&guest_seekdir },
        { (char *)"stat", (uintptr_t)&guest_stat },
        { (char *)"stat64", (uintptr_t)&guest_stat },
        { (char *)"lstat", (uintptr_t)&guest_lstat },
        { (char *)"lstat64", (uintptr_t)&guest_lstat },
        { (char *)"fstat", (uintptr_t)&guest_fstat },
        { (char *)"fstat64", (uintptr_t)&guest_fstat },
        { (char *)"fstatat", (uintptr_t)&guest_fstatat },
        { (char *)"fstatat64", (uintptr_t)&guest_fstatat },
        { (char *)"unlink", (uintptr_t)&guest_unlink },
        { (char *)"rmdir", (uintptr_t)&guest_rmdir },
        { (char *)"mkdir", (uintptr_t)&guest_mkdir },
        { (char *)"rename", (uintptr_t)&guest_rename },
        { (char *)"mkdirat", (uintptr_t)&guest_mkdirat },
        { (char *)"unlinkat", (uintptr_t)&guest_unlinkat },
        { (char *)"renameat", (uintptr_t)&guest_renameat },
        { (char *)"link", (uintptr_t)&guest_link },
        { (char *)"linkat", (uintptr_t)&guest_linkat },
        { (char *)"renameat2", (uintptr_t)&guest_renameat2 },
        { (char *)"access", (uintptr_t)&guest_access },
        { (char *)"faccessat", (uintptr_t)&guest_faccessat },
        { (char *)"readlink", (uintptr_t)&guest_readlink },
        { (char *)"readlinkat", (uintptr_t)&guest_readlinkat },
        { (char *)"symlink", (uintptr_t)&guest_symlink },
        { (char *)"symlinkat", (uintptr_t)&guest_symlinkat }
    };
    size_t count = sizeof(entries) / sizeof(entries[0]);
    if (!symbols || offset > capacity || count > capacity - offset) return 0;
    memcpy(symbols + offset, entries, sizeof(entries));
    return count;
}
