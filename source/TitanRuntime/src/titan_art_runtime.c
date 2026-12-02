#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include "titan_art_runtime.h"
#include <elf.h>
#include <errno.h>
#include <stdio.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif
#ifndef O_NOFOLLOW
#error "ART image preflight requires O_NOFOLLOW"
#endif
#ifndef EF_ARM_ABI_FLOAT_HARD
#define EF_ARM_ABI_FLOAT_HARD 0x400
#endif
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

static int path_for(char *out, size_t cap, const char *root,
                    const char *relative) {
    int n;
    if (!out || !cap || !root || !root[0] || !relative || relative[0] == '/')
        return -1;
    n = snprintf(out, cap, "%s/%s", root, relative);
    return n < 0 || (size_t)n >= cap ? -1 : 0;
}

static uint16_t read_le16(const unsigned char *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t read_le32(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int pread_exact(int fd, void *buffer, size_t length, off_t offset) {
    unsigned char *p = (unsigned char *)buffer;
    size_t done = 0;
    while (done < length) {
        ssize_t n = pread(fd, p + done, length - done,
                          offset + (off_t)done);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return -1;
        done += (size_t)n;
    }
    return 0;
}

/* A runtime ELF must have bounded PT_LOAD and PT_DYNAMIC segments. Merely
 * finding an ELF magic or one PT_LOAD is not sufficient to call it loadable. */
static int valid_arm32_elf(const char *root, const char *relative, int shared) {
    char path[PATH_MAX];
    Elf32_Ehdr eh;
    Elf32_Phdr ph;
    struct stat st;
    uint64_t ph_end;
    int fd, load_seen = 0, dynamic_seen = 0;
    if (path_for(path, sizeof(path), root, relative) != 0) return 0;
    fd = open(path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) return 0;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) ||
        st.st_size < (off_t)sizeof(eh) ||
        pread_exact(fd, &eh, sizeof(eh), 0) != 0) {
        close(fd);
        return 0;
    }
    if (memcmp(eh.e_ident, ELFMAG, SELFMAG) != 0 ||
        eh.e_ident[EI_CLASS] != ELFCLASS32 ||
        eh.e_ident[EI_DATA] != ELFDATA2LSB ||
        eh.e_ident[EI_VERSION] != EV_CURRENT ||
        eh.e_version != EV_CURRENT || eh.e_machine != EM_ARM ||
        (shared ? eh.e_type != ET_DYN :
         (eh.e_type != ET_DYN && eh.e_type != ET_EXEC)) ||
        (eh.e_flags & EF_ARM_EABIMASK) != EF_ARM_EABI_VER5 ||
        (eh.e_flags & EF_ARM_ABI_FLOAT_HARD) != 0u ||
        eh.e_ehsize != sizeof(Elf32_Ehdr) ||
        eh.e_phentsize != sizeof(Elf32_Phdr) ||
        eh.e_phnum == 0u || eh.e_phnum > 256u) {
        close(fd);
        return 0;
    }
    ph_end = (uint64_t)eh.e_phoff +
             (uint64_t)eh.e_phnum * sizeof(Elf32_Phdr);
    if (ph_end > (uint64_t)st.st_size) {
        close(fd);
        return 0;
    }
    for (uint32_t i = 0; i < eh.e_phnum; ++i) {
        uint64_t file_end;
        off_t offset = (off_t)eh.e_phoff +
                       (off_t)i * (off_t)sizeof(Elf32_Phdr);
        if (pread_exact(fd, &ph, sizeof(ph), offset) != 0) {
            close(fd);
            return 0;
        }
        file_end = (uint64_t)ph.p_offset + (uint64_t)ph.p_filesz;
        if (ph.p_type == PT_LOAD) {
            if (ph.p_memsz == 0u || ph.p_filesz > ph.p_memsz ||
                file_end > (uint64_t)st.st_size) {
                close(fd);
                return 0;
            }
            load_seen = 1;
        } else if (ph.p_type == PT_DYNAMIC) {
            if (ph.p_filesz < sizeof(Elf32_Dyn) ||
                ph.p_memsz < sizeof(Elf32_Dyn) ||
                file_end > (uint64_t)st.st_size) {
                close(fd);
                return 0;
            }
            dynamic_seen = 1;
        }
    }
    close(fd);
    return load_seen && dynamic_seen;
}

