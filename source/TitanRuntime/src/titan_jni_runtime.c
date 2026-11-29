#define _GNU_SOURCE
#include "titan_jni_runtime.h"
#include "titan_abi_bridge.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TITAN_JNI_OBJECT_MAGIC 0x544A4E49u

enum TitanJNIObjectKind {
    TITAN_JNI_OBJECT_CLASS = 1,
    TITAN_JNI_OBJECT_BYTE_ARRAY = 2,
    TITAN_JNI_OBJECT_STRING = 3
};

struct TitanJObjectRef {
    uint32_t magic;
    uint32_t kind;
    uint32_t refs;
    uint32_t is_static;
    union {
        const char *class_name;
        struct {
            int8_t *data;
            int32_t length;
        } bytes;
        struct { char *modified_utf8; int32_t modified_utf8_length; uint16_t *utf16; int32_t utf16_length; } string;
    } value;
};

static struct TitanJNINativeInterface g_jni_table;
static struct TitanJNIInvokeInterface g_vm_table;
static _Thread_local TitanJNIEnv g_env_handle;
static _Thread_local int g_thread_attached;
static TitanJavaVM g_vm_handle;
static int g_initialized;

static struct TitanJObjectRef g_classes[] = {
    { TITAN_JNI_OBJECT_MAGIC, TITAN_JNI_OBJECT_CLASS, 1, 1,
      { .class_name = "org/fmod/AudioDevice" } },
    { TITAN_JNI_OBJECT_MAGIC, TITAN_JNI_OBJECT_CLASS, 1, 1,
      { .class_name = "org/fmod/MediaCodec" } },
    { TITAN_JNI_OBJECT_MAGIC, TITAN_JNI_OBJECT_CLASS, 1, 1,
      { .class_name = "org/fmod/FMOD" } },
    { TITAN_JNI_OBJECT_MAGIC, TITAN_JNI_OBJECT_CLASS, 1, 1,
      { .class_name = "com/supercell/titan/GameApp" } },
    { TITAN_JNI_OBJECT_MAGIC, TITAN_JNI_OBJECT_CLASS, 1, 1,
      { .class_name = "java/lang/Object" } },
    { TITAN_JNI_OBJECT_MAGIC, TITAN_JNI_OBJECT_CLASS, 1, 1,
      { .class_name = "java/lang/String" } },
    { TITAN_JNI_OBJECT_MAGIC, TITAN_JNI_OBJECT_CLASS, 1, 1,
      { .class_name = "java/lang/Class" } },
    { TITAN_JNI_OBJECT_MAGIC, TITAN_JNI_OBJECT_CLASS, 1, 1,
      { .class_name = "[B" } }
};

#if UINTPTR_MAX == 0xffffffffu
_Static_assert(sizeof(uintptr_t) == 4, "ARM32 JNI pointers must be 32-bit");
_Static_assert(TITAN_JNI_SLOT_FIND_CLASS * sizeof(uintptr_t) == 0x18,
               "FindClass slot offset mismatch");
_Static_assert(TITAN_JNI_SLOT_NEW_GLOBAL_REF * sizeof(uintptr_t) == 0x54,
               "NewGlobalRef slot offset mismatch");
_Static_assert(TITAN_JNI_SLOT_GET_BYTE_ARRAY_ELEMENTS * sizeof(uintptr_t) == 0x2e0,
               "GetByteArrayElements slot offset mismatch");
_Static_assert(TITAN_JNI_SLOT_RELEASE_BYTE_ARRAY_ELEMENTS * sizeof(uintptr_t) == 0x300,
               "ReleaseByteArrayElements slot offset mismatch");
_Static_assert(TITAN_JNI_INVOKE_GET_ENV * sizeof(uintptr_t) == 0x18,
               "JavaVM.GetEnv slot offset mismatch");
#endif

static int valid_env(TitanJNIEnv *env) {
    return env && *env == &g_jni_table;
}

static int valid_vm(TitanJavaVM *vm) {
    return vm && *vm == &g_vm_table;
}

static struct TitanJObjectRef *as_object(TitanJObject object) {
    struct TitanJObjectRef *ref = (struct TitanJObjectRef *)object;
    if (!ref || ref->magic != TITAN_JNI_OBJECT_MAGIC) return NULL;
    return ref;
}

static int32_t TITAN_GUEST_ABI jni_get_version(TitanJNIEnv *env) {
    return valid_env(env) ? TITAN_JNI_VERSION_1_6 : 0;
}

