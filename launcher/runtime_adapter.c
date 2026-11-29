#include "runtime_adapter.h"

#include <stdio.h>
#include <string.h>

const char *nextos_runtime_status(void) {
    return "OFFICIAL ANDROID RUNTIME NOT INSTALLED";
}

int nextos_runtime_launch(const char *game_id, char *reason, size_t reason_size) {
    if (!game_id || (strcmp(game_id, "clash-royale") != 0 &&
                     strcmp(game_id, "brawl-stars") != 0)) {
        if (reason && reason_size)
            snprintf(reason, reason_size, "Unknown game profile.");
        return NEXTOS_LAUNCH_BLOCKED;
    }

    if (reason && reason_size) {
        snprintf(reason, reason_size,
                 "Launch blocked: no compatible Android ART/runtime is installed. "
                 "The official game APK remains unchanged.");
    }
    return NEXTOS_LAUNCH_BLOCKED;
}
