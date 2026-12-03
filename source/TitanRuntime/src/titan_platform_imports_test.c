#include "titan_platform_imports.h"
#include "titan_abi_bridge.h"
#include "titan_guest_properties.h"
#include "titan_guest_assets.h"
#include "titan_guest_looper.h"
#include "titan_guest_fortify.h"
#include "titan_guest_stdio.h"
#include "titan_guest_tls.h"
#include <math.h>
#include <errno.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/types.h>
#include <time.h>
#include <sys/time.h>
#include <pthread.h>

typedef void *(TITAN_GUEST_ABI *GuestMemcpy)(void *, const void *, size_t);
typedef size_t (TITAN_GUEST_ABI *GuestStrlen)(const char *);
typedef double (TITAN_GUEST_ABI *GuestPow)(double, double);
typedef float (TITAN_GUEST_ABI *GuestSinf)(float);
typedef int (TITAN_GUEST_ABI *GuestLogWrite)(int, const char *, const char *);
typedef int (TITAN_GUEST_ABI *GuestLogVPrint)(int, const char *, const char *, va_list);
typedef int (TITAN_GUEST_ABI *GuestPropertyGet)(const char *, char *);
typedef const void *(TITAN_GUEST_ABI *GuestPropertyFind)(const char *);
typedef void (TITAN_GUEST_ABI *GuestAeabiMemset)(void *, size_t, int);
typedef void *(TITAN_GUEST_ABI *GuestMemcpyChk)(void *, const void *, size_t, size_t);
typedef char *(TITAN_GUEST_ABI *GuestStrcpyChk)(char *, const char *, size_t);
typedef size_t (TITAN_GUEST_ABI *GuestStrlenChk)(const char *, size_t);
typedef void (TITAN_GUEST_ABI *GuestDestructor)(void *);
typedef int (TITAN_GUEST_ABI *GuestCxaAtexit)(GuestDestructor, void *, void *);
typedef void (TITAN_GUEST_ABI *GuestCxaFinalize)(void *);
typedef int (TITAN_GUEST_ABI *GuestClockGettime)(clockid_t, struct timespec *);
typedef int (TITAN_GUEST_ABI *GuestGettimeofday)(struct timeval *, void *);
typedef uid_t (TITAN_GUEST_ABI *GuestGetuid)(void);
typedef int (TITAN_GUEST_ABI *GuestSchedYield)(void);
typedef int *(TITAN_GUEST_ABI *GuestErrnoLocation)(void);
typedef struct { uint32_t module, offset; } GuestTlsIndex;
typedef void *(TITAN_GUEST_ABI *GuestTlsGetAddr)(const GuestTlsIndex *);
typedef struct { uint32_t dtv_marker; unsigned char bytes[64]; } TestTlsContext;
static _Thread_local TestTlsContext test_tls_context;
static void *test_tls_create(void *opaque) {
    (void)opaque;
    memset(&test_tls_context, 0, sizeof(test_tls_context));
    return &test_tls_context;
}
static void test_tls_destroy(void *context) { (void)context; }
static void *test_tls_resolve(void *context, uint32_t module, uint32_t offset) {
    TestTlsContext *tls = (TestTlsContext *)context;
    if (!tls || module != 3u || offset >= sizeof(tls->bytes)) return NULL;
    return &tls->bytes[offset];
}
static void *test_tls_dtv(void *context) {
    TestTlsContext *tls = (TestTlsContext *)context;
    return tls ? &tls->dtv_marker : NULL;
}
static int TITAN_GUEST_ABI test_backend_symbol(int value) { return value + 7; }
typedef int (TITAN_GUEST_ABI *GuestBackendFn)(int);
static int destructor_sum;
static int invoke_guest_log_vprint(GuestLogVPrint fn, const char *tag, const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    int result = fn(4, tag, format, arguments);
    va_end(arguments);
    return result;
}
static void TITAN_GUEST_ABI test_destructor(void *value) {
    destructor_sum += (int)(intptr_t)value;
}