static TitanJClass TITAN_GUEST_ABI jni_find_class(TitanJNIEnv *env, const char *name) {
    if (!valid_env(env) || !name || !name[0]) return NULL;
    for (size_t i = 0; i < sizeof(g_classes) / sizeof(g_classes[0]); ++i) {
        if (strcmp(name, g_classes[i].value.class_name) == 0)
            return (TitanJClass)&g_classes[i];
    }
    fprintf(stderr, "[TitanJNI] FindClass unsupported: %s\n", name);
    return NULL;
}

static TitanJClass TITAN_GUEST_ABI jni_get_object_class(TitanJNIEnv *env, TitanJObject object) {
    struct TitanJObjectRef *ref;
    const char *name = NULL;
    if (!valid_env(env) || !(ref = as_object(object))) return NULL;
    if (ref->kind == TITAN_JNI_OBJECT_CLASS) name = "java/lang/Class";
    else if (ref->kind == TITAN_JNI_OBJECT_STRING) name = "java/lang/String";
    else if (ref->kind == TITAN_JNI_OBJECT_BYTE_ARRAY) name = "[B";
    if (!name) return NULL;
    for (size_t i = 0; i < sizeof(g_classes) / sizeof(g_classes[0]); ++i)
        if (strcmp(name, g_classes[i].value.class_name) == 0)
            return (TitanJClass)&g_classes[i];
    return NULL;
}
static TitanJBoolean TITAN_GUEST_ABI jni_is_instance_of(
    TitanJNIEnv *env, TitanJObject object, TitanJClass clazz) {
    struct TitanJObjectRef *target;
    struct TitanJObjectRef *instance;
    if (!valid_env(env) || !(target = as_object((TitanJObject)clazz)) ||
        target->kind != TITAN_JNI_OBJECT_CLASS) return 0;
    if (!object) return 1;
    if (!(instance = as_object(object))) return 0;
    if (strcmp(target->value.class_name, "java/lang/Object") == 0) return 1;
    if (instance->kind == TITAN_JNI_OBJECT_CLASS)
        return (TitanJBoolean)(strcmp(target->value.class_name, "java/lang/Class") == 0);
    if (instance->kind == TITAN_JNI_OBJECT_STRING)
        return (TitanJBoolean)(strcmp(target->value.class_name, "java/lang/String") == 0);
    if (instance->kind == TITAN_JNI_OBJECT_BYTE_ARRAY)
        return (TitanJBoolean)(strcmp(target->value.class_name, "[B") == 0);
    return 0;
}

static TitanJObject TITAN_GUEST_ABI jni_new_global_ref(TitanJNIEnv *env, TitanJObject object) {
    struct TitanJObjectRef *ref;
    if (!valid_env(env) || !(ref = as_object(object))) return NULL;
    __atomic_add_fetch(&ref->refs, 1u, __ATOMIC_RELAXED);
    return object;
}

