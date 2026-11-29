#include "titan_jni_runtime.h"
#include <stdio.h>

int main(void) {
    int rc;
    if (titan_jni_runtime_init() != 0) {
        fputs("JNI runtime initialization failed\n", stderr);
        return 1;
    }
    rc = titan_jni_runtime_selftest();
    if (rc != 0) {
        fprintf(stderr, "JNI ABI self-test failed: %d\n", rc);
        return 1;
    }
    puts("JNI ABI self-test: PASS");
    puts("Confirmed slots: JavaVM.GetEnv, JNIEnv.FindClass, NewGlobalRef,");
    puts("GetArrayLength, GetByteArrayElements, ReleaseByteArrayElements");
    return 0;
}
