#ifndef TITAN_GUEST_ASSETS_H
#define TITAN_GUEST_ASSETS_H

#include <stddef.h>
#include "nextos_so_util_api.h"

#ifdef __cplusplus
extern "C" {
#endif

/* APK-backed Android NDK asset manager. APK paths refer to the staged split
 * APK files under the installed game directory. The JNI bridge must bind the
 * actual AssetManager jobject/global-ref before guest code calls fromJava.
 * AAsset_openFileDescriptor64 returns a sandbox virtual FD and therefore
 * requires titan_guest_fs_init to have completed. */
int titan_guest_assets_init(const char *const *apk_paths, size_t apk_count);
int titan_guest_assets_bind_java_manager(void *java_asset_manager_ref);
void titan_guest_assets_reset(void);
size_t titan_guest_assets_append_symbols(DynLibFunction *symbols,
                                         size_t capacity,
                                         size_t current_count);

#ifdef __cplusplus
}
#endif
#endif