/* Validate a real ZIP/JAR end-of-central-directory and its first central
 * directory/local header. Four bytes of "PK\003\004" are not a JAR. */
static int valid_zip(const char *root, const char *relative) {
    char path[PATH_MAX];
    struct stat st;
    unsigned char *tail = NULL;
    unsigned char central[46], local[30];
    size_t tail_size, i;
    off_t tail_offset, eocd_offset = -1;
    uint32_t cd_size = 0, cd_offset = 0, local_offset = 0;
    uint16_t entries = 0;
    int fd, valid = 0;
    if (path_for(path, sizeof(path), root, relative) != 0) return 0;
    fd = open(path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) return 0;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 22) {
        close(fd);
        return 0;
    }
    tail_size = (size_t)(st.st_size < 65557 ? st.st_size : 65557);
    tail_offset = st.st_size - (off_t)tail_size;
    tail = (unsigned char *)malloc(tail_size);
    if (!tail || pread_exact(fd, tail, tail_size, tail_offset) != 0)
        goto done;
    for (i = tail_size - 22u + 1u; i-- > 0u;) {
        const unsigned char *e = tail + i;
        uint16_t comment_size;
        if (read_le32(e) != 0x06054b50u) continue;
        comment_size = read_le16(e + 20);
        if (i + 22u + comment_size != tail_size) continue;
        if (read_le16(e + 4) != 0u || read_le16(e + 6) != 0u ||
            read_le16(e + 8) != read_le16(e + 10)) continue;
        entries = read_le16(e + 10);
        cd_size = read_le32(e + 12);
        cd_offset = read_le32(e + 16);
        if (entries == 0u || entries == 0xffffu ||
            cd_size == 0xffffffffu || cd_offset == 0xffffffffu)
            continue; /* Empty jars and ZIP64 are intentionally not accepted. */
        eocd_offset = tail_offset + (off_t)i;
        if ((uint64_t)cd_offset + cd_size > (uint64_t)eocd_offset)
            continue;
        break;
    }
    if (eocd_offset < 0 || cd_size < sizeof(central) ||
        pread_exact(fd, central, sizeof(central), (off_t)cd_offset) != 0 ||
        read_le32(central) != 0x02014b50u)
        goto done;
    local_offset = read_le32(central + 42);
    if ((uint64_t)local_offset + sizeof(local) > cd_offset ||
        pread_exact(fd, local, sizeof(local), (off_t)local_offset) != 0 ||
        read_le32(local) != 0x04034b50u)
        goto done;
    valid = 1;
done:
    free(tail);
    close(fd);
    return valid;
}

static int valid_magic_file(const char *root, const char *relative,
                            const char magic[4]) {
    char path[PATH_MAX];
    struct stat st;
    unsigned char header[4];
    int fd, ok;
    if (path_for(path, sizeof(path), root, relative) != 0) return 0;
    fd = open(path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) return 0;
    ok = fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_size >= 8 &&
         pread_exact(fd, header, sizeof(header), 0) == 0 &&
         memcmp(header, magic, 4) == 0;
    close(fd);
    return ok;
}

static void check_elf(TitanArtProbeResult *r, const char *root, uint32_t bit,
                      const char *relative, int shared) {
    char path[PATH_MAX];
    struct stat st;
    if (path_for(path, sizeof(path), root, relative) != 0 ||
        lstat(path, &st) != 0) {
        r->missing_components |= bit;
    } else if (!valid_arm32_elf(root, relative, shared)) {
        r->invalid_components |= bit;
    }
}

