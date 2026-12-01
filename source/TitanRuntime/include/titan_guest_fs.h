#ifndef TITAN_GUEST_FS_H
#define TITAN_GUEST_FS_H

#include <stddef.h>
#include <stdint.h>
#include "titan_abi_bridge.h"
#include "nextos_so_util_api.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Host-side setup: root_directory must be a trusted, pre-created directory.
 * All guest paths are interpreted beneath it. The root cannot be changed
 * while guest threads are running. */
int titan_guest_fs_init(const char *root_directory);
void titan_guest_fs_shutdown(void);
int titan_guest_fs_is_ready(void);
size_t titan_guest_fs_virtual_fd_count(void);
/* Host-side bridge for APIs that create/consume file descriptors. adopt takes
 * ownership of host_fd; duplicate returns a caller-owned host descriptor. */
int titan_guest_fs_adopt_host_fd(int host_fd);
int titan_guest_fs_duplicate_host_fd(int guest_fd);
int titan_guest_fs_openat_guest(int guest_dirfd, const char *path, int flags, unsigned int mode);
long titan_guest_fs_read_guest(int guest_fd, void *buffer, size_t count);
long titan_guest_fs_write_guest(int guest_fd, const void *buffer, size_t count);
long long titan_guest_fs_lseek_guest(int guest_fd, long long offset, int whence);
int titan_guest_fs_close_guest(int guest_fd);

/* Android Bionic 32-bit ARM stat ABI. This is deliberately distinct from
 * the host libc struct stat; guest pointers must use this exact layout. */
typedef struct TitanAndroidTimespec32 {
    int32_t tv_sec;
    int32_t tv_nsec;
} TitanAndroidTimespec32;

typedef struct TitanAndroidStat32 {
    uint64_t st_dev;
    uint8_t __pad0[4];
    uint32_t __st_ino;
    uint32_t st_mode;
    uint32_t st_nlink;
    uint32_t st_uid;
    uint32_t st_gid;
    uint64_t st_rdev;
    uint8_t __pad3[4];
    int64_t st_size;
    uint32_t st_blksize;
    uint64_t st_blocks;
    TitanAndroidTimespec32 st_atim;
    TitanAndroidTimespec32 st_mtim;
    TitanAndroidTimespec32 st_ctim;
    uint64_t st_ino;
} TitanAndroidStat32;

/* Bionic ARM32 dirent layout (dirent and dirent64 are identical).
 * DIR handles returned to the guest are opaque virtual tokens, never host DIR*. */
typedef struct TitanAndroidDirent32 {
    uint64_t d_ino;
    int64_t d_off;
    uint16_t d_reclen;
    uint8_t d_type;
    char d_name[256];
} TitanAndroidDirent32;

/* Internal: append guest filesystem exports to a caller-owned table. */
size_t titan_guest_fs_append_symbols(DynLibFunction *symbols, size_t capacity,
                                     size_t offset);

#ifdef __cplusplus
}
#endif
#endif
