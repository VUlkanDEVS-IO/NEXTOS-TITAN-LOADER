#define _GNU_SOURCE
#include "titan_elf_dependency_graph.h"
#include <elf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static int write_elf(const char *path,const char *const *needed,size_t count) {
    Elf32_Ehdr eh; Elf32_Phdr ph[3]; Elf32_Dyn *dyn;
    char strings[1024]; size_t used=1;
    FILE *fp=fopen(path,"wb"); if(!fp)return -1;
    strings[0]='\0';
    dyn=calloc(count+3,sizeof(*dyn)); if(!dyn){fclose(fp);return -1;}
    memset(&eh,0,sizeof(eh)); memcpy(eh.e_ident,ELFMAG,SELFMAG);
    eh.e_ident[EI_CLASS]=ELFCLASS32; eh.e_ident[EI_DATA]=ELFDATA2LSB;
    eh.e_ident[EI_VERSION]=EV_CURRENT; eh.e_type=ET_DYN; eh.e_machine=EM_ARM;
    eh.e_version=EV_CURRENT; eh.e_phoff=sizeof(eh); eh.e_ehsize=sizeof(eh);
    eh.e_phentsize=sizeof(Elf32_Phdr); eh.e_phnum=3;
    memset(ph,0,sizeof(ph));
    ph[0].p_type=PT_LOAD; ph[0].p_flags=PF_R|PF_X; ph[0].p_vaddr=0x1000;
    ph[0].p_memsz=0x1000; ph[0].p_align=0x1000;
    uint32_t dynoff=(uint32_t)(sizeof(eh)+sizeof(ph));
    ph[1].p_type=PT_LOAD; ph[1].p_flags=PF_R|PF_W; ph[1].p_offset=dynoff;
    ph[1].p_vaddr=0x2000; ph[1].p_align=0x1000;
    ph[2].p_type=PT_DYNAMIC; ph[2].p_offset=dynoff; ph[2].p_vaddr=0x2000;
    ph[2].p_align=4; ph[2].p_filesz=(Elf32_Word)((count+3)*sizeof(*dyn));
    dyn[0].d_tag=DT_STRTAB; dyn[0].d_un.d_ptr=0x2000+ph[2].p_filesz;
    dyn[1].d_tag=DT_STRSZ;
    for(size_t i=0;i<count;++i) {
        size_t n=strlen(needed[i])+1;
        if(used+n>sizeof(strings)){free(dyn);fclose(fp);return -1;}
        dyn[i+2].d_tag=DT_NEEDED; dyn[i+2].d_un.d_val=(Elf32_Word)used;
        memcpy(strings+used,needed[i],n); used+=n;
    }
    dyn[count+2].d_tag=DT_NULL;
    dyn[1].d_un.d_val=(Elf32_Word)used;
    ph[1].p_filesz=(Elf32_Word)(ph[2].p_filesz+used);
    ph[1].p_memsz=0x1000;
    int ok=fwrite(&eh,sizeof(eh),1,fp)==1 && fwrite(ph,sizeof(ph),1,fp)==1 &&
      fwrite(dyn,sizeof(*dyn),count+3,fp)==count+3 &&
      fwrite(strings,1,used,fp)==used;
    free(dyn); fclose(fp); return ok?0:-1;
}
static int put(const char *dir,const char *name,const char *const *deps,size_t n) {
    char path[512]; snprintf(path,sizeof(path),"%s/%s",dir,name);
    return write_elf(path,deps,n);
}
static int has(const TitanElfLoadPlan *p,const char *name,size_t *where) {
    for(size_t i=0;i<p->count;++i) if(!strcmp(p->order[i],name)){*where=i;return 1;}
    return 0;
}
int main(void) {
    char dir[]="/tmp/titan-graph-XXXXXX"; TitanElfLoadPlan p;
    const char *roots[]={"libroot.so"};
    const char *rootdeps[]={"liba.so","libb.so"};
    const char *adeps[]={"libshared.so"}; const char *bdeps[]={"libshared.so"};
    const char *none[]={NULL}; size_t a,b,c,root;
    if(!mkdtemp(dir))return 1;
    if(put(dir,"libroot.so",rootdeps,2)||put(dir,"liba.so",adeps,1)||
       put(dir,"libb.so",bdeps,1)||put(dir,"libshared.so",none,0))return 2;
    if(titan_elf_build_load_plan(dir,roots,1,&p)||p.count!=4)return 3;
    if(!has(&p,"liba.so",&a)||!has(&p,"libb.so",&b)||
       !has(&p,"libshared.so",&c)||!has(&p,"libroot.so",&root)||
       !(c<a&&c<b&&a<root&&b<root))return 4;
    {
      const char *cycle_a[]={"libcycle-b.so"},*cycle_b[]={"libcycle-a.so"};
      const char *cycle_roots[]={"libcycle-a.so"};
      if(put(dir,"libcycle-a.so",cycle_a,1)||put(dir,"libcycle-b.so",cycle_b,1))return 5;
      if(titan_elf_build_load_plan(dir,cycle_roots,1,&p)!=-3||p.count)return 6;
    }
    {
      const char *missing_dep[]={"libabsent.so"},*missing_roots[]={"libmissing-root.so"};
      if(put(dir,"libmissing-root.so",missing_dep,1))return 7;
      if(titan_elf_build_load_plan(dir,missing_roots,1,&p)!=-2||p.count)return 8;
    }
    {
      const char *system_deps[]={"libc.so","libEGL.so","libGLESv2.so"};
      const char *system_roots[]={"libsystem-user.so"};
      if(put(dir,"libsystem-user.so",system_deps,3))return 10;
      if(titan_elf_build_load_plan(dir,system_roots,1,&p)||p.count!=1||
         strcmp(p.order[0],"libsystem-user.so"))return 11;
    }
    {
      const char *bad_roots[]={"../escape.so"};
      if(titan_elf_build_load_plan(dir,bad_roots,1,&p)!=-1)return 9;
    }
    const char *files[]={"libroot.so","liba.so","libb.so","libshared.so",
      "libcycle-a.so","libcycle-b.so","libmissing-root.so","libsystem-user.so"};
    for(size_t i=0;i<sizeof(files)/sizeof(files[0]);++i){char path[512];
      snprintf(path,sizeof(path),"%s/%s",dir,files[i]);unlink(path);}
    rmdir(dir); puts("ELF dependency graph tests: PASS"); return 0;
}