static void check_zip(TitanArtProbeResult *r, const char *root, uint32_t bit,
                      const char *relative) {
    char path[PATH_MAX];
    struct stat st;
    if (path_for(path, sizeof(path), root, relative) != 0 ||
        lstat(path, &st) != 0) {
        r->missing_components |= bit;
    } else if (!valid_zip(root, relative)) {
        r->invalid_components |= bit;
    }
}

static void check_elf_any(TitanArtProbeResult *r, const char *root,
                          uint32_t bit, const char *const *paths,
                          size_t count, int shared) {
    size_t i;
    int found = 0;
    for (i = 0; i < count; ++i) {
        char path[PATH_MAX];
        struct stat st;
        if (path_for(path, sizeof(path), root, paths[i]) != 0) continue;
        if (lstat(path, &st) == 0) {
            found = 1;
            if (valid_arm32_elf(root, paths[i], shared)) return;
        }
    }
    if (found) r->invalid_components |= bit;
    else r->missing_components |= bit;
}

static void check_zip_any(TitanArtProbeResult *r, const char *root,
                            uint32_t bit, const char *const *paths,
                            size_t count) {
    size_t i;
    int found = 0;
    for (i = 0; i < count; ++i) {
        char path[PATH_MAX];
        struct stat st;
        if (path_for(path, sizeof(path), root, paths[i]) != 0) continue;
        if (lstat(path, &st) == 0) {
            found = 1;
            if (valid_zip(root, paths[i])) return;
        }
    }
    if (found) r->invalid_components |= bit;
    else r->missing_components |= bit;
}

static void check_magic_any(TitanArtProbeResult *r, const char *root,
                            uint32_t bit, const char *const *paths,
                            size_t count, const char magic[4]) {
    size_t i;
    int found = 0;
    for (i = 0; i < count; ++i) {
        char path[PATH_MAX];
        struct stat st;
        if (path_for(path, sizeof(path), root, paths[i]) != 0) continue;
        if (lstat(path, &st) == 0) {
            found = 1;
            if (valid_magic_file(root, paths[i], magic)) return;
        }
    }
    if (found) r->invalid_components |= bit;
    else r->missing_components |= bit;
}

