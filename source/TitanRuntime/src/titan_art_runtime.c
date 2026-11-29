#define _POSIX_C_SOURCE 200809L
#include "titan_art_runtime.h"
#include <stdio.h>
#include <sys/stat.h>
static int readable_regular_file(const char *root,const char *relative){char path[1024];struct stat st;int n=snprintf(path,sizeof(path),"%s/%s",root,relative);if(n<0||(size_t)n>=sizeof(path))return 0;return stat(path,&st)==0&&S_ISREG(st.st_mode)&&(st.st_mode&0444)!=0;}
TitanArtProbeResult titan_art_runtime_probe(const char *root){TitanArtProbeResult r={TITAN_ART_PROBE_ROOT_MISSING,0};struct stat st;if(!root||!root[0]||stat(root,&st)!=0||!S_ISDIR(st.st_mode))return r;r.status=TITAN_ART_PROBE_INCOMPLETE;
#define NEED(bit,path) do{if(!readable_regular_file(root,path))r.missing_components|=(bit);}while(0)
NEED(TITAN_ART_NEED_APP_PROCESS32,"system/bin/app_process32");NEED(TITAN_ART_NEED_LINKER,"system/bin/linker");NEED(TITAN_ART_NEED_LIBART,"system/lib/libart.so");NEED(TITAN_ART_NEED_LIBC,"system/lib/libc.so");NEED(TITAN_ART_NEED_ANDROID_RUNTIME,"system/lib/libandroid_runtime.so");NEED(TITAN_ART_NEED_CORE_OJ,"system/framework/core-oj.jar");NEED(TITAN_ART_NEED_FRAMEWORK,"system/framework/framework.jar");
#undef NEED
if (!r.missing_components) {
    r.status = TITAN_ART_PROBE_READY_FOR_BOOTSTRAP;
}
return r;
}
