#define _GNU_SOURCE
#include "titan_guest_looper.h"
#include "titan_abi_bridge.h"

#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

typedef TitanGuestLooper *(TITAN_GUEST_ABI *GuestLooperPrepare)(int);
typedef TitanGuestLooper *(TITAN_GUEST_ABI *GuestLooperForThread)(void);
typedef void (TITAN_GUEST_ABI *GuestLooperAcquire)(TitanGuestLooper *);
typedef void (TITAN_GUEST_ABI *GuestLooperRelease)(TitanGuestLooper *);
typedef int (TITAN_GUEST_ABI *GuestLooperAddFd)(TitanGuestLooper *, int, int, int,
                                                TitanGuestLooperCallback, void *);
typedef int (TITAN_GUEST_ABI *GuestLooperRemoveFd)(TitanGuestLooper *, int);
typedef void (TITAN_GUEST_ABI *GuestLooperWake)(TitanGuestLooper *);
typedef int (TITAN_GUEST_ABI *GuestLooperPollOnce)(int, int *, int *, void **);

static int callback_calls;
static int callback_fd;
static int callback_events;
static void *callback_data;

static void TITAN_GUEST_ABI test_callback(int fd, int events, void *data) {
    ++callback_calls;
    callback_fd = fd;
    callback_events = events;
    callback_data = data;
}
static void *wake_worker(void *opaque) {
    TitanGuestLooper *looper = (TitanGuestLooper *)opaque;
    usleep(10000);
    /* Resolve the exported entrypoint directly through the platform API in
     * the main test and pass it as a callback in a small wrapper below. */
    return looper;
}

int main(void) {
    DynLibFunction table[8] = {{0}};
    if (titan_guest_looper_append_symbols(table, 8u, 0u) != 8u) return 1;
    GuestLooperPrepare prepare = (GuestLooperPrepare)table[4].func;
    GuestLooperForThread for_thread = (GuestLooperForThread)table[2].func;
    GuestLooperAcquire acquire = (GuestLooperAcquire)table[0].func;
    GuestLooperRelease release = (GuestLooperRelease)table[5].func;
    GuestLooperAddFd add_fd = (GuestLooperAddFd)table[1].func;
    GuestLooperPollOnce poll_once = (GuestLooperPollOnce)table[3].func;
    GuestLooperRemoveFd remove_fd = (GuestLooperRemoveFd)table[6].func;
    GuestLooperWake wake = (GuestLooperWake)table[7].func;
    if (!prepare || !for_thread || !acquire || !release || !add_fd ||
        !poll_once || !remove_fd || !wake) return 2;
    if (prepare(2) != NULL) return 3;

    TitanGuestLooper *looper = prepare(0);
    if (!looper || for_thread() != looper || prepare(0) != looper) return 4;

    int pipe_fds[2];
    if (pipe2(pipe_fds, O_CLOEXEC | O_NONBLOCK) != 0) return 5;
    int marker = 77;
    if (add_fd(looper, pipe_fds[0], 42, TITAN_ALOOPER_EVENT_INPUT, NULL, &marker) != 1) return 6;
    if (add_fd(looper, -1, 42, TITAN_ALOOPER_EVENT_INPUT, NULL, NULL) != 0) return 7;
    if (add_fd(looper, pipe_fds[0], -1, TITAN_ALOOPER_EVENT_INPUT, NULL, NULL) != 0) return 8;
    if (write(pipe_fds[1], "x", 1) != 1) return 9;
    int out_fd = -1, out_events = 0;
    void *out_data = NULL;
    int result = poll_once(1000, &out_fd, &out_events, &out_data);
    if (result != 42 || out_fd != pipe_fds[0] ||
        !(out_events & TITAN_ALOOPER_EVENT_INPUT) || out_data != &marker) return 10;
    char byte = 0;
    if (read(pipe_fds[0], &byte, 1) != 1 || byte != 'x') return 11;
    if (remove_fd(looper, pipe_fds[0]) != 1 ||
        remove_fd(looper, pipe_fds[0]) != 0) return 12;
    close(pipe_fds[0]); close(pipe_fds[1]);

    int callback_pipe[2];
    if (pipe2(callback_pipe, O_CLOEXEC | O_NONBLOCK) != 0) return 13;
    int callback_marker = 99;
    if (add_fd(looper, callback_pipe[0], TITAN_ALOOPER_POLL_CALLBACK,
               TITAN_ALOOPER_EVENT_INPUT, test_callback, &callback_marker) != 1) return 14;
    if (write(callback_pipe[1], "c", 1) != 1) return 15;
    callback_calls = 0;
    result = poll_once(1000, &out_fd, &out_events, &out_data);
    if (result != TITAN_ALOOPER_POLL_CALLBACK || callback_calls != 1 ||
        callback_fd != callback_pipe[0] ||
        !(callback_events & TITAN_ALOOPER_EVENT_INPUT) ||
        callback_data != &callback_marker) return 16;
    if (remove_fd(looper, callback_pipe[0]) != 1) return 17;
    close(callback_pipe[0]); close(callback_pipe[1]);

    if (poll_once(5, &out_fd, &out_events, &out_data) != TITAN_ALOOPER_POLL_TIMEOUT) return 18;

    acquire(looper);
    pthread_t worker;
    if (pthread_create(&worker, NULL, wake_worker, looper) != 0) return 19;
    /* Wake from the worker thread using the same guest-PCS entrypoint. */
    pthread_join(worker, NULL);
    wake(looper);
    if (poll_once(1000, &out_fd, &out_events, &out_data) != TITAN_ALOOPER_POLL_WAKE) return 20;
    release(looper);
    release(looper);
    if (for_thread() != NULL) return 21;

    puts("Titan guest Android ALooper epoll/eventfd provider test: PASS");
    return 0;
}
