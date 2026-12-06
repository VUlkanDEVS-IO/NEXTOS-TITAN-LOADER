#include "titan_guest_properties.h"
#include "titan_abi_bridge.h"

#include <errno.h>
#include <stdatomic.h>
#include <stdint.h>
#include <string.h>

typedef struct TitanGuestPropInfo {
    char name[TITAN_GUEST_PROPERTY_NAME_MAX];
    char value[TITAN_GUEST_PROPERTY_VALUE_MAX];
    uint32_t serial;
} TitanGuestPropInfo;

static TitanGuestPropInfo g_properties[TITAN_GUEST_PROPERTY_CAPACITY];
static size_t g_property_count;
static uint32_t g_property_serial = 1;
static atomic_flag g_property_lock = ATOMIC_FLAG_INIT;

static void properties_lock(void) {
    while (atomic_flag_test_and_set_explicit(&g_property_lock, memory_order_acquire)) {}
}
static void properties_unlock(void) {
    atomic_flag_clear_explicit(&g_property_lock, memory_order_release);
}

static size_t bounded_length(const char *value, size_t capacity) {
    size_t length = 0;
    while (length < capacity && value[length] != '\0') ++length;
    return length;
}

static int validate_name(const char *name, size_t *length) {
    if (!name) return 0;
    size_t n = bounded_length(name, TITAN_GUEST_PROPERTY_NAME_MAX);
    if (n == 0 || n >= TITAN_GUEST_PROPERTY_NAME_MAX) return 0;
    for (size_t i = 0; i < n; ++i) {
        unsigned char ch = (unsigned char)name[i];
        if (!((ch >= 'a' && ch <= 'z') ||
              (ch >= 'A' && ch <= 'Z') ||
              (ch >= '0' && ch <= '9') ||
              ch == '.' || ch == '_' || ch == '-')) return 0;
    }
    if (length) *length = n;
    return 1;
}

static int validate_value(const char *value, size_t *length) {
    if (!value) return 0;
    size_t n = bounded_length(value, TITAN_GUEST_PROPERTY_VALUE_MAX);
    if (n >= TITAN_GUEST_PROPERTY_VALUE_MAX) return 0;
    if (length) *length = n;
    return 1;
}

static size_t find_property_locked(const char *name) {
    for (size_t i = 0; i < g_property_count; ++i) {
        if (strcmp(g_properties[i].name, name) == 0) return i;
    }
    return TITAN_GUEST_PROPERTY_CAPACITY;
}

/* Validate opaque prop_info handles by address before dereferencing them.
 * A guest may pass a stale or foreign pointer; never trust its contents. */
static size_t find_property_info_locked(const TitanGuestPropInfo *info) {
    if (!info) return TITAN_GUEST_PROPERTY_CAPACITY;
    for (size_t i = 0; i < g_property_count; ++i) {
        if (info == &g_properties[i]) return i;
    }
    return TITAN_GUEST_PROPERTY_CAPACITY;
}

int titan_guest_properties_init(const TitanGuestProperty *properties, size_t count) {
    if ((count && !properties) || count > TITAN_GUEST_PROPERTY_CAPACITY) {
        errno = EINVAL;
        return -1;
    }
    for (size_t i = 0; i < count; ++i) {
        if (!validate_name(properties[i].name, NULL) ||
            !validate_value(properties[i].value, NULL)) {
            errno = EINVAL;
            return -1;
        }
        for (size_t j = 0; j < i; ++j) {
            if (strcmp(properties[i].name, properties[j].name) == 0) {
                errno = EEXIST;
                return -1;
            }
        }
    }

    properties_lock();
    memset(g_properties, 0, sizeof(g_properties));
    g_property_count = count;
    for (size_t i = 0; i < count; ++i) {
        strcpy(g_properties[i].name, properties[i].name);
        strcpy(g_properties[i].value, properties[i].value);
        g_properties[i].serial = ++g_property_serial;
        if (g_property_serial == 0) g_properties[i].serial = ++g_property_serial;
    }
    properties_unlock();
    return 0;
}

int titan_guest_properties_set(const char *name, const char *value) {
    if (!validate_name(name, NULL) || !validate_value(value, NULL)) {
        errno = EINVAL;
        return -1;
    }
    properties_lock();
    size_t index = find_property_locked(name);
    if (index == TITAN_GUEST_PROPERTY_CAPACITY) {
        if (g_property_count >= TITAN_GUEST_PROPERTY_CAPACITY) {
            properties_unlock();
            errno = ENOSPC;
            return -1;
        }
        index = g_property_count++;
        strcpy(g_properties[index].name, name);
    }
    strcpy(g_properties[index].value, value);
    g_properties[index].serial = ++g_property_serial;
    if (g_property_serial == 0) g_properties[index].serial = ++g_property_serial;
    properties_unlock();
    return 0;
}

