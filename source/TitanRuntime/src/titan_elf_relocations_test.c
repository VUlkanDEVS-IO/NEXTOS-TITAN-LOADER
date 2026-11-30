#define _GNU_SOURCE
#include "titan_elf_relocations.h"
#include <elf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static int make_fixture(const char *path,int malformed){
    Elf32_Ehdr eh;Elf32_Phdr ph[2];Elf32_Dyn dyn[8];Elf32_Rel rel[3];
    FILE*f=fopen(path,"wb");if(!f)return -1;
    memset(&eh,0,sizeof(eh));memcpy(eh.e_ident,ELFMAG,SELFMAG);
    eh.e_ident[EI_CLASS]=ELFCLASS32;eh.e_ident[EI_DATA]=ELFDATA2LSB;
    eh.e_type=ET_DYN;eh.e_machine=EM_ARM;eh.e_phoff=sizeof(eh);
    eh.e_ehsize=sizeof(eh);eh.e_phentsize=sizeof(Elf32_Phdr);eh.e_phnum=2;
    memset(ph,0,sizeof(ph));ph[0].p_type=PT_LOAD;ph[0].p_offset=0;ph[0].p_vaddr=0;
    ph[0].p_filesz=sizeof(eh)+sizeof(ph)+sizeof(dyn)+sizeof(rel);
    ph[0].p_memsz=0x200;
    ph[1].p_type=PT_DYNAMIC;ph[1].p_offset=sizeof(eh)+sizeof(ph);ph[1].p_filesz=sizeof(dyn);
    memset(dyn,0,sizeof(dyn));uint32_t rel_addr=sizeof(eh)+sizeof(ph)+sizeof(dyn);
    dyn[0].d_tag=DT_REL;dyn[0].d_un.d_ptr=rel_addr;
    dyn[1].d_tag=DT_RELSZ;dyn[1].d_un.d_val=malformed==1?7:2*sizeof(Elf32_Rel);
    dyn[2].d_tag=DT_RELENT;dyn[2].d_un.d_val=sizeof(Elf32_Rel);
    dyn[3].d_tag=DT_JMPREL;dyn[3].d_un.d_ptr=malformed==2?rel_addr:rel_addr+2*sizeof(Elf32_Rel);
    dyn[4].d_tag=DT_PLTRELSZ;dyn[4].d_un.d_val=sizeof(Elf32_Rel);
    dyn[5].d_tag=DT_PLTREL;dyn[5].d_un.d_val=DT_REL;
    dyn[6].d_tag=DT_NULL;
    memset(rel,0,sizeof(rel));rel[0].r_info=ELF32_R_INFO(1,R_ARM_RELATIVE);
    rel[1].r_info=ELF32_R_INFO(2,R_ARM_RELATIVE);
    rel[2].r_info=ELF32_R_INFO(3,R_ARM_JUMP_SLOT);
    int ok=fwrite(&eh,sizeof(eh),1,f)==1&&fwrite(ph,sizeof(ph),1,f)==1&&
      fwrite(dyn,sizeof(dyn),1,f)==1&&fwrite(rel,sizeof(rel),1,f)==1;
    fclose(f);return ok?0:-1;
}
int main(void){
    char path[]="/tmp/titan-reloc-XXXXXX";int fd=mkstemp(path);TitanElfRelocationSummary s;
    if(fd<0)return 1;
    close(fd);
    if(make_fixture(path,0)||titan_elf_inspect_relocations(path,&s)||s.rel_count!=2||
       s.plt_rel_count!=1||s.type_count!=2)return 2;
    if(make_fixture(path,1)||titan_elf_inspect_relocations(path,&s)!=-1||s.type_count)return 3;
    if(make_fixture(path,2)||titan_elf_inspect_relocations(path,&s)!=-1||s.type_count)return 4;
    unlink(path);puts("ELF ARM relocation metadata tests: PASS");return 0;
}
