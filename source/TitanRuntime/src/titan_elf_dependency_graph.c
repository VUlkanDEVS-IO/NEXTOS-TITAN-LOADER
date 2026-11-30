#define _GNU_SOURCE
#include "titan_elf_dependency_graph.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
typedef struct VisitNode {
    char name[TITAN_ELF_SONAME_MAX];
    unsigned char state; /* 0 unseen, 1 visiting, 2 complete */
} VisitNode;
typedef struct GraphContext {
    const char *directory;
    VisitNode nodes[TITAN_ELF_GRAPH_MAX_MODULES];
    size_t node_count;
    TitanElfLoadPlan *plan;
} GraphContext;
static int valid_soname(const char *name) {
    size_t n;
    if (!name || !(n=strlen(name)) || n>=TITAN_ELF_SONAME_MAX ||
        strchr(name,'/') || !strcmp(name,".") || !strcmp(name,"..")) return 0;
    return 1;
}
static int is_platform_provider(const char *name) {
    static const char *const providers[] = {
        "libc.so", "libm.so", "libdl.so", "liblog.so", "libandroid.so",
        "libEGL.so", "libGLESv1_CM.so", "libGLESv2.so", "libOpenSLES.so", "libstdc++.so",
        "libz.so", "libjnigraphics.so"
    };
    for(size_t i=0;i<sizeof(providers)/sizeof(providers[0]);++i)
        if(!strcmp(name,providers[i])) return 1;
    return 0;
}
static int visit(GraphContext *ctx, const char *name) {
    size_t index;
    char path[1024];
    struct stat st;
    TitanElfDependencies deps;
    int written, rc;
    if (!valid_soname(name)) return -1;
    for(index=0; index<ctx->node_count; ++index)
        if(!strcmp(ctx->nodes[index].name,name)) break;
    if(index<ctx->node_count) {
        if(ctx->nodes[index].state==1) return -3;
        if(ctx->nodes[index].state==2) return 0;
    } else {
        if(ctx->node_count>=TITAN_ELF_GRAPH_MAX_MODULES) return -4;
        index=ctx->node_count++;
        memcpy(ctx->nodes[index].name,name,strlen(name)+1);
        ctx->nodes[index].state=0;
    }
    ctx->nodes[index].state=1;
    written=snprintf(path,sizeof(path),"%s/%s",ctx->directory,name);
    if(written<0 || (size_t)written>=sizeof(path)) return -1;
    if(stat(path,&st)!=0 || !S_ISREG(st.st_mode)) return -2;
    rc=titan_elf_read_needed(path,&deps);
    if(rc==-2) return -2;
    if(rc!=0) return -1;
    for(size_t i=0;i<deps.count;++i) {
        if(is_platform_provider(deps.names[i])) continue;
        rc=visit(ctx,deps.names[i]);
        if(rc!=0) return rc;
    }
    ctx->nodes[index].state=2;
    if(ctx->plan->count>=TITAN_ELF_GRAPH_MAX_MODULES) return -4;
    memcpy(ctx->plan->order[ctx->plan->count++],name,strlen(name)+1);
    return 0;
}
int titan_elf_build_load_plan(const char *directory,
                              const char *const *roots,size_t root_count,
                              TitanElfLoadPlan *out) {
    GraphContext ctx;
    int rc;
    if(!directory || !directory[0] || !roots || !root_count || !out) return -1;
    memset(out,0,sizeof(*out));
    memset(&ctx,0,sizeof(ctx));
    ctx.directory=directory; ctx.plan=out;
    for(size_t i=0;i<root_count;++i) {
        rc=visit(&ctx,roots[i]);
        if(rc!=0) { memset(out,0,sizeof(*out)); return rc; }
    }
    return 0;
}
