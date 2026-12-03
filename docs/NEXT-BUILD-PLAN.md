# NEXTOS TITAN — roadmap from Build 707 to the R36S port

## Verified baseline — Build 706

- **Build 706 is CI-approved** on ARMHF/QEMU. The provider table contains 602 unique ARM32 exports.
- The official XAPK was re-audited from its `config.armeabi_v7a.apk` split: 14 ELF libraries, 2,022 undefined import occurrences, no parser errors.
- After resolving imports supplied by sibling APK libraries, 1,294 occurrences match provider names and 208 occurrences across 175 unique names remain unmatched.
- The 602-export list was taken from the ARMHF build artifact, not manually reconstructed.
- The peer-aware report reproduces the Build 705 baseline exactly (1,226 provider-name matches; 276 unmatched occurrences; 207 unique unmatched names), then shows the Build 706 improvement.
- Host and ARMHF/QEMU tests passed, including signal delivery/return, masks, alternate stack, process lifecycle, at-fork callbacks, guest environment, provider table uniqueness and native-loader linking.
- **No official ELF set has been loaded and relocated as a complete game dependency graph. No APK has been executed and no physical R36S game test has passed.** Launch stays blocked until the actual Android guest runtime is ready.

Details: [Build 706 report](BUILD-706-SIGNAL-PROCESS.md) and [coverage JSON](audits/build706-provider-coverage.json).

## Build 707 — extended sandbox filesystem (openat checkpoint)

The first Build 707 checkpoint exposes the existing sandbox-safe resolver as guest-PCS
`openat` and `openat64`; it reuses the already-exported fortified `__openat_2` provider.
Relative paths can use a virtual guest
directory descriptor; absolute paths remain rooted at the guest filesystem root. The resolver
rejects parent traversal and does not follow symlinks. Host and ARMHF/QEMU tests cover creation,
readback, guest dirfds, absolute-path behavior, invalid dirfds, traversal and fortified flags.
This does not complete the remaining filesystem API group.

Prioritize the remaining imported filesystem APIs, based on the Build 706 audit:

- `chdir`, `getcwd`, `fdopendir`, `pathconf`, `realpath`, `remove`, `fchown` (`openat/openat64` added in Build 707; the existing `__openat_2` fortify export now reaches the same sandbox resolver).
- `statvfs`, `utimensat`, `utimes`, `sendfile`/`sendfile64`, `close_range`.
- Path helpers `basename` and `dirname`, plus `fscanf` only if its actual import ABI is confirmed.
- Keep every path and descriptor beneath the Titan guest root. Preserve `O_NOFOLLOW`, virtual-FD ownership, symlink protections and correct errno behavior.
- Never pass host `DIR*`, Bionic `FILE*`, or Android object pointers across incompatible ABIs.
- Add traversal, symlink, invalid-FD, permissions, directory iteration and ARMHF/QEMU tests.
- Re-audit all 14 libraries and retain strong/weak symbol distinctions.

## Build 708 — Android runtime host/graphics preflight

- Fortalece a inspeção da imagem Android ARM32: ELF EABI5 com PT_LOAD/PT_DYNAMIC, arquivos JAR ZIP estruturais (EOCD + central/local headers), dex2oat, libs ART auxiliares e boot.art/oat/vdex.
- A saída passa a chamar-se `image-complete`, não `READY_FOR_BOOTSTRAP`: significa apenas inventário estrutural completo, nunca execução de ART.
- Binder: testa abertura O_RDWR, BINDER_VERSION, BINDER_SET_MAX_THREADS e mmap/unmap do transaction buffer em cada domínio. Não inicia context manager nem service manager.
- Gráficos: carrega EGL/GLES2, cria display/config/pbuffer/contexto, executa glClear e valida pixel com glReadPixels. Renderer desconhecido fica como unclassified, nunca é presumido hardware.
- Adiciona binários de diagnóstico ARMHF e testes de classificação/preflight; validação no R36S físico continua pendente.

## Deferred Bionic ABI work — ARM32 jump-buffer ABI

- Implement and verify the exact ARM32 Bionic `jmp_buf`/`sigjmp_buf` layout and assembly behavior.
- Cover `setjmp`, `longjmp`, `sigsetjmp`, `siglongjmp`, signal-mask restoration and register preservation.
- Test nested calls, cross-library calls, stack alignment, callee-saved registers and signal interruption under ARMHF/QEMU.
- Do not forward guest jump buffers to host GLIBC.

