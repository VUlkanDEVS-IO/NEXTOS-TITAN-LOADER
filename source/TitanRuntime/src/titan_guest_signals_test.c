#define _GNU_SOURCE
#include "titan_guest_signals.h"
#include "titan_abi_bridge.h"
#include <errno.h>
#include <sched.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/select.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

typedef uint32_t GuestSigset;
typedef union { void (TITAN_GUEST_ABI *handler)(int); void (TITAN_GUEST_ABI *sigaction)(int,siginfo_t*,void*); } GuestSigHandler;
typedef struct { GuestSigHandler handler_union; GuestSigset sa_mask; int32_t sa_flags; void (TITAN_GUEST_ABI *sa_restorer)(void); } GuestSigaction;
typedef struct { void *ss_sp; int32_t ss_flags; uint32_t ss_size; } GuestStack;
typedef struct { int32_t tv_sec,tv_usec; } GuestTimeval;

typedef int (TITAN_GUEST_ABI *SigactionFn)(int,const GuestSigaction*,GuestSigaction*);
typedef int (TITAN_GUEST_ABI *SigsetFn)(GuestSigset*);
typedef int (TITAN_GUEST_ABI *SigsetMemberFn)(const GuestSigset*,int);
typedef int (TITAN_GUEST_ABI *SigsetAddFn)(GuestSigset*,int);
typedef int (TITAN_GUEST_ABI *SigprocmaskFn)(int,const GuestSigset*,GuestSigset*);
typedef int (TITAN_GUEST_ABI *SigaltstackFn)(const GuestStack*,GuestStack*);
typedef int (TITAN_GUEST_ABI *SignalFn)(int);
typedef int (TITAN_GUEST_ABI *KillFn)(pid_t,int);
typedef int (TITAN_GUEST_ABI *TgkillFn)(pid_t,pid_t,int);
typedef int (TITAN_GUEST_ABI *PauseFn)(void);
typedef int (TITAN_GUEST_ABI *SigrtFn)(void);
typedef int (TITAN_GUEST_ABI *AtforkFn)(void(*)(void),void(*)(void),void(*)(void));
typedef int (TITAN_GUEST_ABI *RegisterAtforkFn)(void(*)(void),void(*)(void),void(*)(void),void*);
typedef pid_t (TITAN_GUEST_ABI *ForkFn)(void);
typedef pid_t (TITAN_GUEST_ABI *WaitFn)(int*);
typedef pid_t (TITAN_GUEST_ABI *WaitpidFn)(pid_t,int*,int);
typedef pid_t (TITAN_GUEST_ABI *SetsidFn)(void);
typedef void (TITAN_GUEST_ABI *ExitFn)(int);
typedef void (TITAN_GUEST_ABI *AbortFn)(void);
typedef void (TITAN_GUEST_ABI *AbortMsgFn)(const char*);
typedef void (TITAN_GUEST_ABI *AssertFn)(const char*,int,const char*,const char*);
typedef int (TITAN_GUEST_ABI *SelectFn)(int,fd_set*,fd_set*,fd_set*,GuestTimeval*);
typedef int (TITAN_GUEST_ABI *AffinityFn)(pid_t,size_t,const cpu_set_t*);
typedef int (TITAN_GUEST_ABI *PrctlFn)(int,...);
typedef int (TITAN_GUEST_ABI *SetpriorityFn)(int,id_t,int);

static volatile sig_atomic_t g_usr1_seen, g_usr2_seen, g_rt_seen, g_info_seen, g_alarm_seen;
static volatile sig_atomic_t g_alt_seen;
static uintptr_t g_alt_low, g_alt_high;
static volatile int g_prepare_a,g_parent_a,g_child_a,g_prepare_b,g_parent_b,g_child_b;
static char g_alt_stack[65536] __attribute__((aligned(16)));

static void TITAN_GUEST_ABI handler_usr1(int sig) { g_usr1_seen=sig; }
static void TITAN_GUEST_ABI handler_usr2(int sig) { g_usr2_seen=sig; }
static void TITAN_GUEST_ABI handler_rt(int sig) { g_rt_seen=sig; }
static void TITAN_GUEST_ABI handler_alarm(int sig) { g_alarm_seen=sig; }
static void TITAN_GUEST_ABI handler_alt(int sig) {
    int local=0; uintptr_t p=(uintptr_t)&local;
    if(p>=g_alt_low&&p<g_alt_high) g_alt_seen=sig;
}
static void TITAN_GUEST_ABI handler_info(int sig,siginfo_t *info,void *context) {
    (void)context; if(info&&info->si_signo==sig) g_info_seen=sig;
}
static void prepare_a(void){++g_prepare_a;}
static void parent_a(void){++g_parent_a;}
static void child_a(void){++g_child_a;}
static void prepare_b(void){++g_prepare_b;}
static void parent_b(void){++g_parent_b;}
static void child_b(void){++g_child_b;}