static void release_ref(TitanJObject object) {
    struct TitanJObjectRef *ref = as_object(object);
    if (!ref || ref->is_static) return;
    uint32_t previous = __atomic_load_n(&ref->refs, __ATOMIC_RELAXED);
    while (previous != 0u) {
        if (__atomic_compare_exchange_n(&ref->refs, &previous, previous - 1u,
                                        0, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) {
            if (previous == 1u) {
                if (ref->kind == TITAN_JNI_OBJECT_BYTE_ARRAY) {
                    free(ref->value.bytes.data);
                } else if (ref->kind == TITAN_JNI_OBJECT_STRING) {
                    free(ref->value.string.modified_utf8);
                    free(ref->value.string.utf16);
                }
                ref->magic = 0;
                free(ref);
            }
            return;
        }
    }
}


#define TITAN_JNI_LOCAL_REF_CAPACITY 512
#define TITAN_JNI_LOCAL_FRAME_DEPTH 32
static _Thread_local TitanJObject g_local_refs[TITAN_JNI_LOCAL_REF_CAPACITY];
static _Thread_local uint16_t g_local_frame_marks[TITAN_JNI_LOCAL_FRAME_DEPTH];
static _Thread_local unsigned g_local_ref_top;
static _Thread_local unsigned g_local_frame_depth;

static void local_refs_reset(void) {
    memset(g_local_refs, 0, sizeof(g_local_refs));
    memset(g_local_frame_marks, 0, sizeof(g_local_frame_marks));
    g_local_ref_top = 0;
    g_local_frame_depth = 1;
}
static int local_ref_add(TitanJObject object) {
    unsigned mark;
    if (!object) return 1;
    if (g_local_frame_depth == 0) local_refs_reset();
    mark = g_local_frame_marks[g_local_frame_depth - 1u];
    for (unsigned i = mark; i < g_local_ref_top; ++i) {
        if (!g_local_refs[i]) { g_local_refs[i] = object; return 1; }
    }
    if (g_local_ref_top >= TITAN_JNI_LOCAL_REF_CAPACITY) return 0;
    g_local_refs[g_local_ref_top++] = object;
    return 1;
}
static int local_ref_remove(TitanJObject object) {
    if (!object) return 1;
    for (unsigned i = g_local_ref_top; i > 0; --i) {
        if (g_local_refs[i - 1u] == object) {
            g_local_refs[i - 1u] = NULL;
            return 1;
        }
    }
    return 0;
}
static unsigned local_ref_count_from(unsigned mark) {
    unsigned count = 0;
    for (unsigned i = mark; i < g_local_ref_top; ++i)
        if (g_local_refs[i]) ++count;
    return count;
}
static void local_refs_clear_from(unsigned mark) {
    while (g_local_ref_top > mark) {
        TitanJObject object = g_local_refs[--g_local_ref_top];
        g_local_refs[g_local_ref_top] = NULL;
        if (object) release_ref(object);
    }
}
static void TITAN_GUEST_ABI jni_delete_global_ref(TitanJNIEnv *env, TitanJObject object) {
    if (valid_env(env)) release_ref(object);
}

static void TITAN_GUEST_ABI jni_delete_local_ref(TitanJNIEnv *env, TitanJObject object) {
    if (valid_env(env) && object && local_ref_remove(object)) release_ref(object);
}

static TitanJObject TITAN_GUEST_ABI jni_new_local_ref(TitanJNIEnv *env, TitanJObject object) {
    struct TitanJObjectRef *ref;
    if (!valid_env(env) || !(ref = as_object(object))) return NULL;
    if (!local_ref_add(object)) return NULL;
    if (!ref->is_static) __atomic_add_fetch(&ref->refs, 1u, __ATOMIC_RELAXED);
    return object;
}
static int32_t TITAN_GUEST_ABI jni_ensure_local_capacity(TitanJNIEnv *env, int32_t capacity) {
    unsigned mark;
    if (!valid_env(env) || capacity < 0 || capacity > (int32_t)TITAN_JNI_LOCAL_REF_CAPACITY) return TITAN_JNI_ERR;
    if (g_local_frame_depth == 0) local_refs_reset();
    mark = g_local_frame_marks[g_local_frame_depth - 1u];
    return capacity <= (int32_t)(TITAN_JNI_LOCAL_REF_CAPACITY - mark - local_ref_count_from(mark)) ? TITAN_JNI_OK : TITAN_JNI_ERR;
}
static int32_t TITAN_GUEST_ABI jni_push_local_frame(TitanJNIEnv *env, int32_t capacity) {
    if (!valid_env(env) || capacity < 0 || g_local_frame_depth >= TITAN_JNI_LOCAL_FRAME_DEPTH || jni_ensure_local_capacity(env, capacity) != TITAN_JNI_OK) return TITAN_JNI_ERR;
    g_local_frame_marks[g_local_frame_depth++] = (uint16_t)g_local_ref_top;
    return TITAN_JNI_OK;
}
static TitanJObject TITAN_GUEST_ABI jni_pop_local_frame(TitanJNIEnv *env, TitanJObject result) {
    TitanJObject preserved = NULL;
    if (!valid_env(env) || g_local_frame_depth <= 1u) return NULL;
    if (result) {
        struct TitanJObjectRef *ref = as_object(result);
        if (!ref) return NULL;
        if (!ref->is_static) __atomic_add_fetch(&ref->refs, 1u, __ATOMIC_RELAXED);
        preserved = result;
    }
    local_refs_clear_from(g_local_frame_marks[--g_local_frame_depth]);
    if (preserved && !local_ref_add(preserved)) {
        release_ref(preserved);
        return NULL;
    }
    return preserved;
}

static TitanJBoolean TITAN_GUEST_ABI jni_is_same_object(TitanJNIEnv *env,
                                         TitanJObject first,
                                         TitanJObject second) {
    if (!valid_env(env)) return 0;
    return (TitanJBoolean)(first == second);
}


static TitanJString TITAN_GUEST_ABI jni_new_string(TitanJNIEnv *env, const TitanJChar *chars, int32_t length) {
    if (!valid_env(env)) return NULL;
    return titan_jni_runtime_new_string_utf16(chars, length);
}
static int32_t TITAN_GUEST_ABI jni_get_string_length(TitanJNIEnv *env, TitanJString string) {
    struct TitanJObjectRef *ref;
    if (!valid_env(env) || !(ref = as_object((TitanJObject)string)) ||
        ref->kind != TITAN_JNI_OBJECT_STRING || !ref->value.string.utf16) return -1;
    return ref->value.string.utf16_length;
}
static const TitanJChar *TITAN_GUEST_ABI jni_get_string_chars(TitanJNIEnv *env, TitanJString string, TitanJBoolean *is_copy) {
    struct TitanJObjectRef *ref;
    if (is_copy) *is_copy = 0;
    if (!valid_env(env) || !(ref = as_object((TitanJObject)string)) ||
        ref->kind != TITAN_JNI_OBJECT_STRING || !ref->value.string.utf16) return NULL;
    return ref->value.string.utf16;
}
static void TITAN_GUEST_ABI jni_release_string_chars(TitanJNIEnv *env, TitanJString string, const TitanJChar *chars) {
    struct TitanJObjectRef *ref;
    if (!valid_env(env) || !(ref = as_object((TitanJObject)string)) ||
        ref->kind != TITAN_JNI_OBJECT_STRING || chars != ref->value.string.utf16)
        fprintf(stderr, "[TitanJNI] invalid ReleaseStringChars handle\\n");
}

static TitanJString TITAN_GUEST_ABI jni_new_string_utf(TitanJNIEnv *env, const char *text) {
    if (!valid_env(env) || !text) return NULL;
    return titan_jni_runtime_new_string_utf(text);
}
static int32_t modified_utf8_encoded_length(const uint16_t *units, int32_t count) {
    uint64_t length = 0;
    for (int32_t i = 0; i < count; ++i) {
        uint16_t ch = units[i];
        length += (ch == 0) ? 2u : (ch <= 0x7fu) ? 1u : (ch <= 0x7ffu) ? 2u : 3u;
        if (length > INT32_MAX) return -1;
    }
    return (int32_t)length;
}
static char *encode_modified_utf8(const uint16_t *units, int32_t count, int32_t *out_length) {
    int32_t length = modified_utf8_encoded_length(units, count);
    char *out;
    size_t pos = 0;
    if (length < 0) return NULL;
    out = (char *)malloc((size_t)length + 1u);
    if (!out) return NULL;
    for (int32_t i = 0; i < count; ++i) {
        uint16_t ch = units[i];
        if (ch == 0) {
            out[pos++] = (char)0xc0; out[pos++] = (char)0x80;
        } else if (ch <= 0x7f) {
            out[pos++] = (char)ch;
        } else if (ch <= 0x7ff) {
            out[pos++] = (char)(0xc0 | (ch >> 6));
            out[pos++] = (char)(0x80 | (ch & 0x3f));
        } else {
            out[pos++] = (char)(0xe0 | (ch >> 12));
            out[pos++] = (char)(0x80 | ((ch >> 6) & 0x3f));
            out[pos++] = (char)(0x80 | (ch & 0x3f));
        }
    }
    out[pos] = '\0';
    if (out_length) *out_length = length;
    return out;
}
static int32_t TITAN_GUEST_ABI jni_get_string_utf_length(TitanJNIEnv *env, TitanJString string) {
    struct TitanJObjectRef *ref;
    if (!valid_env(env) || !(ref = as_object((TitanJObject)string)) ||
        ref->kind != TITAN_JNI_OBJECT_STRING || !ref->value.string.utf16) return -1;
    return modified_utf8_encoded_length(ref->value.string.utf16, ref->value.string.utf16_length);
}
static const char *TITAN_GUEST_ABI jni_get_string_utf_chars(TitanJNIEnv *env, TitanJString string, TitanJBoolean *is_copy) {
    struct TitanJObjectRef *ref;
    if (is_copy) *is_copy = 0;
    if (!valid_env(env) || !(ref = as_object((TitanJObject)string)) ||
        ref->kind != TITAN_JNI_OBJECT_STRING || !ref->value.string.utf16) return NULL;
    if (!ref->value.string.modified_utf8) {
        ref->value.string.modified_utf8 = encode_modified_utf8(
            ref->value.string.utf16, ref->value.string.utf16_length,
            &ref->value.string.modified_utf8_length);
        if (!ref->value.string.modified_utf8) return NULL;
    }
    if (is_copy) *is_copy = 1;
    return ref->value.string.modified_utf8;
}
static void TITAN_GUEST_ABI jni_release_string_utf_chars(TitanJNIEnv *env, TitanJString string, const char *chars) {
    struct TitanJObjectRef *ref;
    if (!valid_env(env) || !(ref = as_object((TitanJObject)string)) ||
        ref->kind != TITAN_JNI_OBJECT_STRING || !ref->value.string.modified_utf8 ||
        chars != ref->value.string.modified_utf8)
        fprintf(stderr, "[TitanJNI] invalid ReleaseStringUTFChars handle\\n");
}

static int32_t TITAN_GUEST_ABI jni_get_array_length(TitanJNIEnv *env, TitanJObject array) {
    struct TitanJObjectRef *ref;
    if (!valid_env(env) || !(ref = as_object(array)) ||
        ref->kind != TITAN_JNI_OBJECT_BYTE_ARRAY)
        return -1;
    return ref->value.bytes.length;
}

static int8_t *TITAN_GUEST_ABI jni_get_byte_array_elements(TitanJNIEnv *env,
                                            TitanJByteArray array,
                                            TitanJBoolean *is_copy) {
    struct TitanJObjectRef *ref;
    if (is_copy) *is_copy = 0;
    if (!valid_env(env) || !(ref = as_object((TitanJObject)array)) ||
        ref->kind != TITAN_JNI_OBJECT_BYTE_ARRAY)
        return NULL;
    return ref->value.bytes.data;
}

static void TITAN_GUEST_ABI jni_release_byte_array_elements(TitanJNIEnv *env,
                                             TitanJByteArray array,
                                             int8_t *elements,
                                             TitanJInt mode) {
    struct TitanJObjectRef *ref;
    (void)mode;
    if (!valid_env(env) || !(ref = as_object((TitanJObject)array)) ||
        ref->kind != TITAN_JNI_OBJECT_BYTE_ARRAY ||
        elements != ref->value.bytes.data) {
        fprintf(stderr, "[TitanJNI] invalid ReleaseByteArrayElements handle\n");
    }
    /* GetByteArrayElements returns the array's pinned storage, so no copy back. */
}

static int32_t TITAN_GUEST_ABI vm_destroy(TitanJavaVM *vm) {
    return valid_vm(vm) ? TITAN_JNI_OK : TITAN_JNI_ERR;
}

static int32_t TITAN_GUEST_ABI vm_attach(TitanJavaVM *vm, void **out_env, void *args) {
    (void)args;
    if (!valid_vm(vm) || !out_env) return TITAN_JNI_ERR;
    local_refs_reset();
    g_env_handle = &g_jni_table;
    g_thread_attached = 1;
    *out_env = &g_env_handle;
    return TITAN_JNI_OK;
}

static int32_t TITAN_GUEST_ABI vm_detach(TitanJavaVM *vm) {
    if (!valid_vm(vm) || !g_thread_attached) return TITAN_JNI_ERR;
    local_refs_clear_from(0);
    local_refs_reset();
    g_thread_attached = 0;
    g_env_handle = NULL;
    return TITAN_JNI_OK;
}

static int32_t TITAN_GUEST_ABI vm_get_env(TitanJavaVM *vm, void **out_env, int32_t version) {
    if (!valid_vm(vm) || !out_env) return TITAN_JNI_ERR;
    if (version != 0x00010001 && version != 0x00010002 &&
        version != 0x00010004 && version != TITAN_JNI_VERSION_1_6)
        return TITAN_JNI_EVERSION;
    if (!g_thread_attached || g_env_handle != &g_jni_table) return TITAN_JNI_EDETACHED;
    *out_env = &g_env_handle;
    return TITAN_JNI_OK;
}

int titan_jni_runtime_init(void) {
    memset(&g_jni_table, 0, sizeof(g_jni_table));
    memset(&g_vm_table, 0, sizeof(g_vm_table));

#define SET_JNI_SLOT(index, function) \
    (g_jni_table.slots[(index)] = (uintptr_t)(function))
#define SET_VM_SLOT(index, function) \
    (g_vm_table.slots[(index)] = (uintptr_t)(function))

    SET_JNI_SLOT(TITAN_JNI_SLOT_GET_VERSION, jni_get_version);
    SET_JNI_SLOT(TITAN_JNI_SLOT_FIND_CLASS, jni_find_class);
    SET_JNI_SLOT(TITAN_JNI_SLOT_GET_OBJECT_CLASS, jni_get_object_class);
    SET_JNI_SLOT(TITAN_JNI_SLOT_IS_INSTANCE_OF, jni_is_instance_of);
    SET_JNI_SLOT(TITAN_JNI_SLOT_NEW_GLOBAL_REF, jni_new_global_ref);
    SET_JNI_SLOT(TITAN_JNI_SLOT_DELETE_GLOBAL_REF, jni_delete_global_ref);
    SET_JNI_SLOT(TITAN_JNI_SLOT_DELETE_LOCAL_REF, jni_delete_local_ref);
    SET_JNI_SLOT(TITAN_JNI_SLOT_IS_SAME_OBJECT, jni_is_same_object);
    SET_JNI_SLOT(TITAN_JNI_SLOT_NEW_LOCAL_REF, jni_new_local_ref);
    SET_JNI_SLOT(TITAN_JNI_SLOT_PUSH_LOCAL_FRAME, jni_push_local_frame);
    SET_JNI_SLOT(TITAN_JNI_SLOT_POP_LOCAL_FRAME, jni_pop_local_frame);
    SET_JNI_SLOT(TITAN_JNI_SLOT_ENSURE_LOCAL_CAPACITY, jni_ensure_local_capacity);
    SET_JNI_SLOT(TITAN_JNI_SLOT_NEW_STRING, jni_new_string);
    SET_JNI_SLOT(TITAN_JNI_SLOT_GET_STRING_LENGTH, jni_get_string_length);
    SET_JNI_SLOT(TITAN_JNI_SLOT_GET_STRING_CHARS, jni_get_string_chars);
    SET_JNI_SLOT(TITAN_JNI_SLOT_RELEASE_STRING_CHARS, jni_release_string_chars);
    SET_JNI_SLOT(TITAN_JNI_SLOT_NEW_STRING_UTF, jni_new_string_utf);
    SET_JNI_SLOT(TITAN_JNI_SLOT_GET_STRING_UTF_LENGTH, jni_get_string_utf_length);
    SET_JNI_SLOT(TITAN_JNI_SLOT_GET_STRING_UTF_CHARS, jni_get_string_utf_chars);
    SET_JNI_SLOT(TITAN_JNI_SLOT_RELEASE_STRING_UTF_CHARS, jni_release_string_utf_chars);
    SET_JNI_SLOT(TITAN_JNI_SLOT_GET_ARRAY_LENGTH, jni_get_array_length);
    SET_JNI_SLOT(TITAN_JNI_SLOT_GET_BYTE_ARRAY_ELEMENTS,
                 jni_get_byte_array_elements);
    SET_JNI_SLOT(TITAN_JNI_SLOT_RELEASE_BYTE_ARRAY_ELEMENTS,
                 jni_release_byte_array_elements);

    SET_VM_SLOT(TITAN_JNI_INVOKE_DESTROY_VM, vm_destroy);
    SET_VM_SLOT(TITAN_JNI_INVOKE_ATTACH_THREAD, vm_attach);
    SET_VM_SLOT(TITAN_JNI_INVOKE_DETACH_THREAD, vm_detach);
    SET_VM_SLOT(TITAN_JNI_INVOKE_GET_ENV, vm_get_env);
    SET_VM_SLOT(TITAN_JNI_INVOKE_ATTACH_DAEMON, vm_attach);

#undef SET_JNI_SLOT
#undef SET_VM_SLOT

    local_refs_reset();
    g_env_handle = &g_jni_table;
    g_thread_attached = 1; /* The thread creating the VM is attached. */
    g_vm_handle = &g_vm_table;
    g_initialized = 1;
    return 0;
}

TitanJavaVM *titan_jni_runtime_vm(void) {
    return g_initialized ? &g_vm_handle : NULL;
}

TitanJNIEnv *titan_jni_runtime_env(void) {
    return g_initialized && g_thread_attached && g_env_handle == &g_jni_table
        ? &g_env_handle : NULL;
}


static int valid_modified_utf8(const unsigned char *s) {
    while (*s) {
        if (*s <= 0x7f) { ++s; continue; }
        if (*s == 0xc0 && s[1] == 0x80) { s += 2; continue; }
        if (*s >= 0xc2 && *s <= 0xdf && (s[1] & 0xc0) == 0x80) { s += 2; continue; }
        if (*s >= 0xe0 && *s <= 0xef && s[1] && s[2] &&
            (s[2] & 0xc0) == 0x80 &&
            (( *s == 0xe0 && s[1] >= 0xa0 && s[1] <= 0xbf) ||
             ( *s != 0xe0 && (s[1] & 0xc0) == 0x80))) { s += 3; continue; }
        return 0;
    }
    return 1;
}

TitanJString titan_jni_runtime_new_string_utf(const char *modified_utf8) {
    struct TitanJObjectRef *ref;
    const unsigned char *s;
    size_t bytes;
    size_t units = 0;
    if (!g_initialized || !modified_utf8 ||
        !valid_modified_utf8((const unsigned char *)modified_utf8)) return NULL;
    bytes = strlen(modified_utf8);
    if (bytes > INT32_MAX) return NULL;
    for (s = (const unsigned char *)modified_utf8; *s; ) {
        ++units;
        if (*s <= 0x7f) s += 1;
        else if (*s == 0xc0 || (*s >= 0xc2 && *s <= 0xdf)) s += 2;
        else s += 3;
    }
    if (units > INT32_MAX) return NULL;
    ref = (struct TitanJObjectRef *)calloc(1, sizeof(*ref));
    if (!ref) return NULL;
    ref->value.string.utf16 = (uint16_t *)calloc(units ? units : 1u, sizeof(uint16_t));
    if (!ref->value.string.utf16) { free(ref); return NULL; }
    s = (const unsigned char *)modified_utf8;
    for (size_t i = 0; i < units; ++i) {
        if (*s <= 0x7f) {
            ref->value.string.utf16[i] = *s++;
        } else if (*s == 0xc0) {
            ref->value.string.utf16[i] = 0;
            s += 2;
        } else if (*s <= 0xdf) {
            ref->value.string.utf16[i] = (uint16_t)(((s[0] & 0x1f) << 6) | (s[1] & 0x3f));
            s += 2;
        } else {
            ref->value.string.utf16[i] = (uint16_t)(((s[0] & 0x0f) << 12) |
                ((s[1] & 0x3f) << 6) | (s[2] & 0x3f));
            s += 3;
        }
    }
    ref->magic = TITAN_JNI_OBJECT_MAGIC;
    ref->kind = TITAN_JNI_OBJECT_STRING;
    ref->refs = 1;
    ref->value.string.utf16_length = (int32_t)units;
    if (!local_ref_add((TitanJObject)ref)) { release_ref((TitanJObject)ref); return NULL; }
    return (TitanJString)ref;
}

TitanJString titan_jni_runtime_new_string_utf16(const uint16_t *chars, int32_t length) {
    struct TitanJObjectRef *ref;
    if (!g_initialized || length < 0 || (length > 0 && !chars)) return NULL;
    ref = (struct TitanJObjectRef *)calloc(1, sizeof(*ref));
    if (!ref) return NULL;
    if (length > 0) {
        if ((size_t)length > SIZE_MAX / sizeof(uint16_t)) { free(ref); return NULL; }
        ref->value.string.utf16 = (uint16_t *)malloc((size_t)length * sizeof(uint16_t));
        if (!ref->value.string.utf16) { free(ref); return NULL; }
        memcpy(ref->value.string.utf16, chars, (size_t)length * sizeof(uint16_t));
    } else {
        ref->value.string.utf16 = (uint16_t *)calloc(1, sizeof(uint16_t));
        if (!ref->value.string.utf16) { free(ref); return NULL; }
    }
    ref->magic = TITAN_JNI_OBJECT_MAGIC;
    ref->kind = TITAN_JNI_OBJECT_STRING;
    ref->refs = 1;
    ref->value.string.utf16_length = length;
    if (!local_ref_add((TitanJObject)ref)) { release_ref((TitanJObject)ref); return NULL; }
    return (TitanJString)ref;
}

TitanJByteArray titan_jni_runtime_new_byte_array(int32_t length) {
    struct TitanJObjectRef *ref;
    if (!g_initialized || length < 0) return NULL;
    ref = (struct TitanJObjectRef *)calloc(1, sizeof(*ref));
    if (!ref) return NULL;
    if (length > 0) {
        ref->value.bytes.data = (int8_t *)calloc((size_t)length, 1u);
        if (!ref->value.bytes.data) {
            free(ref);
            return NULL;
        }
    }
    ref->magic = TITAN_JNI_OBJECT_MAGIC;
    ref->kind = TITAN_JNI_OBJECT_BYTE_ARRAY;
    ref->refs = 1;
    ref->value.bytes.length = length;
    if (!local_ref_add((TitanJObject)ref)) { release_ref((TitanJObject)ref); return NULL; }
    return (TitanJByteArray)ref;
}

int titan_jni_runtime_selftest(void) {
    typedef int32_t (TITAN_GUEST_ABI *GetEnvFn)(TitanJavaVM *, void **, int32_t);
    typedef TitanJClass (TITAN_GUEST_ABI *FindClassFn)(TitanJNIEnv *, const char *);
    typedef TitanJObject (TITAN_GUEST_ABI *NewGlobalRefFn)(TitanJNIEnv *, TitanJObject);
    typedef int32_t (TITAN_GUEST_ABI *GetArrayLengthFn)(TitanJNIEnv *, TitanJObject);
    typedef int8_t *(TITAN_GUEST_ABI *GetByteArrayElementsFn)(TitanJNIEnv *, TitanJByteArray,
                                               TitanJBoolean *);
    typedef void (TITAN_GUEST_ABI *ReleaseByteArrayElementsFn)(TitanJNIEnv *, TitanJByteArray,
                                                int8_t *, TitanJInt);
    TitanJavaVM *vm = titan_jni_runtime_vm();
    void *env_out = NULL;
    TitanJNIEnv *env;
    GetEnvFn get_env;
    FindClassFn find_class;
    NewGlobalRefFn new_global_ref;
    GetArrayLengthFn get_array_length;
    GetByteArrayElementsFn get_elements;
    ReleaseByteArrayElementsFn release_elements;
    TitanJClass clazz;
    TitanJObject global_class;
    TitanJByteArray array;
    TitanJBoolean is_copy = 1;
    int8_t *bytes;

    if (!vm || !*vm) return -1;
    get_env = (GetEnvFn)(uintptr_t)(*vm)->slots[TITAN_JNI_INVOKE_GET_ENV];
    if (!get_env || get_env(vm, &env_out, TITAN_JNI_VERSION_1_6) != TITAN_JNI_OK)
        return -2;
    env = (TitanJNIEnv *)env_out;
    if (!env || !*env) return -3;

    find_class = (FindClassFn)(uintptr_t)(*env)->slots[TITAN_JNI_SLOT_FIND_CLASS];
    new_global_ref = (NewGlobalRefFn)(uintptr_t)
        (*env)->slots[TITAN_JNI_SLOT_NEW_GLOBAL_REF];
    get_array_length = (GetArrayLengthFn)(uintptr_t)
        (*env)->slots[TITAN_JNI_SLOT_GET_ARRAY_LENGTH];
    get_elements = (GetByteArrayElementsFn)(uintptr_t)
        (*env)->slots[TITAN_JNI_SLOT_GET_BYTE_ARRAY_ELEMENTS];
    release_elements = (ReleaseByteArrayElementsFn)(uintptr_t)
        (*env)->slots[TITAN_JNI_SLOT_RELEASE_BYTE_ARRAY_ELEMENTS];
    if (!find_class || !new_global_ref || !get_array_length ||
        !get_elements || !release_elements) return -4;

    clazz = find_class(env, "org/fmod/MediaCodec");
    if (!clazz) return -5;
    global_class = new_global_ref(env, (TitanJObject)clazz);
    if (global_class != (TitanJObject)clazz) return -6;

    array = titan_jni_runtime_new_byte_array(8);
    if (!array) return -7;
    if (get_array_length(env, (TitanJObject)array) != 8) return -8;
    bytes = get_elements(env, array, &is_copy);
    if (!bytes || is_copy) return -9;
    bytes[0] = 0x2a;
    release_elements(env, array, bytes, 0);
    if (bytes[0] != 0x2a) return -10;

    /* Release the test array's local reference and the class global reference. */
    {
        void (*delete_local)(TitanJNIEnv *, TitanJObject) =
            (void (*)(TitanJNIEnv *, TitanJObject))(uintptr_t)
            (*env)->slots[TITAN_JNI_SLOT_DELETE_LOCAL_REF];
        void (*delete_global)(TitanJNIEnv *, TitanJObject) =
            (void (*)(TitanJNIEnv *, TitanJObject))(uintptr_t)
            (*env)->slots[TITAN_JNI_SLOT_DELETE_GLOBAL_REF];
        if (!delete_local || !delete_global) return -11;
        delete_local(env, (TitanJObject)array);
        delete_global(env, global_class);
    }
    return 0;
}
