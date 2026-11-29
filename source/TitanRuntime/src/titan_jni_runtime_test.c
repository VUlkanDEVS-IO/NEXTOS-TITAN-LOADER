#include "titan_jni_runtime.h"
#include "titan_abi_bridge.h"
#include <stdio.h>
#include <pthread.h>
#include <stdint.h>
#include <string.h>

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
    if (get_env(g_vm, &env, TITAN_JNI_VERSION_1_6) != TITAN_JNI_EDETACHED) { g_thread_result = 5; return NULL; }
    return NULL;
}

int main(void) {
    int rc;
    if (titan_jni_runtime_init() != 0) {
        fputs("JNI runtime initialization failed\n", stderr);
        return 1;
    }
    {
        TitanJNIEnv *env = titan_jni_runtime_env();
        typedef TitanJClass (TITAN_GUEST_ABI *FindClassFn)(TitanJNIEnv *, const char *);
        typedef TitanJClass (TITAN_GUEST_ABI *GetObjectClassFn)(TitanJNIEnv *, TitanJObject);
        typedef TitanJBoolean (TITAN_GUEST_ABI *IsInstanceOfFn)(TitanJNIEnv *, TitanJObject, TitanJClass);
        FindClassFn find = (FindClassFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_FIND_CLASS];
        GetObjectClassFn get_class = (GetObjectClassFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_GET_OBJECT_CLASS];
        IsInstanceOfFn is_instance = (IsInstanceOfFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_IS_INSTANCE_OF];
        TitanJClass string_class = find(env, "java/lang/String");
        TitanJClass object_class = find(env, "java/lang/Object");
        TitanJClass byte_array_class = find(env, "[B");
        TitanJString string = titan_jni_runtime_new_string_utf("class-check");
        TitanJByteArray bytes = titan_jni_runtime_new_byte_array(4);
        if (!find || !get_class || !is_instance || !string_class || !object_class ||
            !byte_array_class || !string || !bytes ||
            get_class(env, (TitanJObject)string) != string_class ||
            get_class(env, (TitanJObject)bytes) != byte_array_class ||
            !is_instance(env, (TitanJObject)string, string_class) ||
            !is_instance(env, (TitanJObject)string, object_class) ||
            is_instance(env, (TitanJObject)string, byte_array_class) ||
            !is_instance(env, (TitanJObject)bytes, byte_array_class) ||
            !is_instance(env, NULL, string_class)) {
            fputs("JNI object class/type self-test failed\\n", stderr);
            return 1;
        }
    }

    g_vm = titan_jni_runtime_vm();
    g_main_env = titan_jni_runtime_env();
    pthread_t worker;
    if (!g_vm || !g_main_env || pthread_create(&worker, NULL, jni_worker, NULL) != 0 ||
        pthread_join(worker, NULL) != 0 || g_thread_result != 0) {
        fputs("JNI per-thread attach/detach test failed\n", stderr);
        return 1;
    }

    {
        TitanJNIEnv *env = titan_jni_runtime_env();
        typedef TitanJString (TITAN_GUEST_ABI *NewStringFn)(TitanJNIEnv *, const char *);
        typedef int32_t (TITAN_GUEST_ABI *LengthFn)(TitanJNIEnv *, TitanJString);
        typedef const char *(TITAN_GUEST_ABI *CharsFn)(TitanJNIEnv *, TitanJString, TitanJBoolean *);
        typedef void (TITAN_GUEST_ABI *ReleaseFn)(TitanJNIEnv *, TitanJString, const char *);
        NewStringFn make = (NewStringFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_NEW_STRING_UTF];
        LengthFn length = (LengthFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_GET_STRING_UTF_LENGTH];
        CharsFn chars_fn = (CharsFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_GET_STRING_UTF_CHARS];
        ReleaseFn release = (ReleaseFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_RELEASE_STRING_UTF_CHARS];
        const char sample[] = "Titan UTF-8 bridge";
        TitanJBoolean is_copy = 0;
        TitanJString value = make(env, sample);
        const char *chars = value ? chars_fn(env, value, &is_copy) : NULL;
        if (!value || !chars || !is_copy || length(env, value) != (int32_t)(sizeof(sample)-1) ||
            strcmp(chars, sample) != 0) {
            fputs("JNI string UTF self-test failed\n", stderr);
            return 1;
        }
        {
            typedef int32_t (TITAN_GUEST_ABI *Get16LengthFn)(TitanJNIEnv *, TitanJString);
            typedef const TitanJChar *(TITAN_GUEST_ABI *Get16CharsFn)(TitanJNIEnv *, TitanJString, TitanJBoolean *);
            Get16LengthFn get16_length = (Get16LengthFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_GET_STRING_LENGTH];
            Get16CharsFn get16_chars = (Get16CharsFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_GET_STRING_CHARS];
            TitanJBoolean copied = 1;
            const TitanJChar *u16 = get16_chars(env, value, &copied);
            if (!u16 || copied || get16_length(env, value) != (int32_t)(sizeof(sample)-1)) {
                fputs("JNI UTF-8 to UTF-16 conversion test failed\n", stderr);
                return 1;
            }
            for (size_t i = 0; i < sizeof(sample)-1; ++i) {
                if (u16[i] != (unsigned char)sample[i]) return 1;
            }
        }
        release(env, value, chars);

        {
            const char modified_nul[] = "\xc0\x80";
            const char malformed[] = "\xc1\x81";
            TitanJString nul_string = make(env, modified_nul);
            if (!nul_string || length(env, nul_string) != 2 || make(env, malformed) != NULL) {
                fputs("JNI modified UTF-8 validation test failed\n", stderr);
                return 1;
            }
            {
                void (TITAN_GUEST_ABI *del_string)(TitanJNIEnv *, TitanJObject) =
                    (void (TITAN_GUEST_ABI *)(TitanJNIEnv *, TitanJObject))(uintptr_t)
                    (*env)->slots[TITAN_JNI_SLOT_DELETE_LOCAL_REF];
                del_string(env, (TitanJObject)nul_string);
            }
        }
        {
            void (TITAN_GUEST_ABI *del)(TitanJNIEnv *, TitanJObject) =
                (void (TITAN_GUEST_ABI *)(TitanJNIEnv *, TitanJObject))(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_DELETE_LOCAL_REF];
            del(env, (TitanJObject)value);
        }
    }

    {
        TitanJNIEnv *env = titan_jni_runtime_env();
        typedef TitanJString (TITAN_GUEST_ABI *NewStringFn)(TitanJNIEnv *, const TitanJChar *, int32_t);
        typedef int32_t (TITAN_GUEST_ABI *LengthFn)(TitanJNIEnv *, TitanJString);
        typedef const TitanJChar *(TITAN_GUEST_ABI *CharsFn)(TitanJNIEnv *, TitanJString, TitanJBoolean *);
        typedef void (TITAN_GUEST_ABI *ReleaseFn)(TitanJNIEnv *, TitanJString, const TitanJChar *);
        NewStringFn make = (NewStringFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_NEW_STRING];
        LengthFn length = (LengthFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_GET_STRING_LENGTH];
        CharsFn chars_fn = (CharsFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_GET_STRING_CHARS];
        ReleaseFn release = (ReleaseFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_RELEASE_STRING_CHARS];
        const TitanJChar sample[] = { 'A', 0, 0xd83d, 0xde00 };
        TitanJBoolean is_copy = 1;
        TitanJString value = make(env, sample, 4);
        const TitanJChar *chars = value ? chars_fn(env, value, &is_copy) : NULL;
        if (!value || !chars || is_copy || length(env, value) != 4 ||
            memcmp(chars, sample, sizeof(sample)) != 0) {
            fputs("JNI UTF-16 string self-test failed\n", stderr);
            return 1;
        }
        release(env, value, chars);
        {
            typedef int32_t (TITAN_GUEST_ABI *UtfLengthFn)(TitanJNIEnv *, TitanJString);
            typedef const char *(TITAN_GUEST_ABI *UtfCharsFn)(TitanJNIEnv *, TitanJString, TitanJBoolean *);
            typedef void (TITAN_GUEST_ABI *UtfReleaseFn)(TitanJNIEnv *, TitanJString, const char *);
            UtfLengthFn utf_length = (UtfLengthFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_GET_STRING_UTF_LENGTH];
            UtfCharsFn utf_chars = (UtfCharsFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_GET_STRING_UTF_CHARS];
            UtfReleaseFn utf_release = (UtfReleaseFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_RELEASE_STRING_UTF_CHARS];
            const char expected[] = { 'A', (char)0xc0, (char)0x80, (char)0xed, (char)0xa0, (char)0xbd, (char)0xed, (char)0xb8, (char)0x80, 0 };
            TitanJBoolean copied = 0;
            const char *encoded = utf_chars(env, value, &copied);
            if (!encoded || !copied || utf_length(env, value) != 9 ||
                memcmp(encoded, expected, sizeof(expected)) != 0) {
                fputs("JNI UTF-16 to modified UTF-8 conversion test failed\n", stderr);
                return 1;
            }
            utf_release(env, value, encoded);
        }

        if (make(env, NULL, 1) != NULL || make(env, sample, -1) != NULL) {
            fputs("JNI UTF-16 invalid-input test failed\n", stderr);
            return 1;
        }
        {
            void (TITAN_GUEST_ABI *del)(TitanJNIEnv *, TitanJObject) =
                (void (TITAN_GUEST_ABI *)(TitanJNIEnv *, TitanJObject))(uintptr_t)
                (*env)->slots[TITAN_JNI_SLOT_DELETE_LOCAL_REF];
            del(env, (TitanJObject)value);
        }
    }


    {
        TitanJNIEnv *env = titan_jni_runtime_env();
        typedef int32_t (TITAN_GUEST_ABI *EnsureFn)(TitanJNIEnv *, int32_t);
        typedef int32_t (TITAN_GUEST_ABI *PushFn)(TitanJNIEnv *, int32_t);
        typedef TitanJObject (TITAN_GUEST_ABI *PopFn)(TitanJNIEnv *, TitanJObject);
        typedef TitanJString (TITAN_GUEST_ABI *NewStringFn)(TitanJNIEnv *, const char *);
        typedef int32_t (TITAN_GUEST_ABI *LengthFn)(TitanJNIEnv *, TitanJString);
        typedef void (TITAN_GUEST_ABI *DeleteFn)(TitanJNIEnv *, TitanJObject);
        EnsureFn ensure = (EnsureFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_ENSURE_LOCAL_CAPACITY];
        PushFn push = (PushFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_PUSH_LOCAL_FRAME];
        PopFn pop = (PopFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_POP_LOCAL_FRAME];
        NewStringFn make = (NewStringFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_NEW_STRING_UTF];
        LengthFn length = (LengthFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_GET_STRING_UTF_LENGTH];
        DeleteFn del = (DeleteFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_DELETE_LOCAL_REF];
        if (!ensure || !push || !pop || !make || !length || !del ||
            ensure(env, 8) != TITAN_JNI_OK || ensure(env, -1) != TITAN_JNI_ERR ||
            push(env, 8) != TITAN_JNI_OK) {
            fputs("JNI local-frame setup test failed\n", stderr); return 1;
        }
        TitanJString child = make(env, "child-frame");
        if (!child || length(env, child) != 11 || push(env, 4) != TITAN_JNI_OK) return 1;
        TitanJString nested = make(env, "nested");
        if (!nested || length(env, nested) != 6 || pop(env, NULL) != NULL || length(env, child) != 11) {
            fputs("JNI nested PopLocalFrame test failed\n", stderr); return 1;
        }
        TitanJString kept = make(env, "preserved");
        if (!kept || pop(env, (TitanJObject)kept) != (TitanJObject)kept || length(env, kept) != 9) {
            fputs("JNI PopLocalFrame result preservation failed\n", stderr); return 1;
        }
        del(env, (TitanJObject)kept);
        if (pop(env, NULL) != NULL) {
            fputs("JNI base local frame must not be popped\n", stderr); return 1;
        }
    }

    rc = titan_jni_runtime_selftest();
    if (rc != 0) {
        fprintf(stderr, "JNI ABI self-test failed: %d\n", rc);
        return 1;
    }
    puts("JNI ABI self-test: PASS");
    puts("JNI per-thread attach/detach test: PASS");
    puts("JNI local-reference frame test: PASS");
    puts("Confirmed slots: JavaVM.GetEnv, JNIEnv.FindClass, NewGlobalRef,");
    puts("GetArrayLength, GetByteArrayElements, ReleaseByteArrayElements");
    return 0;
}
