#ifndef TITAN_ART_RUNTIME_H
#define TITAN_ART_RUNTIME_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef enum TitanArtProbeStatus { TITAN_ART_PROBE_ROOT_MISSING=0, TITAN_ART_PROBE_INCOMPLETE=1, TITAN_ART_PROBE_READY_FOR_BOOTSTRAP=2 } TitanArtProbeStatus;
enum { TITAN_ART_NEED_APP_PROCESS32=1u<<0, TITAN_ART_NEED_LINKER=1u<<1, TITAN_ART_NEED_LIBART=1u<<2, TITAN_ART_NEED_LIBC=1u<<3, TITAN_ART_NEED_ANDROID_RUNTIME=1u<<4, TITAN_ART_NEED_CORE_OJ=1u<<5, TITAN_ART_NEED_FRAMEWORK=1u<<6 };
typedef struct TitanArtProbeResult { TitanArtProbeStatus status; uint32_t missing_components; } TitanArtProbeResult;
/* Preflight only. Does not execute ART, load DEX, or supply Android APIs. */
TitanArtProbeResult titan_art_runtime_probe(const char *android_root);
#ifdef __cplusplus
}
#endif
#endif
