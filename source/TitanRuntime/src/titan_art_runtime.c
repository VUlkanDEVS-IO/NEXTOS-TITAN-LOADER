#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include "titan_art_runtime.h"
#include <elf.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif
#ifndef O_NOFOLLOW
#define O_NOFOLLOW 0
#endif
static int path_for(char *out,size_t cap,const char *root,const char *rel){
 size_t a,b;if(!out||!root||!root[0]||!rel)return -1;a=strlen(root);b=strlen(rel);
 if (a + 1 + b + 1 > cap) return -1;
 memcpy(out, root, a);
 out[a] = '/';
 memcpy(out + a + 1, rel, b + 1);
 return 0;
}
static int valid_arm32_elf(const char *root,const char *rel,int shared){
 char path[1024];Elf32_Ehdr eh;Elf32_Phdr ph;struct stat st;int fd,load=0;uint64_t end;
 if(path_for(path,sizeof(path),root,rel))return 0;
 fd=open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW);if(fd<0)return 0;
 if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_size<(off_t)sizeof(eh)||read(fd,&eh,sizeof(eh))!=(ssize_t)sizeof(eh)){close(fd);return 0;}
 if(memcmp(eh.e_ident,ELFMAG,SELFMAG)||eh.e_ident[EI_CLASS]!=ELFCLASS32||eh.e_ident[EI_DATA]!=ELFDATA2LSB||eh.e_ident[EI_VERSION]!=EV_CURRENT||eh.e_version!=EV_CURRENT||eh.e_machine!=EM_ARM||(shared?eh.e_type!=ET_DYN:(eh.e_type!=ET_DYN&&eh.e_type!=ET_EXEC))||(eh.e_flags&EF_ARM_EABIMASK)!=EF_ARM_EABI_VER5||eh.e_phentsize!=sizeof(Elf32_Phdr)||!eh.e_phnum){close(fd);return 0;}
 end=(uint64_t)eh.e_phoff+(uint64_t)eh.e_phnum*sizeof(Elf32_Phdr);if(end>(uint64_t)st.st_size){close(fd);return 0;}
 for(uint32_t i=0;i<eh.e_phnum;i++){off_t off=(off_t)eh.e_phoff+(off_t)i*sizeof(Elf32_Phdr);if(pread(fd,&ph,sizeof(ph),off)!=(ssize_t)sizeof(ph)){close(fd);return 0;}if(ph.p_type==PT_LOAD&&ph.p_memsz)load=1;}
 close(fd);return load;
}
static int valid_zip(const char *root,const char *rel){
 char path[1024];unsigned char sig[4];struct stat st;int fd,ok;
 if (path_for(path, sizeof(path), root, rel)) return 0;
 fd = open(path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
 if (fd < 0) return 0;
 ok=!fstat(fd,&st)&&S_ISREG(st.st_mode)&&st.st_size>=4&&read(fd,sig,4)==4&&sig[0]=='P'&&sig[1]=='K'&&sig[2]==3&&sig[3]==4;
 close(fd);return ok;
}
TitanArtProbeResult titan_art_runtime_probe(const char *root){
 TitanArtProbeResult r={TITAN_ART_PROBE_ROOT_MISSING,0,0};struct stat st;
 if (!root || !root[0] || stat(root, &st) || !S_ISDIR(st.st_mode)) return r;
 r.status = TITAN_ART_PROBE_INCOMPLETE;
#define CHECK_ELF(bit,rel,shared) do{char p[1024];if(path_for(p,sizeof(p),root,rel)||access(p,F_OK))r.missing_components|=(bit);else if(!valid_arm32_elf(root,rel,shared))r.invalid_components|=(bit);}while(0)
#define CHECK_ZIP(bit,rel) do{char p[1024];if(path_for(p,sizeof(p),root,rel)||access(p,F_OK))r.missing_components|=(bit);else if(!valid_zip(root,rel))r.invalid_components|=(bit);}while(0)
 CHECK_ELF(TITAN_ART_NEED_APP_PROCESS32,"system/bin/app_process32",0);
 CHECK_ELF(TITAN_ART_NEED_LINKER,"system/bin/linker",0);
 CHECK_ELF(TITAN_ART_NEED_LIBART,"system/lib/libart.so",1);
 CHECK_ELF(TITAN_ART_NEED_LIBC,"system/lib/libc.so",1);
 CHECK_ELF(TITAN_ART_NEED_LIBM,"system/lib/libm.so",1);
 CHECK_ELF(TITAN_ART_NEED_LIBDL,"system/lib/libdl.so",1);
 CHECK_ELF(TITAN_ART_NEED_LIBLOG,"system/lib/liblog.so",1);
 CHECK_ELF(TITAN_ART_NEED_LIBANDROID,"system/lib/libandroid.so",1);
 CHECK_ELF(TITAN_ART_NEED_ANDROID_RUNTIME,"system/lib/libandroid_runtime.so",1);
 CHECK_ZIP(TITAN_ART_NEED_CORE_OJ,"system/framework/core-oj.jar");
 CHECK_ZIP(TITAN_ART_NEED_FRAMEWORK,"system/framework/framework.jar");
#undef CHECK_ELF
#undef CHECK_ZIP
 if(!r.missing_components&&!r.invalid_components)r.status=TITAN_ART_PROBE_READY_FOR_BOOTSTRAP;
 return r;
}
