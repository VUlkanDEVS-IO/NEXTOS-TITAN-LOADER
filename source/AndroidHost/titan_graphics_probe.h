#ifndef TITAN_GRAPHICS_PROBE_H
#define TITAN_GRAPHICS_PROBE_H
#ifdef __cplusplus
extern "C" {
#endif
#define TITAN_GRAPHICS_TEXT_MAX 192
typedef enum TitanGraphicsProbeStatus {
    TITAN_GRAPHICS_NO_EGL_LIBRARY = 0,
    TITAN_GRAPHICS_NO_GLES_LIBRARY = 1,
    TITAN_GRAPHICS_NO_DISPLAY = 2,
    TITAN_GRAPHICS_NO_CONFIG = 3,
    TITAN_GRAPHICS_CONTEXT_FAILED = 4,
    TITAN_GRAPHICS_RENDER_FAILED = 5,
    TITAN_GRAPHICS_RENDERED_HARDWARE = 6,
    TITAN_GRAPHICS_RENDERED_SOFTWARE = 7,
    TITAN_GRAPHICS_RENDERED_UNCLASSIFIED = 8
} TitanGraphicsProbeStatus;
typedef struct TitanGraphicsProbeReport {
    TitanGraphicsProbeStatus status;
    int egl_error;
    unsigned int gl_error;
    int display_initialized;
    int context_created;
    int pbuffer_created;
    int make_current_succeeded;
    int render_verified;
    int hardware_renderer;
    char egl_library[TITAN_GRAPHICS_TEXT_MAX];
    char gles_library[TITAN_GRAPHICS_TEXT_MAX];
    char egl_vendor[TITAN_GRAPHICS_TEXT_MAX];
    char egl_version[TITAN_GRAPHICS_TEXT_MAX];
    char gl_vendor[TITAN_GRAPHICS_TEXT_MAX];
    char gl_renderer[TITAN_GRAPHICS_TEXT_MAX];
    char gl_version[TITAN_GRAPHICS_TEXT_MAX];
    unsigned char pixel_rgba[4];
} TitanGraphicsProbeReport;
int titan_graphics_renderer_is_software(const char *renderer);
int titan_graphics_renderer_is_hardware(const char *renderer);
const char *titan_graphics_probe_status_name(TitanGraphicsProbeStatus status);
/* Executes a real EGL/GLES2 pbuffer clear + glReadPixels smoke test.
 * A successful software render is distinguished from a GPU renderer.
 * This does not prove ANativeWindow/display-surface integration. */
int titan_android_graphics_probe(const char *egl_path, const char *gles_path,
                                 TitanGraphicsProbeReport *out);
#ifdef __cplusplus
}
#endif
#endif
