#include "titan_jni_runtime.h"
#include "titan_abi_bridge.h"
#include <stdio.h>
#include <pthread.h>
#include <stdint.h>

static TitanJavaVM *g_vm;
static TitanJNIEnv *g_main_env;
static int g_thread_result;
static void *jni_worker(void *unused) {
    (void)unused;
    void *env = NULL;
    typedef int32_t (TITAN_GUEST_ABI *GetEnvFn)(TitanJavaVM *, void **, int32_t);
    typedef int32_t (TITAN_GUEST_ABI *AttachFn)(TitanJavaVM *, void **, void *);
    typedef int32_t (TITAN_GUEST_ABI *DetachFn)(TitanJavaVM *);
    GetEnvFn get_env = (GetEnvFn)(uintptr_t)(*g_vm)->slots[TITAN_JNI_INVOKE_GET_ENV];
    AttachFn attach = (AttachFn)(uintptr_t)(*g_vm)->slots[TITAN_JNI_INVOKE_ATTACH_THREAD];
    DetachFn detach = (DetachFn)(uintptr_t)(*g_vm)->slots[TITAN_JNI_INVOKE_DETACH_THREAD];
    if (get_env(g_vm, &env, TITAN_JNI_VERSION_1_6) != TITAN_JNI_EDETACHED) { g_thread_result = 1; return NULL; }
    if (attach(g_vm, &env, NULL) != TITAN_JNI_OK || !env || env == g_main_env) { g_thread_result = 2; return NULL; }
    if (get_env(g_vm, &env, TITAN_JNI_VERSION_1_6) != TITAN_JNI_OK) { g_thread_result = 3; return NULL; }
    if (detach(g_vm) != TITAN_JNI_OK) { g_thread_result = 4; return NULL; }
    if (get_env(g_vm, &env, TITAN_JNI_VERSION_1_6) != -2) { g_thread_result = 5; return NULL; }
    return NULL;
}

int main(void) {
    int rc;
    if (titan_jni_runtime_init() != 0) {
        fputs("JNI runtime initialization failed\n", stderr);
        return 1;
    }
    g_vm = titan_jni_runtime_vm();
    g_main_env = titan_jni_runtime_env();
    pthread_t worker;
    if (!g_vm || !g_main_env || pthread_create(&worker, NULL, jni_worker, NULL) != 0 ||
        pthread_join(worker, NULL) != 0 || g_thread_result != 0) {
        fputs("JNI per-thread attach/detach test failed\n", stderr);
        return 1;
    }
    rc = titan_jni_runtime_selftest();
    if (rc != 0) {
        fprintf(stderr, "JNI ABI self-test failed: %d\n", rc);
        return 1;
    }
    puts("JNI ABI self-test: PASS");
    puts("JNI per-thread attach/detach test: PASS");
    puts("Confirmed slots: JavaVM.GetEnv, JNIEnv.FindClass, NewGlobalRef,");
    puts("GetArrayLength, GetByteArrayElements, ReleaseByteArrayElements");
    return 0;
}
