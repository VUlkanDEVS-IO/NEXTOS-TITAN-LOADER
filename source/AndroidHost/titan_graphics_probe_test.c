#include "titan_graphics_probe.h"
#include <stdio.h>
int main(void) {
    if(!titan_graphics_renderer_is_software("llvmpipe (LLVM 18.1.8, 128 bits)"))return 1;
    if(!titan_graphics_renderer_is_software("softpipe"))return 2;
    if(!titan_graphics_renderer_is_software("Mesa swrast"))return 3;
    if(!titan_graphics_renderer_is_software("SwiftShader Device"))return 4;
    if(titan_graphics_renderer_is_software("Mali-G31"))return 5;
    if(titan_graphics_renderer_is_software("Panfrost"))return 6;
    if(titan_graphics_renderer_is_software(NULL))return 7;
    if(!titan_graphics_renderer_is_hardware("Mali-G31"))return 8;
    if(!titan_graphics_renderer_is_hardware("Panfrost"))return 9;
    if(titan_graphics_renderer_is_hardware("Unknown Renderer"))return 10;
    if(!titan_graphics_probe_status_name(TITAN_GRAPHICS_RENDERED_HARDWARE)||
       !titan_graphics_probe_status_name(TITAN_GRAPHICS_RENDERED_SOFTWARE) ||
       !titan_graphics_probe_status_name(TITAN_GRAPHICS_RENDERED_UNCLASSIFIED))return 11;
    puts("Titan EGL/GLES renderer classification tests: PASS");
    return 0;
}
