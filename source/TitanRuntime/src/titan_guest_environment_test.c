#include "titan_guest_environment.h"
#include "titan_abi_bridge.h"
#include <stdio.h>
#include <string.h>

typedef char *(TITAN_GUEST_ABI *GetenvFn)(const char *);
typedef int (TITAN_GUEST_ABI *SetenvFn)(const char *,const char *,int);
typedef int (TITAN_GUEST_ABI *UnsetenvFn)(const char *);
typedef const char *(TITAN_GUEST_ABI *GetprognameFn)(void);
static DynLibFunction *find(DynLibFunction *t,size_t n,const char *name) {
    for(size_t i=0;i<n;++i) if(t[i].symbol&&!strcmp(t[i].symbol,name)) return &t[i];
    return NULL;
}
int main(void) {
    DynLibFunction table[6]={{0}};
    if(titan_guest_environment_append_symbols(table,6u,0u)!=6u) return 1;
#define FN(n,t) ((t)find(table,6u,n)->func)
    GetenvFn getenv_g=FN("getenv",GetenvFn);
    SetenvFn setenv_g=FN("setenv",SetenvFn);
    UnsetenvFn unsetenv_g=FN("unsetenv",UnsetenvFn);
    GetprognameFn prog_g=FN("getprogname",GetprognameFn);
#undef FN
    if(titan_guest_environment_init("clash-royale","/sandbox/data","/sandbox/tmp")) return 2;
    if(strcmp(prog_g(),"clash-royale")||strcmp(getenv_g("LANG"),"C.UTF-8")||
       strcmp(getenv_g("HOME"),"/sandbox/data")||strcmp(getenv_g("TMPDIR"),"/sandbox/tmp")) return 3;
    DynLibFunction *env=find(table,6u,"environ"),*prog=find(table,6u,"__progname");
    if(!env||!prog) return 4;
    char ***envp=(char ***)env->func; char **progname=(char **)prog->func;
    if(!envp||!*envp||!progname||strcmp(*progname,"clash-royale")) return 5;
    if(setenv_g("TITAN_TEST","first",1)||strcmp(getenv_g("TITAN_TEST"),"first")) return 6;
    if(setenv_g("TITAN_TEST","second",0)||strcmp(getenv_g("TITAN_TEST"),"first")) return 7;
    if(setenv_g("TITAN_TEST","second",1)||strcmp(getenv_g("TITAN_TEST"),"second")) return 8;
    if(unsetenv_g("TITAN_TEST")||getenv_g("TITAN_TEST")!=NULL) return 9;
    if(getenv_g("ANDROID_ROOT")!=NULL) return 10;
    puts("Titan guest environment provider test: PASS");
    return 0;
}
