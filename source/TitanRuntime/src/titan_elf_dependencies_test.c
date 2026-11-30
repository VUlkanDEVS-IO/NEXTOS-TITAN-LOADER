#define _GNU_SOURCE
#include "titan_elf_dependencies.h"
#include <elf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static int fixture(const char *path, int malformed) {
    Elf32_Ehdr eh; Elf32_Phdr ph[2]; Elf32_Dyn dyn[5];
    const char strings[] = "\0libc.so\0liblog.so\0";
    FILE *f = fopen(path, "wb"); if (!f) return -1;
    memset(&eh,0,sizeof(eh)); memcpy(eh.e_ident,ELFMAG,SELFMAG);
    eh.e_ident[EI_CLASS]=ELFCLASS32; eh.e_ident[EI_DATA]=ELFDATA2LSB;
    eh.e_type=ET_DYN; eh.e_machine=EM_ARM; eh.e_phoff=sizeof(eh);
    eh.e_ehsize=sizeof(eh); eh.e_phentsize=sizeof(Elf32_Phdr); eh.e_phnum=2;
    memset(ph,0,sizeof(ph));
    ph[0].p_type=PT_LOAD; ph[0].p_offset=0; ph[0].p_vaddr=0;
    ph[0].p_filesz=sizeof(eh)+sizeof(ph)+sizeof(dyn)+sizeof(strings);
    ph[1].p_type=PT_DYNAMIC; ph[1].p_offset=sizeof(eh)+sizeof(ph);
    ph[1].p_filesz=sizeof(dyn);
    memset(dyn,0,sizeof(dyn));
    dyn[0].d_tag=DT_STRTAB; dyn[0].d_un.d_ptr=sizeof(eh)+sizeof(ph)+sizeof(dyn);
    dyn[1].d_tag=DT_STRSZ; dyn[1].d_un.d_val=sizeof(strings);
    dyn[2].d_tag=DT_NEEDED; dyn[2].d_un.d_val=1;
    dyn[3].d_tag=DT_NEEDED; dyn[3].d_un.d_val=9;
    if (!malformed) dyn[4].d_tag=DT_NULL;
    else { dyn[4].d_tag=DT_NEEDED; dyn[4].d_un.d_val=0xfffffff0u; }
    int ok=fwrite(&eh,sizeof(eh),1,f)==1 && fwrite(ph,sizeof(ph),1,f)==1 &&
      fwrite(dyn,sizeof(dyn),1,f)==1 && fwrite(strings,sizeof(strings),1,f)==1;
    fclose(f); return ok?0:-1;
}
int main(void) {
    char path[]="/tmp/titan-needed-XXXXXX"; int fd=mkstemp(path);
    TitanElfDependencies deps; if(fd<0)return 1; close(fd);
    if(fixture(path,0)||titan_elf_read_needed(path,&deps)||deps.count!=2||
       strcmp(deps.names[0],"libc.so")||strcmp(deps.names[1],"liblog.so"))return 2;
    if(fixture(path,1)||titan_elf_read_needed(path,&deps)!=-1||deps.count)return 3;
    unlink(path); puts("ELF DT_NEEDED parser tests: PASS"); return 0;
}
