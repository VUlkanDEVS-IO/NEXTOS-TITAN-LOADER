#include "apk_metadata.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv) {
    char label[128] = {0};
    if (argc != 3) return 2;
    unlink(argv[2]);
    if (!apk_metadata_extract(argv[1], label, sizeof(label), argv[2])) {
        fprintf(stderr, "APK label parsing failed\n");
        return 1;
    }
    if (strcmp(label, "Demo Game") != 0) {
        fprintf(stderr, "Unexpected APK label: %s\n", label);
        return 1;
    }
    SDL_Surface *icon = apk_png_load(argv[2]);
    if (icon == NULL || icon->w != 2 || icon->h != 2) {
        fprintf(stderr, "APK PNG icon decoding failed\n");
        if (icon != NULL) SDL_FreeSurface(icon);
        return 1;
    }
    SDL_FreeSurface(icon);
    puts("APK manifest label, resources.arsc icon reference and PNG decode: PASS");
    return 0;
}
