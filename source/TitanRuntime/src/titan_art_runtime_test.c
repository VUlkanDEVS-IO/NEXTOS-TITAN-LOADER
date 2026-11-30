#define _GNU_SOURCE
#include "titan_art_runtime.h"
#include <elf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
static int dir(const char*r,const char*p){char b[1024];if(snprintf(b,sizeof(b),"%s/%s",r,p)>=(int)sizeof(b))return -1;return mkdir(b,0700);}
static int elf_file(const char*r,const char*p,int type){char b[1024];FILE*f;Elf32_Ehdr e;Elf32_Phdr h;if(snprintf(b,sizeof(b),"%s/%s",r,p)>=(int)sizeof(b))return -1;memset(&e,0,sizeof(e));memcpy(e.e_ident,ELFMAG,SELFMAG);e.e_ident[EI_CLASS]=ELFCLASS32;e.e_ident[EI_DATA]=ELFDATA2LSB;e.e_ident[EI_VERSION]=EV_CURRENT;e.e_type=type;e.e_machine=EM_ARM;e.e_version=EV_CURRENT;e.e_ehsize=sizeof(e);e.e_phoff=sizeof(e);e.e_phentsize=sizeof(h);e.e_phnum=1;e.e_flags=EF_ARM_EABI_VER5;memset(&h,0,sizeof(h));h.p_type=PT_LOAD;h.p_memsz=0x1000;h.p_flags=PF_R|PF_X;f=fopen(b,"wb");if(!f)return -1;if(fwrite(&e,sizeof(e),1,f)!=1||fwrite(&h,sizeof(h),1,f)!=1){fclose(f);return -1;}return fclose(f);}
static int zip_file(const char*r,const char*p){char b[1024];const unsigned char h[4]={'P','K',3,4};FILE*f;if(snprintf(b,sizeof(b),"%s/%s",r,p)>=(int)sizeof(b))return -1;f=fopen(b,"wb");if(!f)return -1;if(fwrite(h,1,4,f)!=4){fclose(f);return -1;}return fclose(f);}
int main(void){char root[]="/tmp/titan-art-probe-XXXXXX";TitanArtProbeResult r;if(!mkdtemp(root))return 1;r=titan_art_runtime_probe(root);if(r.status!=TITAN_ART_PROBE_INCOMPLETE||!(r.missing_components&TITAN_ART_NEED_LIBART)||!(r.missing_components&TITAN_ART_NEED_LIBM))return 2;
 if(dir(root,"system")||dir(root,"system/bin")||dir(root,"system/lib")||dir(root,"system/framework"))return 3;
 if(elf_file(root,"system/bin/app_process32",ET_DYN)||elf_file(root,"system/bin/linker",ET_DYN)||elf_file(root,"system/lib/libart.so",ET_DYN)||elf_file(root,"system/lib/libc.so",ET_DYN)||elf_file(root,"system/lib/libm.so",ET_DYN)||elf_file(root,"system/lib/libdl.so",ET_DYN)||elf_file(root,"system/lib/liblog.so",ET_DYN)||elf_file(root,"system/lib/libandroid.so",ET_DYN)||elf_file(root,"system/lib/libandroid_runtime.so",ET_DYN)||zip_file(root,"system/framework/core-oj.jar")||zip_file(root,"system/framework/framework.jar"))return 4;
 r=titan_art_runtime_probe(root);if(r.status!=TITAN_ART_PROBE_READY_FOR_BOOTSTRAP||r.missing_components||r.invalid_components)return 5;
 if (elf_file(root, "system/lib/libart.so", ET_EXEC)) return 6;
 r = titan_art_runtime_probe(root);
 if (r.status != TITAN_ART_PROBE_INCOMPLETE || !(r.invalid_components & TITAN_ART_NEED_LIBART)) return 7;
 if (elf_file(root, "system/lib/libm.so", ET_EXEC)) return 8;
 r = titan_art_runtime_probe(root);
 if (r.status != TITAN_ART_PROBE_INCOMPLETE || !(r.invalid_components & TITAN_ART_NEED_LIBM)) return 9;
 puts("Titan Android ARM32 ART image validation test: PASS");return 0;}