void titan_guest_properties_reset(void) {
    properties_lock();
    memset(g_properties, 0, sizeof(g_properties));
    g_property_count = 0;
    g_property_serial = 1;
    properties_unlock();
}

/* Bionic's deprecated getter returns the value length; a missing property
 * produces an empty output buffer and zero. PROP_VALUE_MAX is 92 bytes. */
static int TITAN_GUEST_ABI guest_system_property_get(const char *name, char *value) {
    if (!value) {
        errno = EINVAL;
        return 0;
    }
    value[0] = '\0';
    if (!validate_name(name, NULL)) {
        errno = EINVAL;
        return 0;
    }
    properties_lock();
    size_t index = find_property_locked(name);
    if (index == TITAN_GUEST_PROPERTY_CAPACITY) {
        properties_unlock();
        return 0;
    }
    size_t length = strlen(g_properties[index].value);
    memcpy(value, g_properties[index].value, length + 1);
    properties_unlock();
    return (int)length;
}

/* prop_info remains opaque to callers. Records have fixed addresses, so a
 * pointer returned by find stays valid until the guest property area resets. */
static const TitanGuestPropInfo *TITAN_GUEST_ABI
guest_system_property_find(const char *name) {
    if (!validate_name(name, NULL)) {
        errno = EINVAL;
        return NULL;
    }
    properties_lock();
    size_t index = find_property_locked(name);
    const TitanGuestPropInfo *result = index == TITAN_GUEST_PROPERTY_CAPACITY
        ? NULL : &g_properties[index];
    properties_unlock();
    return result;
}

static int TITAN_GUEST_ABI
guest_system_property_read(const TitanGuestPropInfo *info,
                           char *name, char *value) {
    if (!info || !name || !value) {
        errno = EINVAL;
        return -1;
    }
    properties_lock();
    size_t index = find_property_info_locked(info);
    if (index == TITAN_GUEST_PROPERTY_CAPACITY) {
        properties_unlock();
        errno = EINVAL;
        return -1;
    }
    memcpy(name, info->name, strlen(info->name) + 1u);
    memcpy(value, info->value, strlen(info->value) + 1u);
    int result = (int)strlen(info->value);
    properties_unlock();
    return result;
}

static uint32_t TITAN_GUEST_ABI
guest_system_property_serial(const TitanGuestPropInfo *info) {
    uint32_t result = 0;
    if (!info) {
        errno = EINVAL;
        return 0;
    }
    properties_lock();
    size_t index = find_property_info_locked(info);
    if (index < g_property_count && info == &g_properties[index])
        result = info->serial;
    else
        errno = EINVAL;
    properties_unlock();
    return result;
}

static uint32_t TITAN_GUEST_ABI guest_system_property_area_serial(void) {
    uint32_t result;
    properties_lock();
    result = g_property_serial;
    properties_unlock();
    return result;
}

typedef void (TITAN_GUEST_ABI *TitanPropertyReadCallback)(
    void *cookie, const char *name, const char *value, uint32_t serial);

static void TITAN_GUEST_ABI
guest_system_property_read_callback(const TitanGuestPropInfo *info,
                                    TitanPropertyReadCallback callback,
                                    void *cookie) {
    char name[TITAN_GUEST_PROPERTY_NAME_MAX];
    char value[TITAN_GUEST_PROPERTY_VALUE_MAX];
    uint32_t serial;
    if (!info || !callback) {
        errno = EINVAL;
        return;
    }
    properties_lock();
    size_t index = find_property_info_locked(info);
    if (index == TITAN_GUEST_PROPERTY_CAPACITY) {
        properties_unlock();
        errno = EINVAL;
        return;
    }
    memcpy(name, info->name, sizeof(name));
    memcpy(value, info->value, sizeof(value));
    serial = info->serial;
    properties_unlock();

    /* Never call guest code while holding the property-table spin lock. */
    callback(cookie, name, value, serial);
}

size_t titan_guest_properties_append_symbols(DynLibFunction *symbols,
                                             size_t capacity,
                                             size_t current_count) {
    static const struct {
        char *name;
        uintptr_t address;
    } providers[] = {
        {"__system_property_get", (uintptr_t)&guest_system_property_get},
        {"__system_property_find", (uintptr_t)&guest_system_property_find},
        {"__system_property_read", (uintptr_t)&guest_system_property_read},
        {"__system_property_serial", (uintptr_t)&guest_system_property_serial},
        {"__system_property_area_serial", (uintptr_t)&guest_system_property_area_serial},
        {"__system_property_read_callback", (uintptr_t)&guest_system_property_read_callback}
    };
    const size_t count = sizeof(providers) / sizeof(providers[0]);
    if (!symbols || current_count > capacity || capacity - current_count < count)
        return 0;
    for (size_t i = 0; i < count; ++i) {
        symbols[current_count + i].symbol = providers[i].name;
        symbols[current_count + i].func = providers[i].address;
    }
    return count;
}
