#define _GNU_SOURCE
#include "titan_art_runtime.h"
#include <elf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int dir(const char *root,const char *relative) {
    char path[1024];
    if(snprintf(path,sizeof(path),"%s/%s",root,relative)>=(int)sizeof(path))return -1;
    return mkdir(path,0700);
}
static int elf_file(const char *root,const char *relative,int type) {
    char path[1024]; FILE *fp; Elf32_Ehdr eh; Elf32_Phdr ph[2]; Elf32_Dyn dyn;
    if(snprintf(path,sizeof(path),"%s/%s",root,relative)>=(int)sizeof(path))return -1;
    memset(&eh,0,sizeof(eh)); memcpy(eh.e_ident,ELFMAG,SELFMAG);
    eh.e_ident[EI_CLASS]=ELFCLASS32; eh.e_ident[EI_DATA]=ELFDATA2LSB;
    eh.e_ident[EI_VERSION]=EV_CURRENT; eh.e_type=(uint16_t)type;
    eh.e_machine=EM_ARM; eh.e_version=EV_CURRENT; eh.e_ehsize=sizeof(eh);
    eh.e_phoff=sizeof(eh); eh.e_phentsize=sizeof(Elf32_Phdr); eh.e_phnum=2;
    eh.e_flags=EF_ARM_EABI_VER5;
    memset(ph,0,sizeof(ph));
    ph[0].p_type=PT_LOAD; ph[0].p_offset=0; ph[0].p_vaddr=0;
    ph[0].p_filesz=sizeof(eh)+sizeof(ph)+sizeof(dyn);
    ph[0].p_memsz=0x1000; ph[0].p_flags=PF_R|PF_X; ph[0].p_align=4096;
    ph[1].p_type=PT_DYNAMIC; ph[1].p_offset=sizeof(eh)+sizeof(ph);
    ph[1].p_vaddr=0x100; ph[1].p_filesz=sizeof(dyn);
    ph[1].p_memsz=sizeof(dyn); ph[1].p_flags=PF_R|PF_W; ph[1].p_align=4;
    memset(&dyn,0,sizeof(dyn)); dyn.d_tag=DT_NULL;
    fp=fopen(path,"wb"); if(!fp)return -1;
    if(fwrite(&eh,sizeof(eh),1,fp)!=1||fwrite(ph,sizeof(ph),1,fp)!=1||
       fwrite(&dyn,sizeof(dyn),1,fp)!=1){fclose(fp);return -1;}
    return fclose(fp);
}
static void put16(unsigned char *p,unsigned v){p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);}
static void put32(unsigned char *p,unsigned v){p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);p[2]=(unsigned char)(v>>16);p[3]=(unsigned char)(v>>24);}
static int zip_file(const char *root,const char *relative) {
    char path[1024]; unsigned char bytes[114]; FILE *fp;
    if(snprintf(path,sizeof(path),"%s/%s",root,relative)>=(int)sizeof(path))return -1;
    memset(bytes,0,sizeof(bytes));
    /* One empty file named "core.txt": local header (38), central
     * directory (54), EOCD (22). */
    put32(bytes,0x04034b50u); put16(bytes+4,20u); put16(bytes+26,8u);
    memcpy(bytes+30,"core.txt",8u);
    put32(bytes+38,0x02014b50u); put16(bytes+42,20u); put16(bytes+44,20u);
    put16(bytes+66,8u); put32(bytes+80,0u); memcpy(bytes+84,"core.txt",8u);
    put32(bytes+92,0x06054b50u); put16(bytes+100,1u); put16(bytes+102,1u);
    put32(bytes+104,54u); put32(bytes+108,38u); put16(bytes+112,0u);
    fp=fopen(path,"wb"); if(!fp)return -1;
    if(fwrite(bytes,1,sizeof(bytes),fp)!=sizeof(bytes)){fclose(fp);return -1;}
    return fclose(fp);
}
static int magic_file(const char *root,const char *relative,const char magic[4]) {
    char path[1024]; FILE *fp; unsigned char bytes[8]={0};
    if(snprintf(path,sizeof(path),"%s/%s",root,relative)>=(int)sizeof(path))return -1;
    memcpy(bytes,magic,4); bytes[4]='0'; bytes[5]='0'; bytes[6]='1';
    fp=fopen(path,"wb"); if(!fp)return -1;
    if(fwrite(bytes,1,sizeof(bytes),fp)!=sizeof(bytes)){fclose(fp);return -1;}
    return fclose(fp);
}
int main(void) {
    char root[]="/tmp/titan-art-probe-XXXXXX";
    TitanArtProbeResult r;
    const char art_magic[4]={'a','r','t','\n'};
    const char oat_magic[4]={'o','a','t','\n'};
    const char vdex_magic[4]={'v','d','e','x'};
    if(!mkdtemp(root))return 1;
    r=titan_art_runtime_probe(root);
    if(r.status!=TITAN_ART_PROBE_INCOMPLETE||
       !(r.missing_components&TITAN_ART_NEED_LIBART)||
       !(r.missing_components&TITAN_ART_NEED_DEX2OAT)||
       !(r.missing_components&TITAN_ART_NEED_BOOT_ART))return 2;
    if(dir(root,"system")||dir(root,"system/bin")||dir(root,"system/lib")||
       dir(root,"system/framework")||dir(root,"system/framework/arm")||
       dir(root,"apex")||dir(root,"apex/com.android.runtime")||
       dir(root,"apex/com.android.runtime/bin")||
       dir(root,"apex/com.android.runtime/lib")||
       dir(root,"apex/com.android.runtime/javalib")||
       dir(root,"apex/com.android.runtime/javalib/arm"))return 3;
#define ELF(rel,type) if(elf_file(root,(rel),(type))!=0)return 4
#define ZIP(rel) if(zip_file(root,(rel))!=0)return 5
#define MAG(rel,magic) if(magic_file(root,(rel),(magic))!=0)return 6
    ELF("system/bin/app_process32",ET_DYN);
    ELF("system/bin/linker",ET_DYN);
    ELF("apex/com.android.runtime/bin/dex2oat",ET_DYN);
    ELF("apex/com.android.runtime/bin/dalvikvm",ET_DYN);
    ELF("apex/com.android.runtime/bin/dexoptanalyzer",ET_DYN);
    ELF("apex/com.android.runtime/bin/profman",ET_DYN);
    ELF("apex/com.android.runtime/lib/libart.so",ET_DYN);
    ELF("apex/com.android.runtime/lib/libart-compiler.so",ET_DYN);
    ELF("apex/com.android.runtime/lib/libnativehelper.so",ET_DYN);
    ELF("apex/com.android.runtime/lib/libopenjdkjvm.so",ET_DYN);
    ELF("apex/com.android.runtime/lib/libopenjdkjvmti.so",ET_DYN);
    ELF("apex/com.android.runtime/lib/libadbconnection.so",ET_DYN);
    ELF("system/lib/libc.so",ET_DYN);
    ELF("system/lib/libm.so",ET_DYN);
    ELF("system/lib/libdl.so",ET_DYN);
    ELF("system/lib/liblog.so",ET_DYN);
    ELF("system/lib/libandroid.so",ET_DYN);
    ELF("system/lib/libandroid_runtime.so",ET_DYN);
    ZIP("apex/com.android.runtime/javalib/core-oj.jar");
    ZIP("apex/com.android.runtime/javalib/core-libart.jar");
    ZIP("system/framework/framework.jar");
    ZIP("system/framework/services.jar");
    MAG("apex/com.android.runtime/javalib/arm/boot.art",art_magic);
    MAG("apex/com.android.runtime/javalib/arm/boot.oat",oat_magic);
    MAG("apex/com.android.runtime/javalib/arm/boot.vdex",vdex_magic);
#undef ELF
#undef ZIP
#undef MAG
    r=titan_art_runtime_probe(root);
    if(r.status!=TITAN_ART_PROBE_IMAGE_COMPLETE||r.missing_components||r.invalid_components)return 7;
    if(elf_file(root,"apex/com.android.runtime/lib/libart.so",ET_EXEC)!=0)return 8;
    r=titan_art_runtime_probe(root);
    if(r.status!=TITAN_ART_PROBE_INCOMPLETE||
       !(r.invalid_components&TITAN_ART_NEED_LIBART))return 9;
    if(zip_file(root,"apex/com.android.runtime/javalib/core-libart.jar")!=0)return 10;
    {
        char path[1024]; FILE *fp;
        snprintf(path,sizeof(path),"%s/apex/com.android.runtime/javalib/core-libart.jar",root);
        fp=fopen(path,"wb"); if(!fp)return 11;
        fputs("PK\003\004",fp); fclose(fp);
    }
    r=titan_art_runtime_probe(root);
    if(r.status!=TITAN_ART_PROBE_INCOMPLETE||
       !(r.invalid_components&TITAN_ART_NEED_CORE_LIBART))return 12;
    if(magic_file(root,"apex/com.android.runtime/javalib/arm/boot.art","bad!")!=0)return 13;
    r=titan_art_runtime_probe(root);
    if(r.status!=TITAN_ART_PROBE_INCOMPLETE||
       !(r.invalid_components&TITAN_ART_NEED_BOOT_ART))return 14;
    puts("Titan Android ARM32 ART image-structure preflight tests: PASS");
    return 0;
}