## Build 710 — Bionic TLS guest slots and pthread foundation

- Base software dos slots ARM32 API 29, estado por thread e errno guest.
- Não instalar TPIDR nem sobrescrever o TLS do GLIBC host.
- Manter atributos pthread não suportados explícitos.

## Build 711 — ELF TLS DTV e caminho dinâmico

- Criar DTV ARM32 com geração e vetor de módulos; alocar `PT_TLS` lazy por thread.
- Expor `__tls_get_addr` e integrar contexto TLS ao loader e ao ciclo de vida de pthreads.
- Preservar DTVs antigos e blocos removidos até o fim da thread; validar isolamento e refresh de geração.
- Não chamar este estágio de TLS completo: TPIDR e TLS estático ainda estão pendentes.

## Build 712 — layout estático ARM32 (checkpoint parcial)

- Reservar os oito slots API-29 e calcular offsets positivos Variant-I para os módulos PT_TLS do namespace inicial.
- Criar imagem estática software-only por thread, com alinhamento, cópia de p_filesz, zero-fill e bounds.
- Atribuir offsets antes de aplicar R_ARM_TLS_TPOFF32.
- Não declarar TLS completo: ainda faltam TCB privado compatível, TPIDR isolado, TLSDESC e lifecycle de módulos dinâmicos.

## Build 713 — TPIDR guest-call gate e host callback bridge

- Implementar entrada guest ARMv7 que salva TPIDR do host, instala o TP guest apenas durante uma chamada síncrona e restaura o host no retorno.
- Implementar gate guest→host para providers: salvar TP guest, restaurar TP GLIBC durante a chamada do host e reinstalar TP guest ao voltar.
- Bloquear sinais bloqueáveis durante o protótipo síncrono; depois substituir por trampolim de sinais aware do guest antes de permitir loops longos.
- Testar o caminho ARMHF com QEMU e verificar que variáveis thread_local do GLIBC continuam intactas.
- Integrar gradualmente os gates no dispatcher; ainda faltam wrappers para todos os símbolos, TCB Bionic API 29 e threads guest completas.
- TLSDESC é opcional no ARM32/API 29: o caminho padrão priorizado é GD/LD tradicional + IE/LE.

## Build 714 — ARM EHABI `.ARM.exidx` validation (checkpoint)

- Add a PREL31 decoder with overflow-safe signed arithmetic, validate table bounds, strictly increasing function starts, `CANTUNWIND`, inline compact descriptors and external `.ARM.extab` pointers.
- Add binary search for the exidx entry covering a PC, with explicit image bounds and no host unwinder fallback.
- Validate the helper on host and ARMHF/QEMU with positive/negative fixtures, including unsorted entries and out-of-image extab pointers.
- This is index validation and lookup only: it does **not** decode EHABI unwind opcodes, implement personality routines, propagate C++ exceptions, or prove `libc++_shared.so` compatibility.
- Next: wire validated entries into the guest unwinder and implement/test the exact ARM32 `__aeabi_unwind_cpp_pr*` and `__cxa_*` ABI required by the APK.

## Build 715 — Android guest bootstrap and linker namespaces

- Establish a compatible Bionic guest process image, Android linker configuration and namespace/dependency rules.
- Validate ELF load segments, alignment, protections, REL/RELA handling, versioned symbols, SONAME/DT_NEEDED and dependency cycles.
- Run constructors only after dependencies, relocations, TLS and runtime state are valid.
- Keep guest system paths virtualized and separate from host GLIBC.

## Build 716 — Android properties and Binder/service foundations

- Implement the property service contract used by the APK and its libraries.
- Build the minimum real Binder/service-manager path required by the APK; identify service dependencies from actual calls.
- No success-only Binder or framework placeholders. Unsupported transactions must fail explicitly.

## Build 717 — ART and DEX execution

- Integrate a real ARM32-compatible ART runtime or a demonstrably compatible runtime build.
- Support DEX loading, class linking, verification, GC/runtime startup and required core libraries.
- Confirm memory/CPU feasibility on RK3326 before attempting full application startup.

## Build 718 — Java class loading and JNI lifecycle

- Implement classloader/bootstrap behavior, JNI_OnLoad, RegisterNatives, callbacks, references, exceptions and thread attachment.
- Connect JNI to actual guest ART objects and the native module loader.
- Test Java-to-native and native-to-Java calls; partial JNI ABI tests are not enough.

## Build 719 — R36S Mali driver and graphics capability audit

