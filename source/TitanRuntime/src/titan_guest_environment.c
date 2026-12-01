#define _GNU_SOURCE
#include "titan_guest_environment.h"
#include "titan_abi_bridge.h"
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define TITAN_ENV_CAPACITY 32u
#define TITAN_ENV_NAME_LIMIT 128u
#define TITAN_ENV_VALUE_LIMIT 1024u

static pthread_once_t g_environment_once = PTHREAD_ONCE_INIT;
static pthread_mutex_t g_environment_lock = PTHREAD_MUTEX_INITIALIZER;
static char *g_environment[TITAN_ENV_CAPACITY];
static char **g_guest_environ = g_environment;
static char g_default_program_name[] = "clash-royale";
static char *g_guest_program_name = g_default_program_name;

static void environment_initialize(void) {
    static const char *const defaults[] = {
        "LANG=C.UTF-8", "LC_ALL=C.UTF-8", "TZ=UTC", "HOME=/", "TMPDIR=/tmp"
    };
    for (size_t i = 0; i < sizeof(defaults) / sizeof(defaults[0]); ++i) {
        g_environment[i] = strdup(defaults[i]);
        if (!g_environment[i]) break;
    }
}
static void ensure_environment(void) {
    (void)pthread_once(&g_environment_once, environment_initialize);
}
static int valid_name(const char *name) {
    return name && name[0] && !strchr(name, '=') && strlen(name) <= TITAN_ENV_NAME_LIMIT;
}
static char *TITAN_GUEST_ABI guest_getenv(const char *name) {
    if (!valid_name(name)) return NULL;
    ensure_environment();
    size_t n = strlen(name);
    char *value = NULL;
    (void)pthread_mutex_lock(&g_environment_lock);
    for (size_t i = 0; i < TITAN_ENV_CAPACITY && g_guest_environ[i]; ++i) {
        if (!strncmp(g_guest_environ[i], name, n) && g_guest_environ[i][n] == '=') {
            value = g_guest_environ[i] + n + 1u;
            break;
        }
    }
    (void)pthread_mutex_unlock(&g_environment_lock);
    return value;
}
static int TITAN_GUEST_ABI guest_setenv(const char *name, const char *value, int overwrite) {
    if (!valid_name(name) || !value || strlen(value) > TITAN_ENV_VALUE_LIMIT) {
        errno = EINVAL; return -1;
    }
    ensure_environment();
    size_t name_len = strlen(name), value_len = strlen(value);
    char *entry = (char *)malloc(name_len + value_len + 2u);
    if (!entry) { errno = ENOMEM; return -1; }
    memcpy(entry, name, name_len);
    entry[name_len] = '=';
    memcpy(entry + name_len + 1u, value, value_len + 1u);

    int result = 0;
    (void)pthread_mutex_lock(&g_environment_lock);
    size_t free_slot = TITAN_ENV_CAPACITY;
    for (size_t i = 0; i < TITAN_ENV_CAPACITY; ++i) {
        char *old = g_guest_environ[i];
        if (!old) { if (free_slot == TITAN_ENV_CAPACITY) free_slot = i; continue; }
        if (!strncmp(old, name, name_len) && old[name_len] == '=') {
            if (!overwrite) { free(entry); entry = NULL; break; }
            free(old);
            g_guest_environ[i] = entry;
            entry = NULL;
            break;
        }
    }
    if (entry) {
        if (free_slot == TITAN_ENV_CAPACITY) { errno = ENOMEM; result = -1; }
        else { g_guest_environ[free_slot] = entry; entry = NULL; }
    }
    (void)pthread_mutex_unlock(&g_environment_lock);
    free(entry);
    return result;
}
static int TITAN_GUEST_ABI guest_unsetenv(const char *name) {
    if (!valid_name(name)) { errno = EINVAL; return -1; }
    ensure_environment();
    size_t n = strlen(name);
    (void)pthread_mutex_lock(&g_environment_lock);
    for (size_t i = 0; i < TITAN_ENV_CAPACITY; ) {
        char *entry = g_guest_environ[i];
        if (!entry) break;
        if (!strncmp(entry, name, n) && entry[n] == '=') {
            free(entry);
            for (size_t j = i; j + 1u < TITAN_ENV_CAPACITY; ++j)
                g_guest_environ[j] = g_guest_environ[j + 1u];
            g_guest_environ[TITAN_ENV_CAPACITY - 1u] = NULL;
            continue;
        }
        ++i;
    }
    (void)pthread_mutex_unlock(&g_environment_lock);
    return 0;
}
static const char *TITAN_GUEST_ABI guest_getprogname(void) {
    return g_guest_program_name ? g_guest_program_name : "";
}
int titan_guest_environment_init(const char *program_name, const char *home,
                                 const char *temporary_directory) {
    ensure_environment();
    if (program_name && program_name[0]) {
        char *copy = strdup(program_name);
        if (!copy) { errno = ENOMEM; return -1; }
        (void)pthread_mutex_lock(&g_environment_lock);
        if (g_guest_program_name != g_default_program_name) free(g_guest_program_name);
        g_guest_program_name = copy;
        (void)pthread_mutex_unlock(&g_environment_lock);
    }
    if (home && home[0] && guest_setenv("HOME", home, 1) != 0) return -1;
    if (temporary_directory && temporary_directory[0] &&
        guest_setenv("TMPDIR", temporary_directory, 1) != 0) return -1;
    return 0;
}
size_t titan_guest_environment_append_symbols(DynLibFunction *symbols,
                                               size_t capacity, size_t offset) {
    static DynLibFunction entries[6] = {
        {(char *)"getenv", (uintptr_t)&guest_getenv},
        {(char *)"setenv", (uintptr_t)&guest_setenv},
        {(char *)"unsetenv", (uintptr_t)&guest_unsetenv},
        {(char *)"getprogname", (uintptr_t)&guest_getprogname},
        {(char *)"environ", (uintptr_t)&g_guest_environ},
        {(char *)"__progname", (uintptr_t)&g_guest_program_name}
    };
    const size_t count = sizeof(entries) / sizeof(entries[0]);
    if (!symbols || offset > capacity || count > capacity - offset) return 0u;
    memcpy(symbols + offset, entries, sizeof(entries));
    return count;
}
