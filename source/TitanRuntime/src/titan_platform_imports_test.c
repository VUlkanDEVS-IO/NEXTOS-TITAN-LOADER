#include "titan_platform_imports.h"
#include "titan_abi_bridge.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

typedef void *(TITAN_GUEST_ABI *GuestMemcpy)(void *, const void *, size_t);
typedef size_t (TITAN_GUEST_ABI *GuestStrlen)(const char *);
typedef double (TITAN_GUEST_ABI *GuestPow)(double, double);
typedef float (TITAN_GUEST_ABI *GuestSinf)(float);
typedef int (TITAN_GUEST_ABI *GuestLogWrite)(int, const char *, const char *);
typedef void (TITAN_GUEST_ABI *GuestAeabiMemset)(void *, size_t, int);
typedef void (TITAN_GUEST_ABI *GuestDestructor)(void *);
typedef int (TITAN_GUEST_ABI *GuestCxaAtexit)(GuestDestructor, void *, void *);
typedef void (TITAN_GUEST_ABI *GuestCxaFinalize)(void *);
static int destructor_sum;
static void TITAN_GUEST_ABI test_destructor(void *value) {
    destructor_sum += (int)(intptr_t)value;
}

int main(void) {
    size_t n=0; DynLibFunction *t=titan_platform_base_symbols(&n);
    GuestMemcpy cp=NULL; GuestStrlen sl=NULL; GuestPow pw=NULL;
    GuestSinf sf=NULL; GuestLogWrite lw=NULL;
    GuestAeabiMemset ams=NULL; GuestCxaAtexit ca=NULL; GuestCxaFinalize cf=NULL;
    for(size_t i=0;i<n;i++){
        if(!strcmp(t[i].symbol,"memcpy")) cp=(GuestMemcpy)t[i].func;
        if(!strcmp(t[i].symbol,"strlen")) sl=(GuestStrlen)t[i].func;
        if(!strcmp(t[i].symbol,"pow")) pw=(GuestPow)t[i].func;
        if(!strcmp(t[i].symbol,"sinf")) sf=(GuestSinf)t[i].func;
        if(!strcmp(t[i].symbol,"__android_log_write")) lw=(GuestLogWrite)t[i].func;
        if(!strcmp(t[i].symbol,"__aeabi_memset")) ams=(GuestAeabiMemset)t[i].func;
        if(!strcmp(t[i].symbol,"__cxa_atexit")) ca=(GuestCxaAtexit)t[i].func;
        if(!strcmp(t[i].symbol,"__cxa_finalize")) cf=(GuestCxaFinalize)t[i].func;
    }
    if(!cp||!sl||!pw||!sf||!lw||!ams||!ca||!cf) return 1;
    char a[16]={0}; const char *s="Titan ABI";
    cp(a,s,strlen(s)+1);
    if(sl(a)!=9) return 2;
    if(fabs(pw(2.0,3.0)-8.0)>1e-9) return 3;
    if(fabsf(sf(0.0f))>1e-6f) return 4;
    if(lw(4,"TitanPlatform","provider test")!=1) return 5;
    unsigned char bytes[4]={1,1,1,1};
    ams(bytes, sizeof(bytes), 0x2a);
    for(size_t i=0;i<sizeof(bytes);i++) if(bytes[i]!=0x2a) return 6;
    if(ca(test_destructor,(void *)(intptr_t)1,(void *)0x11)!=0) return 7;
    if(ca(test_destructor,(void *)(intptr_t)20,(void *)0x11)!=0) return 8;
    cf((void *)0x11);
    if(destructor_sum!=21) return 9;
    cf((void *)0x11);
    if(destructor_sum!=21) return 10;
    puts("Titan platform guest-PCS libc/libm/log provider test: PASS");
    return 0;
}