- Inspect the actual ArkOS4Clone Mali device, userspace libraries, kernel ABI, EGL/GLES versions and available extensions on the R36S.
- Resolve the known Mali userspace/kernel ABI mismatch before enabling GPU code.
- No software wrapper may claim hardware acceleration without a real rendered surface.

## Build 720 — EGL display, context and surface

- Implement EGL initialization, config selection, context creation, swap and teardown against the actual driver.
- Verify error codes and context lifecycle on the device.

## Build 721 — OpenGL ES rendering

- Implement the GLES functions and extensions actually imported by the 14 libraries.
- Validate shader compilation, buffers, textures, framebuffer formats and synchronization.
- Run real GPU tests on the R36S; QEMU/host tests cannot prove Mali rendering.

## Build 722 — Android NDK window, bitmap and lifecycle

- Connect `ANativeWindow`, AndroidBitmap and surface lifecycle to the EGL/GLES backend.
- Handle 640×480 output, resize, focus, pause/resume and teardown.
- No fake window handles or always-success return values.

## Build 723 — Audio and FMOD

- Implement the audio device/stream contract required by FMOD and FMOD Studio.
- Verify mixer, sample format, latency, pause/resume and device loss on the R36S.
- Resolve native audio imports based on actual module requirements.

## Build 724 — Input, touch, network and Wi-Fi

- Map controls to Android input/touch events and lifecycle focus.
- Verify the R36S USB Wi-Fi adapter through the host networking layer and guest socket APIs.
- Test DNS, TLS and app connectivity only after the guest networking/security libraries are present.

## Build 725 — Load the 14 official ARM32 ELF modules

- Load each official `.so` from the XAPK in dependency order.
- Resolve peer imports, Bionic imports, symbol versions and weak/strong symbol rules.
- Apply relocations and validate memory protections, constructors and failure reporting.
- Produce a per-library load report; no module is marked loaded if required imports remain unresolved.

## Build 726 — Constructors, TLS and native initialization

- Execute DT_INIT and init arrays in correct dependency order.
- Validate C++ static initialization, TLS and EHABI state.
- Exercise all 14 libraries in a controlled native harness before starting ART/application code.

## Build 727 — JNI_OnLoad and native registration

- Run each JNI_OnLoad at the correct lifecycle point.
- Register native methods against real ART classes and verify signatures.
- Test callback exceptions, thread attach/detach and reference lifetime.

## Build 728 — APK resources and application initialization

- Connect APK assets/resources, package metadata, files, network, audio, input and lifecycle.
- Follow the actual Clash Royale startup path and log the first failing API or service precisely.

## Build 729 — First integrated Clash Royale attempt on R36S

- Run on the physical R36S with the official ARM32 APK.
- Capture boot/startup logs, memory use, GPU/audio status and crashes.
- A successful launcher screen or APK extraction is not a successful game launch.

## Builds 730–732 — stabilization and final port package

- **730:** Fix startup and hardware compatibility defects found on the R36S.
- **731:** Optimize memory, CPU, load time, frame pacing and long-session stability; finish DarkLauncher selection (Clash Royale/Brawl Stars), Wi-Fi handling, one-time extraction and controls.
- **732:** Assemble the final `/ports` ZIP and perform a clean SD-card install/boot/game test on the R36S.

## Known unresolved groups after Build 706

- Filesystem/process: `chdir`, `fdopendir`, `getcwd`, `openat`, `pathconf`, `realpath`, `remove`, `statvfs`, `utimensat`, `utimes`, `fchown`, `close_range`, `sendfile`/`sendfile64`.
- Graphics/window: EGL, GLES, `ANativeWindow_*`, AndroidBitmap.
- Runtime/library gaps: `setjmp`/`longjmp` variants, `fscanf`, `malloc_usable_size`, OpenSSL memory hooks, Zstd trace hooks.
- Deliberately unsupported until guest implementations exist: `execv`/`execvp`, `popen`/`pclose`, `ptrace`, generic `syscall`.

## Acceptance rules

1. No fake exports, empty stubs or success-only wrappers.
2. Validate the exact ARM32 ABI, structure sizes, symbol versions and semantics.
3. Every provider group has host and ARMHF/QEMU tests; hardware-only features also require R36S tests.
4. Unimplemented imports remain visible and block loading when required; weak imports must be classified correctly.
5. CI success proves only the tests that actually ran. It does not prove APK execution or physical-device compatibility.
6. The build numbers are a work plan, not a guarantee. If an API or driver needs more work, split the stage rather than weakening validation.