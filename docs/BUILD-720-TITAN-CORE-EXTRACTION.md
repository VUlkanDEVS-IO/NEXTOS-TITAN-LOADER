# Build 720 — selective Android 11 Titan component extraction

The workflow downloads a pinned R36S Android 11 image to a temporary GitHub Actions runner, verifies its SHA-256, mounts only the EROFS system and ext4 vendor partitions read-only, and extracts a component candidate.

The candidate keeps the ARM32 system libraries, linker/app_process tools, Android framework boot JARs, runtime/ART/i18n/conscrypt/tzdata APEX payloads, linker namespace configuration, framework permissions, certificate and locale data. It filters 64-bit and x86 APEX subdirectories.

It excludes the kernel, bootloader, complete disk image, boot partition, SystemUI, Settings, Android home, installed apps, userdata and proprietary vendor binaries. Mali/EGL/GLES/audio candidates are inventoried with path/hash/ELF metadata only; they are not copied.

The artifact is a **runtime candidate**, not a bootable ART runtime. Titan still needs to activate the Bionic/ART environment, pass a DEX/JNI smoke test, provide the app-required Binder services and connect EGL/GLES, input, audio and network to ArkOS before the official APK can run. The candidate is not inserted into the Dark Loader SD ZIP yet.
