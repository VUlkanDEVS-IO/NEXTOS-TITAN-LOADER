#ifndef NEXTOS_APK_METADATA_H
#define NEXTOS_APK_METADATA_H
#include <stddef.h>
#include <SDL2/SDL.h>

/* Reads AndroidManifest.xml/resources.arsc inside an APK and exports its
 * human-readable application label and a PNG launcher icon when available. */
int apk_metadata_extract(const char *apk_path, char *label, size_t label_size,
                         const char *icon_output_path);
SDL_Surface *apk_png_load(const char *path);

#endif