TitanArtProbeResult titan_art_runtime_probe(const char *root) {
    static const char *const runtime_bin_prefixes[] = {
        "system/bin/", "system/apex/com.android.runtime/bin/",
        "apex/com.android.runtime/bin/", "system/apex/com.android.art/bin/",
        "apex/com.android.art/bin/"
    };
    static const char *const art_lib_prefixes[] = {
        "system/lib/", "system/apex/com.android.runtime/lib/",
        "apex/com.android.runtime/lib/", "system/apex/com.android.art/lib/",
        "apex/com.android.art/lib/"
    };
    static const char *const bionic_lib_prefixes[] = {
        "system/lib/", "system/lib/bootstrap/",
        "system/apex/com.android.runtime/lib/bionic/",
        "apex/com.android.runtime/lib/bionic/",
        "system/apex/com.android.runtime/lib/",
        "apex/com.android.runtime/lib/"
    };
    static const char *const dex2oat_paths[] = {
        "system/bin/dex2oat", "system/bin/dex2oat32",
        "system/apex/com.android.runtime/bin/dex2oat",
        "apex/com.android.runtime/bin/dex2oat",
        "system/apex/com.android.art/bin/dex2oat",
        "apex/com.android.art/bin/dex2oat"
    };
    static const char *const dalvikvm_paths[] = {
        "system/bin/dalvikvm", "system/bin/dalvikvm32",
        "system/apex/com.android.runtime/bin/dalvikvm",
        "apex/com.android.runtime/bin/dalvikvm",
        "system/apex/com.android.art/bin/dalvikvm",
        "apex/com.android.art/bin/dalvikvm"
    };
    static const char *const dexoptanalyzer_paths[] = {
        "system/bin/dexoptanalyzer",
        "system/apex/com.android.runtime/bin/dexoptanalyzer",
        "apex/com.android.runtime/bin/dexoptanalyzer",
        "system/apex/com.android.art/bin/dexoptanalyzer",
        "apex/com.android.art/bin/dexoptanalyzer"
    };
    static const char *const profman_paths[] = {
        "system/bin/profman",
        "system/apex/com.android.runtime/bin/profman",
        "apex/com.android.runtime/bin/profman",
        "system/apex/com.android.art/bin/profman",
        "apex/com.android.art/bin/profman"
    };
    static const char *const core_oj_paths[] = {
        "system/framework/core-oj.jar",
        "system/apex/com.android.runtime/javalib/core-oj.jar",
        "apex/com.android.runtime/javalib/core-oj.jar",
        "system/apex/com.android.art/javalib/core-oj.jar",
        "apex/com.android.art/javalib/core-oj.jar"
    };
    static const char *const core_libart_paths[] = {
        "system/framework/core-libart.jar",
        "system/apex/com.android.runtime/javalib/core-libart.jar",
        "apex/com.android.runtime/javalib/core-libart.jar",
        "system/apex/com.android.art/javalib/core-libart.jar",
        "apex/com.android.art/javalib/core-libart.jar"
    };
    static const char *const boot_art_paths[] = {
        "system/framework/arm/boot.art", "system/framework/boot.art",
        "system/apex/com.android.runtime/javalib/arm/boot.art",
        "apex/com.android.runtime/javalib/arm/boot.art",
        "system/apex/com.android.art/javalib/arm/boot.art",
        "apex/com.android.art/javalib/arm/boot.art"
    };
    static const char *const boot_oat_paths[] = {
        "system/framework/arm/boot.oat", "system/framework/boot.oat",
        "system/apex/com.android.runtime/javalib/arm/boot.oat",
        "apex/com.android.runtime/javalib/arm/boot.oat",
        "system/apex/com.android.art/javalib/arm/boot.oat",
        "apex/com.android.art/javalib/arm/boot.oat"
    };
    static const char *const boot_vdex_paths[] = {
        "system/framework/arm/boot.vdex", "system/framework/boot.vdex",
        "system/apex/com.android.runtime/javalib/arm/boot.vdex",
        "apex/com.android.runtime/javalib/arm/boot.vdex",
        "system/apex/com.android.art/javalib/arm/boot.vdex",
        "apex/com.android.art/javalib/arm/boot.vdex"
    };
    static const char *const libart_names[] = {"libart.so"};
    static const char *const libart_compiler_names[] = {"libart-compiler.so"};
    static const char *const libnativehelper_names[] = {"libnativehelper.so"};
    static const char *const libopenjdkjvm_names[] = {"libopenjdkjvm.so"};
    static const char *const libopenjdkjvmti_names[] = {"libopenjdkjvmti.so"};
    static const char *const libadbconnection_names[] = {"libadbconnection.so"};
    static const char *const libc_names[] = {"libc.so"};
    static const char *const libm_names[] = {"libm.so"};
    static const char *const libdl_names[] = {"libdl.so"};
    static const char *const liblog_names[] = {"liblog.so"};
    const char art_magic[4] = {'a','r','t','\n'};
    const char oat_magic[4] = {'o','a','t','\n'};
    const char vdex_magic[4] = {'v','d','e','x'};
    TitanArtProbeResult r = {TITAN_ART_PROBE_ROOT_MISSING, 0u, 0u};
    struct stat st;
    if (!root || !root[0] || stat(root, &st) != 0 || !S_ISDIR(st.st_mode))
        return r;
    r.status = TITAN_ART_PROBE_INCOMPLETE;
    check_elf(&r,root,TITAN_ART_NEED_APP_PROCESS32,"system/bin/app_process32",0);
    check_elf(&r,root,TITAN_ART_NEED_LINKER,"system/bin/linker",0);
    check_elf_any(&r,root,TITAN_ART_NEED_LIBART,libart_names,
                  sizeof(libart_names)/sizeof(libart_names[0]),1);
    check_elf_any(&r,root,TITAN_ART_NEED_LIBART_COMPILER,libart_compiler_names,
                  sizeof(libart_compiler_names)/sizeof(libart_compiler_names[0]),1);
    check_elf_any(&r,root,TITAN_ART_NEED_LIBNATIVEHELPER,libnativehelper_names,
                  sizeof(libnativehelper_names)/sizeof(libnativehelper_names[0]),1);
    check_elf_any(&r,root,TITAN_ART_NEED_LIBOPENJDKJVM,libopenjdkjvm_names,
                  sizeof(libopenjdkjvm_names)/sizeof(libopenjdkjvm_names[0]),1);
    check_elf_any(&r,root,TITAN_ART_NEED_LIBOPENJDKJVMTI,libopenjdkjvmti_names,
                  sizeof(libopenjdkjvmti_names)/sizeof(libopenjdkjvmti_names[0]),1);
    check_elf_any(&r,root,TITAN_ART_NEED_LIBADBCONNECTION,libadbconnection_names,
                  sizeof(libadbconnection_names)/sizeof(libadbconnection_names[0]),1);
    check_elf_any(&r,root,TITAN_ART_NEED_LIBC,libc_names,
                  sizeof(libc_names)/sizeof(libc_names[0]),1);
    check_elf_any(&r,root,TITAN_ART_NEED_LIBM,libm_names,
                  sizeof(libm_names)/sizeof(libm_names[0]),1);
    check_elf_any(&r,root,TITAN_ART_NEED_LIBDL,libdl_names,
                  sizeof(libdl_names)/sizeof(libdl_names[0]),1);
    check_elf_any(&r,root,TITAN_ART_NEED_LIBLOG,liblog_names,
                  sizeof(liblog_names)/sizeof(liblog_names[0]),1);
    check_elf(&r,root,TITAN_ART_NEED_LIBANDROID,"system/lib/libandroid.so",1);
    check_elf(&r,root,TITAN_ART_NEED_ANDROID_RUNTIME,"system/lib/libandroid_runtime.so",1);
    check_elf_any(&r,root,TITAN_ART_NEED_DEX2OAT,dex2oat_paths,
                  sizeof(dex2oat_paths)/sizeof(dex2oat_paths[0]),0);
    check_elf_any(&r,root,TITAN_ART_NEED_DALVIKVM,dalvikvm_paths,
                  sizeof(dalvikvm_paths)/sizeof(dalvikvm_paths[0]),0);
    check_elf_any(&r,root,TITAN_ART_NEED_DEXOPTANALYZER,dexoptanalyzer_paths,
                  sizeof(dexoptanalyzer_paths)/sizeof(dexoptanalyzer_paths[0]),0);
    check_elf_any(&r,root,TITAN_ART_NEED_PROFMAN,profman_paths,
                  sizeof(profman_paths)/sizeof(profman_paths[0]),0);
    check_zip_any(&r,root,TITAN_ART_NEED_CORE_OJ,core_oj_paths,
                  sizeof(core_oj_paths)/sizeof(core_oj_paths[0]));
    check_zip_any(&r,root,TITAN_ART_NEED_CORE_LIBART,core_libart_paths,
                  sizeof(core_libart_paths)/sizeof(core_libart_paths[0]));
    check_zip(&r,root,TITAN_ART_NEED_FRAMEWORK,"system/framework/framework.jar");
    check_zip(&r,root,TITAN_ART_NEED_SERVICES,"system/framework/services.jar");
    check_magic_any(&r,root,TITAN_ART_NEED_BOOT_ART,boot_art_paths,
                    sizeof(boot_art_paths)/sizeof(boot_art_paths[0]),art_magic);
    check_magic_any(&r,root,TITAN_ART_NEED_BOOT_OAT,boot_oat_paths,
                    sizeof(boot_oat_paths)/sizeof(boot_oat_paths[0]),oat_magic);
    check_magic_any(&r,root,TITAN_ART_NEED_BOOT_VDEX,boot_vdex_paths,
                    sizeof(boot_vdex_paths)/sizeof(boot_vdex_paths[0]),vdex_magic);
    if (!r.missing_components && !r.invalid_components)
        r.status = TITAN_ART_PROBE_IMAGE_COMPLETE;
    return r;
}
