#define _GNU_SOURCE
#include "titan_guest_tp_gate.h"

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>

#if defined(__arm__)
static _Thread_local volatile uint32_t host_tls_cookie = 0x713A55AAu;

typedef struct TpGateTestContext {
    void *host_tp;
    void *guest_tp;
} TpGateTestContext;

static int host_callback(void *opaque) {
    TpGateTestContext *context = (TpGateTestContext *)opaque;
    if (titan_guest_tp_read() != context->host_tp) return 71;
    if (host_tls_cookie != 0x713A55AAu) return 72;
    return 73;
}

__attribute__((no_stack_protector))
static int guest_callback(void *opaque) {
    TpGateTestContext *context = (TpGateTestContext *)opaque;
    int result;
    if (titan_guest_tp_read() != context->guest_tp) return 81;
    result = titan_guest_tp_call_host_asm(context->host_tp, host_callback, context);
    if (titan_guest_tp_read() != context->guest_tp) return 82;
    return result;
}

int main(void) {
    TpGateTestContext context;
    int result;
    if (posix_memalign(&context.guest_tp, 32, 64) != 0) return 1;
    context.host_tp = titan_guest_tp_read();
    host_tls_cookie = 0x713A55AAu;
    result = titan_guest_tp_call_guest(context.guest_tp, guest_callback, &context);
    if (result != 73 || titan_guest_tp_read() != context.host_tp ||
        host_tls_cookie != 0x713A55AAu) {
        free(context.guest_tp);
        return 2;
    }
    free(context.guest_tp);
    return 0;
}
#else
static int unused_callback(void *arg) {
    return arg != 0;
}
int main(void) {
    if (titan_guest_tp_call_guest(0, unused_callback, 0) != -EINVAL) return 1;
    if (titan_guest_tp_call_guest((void *)(uintptr_t)32, unused_callback, 0) != -ENOTSUP) return 2;
    return 0;
}
#endif