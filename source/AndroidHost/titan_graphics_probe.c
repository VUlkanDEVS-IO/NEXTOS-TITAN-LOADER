#define _GNU_SOURCE
#include "titan_graphics_probe.h"
#include <dlfcn.h>
#include <stdint.h>
#include <string.h>

typedef void *EGLDisplay; typedef void *EGLConfig; typedef void *EGLContext;
typedef void *EGLSurface; typedef void *EGLNativeDisplayType;
typedef int32_t EGLint; typedef uint32_t EGLenum; typedef uint32_t EGLBoolean;
typedef unsigned char GLubyte; typedef unsigned int GLenum; typedef unsigned int GLbitfield;
typedef int GLint; typedef int GLsizei; typedef float GLfloat;
#define EGL_FALSE 0u
#define EGL_NONE 0x3038
#define EGL_DEFAULT_DISPLAY ((EGLNativeDisplayType)0)
#define EGL_NO_DISPLAY ((EGLDisplay)0)
#define EGL_NO_CONTEXT ((EGLContext)0)
#define EGL_NO_SURFACE ((EGLSurface)0)
#define EGL_VENDOR 0x3053
#define EGL_VERSION 0x3054
#define EGL_SURFACE_TYPE 0x3033
#define EGL_PBUFFER_BIT 0x0001
#define EGL_RENDERABLE_TYPE 0x3040
#define EGL_OPENGL_ES2_BIT 0x0004
#define EGL_RED_SIZE 0x3024
#define EGL_GREEN_SIZE 0x3023
#define EGL_BLUE_SIZE 0x3022
#define EGL_ALPHA_SIZE 0x3021
#define EGL_WIDTH 0x3057
#define EGL_HEIGHT 0x3056
#define EGL_CONTEXT_CLIENT_VERSION 0x3098
#define EGL_OPENGL_ES_API 0x30A0
#define EGL_PLATFORM_SURFACELESS_MESA 0x31DD
#define GL_VENDOR 0x1F00
#define GL_RENDERER 0x1F01
#define GL_VERSION 0x1F02
#define GL_RGBA 0x1908
#define GL_UNSIGNED_BYTE 0x1401
#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_NO_ERROR 0

typedef EGLDisplay (*EglGetDisplayFn)(EGLNativeDisplayType);
typedef EGLBoolean (*EglInitializeFn)(EGLDisplay,EGLint*,EGLint*);
typedef EGLBoolean (*EglChooseConfigFn)(EGLDisplay,const EGLint*,EGLConfig*,EGLint,EGLint*);
typedef EGLSurface (*EglCreatePbufferSurfaceFn)(EGLDisplay,EGLConfig,const EGLint*);
typedef EGLContext (*EglCreateContextFn)(EGLDisplay,EGLConfig,EGLContext,const EGLint*);
typedef EGLBoolean (*EglBindApiFn)(EGLenum);
typedef EGLBoolean (*EglMakeCurrentFn)(EGLDisplay,EGLSurface,EGLSurface,EGLContext);
typedef EGLBoolean (*EglDestroyContextFn)(EGLDisplay,EGLContext);
typedef EGLBoolean (*EglDestroySurfaceFn)(EGLDisplay,EGLSurface);
typedef EGLBoolean (*EglTerminateFn)(EGLDisplay);
typedef EGLint (*EglGetErrorFn)(void);
typedef const char *(*EglQueryStringFn)(EGLDisplay,EGLint);
typedef void *(*EglGetProcAddressFn)(const char*);
typedef EGLDisplay (*EglGetPlatformDisplayFn)(EGLenum,void*,const EGLint*);
typedef const GLubyte *(*GlGetStringFn)(GLenum);
typedef void (*GlViewportFn)(GLint,GLint,GLsizei,GLsizei);
typedef void (*GlClearColorFn)(GLfloat,GLfloat,GLfloat,GLfloat);
typedef void (*GlClearFn)(GLbitfield);
typedef void (*GlFinishFn)(void);
typedef void (*GlReadPixelsFn)(GLint,GLint,GLsizei,GLsizei,GLenum,GLenum,void*);
typedef GLenum (*GlGetErrorFn)(void);

