#define _GNU_SOURCE
#include "titan_guest_looper.h"
#include "titan_guest_fs.h"

#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <unistd.h>

typedef struct TitanLooperRegistration {
    int fd;
    int host_fd;
    int ident;
    int events;
    TitanGuestLooperCallback callback;
    void *data;
    struct TitanLooperRegistration *next;
} TitanLooperRegistration;

struct TitanGuestLooper {
    int epoll_fd;
    int wake_fd;
    atomic_uint references;
    pthread_mutex_t lock;
    pthread_t owner;
    int owner_valid;
    TitanLooperRegistration *registrations;
};

static _Thread_local TitanGuestLooper *g_thread_looper;

static uint32_t to_epoll_events(int events) {
    uint32_t result = 0;
    if (events & TITAN_ALOOPER_EVENT_INPUT) result |= EPOLLIN;
    if (events & TITAN_ALOOPER_EVENT_OUTPUT) result |= EPOLLOUT;
#ifdef EPOLLRDHUP
    if (events & TITAN_ALOOPER_EVENT_HANGUP) result |= EPOLLRDHUP;
#endif
    result |= EPOLLERR | EPOLLHUP;
    return result;
}

static int from_epoll_events(uint32_t events) {
    int result = 0;
    if (events & (EPOLLIN | EPOLLPRI)) result |= TITAN_ALOOPER_EVENT_INPUT;
    if (events & EPOLLOUT) result |= TITAN_ALOOPER_EVENT_OUTPUT;
    if (events & EPOLLERR) result |= TITAN_ALOOPER_EVENT_ERROR;
    if (events & (EPOLLHUP
#ifdef EPOLLRDHUP
                  | EPOLLRDHUP
#endif
                  )) result |= TITAN_ALOOPER_EVENT_HANGUP;
    return result;
}

static TitanLooperRegistration *find_registration_by_guest_fd_locked(TitanGuestLooper *looper,
                                                                           int fd) {
    for (TitanLooperRegistration *item = looper->registrations; item; item = item->next) {
        if (item->fd == fd) return item;
    }
    return NULL;
}
static TitanLooperRegistration *find_registration_by_host_fd_locked(TitanGuestLooper *looper,
                                                                      int fd) {
    for (TitanLooperRegistration *item = looper->registrations; item; item = item->next) {
        if (item->host_fd == fd) return item;
    }
    return NULL;
}

static void destroy_looper(TitanGuestLooper *looper) {
    if (!looper) return;
    if (g_thread_looper == looper) g_thread_looper = NULL;
    TitanLooperRegistration *item = looper->registrations;
    while (item) {
        TitanLooperRegistration *next = item->next;
        if (item->host_fd >= 0) close(item->host_fd);
        free(item);
        item = next;
    }
    if (looper->wake_fd >= 0) close(looper->wake_fd);
    if (looper->epoll_fd >= 0) close(looper->epoll_fd);
    pthread_mutex_destroy(&looper->lock);
    free(looper);
}

static TitanGuestLooper *TITAN_GUEST_ABI guest_alooper_prepare(int options) {
    if ((options & ~TITAN_ALOOPER_PREPARE_ALLOW_NON_CALLBACKS) != 0) {
        errno = EINVAL;
        return NULL;
    }
    if (g_thread_looper) return g_thread_looper;

    TitanGuestLooper *looper = (TitanGuestLooper *)calloc(1, sizeof(*looper));
    if (!looper) return NULL;
    looper->epoll_fd = -1;
    looper->wake_fd = -1;
    if (pthread_mutex_init(&looper->lock, NULL) != 0) {
        free(looper);
        errno = ENOMEM;
        return NULL;
    }
    looper->epoll_fd = epoll_create1(EPOLL_CLOEXEC);
    if (looper->epoll_fd < 0) {
        pthread_mutex_destroy(&looper->lock);
        free(looper);
        return NULL;
    }
    looper->wake_fd = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    if (looper->wake_fd < 0) {
        close(looper->epoll_fd);
        pthread_mutex_destroy(&looper->lock);
        free(looper);
        return NULL;
    }
    struct epoll_event event;
    memset(&event, 0, sizeof(event));
    event.events = EPOLLIN;
    event.data.fd = looper->wake_fd;
    if (epoll_ctl(looper->epoll_fd, EPOLL_CTL_ADD, looper->wake_fd, &event) != 0) {
        close(looper->wake_fd);
        close(looper->epoll_fd);
        pthread_mutex_destroy(&looper->lock);
        free(looper);
        return NULL;
    }
    atomic_init(&looper->references, 1u);
    looper->owner = pthread_self();
    looper->owner_valid = 1;
    g_thread_looper = looper;
    return looper;
}

