#ifndef TITAN_ART_RUNTIME_H
#define TITAN_ART_RUNTIME_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef enum TitanArtProbeStatus {
    TITAN_ART_PROBE_ROOT_MISSING = 0,
    TITAN_ART_PROBE_INCOMPLETE = 1,
    /* Image inventory is structurally complete; ART has NOT been executed. */
    TITAN_ART_PROBE_IMAGE_COMPLETE = 2
} TitanArtProbeStatus;

enum {
    TITAN_ART_NEED_APP_PROCESS32 = 1u << 0,
    TITAN_ART_NEED_LINKER = 1u << 1,
    TITAN_ART_NEED_LIBART = 1u << 2,
    TITAN_ART_NEED_LIBC = 1u << 3,
    TITAN_ART_NEED_ANDROID_RUNTIME = 1u << 4,
    TITAN_ART_NEED_CORE_OJ = 1u << 5,
    TITAN_ART_NEED_FRAMEWORK = 1u << 6,
    TITAN_ART_NEED_LIBM = 1u << 7,
    TITAN_ART_NEED_LIBDL = 1u << 8,
    TITAN_ART_NEED_LIBLOG = 1u << 9,
    TITAN_ART_NEED_LIBANDROID = 1u << 10,
    TITAN_ART_NEED_LIBART_COMPILER = 1u << 11,
    TITAN_ART_NEED_LIBNATIVEHELPER = 1u << 13,
    TITAN_ART_NEED_DEX2OAT = 1u << 14,
    TITAN_ART_NEED_CORE_LIBART = 1u << 15,
    TITAN_ART_NEED_SERVICES = 1u << 16,
    TITAN_ART_NEED_BOOT_ART = 1u << 17,
    TITAN_ART_NEED_BOOT_OAT = 1u << 18,
    TITAN_ART_NEED_BOOT_VDEX = 1u << 19,
    TITAN_ART_NEED_DALVIKVM = 1u << 20,
    TITAN_ART_NEED_DEXOPTANALYZER = 1u << 21,
    TITAN_ART_NEED_PROFMAN = 1u << 22,
    TITAN_ART_NEED_LIBOPENJDKJVM = 1u << 23,
    TITAN_ART_NEED_LIBOPENJDKJVMTI = 1u << 24,
    TITAN_ART_NEED_LIBADBCONNECTION = 1u << 25
};

typedef struct TitanArtProbeResult {
    TitanArtProbeStatus status;
    uint32_t missing_components;
    uint32_t invalid_components;
} TitanArtProbeResult;

/* Strict Android 10/API-29 ARM32 image inventory only:
 * validates ELF program headers, JAR central directories and boot-image magic.
 * It does not execute app_process, start ART/Zygote, load DEX, or contact Binder. */
TitanArtProbeResult titan_art_runtime_probe(const char *android_root);

#ifdef __cplusplus
}
#endif
#endif
