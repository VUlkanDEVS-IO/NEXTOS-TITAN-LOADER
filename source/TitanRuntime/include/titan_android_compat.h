#ifndef TITAN_ANDROID_COMPAT_H
#define TITAN_ANDROID_COMPAT_H

#include "nextos_so_util_api.h"

/* Implemented by the ARMHF compatibility object built for the R36S target.
 * Returns zero after the asset root and Bionic compatibility layer initialize.
 * The symbol-table count is written to out_count (known table: 43 entries). */
int titan_android_compat_init(const char *asset_root);
DynLibFunction *titan_android_compat_symbols(int *out_count);

#endif

[executed on device: SnyX-PC (cde0589c-0418-41c7-a0c5-371e66fb4eb6)]