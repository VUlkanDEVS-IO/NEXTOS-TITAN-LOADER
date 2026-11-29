#include "titan_platform_imports.h"
#include "titan_abi_bridge.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef void *(TITAN_GUEST_ABI *GuestMemcpy)(void *, const void *, size_t);
typedef size_t (TITAN_GUEST_ABI *GuestStrlen)(const char *);
typedef double (TITAN_GUEST_ABI *GuestPow)(double, double);
typedef float (TITAN_GUEST_ABI *GuestSinf)(float);
typedef int (TITAN_GUEST_ABI *GuestLogWrite)(int, const char *, const char *);

int main(void) {
    size_t n=0; DynLibFunction *t=titan_platform_base_symbols(&n);
    GuestMemcpy cp=NULL; GuestStrlen sl=NULL; GuestPow pw=NULL;
    GuestSinf sf=NULL; GuestLogWrite lw=NULL;
    for(size_t i=0;i<n;i++){
        if(!strcmp(t[i].symbol,"memcpy")) cp=(GuestMemcpy)t[i].func;
        if(!strcmp(t[i].symbol,"strlen")) sl=(GuestStrlen)t[i].func;
        if(!strcmp(t[i].symbol,"pow")) pw=(GuestPow)t[i].func;
        if(!strcmp(t[i].symbol,"sinf")) sf=(GuestSinf)t[i].func;
        if(!strcmp(t[i].symbol,"__android_log_write")) lw=(GuestLogWrite)t[i].func;
    }
    if(!cp||!sl||!pw||!sf||!lw) return 1;
    char a[16]={0}; const char *s="Titan ABI";
    cp(a,s,strlen(s)+1);
    if(sl(a)!=9) return 2;
    if(fabs(pw(2.0,3.0)-8.0)>1e-9) return 3;
    if(fabsf(sf(0.0f))>1e-6f) return 4;
    if(lw(4,"TitanPlatform","provider test")!=0) return 5;
    puts("Titan platform guest-PCS libc/libm/log provider test: PASS");
    return 0;
}