static DynLibFunction *find(DynLibFunction *t,size_t n,const char *name) {
    for(size_t i=0;i<n;++i) if(t[i].symbol&&!strcmp(t[i].symbol,name)) return &t[i];
    return NULL;
}
int main(void) {
    DynLibFunction table[30]={{0}};
    if(titan_guest_signals_append_symbols(table,30u,0u)!=30u) return 1;
#define FN(n,t) ((t)find(table,30u,n)->func)
    SigactionFn sigaction_g=FN("sigaction",SigactionFn);
    SigsetFn empty_g=FN("sigemptyset",SigsetFn),fill_g=FN("sigfillset",SigsetFn);
    SigsetAddFn add_g=FN("sigaddset",SigsetAddFn),del_g=FN("sigdelset",SigsetAddFn);
    SigsetMemberFn member_g=FN("sigismember",SigsetMemberFn);
    SigprocmaskFn mask_g=FN("sigprocmask",SigprocmaskFn),pthread_mask_g=FN("pthread_sigmask",SigprocmaskFn);
    SigaltstackFn alt_g=FN("sigaltstack",SigaltstackFn);
    SignalFn raise_g=FN("raise",SignalFn); PauseFn pause_g=FN("pause",PauseFn); SigrtFn rtmin_g=FN("__libc_current_sigrtmin",SigrtFn),rtmax_g=FN("__libc_current_sigrtmax",SigrtFn);
    KillFn kill_g=FN("kill",KillFn); TgkillFn tgkill_g=FN("tgkill",TgkillFn);
    AtforkFn atfork_g=FN("pthread_atfork",AtforkFn); RegisterAtforkFn register_g=FN("__register_atfork",RegisterAtforkFn);
    ForkFn fork_g=FN("fork",ForkFn); WaitFn wait_g=FN("wait",WaitFn); WaitpidFn waitpid_g=FN("waitpid",WaitpidFn);
    SetsidFn setsid_g=FN("setsid",SetsidFn); ExitFn exit_g=FN("exit",ExitFn),_exit_g=FN("_exit",ExitFn);
    AbortFn abort_g=FN("abort",AbortFn); AbortMsgFn abortmsg_g=FN("android_set_abort_message",AbortMsgFn);
    AssertFn assert_g=FN("__assert2",AssertFn); SelectFn select_g=FN("select",SelectFn);
    AffinityFn affinity_g=FN("sched_setaffinity",AffinityFn); PrctlFn prctl_g=FN("prctl",PrctlFn);
    SetpriorityFn priority_g=FN("setpriority",SetpriorityFn);
#undef FN

    GuestSigset set=0,old=0;
    if(empty_g(&set)||set!=0||add_g(&set,SIGUSR1)||member_g(&set,SIGUSR1)!=1||
       del_g(&set,SIGUSR1)||member_g(&set,SIGUSR1)!=0) return 2;
    if(add_g(&set,32)||member_g(&set,32)!=1||del_g(&set,32)||fill_g(&set)||set!=UINT32_MAX) return 3;
    errno=0;if(add_g(&set,33)!=-1||errno!=EINVAL)return 4;
    if(rtmin_g()!=40||rtmax_g()!=64)return 5;

    GuestSigaction act={0},oldact={0};
    act.handler_union.handler=handler_usr1;
    if(sigaction_g(SIGUSR1,&act,&oldact))return 6;
    if(mask_g(SIG_BLOCK,&(GuestSigset){(uint32_t)1u<<(SIGUSR1-1)},&old))return 7;
    if(raise_g(SIGUSR1)||g_usr1_seen)return 8;
    if(mask_g(SIG_UNBLOCK,&(GuestSigset){(uint32_t)1u<<(SIGUSR1-1)},&old)||g_usr1_seen!=SIGUSR1)return 9;

    act.sa_handler.handler=handler_usr2;act.sa_flags=0;
    if(sigaction_g(SIGUSR2,&act,NULL))return 10;
    GuestSigset usr2=(uint32_t)1u<<(SIGUSR2-1);
    if(pthread_mask_g(SIG_BLOCK,&usr2,&old))return 11;
    if(kill_g(getpid(),SIGUSR2)||g_usr2_seen)return 12;
    if(pthread_mask_g(SIG_UNBLOCK,&usr2,&old)||g_usr2_seen!=SIGUSR2)return 13;
    g_usr1_seen=0;
    pid_t tid=(pid_t)syscall(SYS_gettid);
    if(tgkill_g(getpid(),tid,SIGUSR1)||g_usr1_seen!=SIGUSR1)return 14;

    GuestSigaction rtact={0};
    rtact.handler_union.handler=handler_rt;
    if(sigaction_g(rtmin_g(),&rtact,NULL)||raise_g(rtmin_g())||g_rt_seen!=rtmin_g())return 15;
    GuestSigaction infoact={0};
    infoact.handler_union.sigaction=handler_info;infoact.sa_flags=SA_SIGINFO;
    if(sigaction_g(SIGTERM,&infoact,NULL)||raise_g(SIGTERM)||g_info_seen!=SIGTERM)return 16;

    GuestStack alt={g_alt_stack,0,(uint32_t)sizeof(g_alt_stack)},old_alt={0};
    g_alt_low=(uintptr_t)g_alt_stack;g_alt_high=g_alt_low+sizeof(g_alt_stack);
    if(alt_g(&alt,&old_alt))return 17;
    GuestSigaction altact={0};altact.handler_union.handler=handler_alt;altact.sa_flags=SA_ONSTACK;
    if(sigaction_g(SIGUSR2,&altact,NULL)||raise_g(SIGUSR2)||g_alt_seen!=SIGUSR2)return 18;
    GuestStack disable={NULL,SS_DISABLE,0};
    if(alt_g(&disable,NULL))return 19;

    GuestSigaction alarmact={0};alarmact.handler_union.handler=handler_alarm;
    if(sigaction_g(SIGALRM,&alarmact,NULL))return 20;
    (void)ualarm(10000u,0u);errno=0;
    if(pause_g()!=-1||errno!=EINTR||g_alarm_seen!=SIGALRM)return 21;

    if(atfork_g(prepare_a,parent_a,child_a))return 22;
    if(register_g(prepare_b,parent_b,child_b,(void*)0x1234))return 23;
    pid_t child=fork_g();if(child<0)return 24;
    if(child==0)_exit_g(g_child_a==1&&g_child_b==1?0:91);
    int status=0;
    if(waitpid_g(child,&status,0)!=child||!WIFEXITED(status)||WEXITSTATUS(status)!=0||
       g_prepare_a!=1||g_parent_a!=1||g_prepare_b!=1||g_parent_b!=1)return 25;

    child=fork_g();if(child<0)return 26;
    if(child==0){pid_t sid=setsid_g();_exit_g(sid==getpid()?0:92);}
    if(waitpid_g(child,&status,0)!=child||!WIFEXITED(status)||WEXITSTATUS(status)!=0)return 27;
    child=fork_g();if(child<0)return 28;
    if(child==0)_exit_g(23);
    if(wait_g(&status)!=child||!WIFEXITED(status)||WEXITSTATUS(status)!=23)return 29;
    child=fork_g();if(child<0)return 30;
    if(child==0)exit_g(24);
    if(waitpid_g(child,&status,0)!=child||!WIFEXITED(status)||WEXITSTATUS(status)!=24)return 31;

    struct rlimit core={0,0};(void)setrlimit(RLIMIT_CORE,&core);
    abortmsg_g("expected signal-provider assertion");
    child=fork_g();if(child<0)return 32;
    if(child==0){assert_g("signals_test.c",1,"main","intentional assertion");_exit_g(99);}
    if(waitpid_g(child,&status,0)!=child||!WIFSIGNALED(status)||WTERMSIG(status)!=SIGABRT)return 33;
    child=fork_g();if(child<0)return 34;
    if(child==0){abort_g();_exit_g(99);}
    if(waitpid_g(child,&status,0)!=child||!WIFSIGNALED(status)||WTERMSIG(status)!=SIGABRT)return 35;

    GuestTimeval timeout={0,0};
    if(select_g(0,NULL,NULL,NULL,&timeout)!=0)return 36;
    cpu_set_t cpus;
    if(sched_getaffinity(0,sizeof(cpus),&cpus)==0&&affinity_g(0,sizeof(cpus),&cpus)!=0)return 37;
    char thread_name[16]={0};
    if(prctl_g(PR_SET_NAME,"titan-signal-ci")||prctl_g(PR_GET_NAME,thread_name)||
       strcmp(thread_name,"titan-signal-ci"))return 38;
    errno=0;int nice_value=getpriority(PRIO_PROCESS,0);
    if(nice_value==-1&&errno)return 39;
    if(priority_g(PRIO_PROCESS,0,nice_value))return 40;

    puts("Titan Bionic signal, process-control and scheduler provider test: PASS");
    return 0;
}