static TitanGuestLooper *TITAN_GUEST_ABI guest_alooper_for_thread(void) {
    return g_thread_looper;
}

static void TITAN_GUEST_ABI guest_alooper_acquire(TitanGuestLooper *looper) {
    if (looper) (void)atomic_fetch_add_explicit(&looper->references, 1u,
                                                memory_order_relaxed);
}

static void TITAN_GUEST_ABI guest_alooper_release(TitanGuestLooper *looper) {
    if (!looper) return;
    unsigned current = atomic_load_explicit(&looper->references, memory_order_acquire);
    while (current != 0u) {
        if (atomic_compare_exchange_weak_explicit(&looper->references, &current,
                                                  current - 1u,
                                                  memory_order_acq_rel,
                                                  memory_order_acquire)) {
            if (current == 1u) destroy_looper(looper);
            return;
        }
    }
}

static int TITAN_GUEST_ABI guest_alooper_add_fd(TitanGuestLooper *looper,
                                                 int fd,
                                                 int ident,
                                                 int events,
                                                 TitanGuestLooperCallback callback,
                                                 void *data) {
    if (!looper || fd < 0 || (events & ~(TITAN_ALOOPER_EVENT_INPUT |
        TITAN_ALOOPER_EVENT_OUTPUT)) != 0 || (!callback && ident < 0)) {
        errno = EINVAL;
        return 0;
    }
    int host_fd = titan_guest_fs_duplicate_host_fd(fd);
    if (host_fd < 0) return 0;

    TitanLooperRegistration *created = NULL;
    pthread_mutex_lock(&looper->lock);
    TitanLooperRegistration *registration =
        find_registration_by_guest_fd_locked(looper, fd);
    if (!registration) {
        created = (TitanLooperRegistration *)calloc(1, sizeof(*created));
        if (!created) {
            pthread_mutex_unlock(&looper->lock);
            close(host_fd);
            return 0;
        }
        registration = created;
    }
    struct epoll_event event;
    memset(&event, 0, sizeof(event));
    event.events = to_epoll_events(events);
    event.data.fd = host_fd;
    if (epoll_ctl(looper->epoll_fd, EPOLL_CTL_ADD, host_fd, &event) != 0) {
        free(created);
        pthread_mutex_unlock(&looper->lock);
        close(host_fd);
        return 0;
    }
    if (created) {
        registration->next = looper->registrations;
        looper->registrations = registration;
    } else {
        (void)epoll_ctl(looper->epoll_fd, EPOLL_CTL_DEL, registration->host_fd, NULL);
        close(registration->host_fd);
    }
    registration->fd = fd;
    registration->host_fd = host_fd;
    registration->ident = ident;
    registration->events = events;
    registration->callback = callback;
    registration->data = data;
    pthread_mutex_unlock(&looper->lock);
    return 1;
}

static int TITAN_GUEST_ABI guest_alooper_remove_fd(TitanGuestLooper *looper, int fd) {
    if (!looper || fd < 0) { errno = EINVAL; return 0; }
    pthread_mutex_lock(&looper->lock);
    TitanLooperRegistration **link = &looper->registrations;
    while (*link && (*link)->fd != fd) link = &(*link)->next;
    if (!*link) {
        pthread_mutex_unlock(&looper->lock);
        return 0;
    }
    TitanLooperRegistration *removed = *link;
    *link = removed->next;
    (void)epoll_ctl(looper->epoll_fd, EPOLL_CTL_DEL, removed->host_fd, NULL);
    pthread_mutex_unlock(&looper->lock);
    close(removed->host_fd);
    free(removed);
    return 1;
}

