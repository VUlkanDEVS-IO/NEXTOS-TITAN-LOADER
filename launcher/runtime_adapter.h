#ifndef NEXTOS_RUNTIME_ADAPTER_H
#define NEXTOS_RUNTIME_ADAPTER_H
#include <stddef.h>
int nextos_runtime_is_ready(void);
const char *nextos_runtime_status(void);
int nextos_runtime_launch(const char *app_directory,char *reason,size_t reason_size);
#endif
