#include "titan_graphics_probe.h"
#include <stdio.h>
#include <string.h>
static void json_string(const char *key,const char *value,int comma) {
    const unsigned char *p=(const unsigned char*)(value?value:"");
    printf("  \"%s\":\"",key);
    while(*p){
        if(*p=='"'||*p=='\\'){putchar('\\');putchar(*p);}
        else if(*p=='\n')fputs("\\n",stdout);
        else if(*p=='\r')fputs("\\r",stdout);
        else if(*p=='\t')fputs("\\t",stdout);
        else if(*p<0x20u)printf("\\u%04x",(unsigned int)*p);
        else putchar(*p);
        ++p;
    }
    printf("\"%s\n",comma?",":"");
}
int main(int argc,char **argv) {
    const char *ep=NULL,*gp=NULL; TitanGraphicsProbeReport r; int rc;
    for(int i=1;i<argc;++i){
        if(strcmp(argv[i],"--egl")==0&&i+1<argc)ep=argv[++i];
        else if(strcmp(argv[i],"--gles")==0&&i+1<argc)gp=argv[++i];
        else {fprintf(stderr,"Usage: %s [--egl LIBEGL] [--gles LIBGLESv2]\n",argv[0]);return 64;}
    }
    rc=titan_android_graphics_probe(ep,gp,&r);
    puts("{");
    json_string("status",titan_graphics_probe_status_name(r.status),1);
    json_string("egl_library",r.egl_library,1); json_string("gles_library",r.gles_library,1);
    json_string("egl_vendor",r.egl_vendor,1); json_string("egl_version",r.egl_version,1);
    json_string("gl_vendor",r.gl_vendor,1); json_string("gl_renderer",r.gl_renderer,1);
    json_string("gl_version",r.gl_version,1);
    printf("  \"egl_error\":%d,\n",r.egl_error);
    printf("  \"gl_error\":%u,\n",r.gl_error);
    printf("  \"display_initialized\":%s,\n",r.display_initialized?"true":"false");
    printf("  \"context_created\":%s,\n",r.context_created?"true":"false");
    printf("  \"pbuffer_created\":%s,\n",r.pbuffer_created?"true":"false");
    printf("  \"make_current_succeeded\":%s,\n",r.make_current_succeeded?"true":"false");
    printf("  \"render_verified\":%s,\n",r.render_verified?"true":"false");
    printf("  \"hardware_renderer\":%s,\n",r.hardware_renderer?"true":"false");
    printf("  \"pixel_rgba\":[%u,%u,%u,%u]\n",r.pixel_rgba[0],r.pixel_rgba[1],r.pixel_rgba[2],r.pixel_rgba[3]);
    puts("}");
    if(rc==0)return 0;
    if(rc==1)return 2; /* Render succeeded on software; not GPU acceleration. */
    if(rc==2)return 3; /* Render succeeded; renderer not confidently classified. */
    return 1;
}
