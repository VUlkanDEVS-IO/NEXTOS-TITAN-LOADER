#define _FILE_OFFSET_BITS 64
#include "titan_elf_relocations.h"
#include <elf.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct DynamicInfo {
    uint32_t rel, relsz, relent, jmprel, pltrelsz, pltrel, relcount;
    unsigned have_rel, have_relsz, have_relent;
    unsigned have_jmprel, have_pltrelsz, have_pltrel, have_relcount;
} DynamicInfo;
static int read_at(FILE *f, uint64_t off, void *dst, size_t n, long size) {
    if (off > (uint64_t)size || n > (uint64_t)size-off ||
        off > LONG_MAX || fseek(f,(long)off,SEEK_SET)) return -1;
    return fread(dst,1,n,f)==n ? 0 : -1;
}
static int vaddr_to_offset(const Elf32_Phdr *ph, unsigned count,
                           uint32_t address, uint32_t length,
                           uint64_t *offset) {
    for (unsigned i=0;i<count;i++) {
        uint64_t start=ph[i].p_vaddr, end=start+ph[i].p_filesz;
        if (ph[i].p_type==PT_LOAD && address>=start &&
            (uint64_t)address+length<=end) {
            *offset=(uint64_t)ph[i].p_offset+(address-start);
            return 0;
        }
    }
    return -1;
}
static uint32_t relocation_width(uint32_t type) {
    switch (type) {
#ifdef R_ARM_NONE
    case R_ARM_NONE: return 0;
#endif
#ifdef R_ARM_ABS8
    case R_ARM_ABS8:
#endif
#ifdef R_ARM_REL8
    case R_ARM_REL8: return 1;
#endif
#ifdef R_ARM_ABS16
    case R_ARM_ABS16:
#endif
#ifdef R_ARM_REL16
    case R_ARM_REL16: return 2;
#endif
    default: return 4;
    }
}
static int target_is_mapped(const Elf32_Phdr *ph, unsigned count,
                            uint32_t address, uint32_t width) {
    if (width == 0) return 1;
    for (unsigned i = 0; i < count; ++i) {
        uint64_t start = ph[i].p_vaddr;
        uint64_t end = start + ph[i].p_memsz;
        if (ph[i].p_type == PT_LOAD && address >= start &&
            (uint64_t)address + width <= end) return 1;
    }
    return 0;
}
static int add_table(FILE *f,long file_size,const Elf32_Phdr *ph,unsigned phnum,
                     uint32_t address,uint32_t bytes,uint32_t entry_size,
                     TitanElfRelocationSummary *out,int is_plt) {
    uint64_t offset;
    if (!bytes) return 0;
    if (entry_size!=sizeof(Elf32_Rel) || bytes%entry_size ||
        vaddr_to_offset(ph,phnum,address,bytes,&offset) ||
        offset+(uint64_t)bytes>(uint64_t)file_size) return -1;
    uint32_t count=bytes/entry_size;
    for(uint32_t i=0;i<count;i++) {
        Elf32_Rel rel;
        if(read_at(f,offset+(uint64_t)i*entry_size,&rel,sizeof(rel),file_size))return -1;
        uint32_t type=ELF32_R_TYPE(rel.r_info);
        uint32_t width=relocation_width(type);
        uint32_t slot=0;
        if (!target_is_mapped(ph, phnum, rel.r_offset, width)) return -1;
        while(slot<out->type_count && out->types[slot]!=type)slot++;
        if(slot==TITAN_ELF_RELOC_MAX_TYPES)return -1;
        if(slot==out->type_count){out->types[slot]=type;out->type_count++;}
        if(out->occurrences[slot]==UINT32_MAX)return -1;
        out->occurrences[slot]++;
    }
    if(is_plt)out->plt_rel_count=count;else out->rel_count=count;
    return 0;
}
int titan_elf_inspect_relocations(const char *path,TitanElfRelocationSummary *out) {
    FILE *f=NULL; Elf32_Ehdr eh; Elf32_Phdr *ph=NULL; Elf32_Dyn *dyn=NULL;
    long file_size; uint64_t dyn_off=0,dyn_size=0; size_t dyn_count=0;
    DynamicInfo d={0}; int have_dynamic=0,terminated=0,result=-1;
    if(!path||!out)return -1;
    memset(out,0,sizeof(*out)); f=fopen(path,"rb"); if(!f)return -2;
    if(fseek(f,0,SEEK_END)||(file_size=ftell(f))<0)goto done;
    if(read_at(f,0,&eh,sizeof(eh),file_size)||
       memcmp(eh.e_ident,ELFMAG,SELFMAG)||eh.e_ident[EI_CLASS]!=ELFCLASS32||
       eh.e_ident[EI_DATA]!=ELFDATA2LSB||eh.e_machine!=EM_ARM||
       eh.e_type!=ET_DYN||eh.e_phentsize!=sizeof(Elf32_Phdr)||!eh.e_phnum||
       (uint64_t)eh.e_phoff+(uint64_t)eh.e_phnum*sizeof(Elf32_Phdr)>(uint64_t)file_size)goto done;
    ph=calloc(eh.e_phnum,sizeof(*ph)); if(!ph||read_at(f,eh.e_phoff,ph,sizeof(*ph)*eh.e_phnum,file_size))goto done;
    for(unsigned i=0;i<eh.e_phnum;i++)if(ph[i].p_type==PT_DYNAMIC){
        if(have_dynamic||!ph[i].p_filesz||ph[i].p_filesz%sizeof(Elf32_Dyn)||
           (uint64_t)ph[i].p_offset+ph[i].p_filesz>(uint64_t)file_size)goto done;
        have_dynamic=1;dyn_off=ph[i].p_offset;dyn_size=ph[i].p_filesz;
    }
    if(!have_dynamic||dyn_size/sizeof(Elf32_Dyn)>SIZE_MAX/sizeof(*dyn))goto done;
    dyn_count=(size_t)(dyn_size/sizeof(Elf32_Dyn));dyn=calloc(dyn_count,sizeof(*dyn));
    if(!dyn||read_at(f,dyn_off,dyn,(size_t)dyn_size,file_size))goto done;
    for(size_t i=0;i<dyn_count;i++){
        uint32_t *value=NULL; unsigned *present=NULL;
        switch(dyn[i].d_tag){
        case DT_NULL:terminated=1;break;
        case DT_REL:value=&d.rel;present=&d.have_rel;break;
        case DT_RELSZ:value=&d.relsz;present=&d.have_relsz;break;
        case DT_RELENT:value=&d.relent;present=&d.have_relent;break;
        case DT_JMPREL:value=&d.jmprel;present=&d.have_jmprel;break;
        case DT_PLTRELSZ:value=&d.pltrelsz;present=&d.have_pltrelsz;break;
        case DT_PLTREL:value=&d.pltrel;present=&d.have_pltrel;break;
#ifdef DT_RELCOUNT
        case DT_RELCOUNT:value=&d.relcount;present=&d.have_relcount;break;
#endif
        default:break;
        }
        if(terminated)break;
        if(value){if(*present)goto done;*value=dyn[i].d_un.d_val;*present=1;}
    }
    if(!terminated)goto done;
    if((d.have_rel||d.have_relsz||d.have_relent)&&
       !(d.have_rel&&d.have_relsz&&d.have_relent))goto done;
    if((d.have_jmprel||d.have_pltrelsz||d.have_pltrel)&&
       !(d.have_jmprel&&d.have_pltrelsz&&d.have_pltrel))goto done;
    if(d.have_pltrel&&d.pltrel!=DT_REL)goto done;
    if(d.have_relcount&&(!d.have_rel||d.relcount>d.relsz/sizeof(Elf32_Rel)))goto done;
    /* DT_REL and DT_JMPREL are separate relocation tables. Overlap would
     * apply the same records twice (or interpret one table as two formats). */
    if(d.have_rel&&d.have_jmprel&&d.relsz&&d.pltrelsz){
        uint64_t rel_end=(uint64_t)d.rel+d.relsz;
        uint64_t plt_end=(uint64_t)d.jmprel+d.pltrelsz;
        if((uint64_t)d.rel<plt_end&&(uint64_t)d.jmprel<rel_end)goto done;
    }
    if(d.have_rel&&add_table(f,file_size,ph,eh.e_phnum,d.rel,d.relsz,d.relent,out,0))goto done;
    if(d.have_jmprel&&add_table(f,file_size,ph,eh.e_phnum,d.jmprel,d.pltrelsz,sizeof(Elf32_Rel),out,1))goto done;
    result=0;
done:
    free(dyn);free(ph);fclose(f);
    if(result)memset(out,0,sizeof(*out));
    return result;
}