static void *dynamic_tls_thread_probe(void *opaque) {
    uint32_t value = (uint32_t)(uintptr_t)opaque;
    if (titan_guest_tls_attach(value + 100u, 0u) != 0) return (void *)1;
    unsigned char *address = (unsigned char *)titan_guest_tls_get_dynamic_addr(3u, 7u);
    if (!address || titan_guest_tls_get_slot(TITAN_BIONIC_TLS_SLOT_DTV) == 0) {
        titan_guest_tls_detach();
        return (void *)1;
    }
    *address = (unsigned char)value;
    int ok = *address == (unsigned char)value;
    void *identity = address;
    titan_guest_tls_detach();
    return ok ? identity : (void *)1;
}

static void *guest_tls_thread_probe(void *opaque) {
    uint32_t id = (uint32_t)(uintptr_t)opaque;
    if (titan_guest_tls_attach(id, id + 0x100u) != 0) return (void *)1;
    TitanGuestTlsState *state = titan_guest_tls_current();
    int *guest_errno = titan_guest_tls_errno_location();
    *guest_errno = (int)id;
    int ok = state->guest_thread_id == id && state->stack_guard == id + 0x100u &&
        *guest_errno == (int)id &&
        titan_guest_tls_get_slot(TITAN_BIONIC_TLS_SLOT_THREAD_ID) == (uintptr_t)state &&
        titan_guest_tls_get_slot(TITAN_BIONIC_TLS_SLOT_STACK_GUARD) == id + 0x100u;
    titan_guest_tls_detach();
    return ok ? NULL : (void *)1;
}

