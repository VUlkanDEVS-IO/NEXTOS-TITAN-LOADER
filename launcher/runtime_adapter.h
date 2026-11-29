#ifndef NEXTOS_RUNTIME_ADAPTER_H
#define NEXTOS_RUNTIME_ADAPTER_H

#include <stddef.h>

#define NEXTOS_LAUNCH_BLOCKED 78

const char *nextos_runtime_status(void);
int nextos_runtime_launch(const char *game_id, char *reason, size_t reason_size);

#endif