static void TITAN_GUEST_ABI guest_alooper_wake(TitanGuestLooper *looper) {
    if (!looper || looper->wake_fd < 0) return;
    uint64_t value = 1;
    ssize_t result;
    do {
        result = write(looper->wake_fd, &value, sizeof(value));
    } while (result < 0 && errno == EINTR);
}

static int TITAN_GUEST_ABI guest_alooper_poll_once(int timeout_millis,
                                                    int *out_fd,
                                                    int *out_events,
                                                    void **out_data) {
    TitanGuestLooper *looper = g_thread_looper;
    if (out_fd) *out_fd = -1;
    if (out_events) *out_events = 0;
    if (out_data) *out_data = NULL;
    if (!looper || (timeout_millis < -1) ||
        (looper->owner_valid && !pthread_equal(looper->owner, pthread_self()))) {
        errno = EINVAL;
        return TITAN_ALOOPER_POLL_ERROR;
    }

    struct epoll_event events[16];
    int count = epoll_wait(looper->epoll_fd, events, 16, timeout_millis);
    if (count == 0) return TITAN_ALOOPER_POLL_TIMEOUT;
    if (count < 0) {
        if (errno == EINTR) return TITAN_ALOOPER_POLL_WAKE;
        return TITAN_ALOOPER_POLL_ERROR;
    }

    for (int i = 0; i < count; ++i) {
        int fd = events[i].data.fd;
        if (fd == looper->wake_fd) {
            uint64_t value;
            while (read(looper->wake_fd, &value, sizeof(value)) > 0) {}
            return TITAN_ALOOPER_POLL_WAKE;
        }

        pthread_mutex_lock(&looper->lock);
        TitanLooperRegistration *registration = find_registration_by_host_fd_locked(looper, fd);
        if (!registration) {
            pthread_mutex_unlock(&looper->lock);
            continue;
        }
        int guest_fd = registration->fd;
        int ident = registration->ident;
        TitanGuestLooperCallback callback = registration->callback;
        void *data = registration->data;
        pthread_mutex_unlock(&looper->lock);

        int translated = from_epoll_events(events[i].events);
        if (callback) {
            callback(guest_fd, translated, data);
            return TITAN_ALOOPER_POLL_CALLBACK;
        }
        if (out_fd) *out_fd = guest_fd;
        if (out_events) *out_events = translated;
        if (out_data) *out_data = data;
        return ident;
    }
    return TITAN_ALOOPER_POLL_WAKE;
}

size_t titan_guest_looper_append_symbols(DynLibFunction *symbols,
                                         size_t capacity,
                                         size_t current_count) {
    static const size_t required = 8u;
    if (!symbols || current_count > capacity || capacity - current_count < required)
        return 0;
    DynLibFunction entries[8] = {
        {(char *)"ALooper_acquire", (uintptr_t)&guest_alooper_acquire},
        {(char *)"ALooper_addFd", (uintptr_t)&guest_alooper_add_fd},
        {(char *)"ALooper_forThread", (uintptr_t)&guest_alooper_for_thread},
        {(char *)"ALooper_pollOnce", (uintptr_t)&guest_alooper_poll_once},
        {(char *)"ALooper_prepare", (uintptr_t)&guest_alooper_prepare},
        {(char *)"ALooper_release", (uintptr_t)&guest_alooper_release},
        {(char *)"ALooper_removeFd", (uintptr_t)&guest_alooper_remove_fd},
        {(char *)"ALooper_wake", (uintptr_t)&guest_alooper_wake}
    };
    memcpy(symbols + current_count, entries, sizeof(entries));
    return required;
}
