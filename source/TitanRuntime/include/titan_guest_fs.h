#ifndef TITAN_GUEST_FS_H
#define TITAN_GUEST_FS_H

#include <stddef.h>
#include <stdint.h>
#include "titan_abi_bridge.h"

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

#ifdef __cplusplus
}
#endif
#endif
