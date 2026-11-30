#ifndef TITAN_ART_RUNTIME_H
#define TITAN_ART_RUNTIME_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef enum TitanArtProbeStatus { TITAN_ART_PROBE_ROOT_MISSING=0, TITAN_ART_PROBE_INCOMPLETE=1, TITAN_ART_PROBE_READY_FOR_BOOTSTRAP=2 } TitanArtProbeStatus;
enum { TITAN_ART_NEED_APP_PROCESS32=1u<<0, TITAN_ART_NEED_LINKER=1u<<1, TITAN_ART_NEED_LIBART=1u<<2, TITAN_ART_NEED_LIBC=1u<<3, TITAN_ART_NEED_ANDROID_RUNTIME=1u<<4, TITAN_ART_NEED_CORE_OJ=1u<<5, TITAN_ART_NEED_FRAMEWORK=1u<<6, TITAN_ART_NEED_LIBM=1u<<7, TITAN_ART_NEED_LIBDL=1u<<8, TITAN_ART_NEED_LIBLOG=1u<<9, TITAN_ART_NEED_LIBANDROID=1u<<10 };
typedef struct TitanArtProbeResult { TitanArtProbeStatus status; uint32_t missing_components; uint32_t invalid_components; } TitanArtProbeResult;
/* Strict preflight only: it does not execute ART or load DEX. */
TitanArtProbeResult titan_art_runtime_probe(const char *android_root);
#ifdef __cplusplus
}
#endif
#endif
