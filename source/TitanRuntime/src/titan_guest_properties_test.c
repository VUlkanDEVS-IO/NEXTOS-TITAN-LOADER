#include "titan_guest_properties.h"
#include "titan_abi_bridge.h"

#include <stdio.h>
#include <string.h>

typedef int (TITAN_GUEST_ABI *GuestPropertyGet)(const char *, char *);
typedef const void *(TITAN_GUEST_ABI *GuestPropertyFind)(const char *);

int main(void) {
    const TitanGuestProperty initial[] = {
        {"ro.titan.test", "ready"},
        {"debug.titan.mode", "audit"}
    };
    if (titan_guest_properties_init(initial, 2u) != 0) return 1;

    DynLibFunction table[2] = {{0}};
    if (titan_guest_properties_append_symbols(table, 2u, 0u) != 2u) return 2;
    GuestPropertyGet get = (GuestPropertyGet)table[0].func;
    GuestPropertyFind find = (GuestPropertyFind)table[1].func;
    if (!get || !find) return 3;

    char value[TITAN_GUEST_PROPERTY_VALUE_MAX] = {0};
    if (get("ro.titan.test", value) != 5 || strcmp(value, "ready") != 0) return 4;
    if (!find("ro.titan.test") || find("ro.titan.missing")) return 5;
    if (get("ro.titan.missing", value) != 0 || value[0] != '\0') return 6;

    if (titan_guest_properties_set("ro.titan.test", "updated") != 0) return 7;
    memset(value, 0x7f, sizeof(value));
    if (get("ro.titan.test", value) != 7 || strcmp(value, "updated") != 0) return 8;

    if (titan_guest_properties_set("invalid name", "x") == 0) return 9;
    if (titan_guest_properties_set("ro.titan.long", "12345678901234567890123456789012345678901234567890123456789012345678901234567890123456789012") == 0) return 10;
    if (titan_guest_properties_append_symbols(table, 1u, 0u) != 0u) return 11;

    titan_guest_properties_reset();
    if (get("ro.titan.test", value) != 0 || value[0] != '\0') return 12;
    puts("Titan guest Bionic property provider test: PASS");
    return 0;
}