int main(void) {
    const TitanGuestProperty initial_properties[] = { {"ro.titan.test", "ready"} };
    if (titan_guest_properties_init(initial_properties, 1u) != 0) return 27;
    size_t n=0; DynLibFunction *t=titan_platform_base_symbols(&n);
    if (!t || n != 605u || n > 640u) return 21;
    for (size_t i = 0; i < n; ++i) {
        if (!t[i].symbol || !t[i].symbol[0] || t[i].func == 0) return 22;
        for (size_t j = 0; j < i; ++j) {
            if (strcmp(t[i].symbol, t[j].symbol) == 0) return 23;
        }
    }
    GuestMemcpy cp=NULL; GuestStrlen sl=NULL; GuestPow pw=NULL;
    GuestSinf sf=NULL; GuestLogWrite lw=NULL; GuestLogVPrint lv=NULL;
    GuestPropertyGet property_get=NULL; GuestPropertyFind property_find=NULL;
    GuestAeabiMemset ams=NULL; GuestCxaAtexit ca=NULL; GuestCxaFinalize cf=NULL;
    GuestMemcpyChk mchk=NULL; GuestStrcpyChk cchk=NULL; GuestStrlenChk lchk=NULL;
    GuestClockGettime cgt=NULL; GuestGettimeofday gtv=NULL; GuestGetuid guid=NULL;
    GuestSchedYield sy=NULL;
    GuestErrnoLocation guest_errno_location=NULL;
    GuestTlsGetAddr tls_get_addr=NULL;
    uint32_t *stack_guard = NULL;
    unsigned has_strdup=0, has_qsort=0, has_bsearch=0, has_acosf=0, has_zlib=0;
    size_t asset_exports=0, looper_exports=0, fortify_exports=0, stdio_exports=0, locale_exports=0, process_exports=0, environment_exports=0, signals_exports=0;
    for(size_t i=0;i<n;i++){
        if(!strcmp(t[i].symbol,"memcpy")) cp=(GuestMemcpy)t[i].func;
        if(!strcmp(t[i].symbol,"strlen")) sl=(GuestStrlen)t[i].func;
        if(!strcmp(t[i].symbol,"pow")) pw=(GuestPow)t[i].func;
        if(!strcmp(t[i].symbol,"sinf")) sf=(GuestSinf)t[i].func;
        if(!strcmp(t[i].symbol,"__android_log_write")) lw=(GuestLogWrite)t[i].func;
        if(!strcmp(t[i].symbol,"__android_log_vprint")) lv=(GuestLogVPrint)t[i].func;
        if(!strcmp(t[i].symbol,"__system_property_get")) property_get=(GuestPropertyGet)t[i].func;
        if(!strcmp(t[i].symbol,"__system_property_find")) property_find=(GuestPropertyFind)t[i].func;
        if(!strncmp(t[i].symbol,"AAsset",6)) ++asset_exports;
        if(!strncmp(t[i].symbol,"ALooper",7)) ++looper_exports;
        if(!strcmp(t[i].symbol,"__vsnprintf_chk")) ++fortify_exports;
        if(!strcmp(t[i].symbol,"__vsprintf_chk")) ++fortify_exports;
        if(!strcmp(t[i].symbol,"__strncpy_chk2")) ++fortify_exports;
        if(!strcmp(t[i].symbol,"__strchr_chk")) ++fortify_exports;
        if(!strcmp(t[i].symbol,"__strrchr_chk")) ++fortify_exports;
        if(!strcmp(t[i].symbol,"__read_chk")) ++fortify_exports;
        if(!strcmp(t[i].symbol,"__write_chk")) ++fortify_exports;
        if(!strcmp(t[i].symbol,"__openat_2")) ++fortify_exports;
        if(!strcmp(t[i].symbol,"__sF")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"stdin")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"stdout")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"stderr")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"fopen")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"fdopen")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"fclose")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"fflush")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"fread")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"fwrite")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"fseek")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"fseeko")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"ftell")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"ftello")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"fgets")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"fputs")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"fputc")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"getc")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"fgetc")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"ungetc")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"feof")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"ferror")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"fileno")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"fprintf")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"vfprintf")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"printf")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"puts")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"putchar")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"snprintf")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"vsnprintf")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"asprintf")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"vasprintf")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"sscanf")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"vsscanf")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"__fgets_chk")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"__fwrite_chk")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"setbuf")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"fgetwc")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"fputwc")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"getwc")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"ungetwc")) ++stdio_exports;
        if(!strcmp(t[i].symbol,"setlocale")) ++locale_exports;
        if(!strcmp(t[i].symbol,"newlocale")) ++locale_exports;
        if(!strcmp(t[i].symbol,"freelocale")) ++locale_exports;
        if(!strcmp(t[i].symbol,"uselocale")) ++locale_exports;
        if(!strcmp(t[i].symbol,"localeconv")) ++locale_exports;
        if(!strcmp(t[i].symbol,"iswalpha_l")) ++locale_exports;
        if(!strcmp(t[i].symbol,"iswblank_l")) ++locale_exports;
        if(!strcmp(t[i].symbol,"iswcntrl_l")) ++locale_exports;
        if(!strcmp(t[i].symbol,"iswdigit_l")) ++locale_exports;
        if(!strcmp(t[i].symbol,"iswlower_l")) ++locale_exports;
        if(!strcmp(t[i].symbol,"iswprint_l")) ++locale_exports;
        if(!strcmp(t[i].symbol,"iswpunct_l")) ++locale_exports;
        if(!strcmp(t[i].symbol,"iswspace_l")) ++locale_exports;
        if(!strcmp(t[i].symbol,"iswupper_l")) ++locale_exports;
        if(!strcmp(t[i].symbol,"iswxdigit_l")) ++locale_exports;
        if(!strcmp(t[i].symbol,"mbrlen")) ++locale_exports;
        if(!strcmp(t[i].symbol,"mbrtowc")) ++locale_exports;
        if(!strcmp(t[i].symbol,"mbsnrtowcs")) ++locale_exports;
        if(!strcmp(t[i].symbol,"mbsrtowcs")) ++locale_exports;
        if(!strcmp(t[i].symbol,"mbtowc")) ++locale_exports;
        if(!strcmp(t[i].symbol,"strcoll_l")) ++locale_exports;
        if(!strcmp(t[i].symbol,"strftime_l")) ++locale_exports;
        if(!strcmp(t[i].symbol,"strtold_l")) ++locale_exports;
        if(!strcmp(t[i].symbol,"strtoll_l")) ++locale_exports;
        if(!strcmp(t[i].symbol,"strtoull_l")) ++locale_exports;
        if(!strcmp(t[i].symbol,"strxfrm_l")) ++locale_exports;
        if(!strcmp(t[i].symbol,"towlower_l")) ++locale_exports;
        if(!strcmp(t[i].symbol,"towupper_l")) ++locale_exports;
        if(!strcmp(t[i].symbol,"wcrtomb")) ++locale_exports;
        if(!strcmp(t[i].symbol,"wcscoll_l")) ++locale_exports;
        if(!strcmp(t[i].symbol,"wcslen")) ++locale_exports;
        if(!strcmp(t[i].symbol,"wcsnrtombs")) ++locale_exports;
        if(!strcmp(t[i].symbol,"wcstod")) ++locale_exports;
        if(!strcmp(t[i].symbol,"wcstof")) ++locale_exports;
        if(!strcmp(t[i].symbol,"wcstol")) ++locale_exports;
        if(!strcmp(t[i].symbol,"wcstold")) ++locale_exports;
        if(!strcmp(t[i].symbol,"wcstoll")) ++locale_exports;
        if(!strcmp(t[i].symbol,"wcstoul")) ++locale_exports;
        if(!strcmp(t[i].symbol,"wcstoull")) ++locale_exports;
        if(!strcmp(t[i].symbol,"wcsxfrm_l")) ++locale_exports;
        if(!strcmp(t[i].symbol,"wctob")) ++locale_exports;
        if(!strcmp(t[i].symbol,"wmemcmp")) ++locale_exports;
        if(!strcmp(t[i].symbol,"btowc")) ++locale_exports;
        if(!strcmp(t[i].symbol,"mbsinit")) ++locale_exports;
        if(!strcmp(t[i].symbol,"openlog")) ++process_exports;
        if(!strcmp(t[i].symbol,"closelog")) ++process_exports;
        if(!strcmp(t[i].symbol,"syslog")) ++process_exports;
        if(!strcmp(t[i].symbol,"vsyslog")) ++process_exports;
        if(!strcmp(t[i].symbol,"perror")) ++process_exports;
        if(!strcmp(t[i].symbol,"strerror_r")) ++process_exports;
        if(!strcmp(t[i].symbol,"__gnu_strerror_r")) ++process_exports;
        if(!strcmp(t[i].symbol,"getauxval")) ++process_exports;
        if(!strcmp(t[i].symbol,"arc4random_buf")) ++process_exports;
        if(!strcmp(t[i].symbol,"arc4random_uniform")) ++process_exports;
        if(!strcmp(t[i].symbol,"cacheflush")) ++process_exports;
        if(!strcmp(t[i].symbol,"__cmsg_nxthdr")) ++process_exports;
        if(!strcmp(t[i].symbol,"clock")) ++process_exports;
        if(!strcmp(t[i].symbol,"gmtime")) ++process_exports;
        if(!strcmp(t[i].symbol,"gmtime_r")) ++process_exports;
        if(!strcmp(t[i].symbol,"localtime")) ++process_exports;
        if(!strcmp(t[i].symbol,"localtime_r")) ++process_exports;
        if(!strcmp(t[i].symbol,"mktime")) ++process_exports;
        if(!strcmp(t[i].symbol,"timegm")) ++process_exports;
        if(!strcmp(t[i].symbol,"strftime")) ++process_exports;
        if(!strcmp(t[i].symbol,"tzset")) ++process_exports;
        if(!strcmp(t[i].symbol,"sleep")) ++process_exports;
        if(!strcmp(t[i].symbol,"getrusage")) ++process_exports;
        if(!strcmp(t[i].symbol,"sched_get_priority_min")) ++process_exports;
        if(!strcmp(t[i].symbol,"strpbrk")) ++process_exports;
        if(!strcmp(t[i].symbol,"strtold")) ++process_exports;
        if(!strcmp(t[i].symbol,"strtoull")) ++process_exports;
        if(!strcmp(t[i].symbol,"swprintf")) ++process_exports;
        if(!strcmp(t[i].symbol,"log10f")) ++process_exports;
        if(!strcmp(t[i].symbol,"getenv")) ++environment_exports;
        if(!strcmp(t[i].symbol,"setenv")) ++environment_exports;
        if(!strcmp(t[i].symbol,"unsetenv")) ++environment_exports;
        if(!strcmp(t[i].symbol,"getprogname")) ++environment_exports;
        if(!strcmp(t[i].symbol,"environ")) ++environment_exports;
        if(!strcmp(t[i].symbol,"__progname")) ++environment_exports;
        if(!strcmp(t[i].symbol,"sigaction")) ++signals_exports;
        if(!strcmp(t[i].symbol,"sigaddset")) ++signals_exports;
        if(!strcmp(t[i].symbol,"sigdelset")) ++signals_exports;
        if(!strcmp(t[i].symbol,"sigemptyset")) ++signals_exports;
        if(!strcmp(t[i].symbol,"sigfillset")) ++signals_exports;
        if(!strcmp(t[i].symbol,"sigismember")) ++signals_exports;
        if(!strcmp(t[i].symbol,"sigprocmask")) ++signals_exports;
        if(!strcmp(t[i].symbol,"pthread_sigmask")) ++signals_exports;
        if(!strcmp(t[i].symbol,"sigaltstack")) ++signals_exports;
        if(!strcmp(t[i].symbol,"raise")) ++signals_exports;
        if(!strcmp(t[i].symbol,"kill")) ++signals_exports;
        if(!strcmp(t[i].symbol,"tgkill")) ++signals_exports;
        if(!strcmp(t[i].symbol,"pause")) ++signals_exports;
        if(!strcmp(t[i].symbol,"__libc_current_sigrtmin")) ++signals_exports;
        if(!strcmp(t[i].symbol,"__libc_current_sigrtmax")) ++signals_exports;
        if(!strcmp(t[i].symbol,"pthread_atfork")) ++signals_exports;
        if(!strcmp(t[i].symbol,"__register_atfork")) ++signals_exports;
        if(!strcmp(t[i].symbol,"fork")) ++signals_exports;
        if(!strcmp(t[i].symbol,"wait")) ++signals_exports;
        if(!strcmp(t[i].symbol,"waitpid")) ++signals_exports;
        if(!strcmp(t[i].symbol,"setsid")) ++signals_exports;
        if(!strcmp(t[i].symbol,"exit")) ++signals_exports;
        if(!strcmp(t[i].symbol,"_exit")) ++signals_exports;
        if(!strcmp(t[i].symbol,"abort")) ++signals_exports;
        if(!strcmp(t[i].symbol,"__assert2")) ++signals_exports;
        if(!strcmp(t[i].symbol,"android_set_abort_message")) ++signals_exports;
        if(!strcmp(t[i].symbol,"select")) ++signals_exports;
        if(!strcmp(t[i].symbol,"sched_setaffinity")) ++signals_exports;
        if(!strcmp(t[i].symbol,"prctl")) ++signals_exports;
        if(!strcmp(t[i].symbol,"setpriority")) ++signals_exports;
        if(!strcmp(t[i].symbol,"__aeabi_memset")) ams=(GuestAeabiMemset)t[i].func;
        if(!strcmp(t[i].symbol,"__cxa_atexit")) ca=(GuestCxaAtexit)t[i].func;
        if(!strcmp(t[i].symbol,"__cxa_finalize")) cf=(GuestCxaFinalize)t[i].func;
        if(!strcmp(t[i].symbol,"__memcpy_chk")) mchk=(GuestMemcpyChk)t[i].func;
        if(!strcmp(t[i].symbol,"__strcpy_chk")) cchk=(GuestStrcpyChk)t[i].func;
        if(!strcmp(t[i].symbol,"__strlen_chk")) lchk=(GuestStrlenChk)t[i].func;
        if(!strcmp(t[i].symbol,"clock_gettime")) cgt=(GuestClockGettime)t[i].func;
        if(!strcmp(t[i].symbol,"gettimeofday")) gtv=(GuestGettimeofday)t[i].func;
        if(!strcmp(t[i].symbol,"getuid")) guid=(GuestGetuid)t[i].func;
        if(!strcmp(t[i].symbol,"sched_yield")) sy=(GuestSchedYield)t[i].func;
        if(!strcmp(t[i].symbol,"__errno")) guest_errno_location=(GuestErrnoLocation)t[i].func;
        if(!strcmp(t[i].symbol,"__tls_get_addr")) tls_get_addr=(GuestTlsGetAddr)t[i].func;
        if(!strcmp(t[i].symbol,"strdup")) has_strdup=1;
        if(!strcmp(t[i].symbol,"qsort")) has_qsort=1;
        if(!strcmp(t[i].symbol,"bsearch")) has_bsearch=1;
        if(!strcmp(t[i].symbol,"acosf")) has_acosf=1;
        if(!strcmp(t[i].symbol,"deflateInit2_") || !strcmp(t[i].symbol,"crc32")) has_zlib++;
        if(!strcmp(t[i].symbol,"__stack_chk_guard")) stack_guard=(uint32_t *)t[i].func;
    }
    if(!cp||!sl||!pw||!sf||!lw||!lv||!property_get||!property_find||!ams||!ca||!cf||!mchk||!cchk||!lchk||!cgt||!gtv||!guid||!sy||!guest_errno_location||!tls_get_addr||asset_exports!=11u||looper_exports!=8u||fortify_exports!=8u||stdio_exports!=41u||locale_exports!=44u||process_exports!=29u||environment_exports!=6u||signals_exports!=30u) return 1;
    if(!has_strdup||!has_qsort||!has_bsearch||!has_acosf||has_zlib!=2||!stack_guard||
       *stack_guard==0||(*stack_guard&0xffu)!=0) return 26;
    {
        int *guest_errno = guest_errno_location();
        if (!guest_errno) return 31;
        TitanGuestTlsState *tls = titan_guest_tls_current();
        if (!tls->guest_thread_id || titan_guest_tls_get_slot(-1) != 0) return 33;
        if (titan_guest_tls_get_slot(TITAN_BIONIC_TLS_SLOT_THREAD_ID) != (uintptr_t)tls) return 34;
        if ((uintptr_t)titan_guest_tls_thread_pointer() != (uintptr_t)&tls->slots[1]) return 35;
        if (titan_guest_tls_set_slot(3, 0x55u) != 0 || titan_guest_tls_get_slot(3) != 0x55u) return 36;
        if (titan_guest_tls_set_slot(8, 1u) == 0) return 37;
        guest_errno = guest_errno_location();
        *guest_errno = EDOM;
        if (*guest_errno != EDOM) return 32;
        pthread_t tls_a, tls_b;
        void *tls_ra = NULL, *tls_rb = NULL;
        if (pthread_create(&tls_a, NULL, guest_tls_thread_probe, (void *)(uintptr_t)31u) != 0) return 38;
        if (pthread_create(&tls_b, NULL, guest_tls_thread_probe, (void *)(uintptr_t)47u) != 0) return 39;
        if (pthread_join(tls_a, &tls_ra) != 0 || pthread_join(tls_b, &tls_rb) != 0) return 40;
        if (tls_ra || tls_rb || *guest_errno != EDOM) return 41;
    }
    {
        struct timespec ts;
        struct timeval tv;
        if (cgt(CLOCK_MONOTONIC, &ts) != 0 || ts.tv_sec < 0 || ts.tv_nsec < 0 || ts.tv_nsec >= 1000000000L) return 18;
        if (gtv(&tv, NULL) != 0 || tv.tv_usec < 0 || tv.tv_usec >= 1000000) return 19;
        (void)guid();
        if (sy() != 0) return 20;
    }
    char a[16]={0}; const char *s="Titan ABI";
    cp(a,s,strlen(s)+1);
    if(sl(a)!=9) return 2;
    char checked[16]={0};
    cchk(checked,"safe",sizeof(checked));
    if(lchk(checked,sizeof(checked))!=4) return 11;
    mchk(checked,"ok",3,sizeof(checked));
    if(strcmp(checked,"ok")!=0) return 12;
    if(fabs(pw(2.0,3.0)-8.0)>1e-9) return 3;
    if(fabsf(sf(0.0f))>1e-6f) return 4;
    if(lw(4,"TitanPlatform","provider test")!=1) return 5;
    if(invoke_guest_log_vprint(lv,"TitanPlatform","vprint=%d",42)!=1) return 28;
    char property_value[TITAN_GUEST_PROPERTY_VALUE_MAX]={0};
    if(property_get("ro.titan.test",property_value)!=5||strcmp(property_value,"ready")!=0) return 29;
    if(!property_find("ro.titan.test")||property_find("ro.titan.missing")) return 30;
    unsigned char bytes[4]={1,1,1,1};
    ams(bytes, sizeof(bytes), 0x2a);
    for(size_t i=0;i<sizeof(bytes);i++) if(bytes[i]!=0x2a) return 6;
    if(ca(test_destructor,(void *)(intptr_t)1,(void *)0x11)!=0) return 7;
    if(ca(test_destructor,(void *)(intptr_t)20,(void *)0x11)!=0) return 8;
    cf((void *)0x11);
    if(destructor_sum!=21) return 9;
    cf((void *)0x11);
    if(destructor_sum!=21) return 10;
    {
        if (titan_guest_tls_configure_elf_tls((void *)0x1, test_tls_create,
                test_tls_destroy, test_tls_resolve, test_tls_dtv) != 0) return 48;
        if (titan_guest_tls_attach(501u, 0u) != 0) return 49;
        GuestTlsIndex index = {3u, 4u};
        unsigned char *main_tls = (unsigned char *)tls_get_addr(&index);
        if (!main_tls || titan_guest_tls_get_slot(TITAN_BIONIC_TLS_SLOT_DTV) == 0) return 50;
        *main_tls = 0xa5u;
        pthread_t thread_a, thread_b;
        void *thread_result_a = NULL, *thread_result_b = NULL;
        if (pthread_create(&thread_a, NULL, dynamic_tls_thread_probe, (void *)(uintptr_t)11u) != 0) return 51;
        if (pthread_create(&thread_b, NULL, dynamic_tls_thread_probe, (void *)(uintptr_t)22u) != 0) return 52;
        if (pthread_join(thread_a, &thread_result_a) != 0 ||
            pthread_join(thread_b, &thread_result_b) != 0 ||
            !thread_result_a || !thread_result_b ||
            thread_result_a == thread_result_b || *main_tls != 0xa5u) return 53;
        index.module = 0u;
        if (tls_get_addr(&index) != NULL) return 54;
        titan_guest_tls_unconfigure_elf_tls();
    }
    {
        DynLibFunction extra = { (char *)"test_backend", (uintptr_t)&test_backend_symbol };
        DynLibFunction *combined = NULL;
        size_t combined_count = 0;
        if (titan_platform_compose_symbols(&extra, 1, &combined, &combined_count) != 0)
            return 14;
        GuestBackendFn backend = NULL;
        for (size_t i = 0; i < combined_count; ++i)
            if (strcmp(combined[i].symbol, "test_backend") == 0)
                backend = (GuestBackendFn)combined[i].func;
        if (!backend || backend(5) != 12) return 15;
        titan_platform_free_symbols(combined);
        extra.symbol = (char *)"memcpy";
        if (titan_platform_compose_symbols(&extra, 1, &combined, &combined_count) == 0)
            return 16;
        if (combined != NULL || combined_count != 0) return 17;
        extra.symbol = (char *)"__cxa_atexit";
        if (titan_platform_compose_symbols(&extra, 1, &combined, &combined_count) == 0)
            return 24;
        if (combined != NULL || combined_count != 0) return 25;
    }
    puts("Titan platform guest-PCS libc/libm/Android provider test (605 entries; ELF TLS DTV): PASS");
    return 0;
}