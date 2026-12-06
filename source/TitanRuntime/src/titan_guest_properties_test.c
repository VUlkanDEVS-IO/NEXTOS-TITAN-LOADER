#include "titan_guest_properties.h"
#include "titan_abi_bridge.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef int (TITAN_GUEST_ABI *GuestPropertyGet)(const char *, char *);
typedef const void *(TITAN_GUEST_ABI *GuestPropertyFind)(const char *);
typedef int (TITAN_GUEST_ABI *GuestPropertyRead)(const void *, char *, char *);
typedef uint32_t (TITAN_GUEST_ABI *GuestPropertySerial)(const void *);
typedef uint32_t (TITAN_GUEST_ABI *GuestPropertyAreaSerial)(void);
typedef void (TITAN_GUEST_ABI *GuestPropertyReadCallback)(
    void *, const char *, const char *, uint32_t);
typedef void (TITAN_GUEST_ABI *GuestPropertyReadWithCallback)(
    const void *, GuestPropertyReadCallback, void *);

typedef struct CallbackResult {
    int called;
    char name[TITAN_GUEST_PROPERTY_NAME_MAX];
    char value[TITAN_GUEST_PROPERTY_VALUE_MAX];
    uint32_t serial;
} CallbackResult;

static void TITAN_GUEST_ABI capture_property(void *cookie, const char *name,
                                              const char *value, uint32_t serial) {
    CallbackResult *result = (CallbackResult *)cookie;
    result->called++;
    snprintf(result->name, sizeof(result->name), "%s", name);
    snprintf(result->value, sizeof(result->value), "%s", value);
    result->serial = serial;
}

int main(void) {
    const TitanGuestProperty initial[] = {
        {"ro.titan.test", "ready"},
        {"debug.titan.mode", "audit"}
    };
    if (titan_guest_properties_init(initial, 2u) != 0) return 1;

    DynLibFunction table[6] = {{0}};
    if (titan_guest_properties_append_symbols(table, 6u, 0u) != 6u) return 2;
    GuestPropertyGet get = (GuestPropertyGet)table[0].func;
    GuestPropertyFind find = (GuestPropertyFind)table[1].func;
    GuestPropertyRead read = (GuestPropertyRead)table[2].func;
    GuestPropertySerial serial = (GuestPropertySerial)table[3].func;
    GuestPropertyAreaSerial area_serial = (GuestPropertyAreaSerial)table[4].func;
    GuestPropertyReadWithCallback read_callback =
        (GuestPropertyReadWithCallback)table[5].func;
    if (!get || !find || !read || !serial || !area_serial || !read_callback) return 3;

    char value[TITAN_GUEST_PROPERTY_VALUE_MAX] = {0};
    if (get("ro.titan.test", value) != 5 || strcmp(value, "ready") != 0) return 4;
    const void *info = find("ro.titan.test");
    if (!info || find("ro.titan.missing")) return 5;
    if (get("ro.titan.missing", value) != 0 || value[0] != '\0') return 6;

    char name[TITAN_GUEST_PROPERTY_NAME_MAX] = {0};
    const void *foreign_info = (const void *)(uintptr_t)1u;
    if (read(foreign_info, name, value) != -1 || serial(foreign_info) != 0u)
        return 18;
    CallbackResult invalid_callback = {0};
    read_callback(foreign_info, capture_property, &invalid_callback);
    if (invalid_callback.called != 0) return 19;
    memset(value, 0, sizeof(value));
    if (read(info, name, value) != 5 ||
        strcmp(name, "ro.titan.test") != 0 || strcmp(value, "ready") != 0) return 7;
    uint32_t before = serial(info);
    uint32_t area_before = area_serial();
    if (!before || !area_before) return 8;

    CallbackResult callback_result = {0};
    read_callback(info, capture_property, &callback_result);
    if (callback_result.called != 1 ||
        strcmp(callback_result.name, "ro.titan.test") != 0 ||
        strcmp(callback_result.value, "ready") != 0 ||
        callback_result.serial != before) return 9;

    if (titan_guest_properties_set("ro.titan.test", "updated") != 0) return 10;
    memset(value, 0x7f, sizeof(value));
    if (get("ro.titan.test", value) != 7 || strcmp(value, "updated") != 0) return 11;
    if (serial(info) == before || area_serial() == area_before) return 12;
    memset(value, 0, sizeof(value));
    if (read(info, name, value) != 7 || strcmp(value, "updated") != 0) return 13;

    if (titan_guest_properties_set("invalid name", "x") == 0) return 14;
    if (titan_guest_properties_set("ro.titan.long", "12345678901234567890123456789012345678901234567890123456789012345678901234567890123456789012") == 0) return 15;
    if (titan_guest_properties_append_symbols(table, 5u, 0u) != 0u) return 16;

    titan_guest_properties_reset();
    if (get("ro.titan.test", value) != 0 || value[0] != '\0') return 17;
    if (read(info, name, value) != -1 || serial(info) != 0u) return 20;
    puts("Titan guest Bionic property provider test: PASS");
    return 0;
}
