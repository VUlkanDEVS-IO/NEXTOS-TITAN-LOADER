#ifndef TITAN_GUEST_LOOPER_H
#define TITAN_GUEST_LOOPER_H

#include <stddef.h>
#include "nextos_so_util_api.h"
#include "titan_abi_bridge.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TITAN_ALOOPER_PREPARE_ALLOW_NON_CALLBACKS 1
#define TITAN_ALOOPER_EVENT_INPUT 1
#define TITAN_ALOOPER_EVENT_OUTPUT 2
#define TITAN_ALOOPER_EVENT_ERROR 4
#define TITAN_ALOOPER_EVENT_HANGUP 8
#define TITAN_ALOOPER_EVENT_INVALID 16
#define TITAN_ALOOPER_POLL_WAKE (-1)
#define TITAN_ALOOPER_POLL_CALLBACK (-2)
#define TITAN_ALOOPER_POLL_TIMEOUT (-3)
#define TITAN_ALOOPER_POLL_ERROR (-4)

typedef struct TitanGuestLooper TitanGuestLooper;
typedef void (TITAN_GUEST_ABI *TitanGuestLooperCallback)(int fd, int events, void *data);

size_t titan_guest_looper_append_symbols(DynLibFunction *symbols,
                                         size_t capacity,
                                         size_t current_count);

#ifdef __cplusplus
}
#endif
#endif
