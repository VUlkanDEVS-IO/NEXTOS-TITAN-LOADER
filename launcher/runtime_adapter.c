#define _POSIX_C_SOURCE 200809L
#include "runtime_adapter.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
int nextos_runtime_is_ready(void) {
    struct stat st;
    return stat("./runtime/TITAN_RUNTIME_READY",&st)==0 && S_ISREG(st.st_mode) &&
           access("./runtime/titan-launch",X_OK)==0;
}
const char *nextos_runtime_status(void) {
    return nextos_runtime_is_ready() ? "TITAN RUNTIME READY" : "TITAN CORE NOT INTEGRATED";
}
int nextos_runtime_launch(const char *app_directory,char *reason,size_t reason_size) {
    pid_t pid;
    int status=0;
    if (!app_directory || !app_directory[0] || app_directory[0]=='/' || strstr(app_directory,"..")) {
        if (reason && reason_size) snprintf(reason,reason_size,"INVALID APP DIRECTORY");
        return 2;
    }
    if (!nextos_runtime_is_ready()) {
        if (reason && reason_size) snprintf(reason,reason_size,"TITAN CORE NOT INSTALLED - APP NOT STARTED");
        return 78;
    }
    pid=fork();
    if (pid<0) {
        if (reason && reason_size) snprintf(reason,reason_size,"TITAN START FAILED");
        return 1;
    }
    if (pid==0) {
        execl("./runtime/titan-launch","titan-launch","--app",app_directory,(char *)NULL);
        _exit(errno==ENOENT?127:126);
    }
    while (waitpid(pid,&status,0)<0) {
        if (errno==EINTR) continue;
        if (reason && reason_size) snprintf(reason,reason_size,"TITAN WAIT FAILED");
        return 1;
    }
    if (WIFEXITED(status) && WEXITSTATUS(status)==0) {
        if (reason && reason_size) snprintf(reason,reason_size,"APP CLOSED");
        return 0;
    }
    if (reason && reason_size) snprintf(reason,reason_size,"TITAN APP EXITED WITH ERROR");
    return WIFEXITED(status)?WEXITSTATUS(status):1;
}
