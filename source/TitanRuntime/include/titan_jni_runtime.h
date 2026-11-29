#ifndef TITAN_JNI_RUNTIME_H
#define TITAN_JNI_RUNTIME_H

#include "titan_native_methods.h"
#include <stdint.h>

/*
 * ARM32 JNI ABI tables.
 *
 * JNI uses pointers to interface pointers in C: native entrypoints receive
 * TitanJNIEnv* and JNI_OnLoad receives TitanJavaVM*. The slot layout is
 * standardized; this runtime deliberately implements only the functions that
 * have been confirmed by disassembly of the beta3 native libraries.
 */
#define TITAN_JNI_VERSION_1_6 0x00010006
#define TITAN_JNI_OK 0
#define TITAN_JNI_ERR (-1)
#define TITAN_JNI_EDETACHED (-2)
#define TITAN_JNI_EVERSION (-3)

#define TITAN_JNI_SLOT_GET_VERSION 4
#define TITAN_JNI_SLOT_FIND_CLASS 6
#define TITAN_JNI_SLOT_GET_OBJECT_CLASS 31
#define TITAN_JNI_SLOT_IS_INSTANCE_OF 32
#define TITAN_JNI_SLOT_NEW_GLOBAL_REF 21
#define TITAN_JNI_SLOT_DELETE_GLOBAL_REF 22
#define TITAN_JNI_SLOT_DELETE_LOCAL_REF 23
#define TITAN_JNI_SLOT_IS_SAME_OBJECT 24
#define TITAN_JNI_SLOT_NEW_LOCAL_REF 25
#define TITAN_JNI_SLOT_PUSH_LOCAL_FRAME 19
#define TITAN_JNI_SLOT_POP_LOCAL_FRAME 20
#define TITAN_JNI_SLOT_ENSURE_LOCAL_CAPACITY 26
#define TITAN_JNI_SLOT_NEW_STRING 163
#define TITAN_JNI_SLOT_GET_STRING_LENGTH 164
#define TITAN_JNI_SLOT_GET_STRING_CHARS 165
#define TITAN_JNI_SLOT_RELEASE_STRING_CHARS 166
#define TITAN_JNI_SLOT_NEW_STRING_UTF 167
#define TITAN_JNI_SLOT_GET_STRING_UTF_LENGTH 168
#define TITAN_JNI_SLOT_GET_STRING_UTF_CHARS 169
#define TITAN_JNI_SLOT_RELEASE_STRING_UTF_CHARS 170
#define TITAN_JNI_SLOT_GET_ARRAY_LENGTH 171
#define TITAN_JNI_SLOT_GET_BYTE_ARRAY_ELEMENTS 184
#define TITAN_JNI_SLOT_RELEASE_BYTE_ARRAY_ELEMENTS 192

#define TITAN_JNI_INVOKE_DESTROY_VM 3
#define TITAN_JNI_INVOKE_ATTACH_THREAD 4
#define TITAN_JNI_INVOKE_DETACH_THREAD 5
#define TITAN_JNI_INVOKE_GET_ENV 6
#define TITAN_JNI_INVOKE_ATTACH_DAEMON 7

#define TITAN_JNI_NATIVE_TABLE_SLOTS 234
#define TITAN_JNI_VM_TABLE_SLOTS 8

struct TitanJNINativeInterface {
    uintptr_t slots[TITAN_JNI_NATIVE_TABLE_SLOTS];
};

struct TitanJNIInvokeInterface {
    uintptr_t slots[TITAN_JNI_VM_TABLE_SLOTS];
};

#ifdef __cplusplus
extern "C" {
#endif

/* Initialize the partial JNI 1.6 ABI and its JavaVM invocation table. */
int titan_jni_runtime_init(void);
TitanJavaVM *titan_jni_runtime_vm(void);
TitanJNIEnv *titan_jni_runtime_env(void);

/* Create JNI string/byte[] handles for bridge code; caller owns each local ref. */
TitanJString titan_jni_runtime_new_string_utf(const char *modified_utf8);
TitanJString titan_jni_runtime_new_string_utf16(const uint16_t *chars, int32_t length);
TitanJByteArray titan_jni_runtime_new_byte_array(int32_t length);

/* Exercises the exact JNI slots used by the audited JNI_OnLoad/FM0D paths. */
int titan_jni_runtime_selftest(void);

#ifdef __cplusplus
}
#endif

#endif
