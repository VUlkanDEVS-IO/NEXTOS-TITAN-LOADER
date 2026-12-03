#include "titan_art_runtime.h"

#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
    const char *root = NULL;
    TitanArtProbeResult report;
    int i;

    for (i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--root") == 0 && i + 1 < argc) {
            root = argv[++i];
        } else {
            fprintf(stderr, "Usage: %s --root ANDROID_SYSTEM_ROOT\n", argv[0]);
            return 64;
        }
    }
    if (!root) {
        fprintf(stderr, "An explicit Android system root is required.\n");
        return 64;
    }

    report = titan_art_runtime_probe(root);
    puts("{");
    printf("  \"status\":\"%s\",\n",
           report.status == TITAN_ART_PROBE_IMAGE_COMPLETE ? "image-complete" :
           report.status == TITAN_ART_PROBE_INCOMPLETE ? "incomplete" :
           "root-missing");
    printf("  \"missing_components_mask\":%u,\n",
           report.missing_components);
    printf("  \"invalid_components_mask\":%u\n",
           report.invalid_components);
    puts("}");

    /* 0 means only that the declared Android 10 ARM32 image inventory passed.
     * It does not boot ART, Zygote, system_server, Binder services or an APK. */
    if (report.status == TITAN_ART_PROBE_IMAGE_COMPLETE) return 0;
    if (report.status == TITAN_ART_PROBE_ROOT_MISSING) return 2;
    return 1;
}
