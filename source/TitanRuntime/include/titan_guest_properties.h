#ifndef TITAN_GUEST_PROPERTIES_H
#define TITAN_GUEST_PROPERTIES_H

#include <stddef.h>
#include "nextos_so_util_api.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TITAN_GUEST_PROPERTY_NAME_MAX 32u
#define TITAN_GUEST_PROPERTY_VALUE_MAX 92u
#define TITAN_GUEST_PROPERTY_CAPACITY 128u

typedef struct TitanGuestProperty {
    const char *name;
    const char *value;
} TitanGuestProperty;

/* Populate the read-only Bionic property view from the runtime's real
 * environment/profile before guest application startup. No synthetic Android
 * build properties are inserted by this module. */
int titan_guest_properties_init(const TitanGuestProperty *properties, size_t count);
int titan_guest_properties_set(const char *name, const char *value);
void titan_guest_properties_reset(void);

/* Appends the guest-PCS __system_property_get/find entrypoints. */
size_t titan_guest_properties_append_symbols(DynLibFunction *symbols,
                                             size_t capacity,
                                             size_t current_count);

#ifdef __cplusplus
}
#endif
#endif
