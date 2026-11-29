#define _GNU_SOURCE
#include "titan_art_runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
static int dir(const char*r,const char*p){char b[1024];if(snprintf(b,sizeof(b),"%s/%s",r,p)>=(int)sizeof(b))return -1;return mkdir(b,0700);}
static int file(const char*r,const char*p){char b[1024];if(snprintf(b,sizeof(b),"%s/%s",r,p)>=(int)sizeof(b))return -1;FILE*f=fopen(b,"wb");if(!f)return -1;fputs("fixture",f);return fclose(f);}
int main(void){char root[]="/tmp/titan-art-probe-XXXXXX";if(!mkdtemp(root))return 1;TitanArtProbeResult r=titan_art_runtime_probe(root);if(r.status!=TITAN_ART_PROBE_INCOMPLETE||!(r.missing_components&TITAN_ART_NEED_LIBART))return 2;if(dir(root,"system")||dir(root,"system/bin")||dir(root,"system/lib")||dir(root,"system/framework"))return 3;if(file(root,"system/bin/app_process32")||file(root,"system/bin/linker")||file(root,"system/lib/libart.so")||file(root,"system/lib/libc.so")||file(root,"system/lib/libandroid_runtime.so")||file(root,"system/framework/core-oj.jar")||file(root,"system/framework/framework.jar"))return 4;r=titan_art_runtime_probe(root);if(r.status!=TITAN_ART_PROBE_READY_FOR_BOOTSTRAP||r.missing_components)return 5;puts("Titan Android ART system-image preflight test: PASS");return 0;}