static void copy_text(char *o,size_t cap,const char *v) {
    size_t n; if(!o||!cap)return; if(!v)v="";
    n=strnlen(v,cap-1u); memcpy(o,v,n); o[n]='\0';
}
static int has_case(const char *s,const char *n) {
    size_t i,j; if(!s||!n||!n[0])return 0;
    for(i=0;s[i];++i){for(j=0;n[j];++j){
        unsigned char a=(unsigned char)s[i+j],b=(unsigned char)n[j];
        if(!a)break;
        if(a>='A'&&a<='Z')a=(unsigned char)(a-'A'+'a');
        if(b>='A'&&b<='Z')b=(unsigned char)(b-'A'+'a');
        if(a!=b)break;
    } if(!n[j])return 1;} return 0;
}
int titan_graphics_renderer_is_hardware(const char *r) {
    static const char *const names[] = {
        "mali", "panfrost", "adreno", "powervr", "vivante",
        "radeonsi", "iris", "nouveau"
    };
    size_t i;
    if (!r || !r[0]) return 0;
    for (i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
        if (has_case(r, names[i])) return 1;
    return 0;
}
int titan_graphics_renderer_is_software(const char *r) {
    static const char *const names[]={"llvmpipe","softpipe","swrast","lavapipe",
        "swiftshader","software rasterizer","kms_swrast"};
    size_t i; if(!r||!r[0])return 0;
    for(i=0;i<sizeof(names)/sizeof(names[0]);++i)if(has_case(r,names[i]))return 1;
    return 0;
}
const char *titan_graphics_probe_status_name(TitanGraphicsProbeStatus s) {
    switch(s){
    case TITAN_GRAPHICS_NO_EGL_LIBRARY:return "no-egl-library";
    case TITAN_GRAPHICS_NO_GLES_LIBRARY:return "no-gles-library";
    case TITAN_GRAPHICS_NO_DISPLAY:return "no-egl-display";
    case TITAN_GRAPHICS_NO_CONFIG:return "no-pbuffer-gles2-config";
    case TITAN_GRAPHICS_CONTEXT_FAILED:return "context-create-failed";
    case TITAN_GRAPHICS_RENDER_FAILED:return "gles-render-test-failed";
    case TITAN_GRAPHICS_RENDERED_HARDWARE:return "rendered-hardware";
    case TITAN_GRAPHICS_RENDERED_SOFTWARE:return "rendered-software";
    case TITAN_GRAPHICS_RENDERED_UNCLASSIFIED:return "rendered-unclassified";
    default:return "unknown";
    }
}
static void *open_first(const char *explicit_path,const char *const *c,size_t n,
                        char *selected,size_t cap) {
    size_t i; void *h;
    if(explicit_path&&explicit_path[0]){
        h=dlopen(explicit_path,RTLD_NOW|RTLD_LOCAL);
        if (h) { copy_text(selected,cap,explicit_path); }
        return h;
    }
    for(i=0;i<n;++i){h=dlopen(c[i],RTLD_NOW|RTLD_LOCAL);
        if(h){copy_text(selected,cap,c[i]);return h;}}
    return NULL;
}
#define LOAD_SYMBOL(dst,h,name) do { void *sym__=dlsym((h),(name)); memcpy(&(dst),&sym__,sizeof(dst)); } while(0)
#define LOAD_GL_SYMBOL(dst,g,e,gp,name) do { void *sym__=NULL; if(g)sym__=dlsym((g),(name)); if(!sym__&&e)sym__=dlsym((e),(name)); if(!sym__&&(gp))sym__=(gp)(name); memcpy(&(dst),&sym__,sizeof(dst)); } while(0)

int titan_android_graphics_probe(const char *egl_path,const char *gles_path,
                                 TitanGraphicsProbeReport *out) {
    static const char *const ec[]={"libEGL.so.1","libEGL.so","libMali.so","libmali.so"};
    static const char *const gc[]={"libGLESv2.so.2","libGLESv2.so","libMali.so","libmali.so"};
    void *eh=NULL,*gh=NULL; int gles_alias=0; EGLDisplay d=EGL_NO_DISPLAY; EGLConfig cfg=NULL;
    EGLContext ctx=EGL_NO_CONTEXT; EGLSurface surf=EGL_NO_SURFACE;
    EGLint major=0,minor=0,ncfg=0;
    const EGLint ca[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,
      EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
    const EGLint sa[]={EGL_WIDTH,16,EGL_HEIGHT,16,EGL_NONE};
    const EGLint xa[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};
    EglGetDisplayFn getd=NULL; EglInitializeFn init=NULL; EglChooseConfigFn choose=NULL;
    EglCreatePbufferSurfaceFn pbuffer=NULL; EglCreateContextFn createctx=NULL;
    EglBindApiFn bindapi=NULL; EglMakeCurrentFn current=NULL;
    EglDestroyContextFn destroyctx=NULL; EglDestroySurfaceFn destroysurf=NULL;
    EglTerminateFn terminate=NULL; EglGetErrorFn geterr=NULL;
    EglQueryStringFn query=NULL; EglGetProcAddressFn getproc=NULL;
    EglGetPlatformDisplayFn platform_display=NULL;
    GlGetStringFn glstring=NULL; GlViewportFn viewport=NULL; GlClearColorFn clearcolor=NULL;
    GlClearFn clear=NULL; GlFinishFn finish=NULL; GlReadPixelsFn readpixels=NULL; GlGetErrorFn glerror=NULL;
    int rc=-1;
    if(!out)return -1;
    memset(out,0,sizeof(*out)); out->status=TITAN_GRAPHICS_NO_EGL_LIBRARY;
    eh=open_first(egl_path,ec,sizeof(ec)/sizeof(ec[0]),out->egl_library,sizeof(out->egl_library));
    if(!eh)goto done;
    gh=open_first(gles_path,gc,sizeof(gc)/sizeof(gc[0]),out->gles_library,sizeof(out->gles_library));
    if(!gh){gh=eh;gles_alias=1;copy_text(out->gles_library,sizeof(out->gles_library),out->egl_library);}
    LOAD_SYMBOL(getd,eh,"eglGetDisplay"); LOAD_SYMBOL(init,eh,"eglInitialize");
    LOAD_SYMBOL(choose,eh,"eglChooseConfig"); LOAD_SYMBOL(pbuffer,eh,"eglCreatePbufferSurface");
    LOAD_SYMBOL(createctx,eh,"eglCreateContext"); LOAD_SYMBOL(bindapi,eh,"eglBindAPI");
    LOAD_SYMBOL(current,eh,"eglMakeCurrent"); LOAD_SYMBOL(destroyctx,eh,"eglDestroyContext");
    LOAD_SYMBOL(destroysurf,eh,"eglDestroySurface"); LOAD_SYMBOL(terminate,eh,"eglTerminate");
    LOAD_SYMBOL(geterr,eh,"eglGetError"); LOAD_SYMBOL(query,eh,"eglQueryString");
    LOAD_SYMBOL(getproc,eh,"eglGetProcAddress");
    if(!getd||!init||!choose||!pbuffer||!createctx||!bindapi||!current||
       !destroyctx||!destroysurf||!terminate||!geterr||!query){
        out->status=TITAN_GRAPHICS_NO_EGL_LIBRARY; goto done;
    }
    d=getd(EGL_DEFAULT_DISPLAY);
    if(d==EGL_NO_DISPLAY||!init(d,&major,&minor)){
        out->egl_error=geterr(); d=EGL_NO_DISPLAY;
        if(getproc){
            void *sym=dlsym(eh,"eglGetPlatformDisplayEXT");
            if(!sym)sym=getproc("eglGetPlatformDisplayEXT");
            memcpy(&platform_display,&sym,sizeof(platform_display));
        }
        if(platform_display){
            d=platform_display(EGL_PLATFORM_SURFACELESS_MESA,NULL,NULL);
            if(d==EGL_NO_DISPLAY||!init(d,&major,&minor)){
                out->egl_error=geterr(); d=EGL_NO_DISPLAY;
            }
        }
    }
    if(d==EGL_NO_DISPLAY){out->status=TITAN_GRAPHICS_NO_DISPLAY;goto done;}
    out->display_initialized=1;
    copy_text(out->egl_vendor,sizeof(out->egl_vendor),query(d,EGL_VENDOR));
    copy_text(out->egl_version,sizeof(out->egl_version),query(d,EGL_VERSION));
    if(!choose(d,ca,&cfg,1,&ncfg)||ncfg<1||!cfg){
        out->status=TITAN_GRAPHICS_NO_CONFIG;goto done;
    }
    if(!bindapi(EGL_OPENGL_ES_API)){out->egl_error=geterr();out->status=TITAN_GRAPHICS_CONTEXT_FAILED;goto done;}
    surf=pbuffer(d,cfg,sa);
    if(surf==EGL_NO_SURFACE){out->egl_error=geterr();out->status=TITAN_GRAPHICS_CONTEXT_FAILED;goto done;}
    out->pbuffer_created=1;
    ctx=createctx(d,cfg,EGL_NO_CONTEXT,xa);
    if(ctx==EGL_NO_CONTEXT){out->egl_error=geterr();out->status=TITAN_GRAPHICS_CONTEXT_FAILED;goto done;}
    out->context_created=1;
    if(!current(d,surf,surf,ctx)){out->egl_error=geterr();out->status=TITAN_GRAPHICS_CONTEXT_FAILED;goto done;}
    out->make_current_succeeded=1;
    LOAD_GL_SYMBOL(glstring,gh,eh,getproc,"glGetString");
    LOAD_GL_SYMBOL(viewport,gh,eh,getproc,"glViewport");
    LOAD_GL_SYMBOL(clearcolor,gh,eh,getproc,"glClearColor");
    LOAD_GL_SYMBOL(clear,gh,eh,getproc,"glClear");
    LOAD_GL_SYMBOL(finish,gh,eh,getproc,"glFinish");
    LOAD_GL_SYMBOL(readpixels,gh,eh,getproc,"glReadPixels");
    LOAD_GL_SYMBOL(glerror,gh,eh,getproc,"glGetError");
    if(!glstring||!viewport||!clearcolor||!clear||!finish||!readpixels||!glerror){
        out->status=TITAN_GRAPHICS_RENDER_FAILED;goto done;
    }
    copy_text(out->gl_vendor,sizeof(out->gl_vendor),(const char*)glstring(GL_VENDOR));
    copy_text(out->gl_renderer,sizeof(out->gl_renderer),(const char*)glstring(GL_RENDERER));
    copy_text(out->gl_version,sizeof(out->gl_version),(const char*)glstring(GL_VERSION));
    if(!out->gl_renderer[0]||!out->gl_version[0]){out->status=TITAN_GRAPHICS_RENDER_FAILED;goto done;}
    viewport(0,0,16,16); clearcolor(1.0f,0.0f,0.0f,1.0f); clear(GL_COLOR_BUFFER_BIT); finish();
    readpixels(8,8,1,1,GL_RGBA,GL_UNSIGNED_BYTE,out->pixel_rgba);
    out->gl_error=glerror();
    if(out->gl_error!=GL_NO_ERROR||out->pixel_rgba[0]<240u||out->pixel_rgba[1]>15u||
       out->pixel_rgba[2]>15u||out->pixel_rgba[3]<240u){
        out->status=TITAN_GRAPHICS_RENDER_FAILED;goto done;
    }
    out->render_verified=1;
    out->hardware_renderer=titan_graphics_renderer_is_hardware(out->gl_renderer);
    if (titan_graphics_renderer_is_software(out->gl_renderer)) {
        out->status=TITAN_GRAPHICS_RENDERED_SOFTWARE;
        rc=1;
    } else if (out->hardware_renderer) {
        out->status=TITAN_GRAPHICS_RENDERED_HARDWARE;
        rc=0;
    } else {
        out->status=TITAN_GRAPHICS_RENDERED_UNCLASSIFIED;
        rc=2;
    }
done:
    if(d!=EGL_NO_DISPLAY){
        if(ctx!=EGL_NO_CONTEXT&&destroyctx)destroyctx(d,ctx);
        if(surf!=EGL_NO_SURFACE&&destroysurf)destroysurf(d,surf);
        if(terminate)terminate(d);
    }
    if(gh&&!gles_alias)dlclose(gh);
    if(eh)dlclose(eh);
    return rc;
}
