#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64

#include "titan_android_compat.h"
#include "titan_jni_runtime.h"
#include "titan_native_loader.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/utsname.h>
#include <unistd.h>
#include <gnu/libc-version.h>

#define TITAN_EXIT_NOT_READY 78

static int make_path(char *out, size_t out_size,
                     const char *root, const char *leaf) {
    int n;
    if (!out || !root || !leaf || !out_size) return -1;
    n = snprintf(out, out_size, "%s/%s", root, leaf);
    return (n < 0 || (size_t)n >= out_size) ? -1 : 0;
}

static int require_file(const char *path) {
    return path && access(path, R_OK) == 0;
}

int main(int argc, char **argv) {
    char root_buf[PATH_MAX];
    char assets[PATH_MAX];
    char libdir[PATH_MAX];
    char module[PATH_MAX];
    const char *root_arg = (argc > 1) ? argv[1] : ".";
    const char *root;
    struct utsname uts;
    DynLibFunction *base_symbols;
    int base_symbol_count = 0;
    int unresolved = 0;
    TitanNativeLoader loader;

    if (argc > 1 && strcmp(argv[1], "--version") == 0) {
        puts("Royale Offline NextOS Titan runtime bootstrap 0.2-jni-foundation");
        puts("ARMHF ELF loader + partial JNI 1.6 ABI tables");
        return 0;
    }

    if (argc > 1 && strcmp(argv[1], "--jni-selftest") == 0) {
        if (titan_jni_runtime_init() != 0) {
            fputs("[TitanJNI] initialization failed\n", stderr);
            return 1;
        }
        return titan_jni_runtime_selftest() == 0 ? 0 : 1;
    }

    memset(&loader, 0, sizeof(loader));
    if (titan_jni_runtime_init() != 0) {
        fputs("[TitanJNI] partial JNI table initialization failed\n", stderr);
        return TITAN_EXIT_NOT_READY;
    }

    root = realpath(root_arg, root_buf);
    if (!root) {
        fprintf(stderr, "[TitanRuntime] cannot resolve game directory '%s': %s\n",
                root_arg, strerror(errno));
        return TITAN_EXIT_NOT_READY;
    }

    puts("Royale Offline / NextOS Titan runtime bootstrap");
    printf("game_dir=%s\n", root);
    printf("pointer_bits=%u\n", (unsigned)(sizeof(void *) * 8u));
    printf("glibc=%s\n", gnu_get_libc_version());
    if (uname(&uts) == 0)
        printf("host=%s %s %s\n", uts.sysname, uts.machine, uts.release);
    puts("jni_abi=1.6 partial");
    puts("jni_slots=GetEnv,GetVersion,FindClass,NewGlobalRef,byte-array access");
    puts("jni_scope=ABI foundation only; no ART, Java class loader or Android framework");

    if (make_path(assets, sizeof(assets), root, "assets") != 0 ||
        make_path(libdir, sizeof(libdir), root, "lib/armeabi-v7a") != 0) {
        fputs("[TitanRuntime] game path is too long\n", stderr);
        return TITAN_EXIT_NOT_READY;
    }

    if (make_path(module, sizeof(module), libdir, "libfmod.so") != 0 ||
        !require_file(module) ||
        make_path(module, sizeof(module), libdir, "libg.so") != 0 ||
        !require_file(module) ||
        make_path(module, sizeof(module), libdir, "liboffline.so") != 0 ||
        !require_file(module)) {
        fprintf(stderr, "[TitanRuntime] required ARM32 modules are missing under %s\n",
                libdir);
        return TITAN_EXIT_NOT_READY;
    }

    if (titan_android_compat_init(assets) != 0) {
        fprintf(stderr, "[TitanRuntime] Android/Bionic compatibility init failed for %s\n",
                assets);
        return TITAN_EXIT_NOT_READY;
    }

    base_symbols = titan_android_compat_symbols(&base_symbol_count);
    if (!base_symbols || base_symbol_count <= 0) {
        fputs("[TitanRuntime] compatibility symbol table is unavailable\n", stderr);
        return TITAN_EXIT_NOT_READY;
    }
    printf("android_compat_symbols=%d\n", base_symbol_count);
    printf("native_lib_dir=%s\n", libdir);
    puts("loading native modules in APK order; ELF constructors and JNI_OnLoad are disabled");
    fflush(stdout);

    if (titan_native_loader_init(&loader, base_symbols,
                                 (size_t)base_symbol_count, libdir, 0) != 0) {
        unresolved = so_unresolved_import_count();
        fprintf(stderr,
                "[TitanRuntime] stage-1 loader stopped safely; unresolved_imports=%d\n",
                unresolved);
        fputs("[TitanRuntime] no game entrypoint was called\n", stderr);
        return TITAN_EXIT_NOT_READY;
    }

    puts("[TitanRuntime] all three ELF modules relocated with constructors disabled");
    puts("[TitanRuntime] JNI_OnLoad remains disabled until constructors and all Android,");
    puts("[TitanRuntime] EGL/GLES2, FMOD audio and Titan lifecycle interfaces are ready.");
    puts("[TitanRuntime] refusing to enter the game until those interfaces are ready.");
    titan_native_loader_dispose(&loader);
    return TITAN_EXIT_NOT_READY;
}

[executed on device: SnyX-PC (cde0589c-0418-41c7-a0c5-371e66fb4eb6)]