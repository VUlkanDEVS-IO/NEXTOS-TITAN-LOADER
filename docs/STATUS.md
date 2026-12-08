# Estado do projeto

## Build 723 — Android 11 APEX/CAPEX extraction

- CAPEX wrappers now unwrap the original_apex member into a temporary build-only APEX, validate the manifest/payload and extract selected runtime content read-only.
- Ext4 and EROFS payload types are distinguished; only selected runtime directories are copied into the Titan candidate.
- The normalized APEX package and required metadata are retained in the candidate artifact, not in the Dark Loader SD ZIP.
- CI tests cover normal APEX, CAPEX, malformed input and overwrite protection.
- This is still a component candidate, not an ART boot. Kernel Binder/memfd/namespaces/cgroup compatibility, Bionic API-30 TCB/TLS, init/servicemanager/ART/Zygote, Framework, Mali surfaces and physical game execution remain blocked.
- Report: [Build 723 — APEX/CAPEX extraction](BUILD-723-APEX-CAPEX-EXTRACTION.md).

Atualizado em 2026-12-02. Build 709 auditou as dependências das 14 bibliotecas oficiais. Build 710 criou a base de slots TLS guest; Build 711 adicionou DTV ARM32 e __tls_get_addr (host + ARMHF/QEMU aprovados nas runs 47014687746 e 47015126630). Build 712 adiciona layout inicial de TLS estático Variant-I e imagem por thread; host + ARMHF/QEMU CI aprovados na run 47017940916; pacote DarkLauncher validado. Ainda não há TCB privado Bionic compatível, TPIDR guest instalado, TLSDESC, ART, Zygote, system_server ou execução do Clash Royale. Launch permanece bloqueado.

## Build 714 — ARM EHABI exidx validation (in progress)

- Added PREL31 decoding with overflow-safe signed arithmetic, table bounds validation, monotonic function starts, CANTUNWIND/compact descriptors and external extab pointer checks.
- Added binary search for the exidx entry covering a PC; host and ARMHF/QEMU tests are being added in this build.
- This is not yet a guest unwinder: no EHABI opcode interpreter, personality routines, C++ exception propagation or full libc++ ABI.
- Report: [Build 714 — EHABI index](BUILD-714-EHABI-INDEX.md).

## Build 713 — guest TPIDR call gate (CI aprovada)

- Protótipo ARM assembly salva o TPIDR do host, instala TP guest para uma chamada síncrona e restaura o host ao retornar.
- Gate inverso restaura TP host durante callback de provider e depois reinstala TP guest.
- Sinais bloqueáveis são mascarados durante a chamada guest; não é ainda adequado para loops longos/asynchronous.
- Teste host valida ENOTSUP explícito; teste ARMHF/QEMU valida TPIDRURO guest via __ARM_NR_set_tls, callback host com TLS GLIBC e restauração.
- Host, linker, JNI, ARMHF/QEMU, screenshots e pacote passaram na run 47019176155. Artifact darklauncher-r36s-armhf (273.519 bytes; SHA-256 747d78818f4c897a766ef93dbe1c8ca22811b831c754cf518915975a0dbb6119) publicado.
- Ainda não está ligado a todos os imports/JNI; TCB Bionic privado, thread dispatcher, signal trampoline e teste físico R36S continuam pendentes.
- Relatório: [Build 713 — TPIDR Gate](BUILD-713-TPIDR-GATE.md).

## Build 712 — layout de TLS estático ARM32 (CI aprovada)

- Layout Variant-I para o namespace inicial: reserva 8 palavras de slot API-29, calcula offsets TP-relative positivos e respeita PT_TLS.p_align.
- Aplica o layout antes das relocations, permitindo que R_ARM_TLS_TPOFF32 use offsets atribuídos pelo loader.
- Cria uma imagem estática alinhada por thread, copia p_filesz e mantém zero-fill até p_memsz; testes cobrem alinhamento, bounds e isolamento.
- A imagem é software-only. A área de 8 palavras não é bionic_tcb/pthread_internal_t binariamente compatível e não é instalada em TPIDR.
- Sem TLSDESC, TPIDR guest isolado ou ciclo completo dlopen/dlclose. TLS continua incompleto e o APK não inicia.
- CI host, ARMHF/QEMU, screenshots e montagem/validação do pacote passaram na run 47017940916. Artifact `darklauncher-r36s-armhf` publicado.
- Relatório: [Build 712 — Static TLS](BUILD-712-STATIC-TLS.md).

## Build 711 — DTV e TLS dinâmico ELF ARM32 (CI aprovada)

- DTV por thread com geração e vetor de módulos no layout API-29 ARM32; slot DTV aponta para o campo `generation`.
- Alocação lazy de blocos `PT_TLS`, cópia de `p_filesz`, zero-fill até `p_memsz` e alinhamento de cada módulo.
- Refresh de geração preserva blocos ativos e retém DTVs/blocos removidos até o fim da thread para evitar UAF em handlers de sinal.
- Provider guest `__tls_get_addr` integrado ao contexto TLS criado no loader e ao ciclo de vida das threads Titan.
- Tabela de símbolos: 605 exports únicos, incluindo `__tls_get_addr`.
- Testes host e ARMHF/QEMU passaram para DTV, módulos adicionados/removidos, isolamento e refresh de geração na run 47014687746.
- Limite: apenas o caminho dinâmico via provider. Sem TPIDR Android, TCB privado Bionic, layout estático automático/TPOFF32, TLSDESC ou compatibilidade de instruções TLS diretas. Não é TLS completo nem permite iniciar o APK.
- Relatório: [Build 711 — ELF TLS/DTV](BUILD-711-ELF-TLS-DTV.md).

## Build 710 — fundação TLS ARM32 Bionic (histórico; CI aprovada na PR #5)

- Criada a camada `titan_guest_tls` junto ao provider pthread: imagem software dos slots Bionic ARM32 API 29 (-1 até 7), contexto separado por host thread, errno guest sincronizado com o errno do host e slot stack guard.
- Integração inicial com o wrapper guest `__errno` e com o ciclo de vida das threads criadas por Titan.
- Testes novos cobrem layout relativo ao TP, validação de slots, identidade e isolamento entre threads.
- Limite explícito: não instala TPIDR, não substitui GLIBC TLS, não implementa `pthread_internal_t`, DTV, `__tls_get_addr` nem relocations TLS. Ainda não é Bionic TLS completo.
- Relatório: [Build 710 — Bionic TLS](BUILD-710-BIONIC-TLS.md). Host e ARMHF/QEMU passaram na CI da PR #5.

## Build 709 — auditoria recursiva de dependências ELF (teste local aprovado; CI nesta revisão)

- Adicionado `scripts/resolve-elf-dependencies.py`: parser read-only de ELF32/ELF64 `ET_DYN`, valida cabeçalhos/program headers e lê `DT_NEEDED`, `DT_SONAME`, `DT_RPATH` e `DT_RUNPATH`.
- O DFS percorre dependências do pacote, detecta dependências ausentes, SONAMEs ambíguos e ciclos. A ordem `package_order` é apenas informativa; `load_order` fica vazio se qualquer dependência estiver sem resolução.
- O teste de sintaxe e o self-test passaram no PC Windows conectado. O self-test cobre ELF32 ARM, ordem dependência-primeiro, SONAMEs externos declarados, dependência ausente e ciclo.
- Entrada real verificada: `clash-royale-160402017.xapk`, SHA-256 `70db418561456645851825db676153f71e4de417ab3cff5c99cd6cc96d2d3d35`. O split interno `config.armeabi_v7a.apk` corresponde byte a byte ao split extraído (SHA-256 `96759c00c5ec4818afcd70da28bc183f6a945f80ac2aa150877fc7f3874d11fd)); os 14 arquivos `.so` extraídos também tiveram hashes correspondentes.
- Resultado: 14/14 ELF analisados; 70 arestas `DT_NEEDED`; 9 dependências internas resolvidas; 61 ocorrências externas pendentes em 10 SONAMEs; zero ciclos, zero ambiguidades e zero erros de parsing.
- Dependências externas pendentes: `libc.so` (13), `libdl.so` (13), `libm.so` (13), `liblog.so` (9), `libandroid.so` (5), `libEGL.so` (2), `libjnigraphics.so` (2), `libstdc++.so` (2), `libGLESv2.so` (1) e `libz.so` (1).
- Resultado de carregamento: `package_order` contém 14 entradas, mas `load_order` contém 0. Não foi fornecido um sysroot/imagem Android ARM32 correspondente para comprovar a presença e os exports dessas bibliotecas; o resultado permanece **BLOCKED**.
- Relatório: [Build 709 — método e limites](BUILD-709-RECURSIVE-ELF-DEPENDENCIES.md) e [grafo JSON](audits/build709-clash-royale-160402017-dependencies.json).
- Limite: a ferramenta audita metadados e não resolve símbolos importados, não aplica relocations e não executa módulos. A rota C opt-in `titan_native_loader_init_clash_royale_elf32()` usa o grafo C antes de mapear objetos, mas ainda depende de providers Android reais e do runtime completo.


## Build 705 — Bionic process/time (CI aprovado)

- 29 exports: logging/diagnóstico, `getauxval`, random seguro, `cacheflush`, `__cmsg_nxthdr`, time APIs, `getrusage`, scheduler e conversões de strings.
- ABI ARM32 verificada com asserts para `time_t`, `struct tm`, `struct rusage`, `msghdr` e `cmsghdr`.
- Host e ARMHF/QEMU passaram; a tabela passou com 566 exports únicos. O ZIP foi montado e validado.
- Auditoria dos 14 ELF: 2.022 imports, 520 resolvidos entre bibliotecas peer, 1.226 correspondências nominais de providers, 276 ocorrências/207 nomes ainda pendentes.
- CI: [Build 705 — Actions](https://github.com/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/runs/46772830128). Artefato darklauncher-r36s-armhf ID 15553218614.
- Relatório: [Build 705 — process/time](BUILD-705-BIONIC-PROCESS-TIME.md) e [auditoria JSON](audits/build705-provider-coverage.json).
- A comparação é nominal; não substitui validação ABI/semântica de cada provider. Nenhum ELF foi executado como aplicação e não houve teste físico do R36S.

## Build 706 — sinais, controle de processo e ambiente guest (CI aprovado)

- 30 exports de sinais/controle de processo e 6 exports de ambiente guest; tabela total de 602 símbolos ARM32 únicos.
- ABI verificada: `sigset_t` 4 bytes, Bionic `sigaction` 16, kernel `sigaction` 20, `stack_t` 12, `timeval` 8, `fd_set` 128, `cpu_set_t` 128 e `siginfo_t` 128.
- Host e ARMHF/QEMU passaram, incluindo entrega/retorno de sinais, masks, RT signal40, alternate stack, fork/wait, at-fork, select, affinity, prctl e ambiente guest.
- Reauditoria do XAPK ARM32: 2.022 imports, 520 resolvidos entre ELF peer, 1.294 correspondências nominais de providers, 208 ocorrências/175 nomes ainda sem correspondência.
- Redução desde Build705: 68 ocorrências e 32 nomes únicos.
- CI: [Build706 — Actions #884](https://github.com/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/runs/46775294194). Artefato ZIP ID 15552974051; screenshots ID 15553038773.
- Relatório: [Build706 — sinais/processo](BUILD-706-SIGNAL-PROCESS.md) e [auditoria JSON](audits/build706-provider-coverage.json).
- A auditoria compara nomes após resolução peer; não prova ABI/semântica de todos os imports. Não houve execução do APK nem teste físico do jogo no R36S.


## Build 704 — Bionic locale, UTF-8 e wide stdio (CI aprovado)

- Adicionadas 44 APIs de locale/multibyte e quatro exports wide FILE: fgetwc, fputwc, getwc e ungetwc. O __ctype_get_mb_cur_max existente foi conectado ao estado de locale do Titan, sem duplicação.
- ABI ARM32 verificada: locale_t 4 bytes, mbstate_t 4 bytes e struct lconv 56 bytes. Suporte explícito a C, POSIX e C.UTF-8; nomes não suportados falham.
- Implementadas conversões UTF-8 com estado Bionic, validação de sequências incompletas/inválidas, classificação wide e funções de parsing/conversão.
- Host e ARMHF/QEMU passaram; teste do carregador nativo passou com 537 exports únicos. Screenshot, montagem e validação do ZIP passaram.
- Auditoria das 14 bibliotecas: 2.022 import occurrences, 520 peer-resolved, 1.175 correspondências nominais de providers, 327 ocorrências/236 nomes ainda pendentes.
- Maiores resíduos: libflutter.so 181, libg.so 40, libsupercell_clashroyale.so 38, libsentry.so 28 e libc++_shared.so 22. EGL/GLES e ANativeWindow/AndroidBitmap são os maiores bloqueios gráficos.
- CI e validação do ZIP: [Build 704 — Actions](https://github.com/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/runs/46771467443).
- Artefato darklauncher-r36s-armhf ID 15552532116 (164.741 bytes); screenshots ID 15552467293. Retenção até 2027-03-01.
- Relatórios: [Build 704 — Bionic locale e wide stdio](BUILD-704-BIONIC-LOCALE-WIDE.md) e [auditoria JSON](audits/build704-provider-coverage.json).
- Build 705 concluída; a próxima etapa é Build 706 — ABI de sinais, controle de processo e ambiente guest.

## Build 703 — Bionic FILE/stdio e símbolos de dados (CI aprovado)

- Adicionadas 37 entradas: __sF, stdin/stdout/stderr, fopen/fdopen/fclose, fread/fwrite, seek/tell, fgets/fputs/fputc/getc/fgetc/ungetc, feof/ferror/fileno, fprintf/vfprintf/printf/puts/putchar, snprintf/vsnprintf/asprintf/vasprintf/sscanf/vsscanf, __fgets_chk/__fwrite_chk e setbuf.
- Implementado FILE Bionic ARM32 separado do GLIBC. O layout de 84 bytes e offsets principais são verificados por static asserts na compilação ARMHF.
- Streams usam a camada sandbox de FDs virtuais; nenhuma FILE* Bionic é encaminhada a funções GLIBC.
- Testes host e ARMHF/QEMU passaram para dados __sF/stdin/stdout/stderr, fopen/fdopen/fclose, leitura/escrita, seek/tell, pushback, formatação, scanning e fortify de streams.
- Tabela: 489 exports. Auditoria: 1.085 correspondências nominais após resolução peer; 417 ocorrências/282 nomes ainda pendentes.
- CI e validação do ZIP: [Build 703 — Actions](https://github.com/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/runs/46768924040).
- Artefato darklauncher-r36s-armhf ID 15551691994 (154.079 bytes); screenshots ID 15551547313. Retenção até 2027-03-01.
- Limites: stdio ainda é parcial e sem buffering; fscanf, wide-char streams, popen/pclose e locale completa continuam pendentes.
- Relatório: [Build 703 — Bionic FILE/stdio](BUILD-703-BIONIC-STDIO.md).
- Próxima etapa: Build 705 — processo, tempo e sinais.

## Build 702 — Bionic fortify e checked libc (CI aprovado)

- Adicionados oito exports: __vsnprintf_chk, __vsprintf_chk, __strncpy_chk2, __strchr_chk, __strrchr_chk, __read_chk, __write_chk e __openat_2.
- Verificações de limites abortam em caso de violação; read/write/openat usam a camada sandbox de FDs virtuais.
- Filesystem recebeu APIs host para openat relativo a AT_FDCWD ou guest dirfd, read/write/seek/close; travessia .. e symlink é rejeitada.
- Testes host e ARMHF/QEMU passaram; teste host confirma SIGABRT para violação de fortify. Tabela: 452 exports, capacidade 512.
- Auditoria atualizada: 952 correspondências nominais após resolução peer; 550 ocorrências/316 nomes pendentes nas 14 bibliotecas.
- CI e validação do ZIP: [Build 702 — Actions](https://github.com/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/runs/46767924841).
- Relatório: [Build 702 — Bionic fortify](BUILD-702-BIONIC-FORTIFY.md).
- Próxima etapa: Build 703 — Bionic FILE/stdio com layout ARM32 real; não encaminhar FILE* do Android para GLIBC.

## Build 701 — Android ALooper e virtual FDs (CI aprovado)

- Adicionadas oito APIs guest AAPCS: ALooper_prepare/forThread/acquire/release/addFd/removeFd/pollOnce/wake.
- Cada thread recebe um looper epoll/eventfd próprio; implementados IDs, callbacks guest-PCS, timeout, wake entre threads, refcount e remoção de descritores.
- ALooper_addFd duplica o host FD por meio de titan_guest_fs_duplicate_host_fd, mas devolve o guest FD nos callbacks e em outFd. Isso mantém o isolamento do sandbox.
- O bridge do filesystem agora oferece titan_guest_fs_adopt_host_fd e titan_guest_fs_duplicate_host_fd. AAsset_openFileDescriptor64 foi corrigido para devolver um FD virtual, não um host FD bruto.
- Host, ARMHF e QEMU passaram: callbacks, timeout, wake/refcount cross-thread e fluxo de FDs virtuais.
- Tabela: 444 exports únicos.
- CI: [Build 701 — Actions](https://github.com/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/runs/46766263721).
- Artefato darklauncher-r36s-armhf ID 15549277634 (139.215 bytes); screenshots ID 15550148227. Retenção até 2027-03-01.
- Limites: o looper precisa ser preparado na thread guest real; AssetManager ainda depende de ligação JNI/ART. ALooper_pollAll não está no import set e não foi implementado.
- Relatório: [Build 701 — ALooper](BUILD-701-ALOOPER.md).

## Build 700 — Android NDK assets com APK ZIP backend (CI aprovado)

- Adicionadas 11 APIs guest AAPCS: AAssetManager_fromJava/open, AAsset_close/read/seek64/getBuffer/getLength/getLength64/getRemainingLength64/isAllocated/openFileDescriptor64.
- O backend procura entradas assets/ nos diretórios centrais ZIP dos APKs staged, suporta stored e deflate via zlib, faz leitura streaming, seek, buffer e descritor de arquivo; CRC é verificado ao materializar o buffer.
- Proteção contra caminhos absolutos e ..; limite atual de 128 APKs por manager e 128 MiB para AAsset_getBuffer. Zip64 não está suportado.
- AAssetManager_fromJava só aceita o jobject que o futuro JNI bridge registrar explicitamente com titan_guest_assets_bind_java_manager. A criação do objeto Java e essa ligação ainda não estão integradas ao ART/JNI.
- Host e ARMHF/QEMU passaram com APK sintético comprimido, incluindo open/read/seek/buffer/FD, entrada ausente e path traversal. A tabela passou a 436 exports únicos.
- CI principal: [Build 700 — Actions](https://github.com/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/runs/46765079102); validação da capacidade 128 APKs: [Actions run 46765198260](https://github.com/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/runs/46765198260).
- Artefato da validação: darklauncher-r36s-armhf, ID 15549532430 (116.674 bytes); screenshots ID 15550146905. Retenção até 2027-03-01.
- ALooper foi separado para Build 701 para implementar e testar epoll/eventfd, wake, callbacks e descritores por thread de forma independente.
- Relatório: [Build 700 — APK-backed Android NDK assets](BUILD-700-APK-ASSETS.md).

## Build 699 — Android logging e propriedades Bionic (CI aprovado)

- Adicionado __android_log_vprint, que formata va_list e usa o logger guest existente. O sink atual escreve em stderr do host; não é um serviço logd/logcat completo.
- Adicionados __system_property_get e __system_property_find com ABI guest AAPCS.
- Novo banco de propriedades limitado a 128 entradas, nomes de até 31 caracteres e valores de até 91 caracteres; validação, atualização com ponteiros estáveis e sincronização por atomic flag.
- Nenhum valor Android fictício é inserido. O runtime ainda precisa popular a tabela a partir de uma fonte real de propriedades antes de iniciar o jogo.
- Tabela: 425 exports únicos (422 anteriores + 1 logging + 2 propriedades).
- Self-tests host, ARMHF/QEMU, compilação, screenshots, montagem e validação do ZIP passaram.
- CI: [Build 699 — Actions](https://github.com/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/runs/46763894900). Commit principal de workflow 51f8fe247764245db3c6577d36d5f6abd9e73aa3.
- Artefato darklauncher-r36s-armhf, ID 15547972911 (107.489 bytes); screenshots ID 15547684122. Retenção até 2027-03-01.
- Limites: não há ainda serviço logd, protocolo completo de property area, callbacks/waits/serial APIs, nem integração do banco com uma fonte de propriedades do sistema. O jogo não foi carregado ou executado.
- Relatório: [Build 699 — Android logging and Bionic properties](BUILD-699-ANDROID-LOG-PROPERTIES.md).

## Build 698 — auditoria real dos providers (CI aprovado)

- O XAPK oficial foi reaberto no PC do usuário e o split `config.armeabi_v7a.apk` foi auditado novamente; não foi necessário confiar na fotografia antiga da Build 695.\n- `scripts/audit-native-libs.py` agora preserva ocorrências repetidas de símbolos indefinidos, além do conjunto único.\n- O comparador remove primeiro exports peer das outras bibliotecas do split e só então compara os imports restantes com a lista real de 422 exports extraída do binário ARMHF/QEMU da Build 697.\n- Resultado: 2.022 imports, 520 peer-resolved, 902 correspondências nominais dos providers e 600 ocorrências/346 nomes pendentes. Os maiores resíduos estão em `libflutter.so`, `libc++_shared.so`, `libsupercell_clashroyale.so`, `libg.so` e `libsentry.so`.\n- O comparador passou os self-tests no PC do usuário e na CI.\n- Relatório detalhado: [Build 698 — provider coverage](BUILD-698-PROVIDER-COVERAGE.md).

## Build 697 — provider zlib guest-PCS (CI aprovado)

- Adicionado `titan_guest_zlib.c` com 30 exports funcionais baseados na biblioteca zlib: versionamento, compressão/descompressão, streaming deflate/inflate, CRC32, Adler32, cópia/reset de streams e parâmetros.
- `deflateInit_/` e `inflateInit_/` validam versão principal e tamanho de `z_stream`; no alvo ARM32, o código exige layout de 56 bytes com offsets de campos conferidos em compilação.
- O provider só é anexado no ARM32 quando a zlib ligada é exatamente 1.2.11, correspondente à baseline documentada para Android API 28+ / minSdk 29. Se a versão ou ABI não corresponder, os exports zlib são omitidos e os imports continuam sem resolução.
- O CI usa a biblioteca zlib ARMHF estática 1.2.11 nos testes QEMU, além de self-tests host para compressão, descompressão, streaming, callbacks de alocação, CRC32 e Adler32.
- Tabela Titan: 422 exports quando zlib é compatível (392 anteriores + 30 zlib). O limite permanece 448.
- CI aprovado: [Build 697 — Actions](https://github.com/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/runs/46756787204), commit `822d58964755eb0aaec4736e2c9b149eec87f725`.
- Artefato `darklauncher-r36s-armhf`, ID `15545399626` (97.300 bytes); screenshots `nextos-launcher-screenshots`, ID `15545444578` (19.113 bytes). Retenção até 2027-03-01.
- A auditoria foi reexecutada na Build 698: 14 ELF, 2.022 imports indefinidos, 520 ocorrências resolvidas entre bibliotecas peer, 902 correspondências nominais na tabela de 422 exports e 600 ocorrências/346 nomes ainda sem correspondência. Detalhes e limites em [Build 698 — provider coverage](BUILD-698-PROVIDER-COVERAGE.md).
- Nenhum ELF oficial foi carregado/relocado e nenhum APK foi executado. ART, Binder/Framework, JNI real, NDK asset/window lifecycle, EGL/GLES, FMOD e o teste físico continuam pendentes.

Atualizado em 2026-11-30. Build 695 foi aprovada na CI. A Build 696 ampliou providers libc/libm orientados pela auditoria oficial do XAPK e foi aprovada na CI.

## Build 696 — providers libc/libm guiados pelo APK (CI aprovado)

- Expansão de 39 nomes de provider que aparecem no inventário real; esses nomes representam 70 ocorrências dos imports antes sem resolução estática.
- Inclui `strdup/strndup`, `memmem`, `strcasestr`, `strsep`, `strtok_r`, `gettid`, `qsort/bsearch`, 24 funções libm, quatro helpers `__aeabi_mem*` e o dado `__stack_chk_guard`.
- `qsort/bsearch` usam trampoline de callback AAPCS por thread; o canary usa `getrandom(GRND_NONBLOCK)` e fallback.
- Capacidade da tabela de 384 para 448; total esperado 392 exports entre base/filesystem/pthread.
- Testes host e ARMHF/QEMU passaram, incluindo tabela com 392 exports, helpers ARM EABI, busca/ordenação, matemática e canary.
- O cruzamento nominal remanescente de 353 nomes/607 ocorrências é a fotografia pré-Build 697 e não foi recalculada. Não são expostos wrappers falsos para stdio/FILE, EGL/GLES ou serviços Android.
- Run CI aprovado: [Build 696 — Actions](https://github.com/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/runs/46552434125). Commit de código `11a60f99ca06c8aa698c6d61d0ccfc1638ca0aa4`.
- Artefato `darklauncher-r36s-armhf`, ID `15441259665` (97.215 bytes); screenshots `nextos-launcher-screenshots`, ID `15441487482` (19.113 bytes). Retenção até 2027-03-01.

## Build 695 — XAPK oficial e versionamento ELF (CI aprovado)

- Análise estática do XAPK oficial `clash-royale-160402017.xapk` no PC do usuário, sem instalar ou executar APKs/binários.
- Split `config.armeabi_v7a.apk`: 14 ELF ARM32, 2.022 imports dinâmicos indefinidos e 182.038 relocations.
- Os cinco tipos de relocation observados já são atendidos pelo subconjunto experimental do linker. Não foram detectados RELA, Android packed relocations, RELR, PT_TLS ou text relocations neste conjunto.
- 1.257 ocorrências de imports são versionadas por `DT_VERSYM`/`DT_VERNEED`, com requisitos `LIBC`, `LIBC_N` e `LIBC_O`. O linker agora valida esses metadados e tenta resolver cada import condicionado ao SONAME, hash e versão; foram acrescentados fixtures positivos e negativos.
- Restam 677 ocorrências (392 nomes únicos) sem correspondência estática conhecida nos exports peer ou nos 353 providers atuais, com forte presença de EGL/GLES, libc/Bionic e Android NDK.
- Relatório: [Auditoria estática do XAPK ARM32](CLASH-ROYALE-ARM32-XAPK-AUDIT.md).
- O bundle de fonte consumido pelo workflow foi atualizado; reconstrução/checksum, self-test do linker, testes host/JNI, compilação ARMHF, screenshots, montagem do ZIP e validação do pacote passaram na CI.
- Run: [Build 695 — Actions](https://github.com/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/runs/46548558867). Commit de código: `37ce3d083a50a60f7065eb18d1676b12bc60bef5`.
- Artefato `darklauncher-r36s-armhf`, ID `15440735420` (95.953 bytes); screenshots `nextos-launcher-screenshots`, ID `15438819743` (19.113 bytes). Ambos expiram em 2027-03-01.
- Nada nesta etapa demonstra execução do Clash Royale. ART/framework Android, Binder, APIs NDK/gráficas, áudio/input e teste físico permanecem pendentes.

## Estado real do pacote

- Artefato mais recente: `darklauncher-r36s-armhf.zip`, Actions artifact ID `15549277634` (expira em 2027-03-01).
- Capturas da interface: `nextos-launcher-screenshots`, artifact ID `15550148227` (expira em 2027-03-01).
- Conteúdo: launcher SDL2 ARMHF, probe Android-host, scripts de importação/diagnóstico, perfis, documentação, fontes experimentais do linker e provider Bionic de propriedades e provider NDK APK-backed de assets, ALooper epoll/eventfd e ponte de FDs virtuais.
- Testado até a Build 704: self-tests da auditoria APK/runtime, parser e grafo ELF, linker ARM32, JNI/ART preflight, provider zlib guest-PCS, logging/propriedades Bionic, assets NDK via ZIP, sandbox filesystem/virtual-FD, pthread/TLS, ABI ARMHF host ↔ ARM32 softfp guest, compilação ARMHF, testes ARM32 sob QEMU, capturas, montagem e integridade do ZIP.
- Ainda não testado no R36S físico: boot pelo firmware, presença/versão de SDL2, controles reais, áudio, rede, EGL/GLES ou memória disponível.
- Limite funcional: o launcher não executa o Clash Royale. O adaptador continua bloqueando o launch porque ART, Bionic e Android Framework não formam ainda um guest Android funcional.
- O estado `PREPARADO` significa somente que o arquivo foi extraído/preparado no cartão SD; não significa instalação Android nem execução do jogo.

## Build 693 — tabela de imports Android sem duplicatas

- Build 692 identificou que o wrapper antigo `guest_sched_yield` ficou sem referência depois da remoção da exportação duplicada. A Build 693 removeu o wrapper órfão.
- Os exports redundantes `sched_yield`, `__cxa_atexit` e `__cxa_finalize` foram removidos do provedor base; as implementações permanecem no provedor pthread, que já possui os caminhos de thread/destrutor.
- A tabela agregada agora exige 353 exports com nomes únicos, símbolo não vazio e endereço não nulo. Erro de capacidade ou tabela inválida falha fechado, retornando ausência da tabela.
- O teste verifica os 353 nomes, rejeita duplicatas e confirma que uma tabela backend não pode sobrescrever símbolos existentes.
- Build 693 passou no host, compilação ARMHF, testes QEMU, geração de capturas, montagem do ZIP e validador de pacote.
- Isso valida os provedores e fixtures de CI; não prova import closure dos binários oficiais do jogo nem execução no hardware R36S.

## Build 690 — validação do linker ARM32 em host e ARMHF/QEMU

- Build 687 entregou o núcleo experimental; Build 688 corrigiu a transferência das fontes; Build 689 corrigiu a ligação do auditor legacy; Build 690 corrigiu a ligação do namespace novo na regressão do loader.
- Aprovação verificada em Actions run 46542108864: teste host do linker (mapa ELF, símbolos, TLS e EXIDX), self-tests da auditoria, Android host probe, suíte JNI/native-loader, compilação ARMHF e execução do teste do linker em QEMU.
- O pacote de desenvolvimento contém `titan_elf32_linker.c`, `titan_elf32_linker.h` e `titan_elf32_linker_test.c`; ZIP validado e capturas publicadas.
- Isso comprova as fixtures controladas, não o conjunto binário oficial do Clash Royale nem o R36S físico.

## Build 687 — linker ARM32 experimental integrado

- Criado o núcleo ELF32 ARM separado: mapeamento PT_LOAD/BSS, staging RW com proteção final W^X, dynamic tags, SysV/GNU hash, dynsym, resolução guest/provedores explícitos e aplicação transacional de relocations REL selecionadas.
- Relocations iniciais: R_ARM_RELATIVE, ABS32, REL32, GLOB_DAT, JUMP_SLOT, TLS_DTPMOD32, TLS_DTPOFF32; TLS por blocos independentes por thread, preservação do bit Thumb e consulta PT_ARM_EXIDX.
- Criada API opt-in no TitanNativeLoader com os 14 nomes de bibliotecas do Clash Royale; o caminho legado so_util permanece intacto. A rota nova não executa constructors nem JNI_OnLoad.
- Self-test host e build/teste ARMHF-QEMU adicionados ao Actions. A aprovação da CI será registrada após a execução.
- Limites: sem RELA/RELR, Android packed relocations, symbol versions, IFUNC/COPY/TLSDESC, branch relocations de instrução, unwinder completo ou TCB real do Bionic. Imports fortes ainda exigem provedores guest-PCS.
- Inventário das relocation types reais e execução no R36S continuam pendentes; os 14 .so binários originais ainda não foram fornecidos ao ambiente.

## Próximos bloqueios do linker

- Obter/extrair o split oficial `config.armeabi_v7a.apk` e executar `inventory-arm32-elf.py` sobre as 14 bibliotecas reais; confirmar por hash e relatório a matriz de relocations e dynamic tags por módulo.
- Implementar os tipos de relocation ainda presentes no inventário real, incluindo eventuais formatos compactados, versões de símbolos e relocations de instruções ARM/Thumb, com fixtures positivas/negativas.
- Ligar TLS ao TCB/thread pointer Android real e implementar unwind efetivo sobre EXIDX.
- Construir os provedores guest-PCS completos exigidos pelos imports fortes e só então testar a rota opt-in nos módulos reais, sem executar JNI_OnLoad/constructors prematuramente.
- Ainda faltam ART/Framework/Binder, EGL/GLES, áudio, input/touch e validação física; nenhum APK oficial é executado por esta build.

## Linker ARM32 — primeira ferramenta

- Adicionada a ferramenta `scripts/inventory-arm32-elf.py`: gera inventário reproduzível de cada `.so`, hash, ELF header, PT_LOAD/TLS/EXIDX, tags dinâmicas, DT_NEEDED, relocations, símbolos indefinidos/exports e resumo de versões.
- Self-test do parser incluído no CI; o relatório real dos 14 módulos oficiais ainda depende de executar a ferramenta sobre os arquivos `.so` extraídos do split original. Nenhuma relocation foi aplicada nesta entrega.

## Próxima etapa de runtime

O plano do linker dinâmico ARM32 foi documentado em docs/ARM32-LINKER-PLAN.md. A implementação deverá começar depois da estabilização/validação do pacote, usando inventário de relocations e símbolos dos módulos oficiais da versão exata do APK. Parser e grafo de dependências existentes não equivalem a um linker completo.

## Histórico de builds





- Build 38/100: adicionados `inet_pton` e `inet_ntop` para conversão textual IPv4/IPv6; testes de loopback, endereços inválidos e conversão reversa; CI #46319855875, #46319872509 e #46319889091 aprovados.
- Build 37/100: adicionados `getaddrinfo`, `freeaddrinfo`, `getnameinfo` e `gai_strerror`, encaminhando resolução de nomes ao resolver do host; teste de resolução `localhost` e conversão numérica sem depender de DNS externo; CI #46319804260, #46319821286 e #46319833779 aprovados.








- Build 28/100: `fsync` e `fdatasync` agora encaminham stdin/stdout/stderr ao descritor host correspondente, preservando os resultados nativos do sistema; testes garantem que FDs padrão não sejam confundidos com `EBADF`; CI #46319068108, #46319078891 e #46319105201 aprovados.
- Build 27/100: `pread` e `pwrite` agora encaminham stdin/stdout/stderr ao host, preservando a semântica nativa do kernel; testes de I/O posicional sem efeitos com comprimento zero; CI #46319043959, #46319054808 e #46319105201 aprovados.
- Build 26/100: `dup`, `dup2` e `lseek` agora aceitam stdin/stdout/stderr como origem, mantendo destinos duplicados no espaço virtual; testes de duplicação e comportamento `lseek` sem tratar pipe/terminal como FD inválido; CI #46319002455, #46319012971 e #46319021479 aprovados.
- Build 25/100: `fstat` agora aceita stdin/stdout/stderr além dos descritores virtuais; teste de metadados do stdout. CI #46318935786, #46318944339 e #46318958461 aprovados.
- Build 24/100: ampliado `fcntl` para aceitar stdin/stdout/stderr diretamente, preservando duplicação para o espaço de FDs virtuais; testes de `F_GETFL`, `F_GETFD` e `F_DUPFD` no stdout. CI #46318867932, #46318887664 e #46318896756 aprovados.

- Build 103/100: parser `DT_NEEDED` integrado ao loader; resolução recursiva com deduplicação, detecção de ciclos/ausências e ordem topológica antes do mapeamento. Testes host e ARMHF/QEMU adicionados; CI #648 aprovado para integração inicial; revisão final com provedores Android externos em CI #652. Ainda não comprova linker Bionic completo, ART ou APK real.\n- Build 102/100: adicionado parser limitado de `DT_NEEDED` para ELF32 ARM, com validação de `PT_DYNAMIC`, `DT_STRTAB`, offsets, terminadores, nomes e duplicatas; testes host e ARMHF/QEMU adicionados. CI #637 aprovado; parser fornece metadados ELF validados para a Build 103.\n- Build 101/100: preflight Bionic ARM32 exige `libc.so`, `libm.so`, `libdl.so`, `liblog.so`, `libandroid.so`, `libart.so` e `libandroid_runtime.so`; CI #627 aprovado; ainda não carrega Bionic nem inicia ART.\n- Build 98/100: após identificar a interface DRM, o probe consulta `DRM_IOCTL_GET_CAP` para dumb buffers, PRIME, syncobj e syncobj timeline; a máscara só registra respostas bem-sucedidas com valor não zero. Teste host e ARMHF/QEMU pendentes; isso não comprova GLES/Vulkan nem funcionamento no R36S.
- Build 97/100: o relatório separa nós gráficos presentes de nós com permissões de leitura e escrita para o processo (gpu_rw_devices). Testes usam /dev/null via symlink para caracterizar acesso permitido e arquivos regulares para assegurar que não sejam considerados nós. CI pendente.

## Concluído nesta etapa
- Build 95/100: probe DRM consulta `DRM_IOCTL_VERSION` em card/render nodes e framebuffer consulta `FBIOGET_FSCREENINFO`/`FBIOGET_VSCREENINFO`; máscara de respostas é separada da presença dos nós. Fixture com `/dev/null` confirma rejeição dos ioctls. CI #601 aprovado; não comprova aceleração 3D, Vulkan ou funcionamento no R36S.
- Build 94/100: a enumeração de nós gráficos agora exige dispositivo de caractere. Arquivos comuns nomeados mali0, renderD128 e fb0 são rejeitados; tipo de nó não prova aceleração. CI #599 aprovado; sem validação de OpenGL ES/Vulkan ou teste físico.
- Build 93/100: o diagnóstico Binder agora só marca um endpoint como dispositivo quando o caminho resolve para um dispositivo de caractere; o ioctl também só é tentado nesses nós. Testes cobrem /dev/null via symlink (dispositivo de caractere, mas não Binder), arquivos regulares e symlink para arquivo comum. CI #598 aprovado; não prova boot Android nem execução no R36S.
- Build 92/100: o gate `kernel_host_candidate` agora exige resposta positiva ao `BINDER_VERSION` nos três contextos (`/dev/binder`, `/dev/hwbinder` e `/dev/vndbinder`), não apenas no Binder principal. Fixtures com arquivos regulares continuam reprovando o gate; isso reduz falsos positivos, mas não comprova inicialização de ART/Framework nem teste físico.
- Build 89/100: diagnóstico agora lê limites e uso efetivo de memória dos cgroups v2 (`memory.max/current`) e v1 (`memory.limit_in_bytes/usage_in_bytes`), tratando `max` e sentinelas ilimitadas como ausência de limite; teste com fixture confirma limite de 256 MiB e uso de 1 MiB. CI #46424189680 aprovado; ainda não equivale a medir o R36S físico.\n- Build 90/100: adicionada consulta real `BINDER_VERSION` por ioctl nos nós Binder visíveis. O relatório distingue nós existentes/com permissão de um driver que responde ao handshake UAPI. CI #46424831636 aprovado; exige execução no R36S para comprovar o driver do aparelho.\n- Build 91/100: o indicador `kernel_host_candidate` agora exige resposta positiva ao `BINDER_VERSION` no nó `/dev/binder`, além de permissões, namespaces, memória e dispositivos. Fixtures com arquivos comuns não podem mais ser classificados como host Android candidato apenas por imitar nomes de dispositivos. Em validação CI; não comprova boot do Android.\n- Build 88/100: criado titan-android-host-probe, diagnóstico somente leitura que verifica os três contextos Binder e permissões R/W, Ashmem/memfd, namespaces, cgroups, RAM/swap e nós gráficos; integrado ao pacote SD e ao script de diagnóstico. Suíte host, cross-compile ARMHF e teste QEMU aprovados; workflows #46333043146, #46333054916, #46333112208 e #46333134021 aprovados. Não representa boot de ART/Framework nem teste físico no R36S.
- Build 87/100: teste de cancelamento de `sem_timedwait`: cancela um waiter com prazo futuro, exige `PTHREAD_CANCELED` e confirma que um token publicado depois continua consumível; CI #46332161624 aprovado.
- Build 86/100: teste de cancelamento de `sem_wait`: waiter bloqueado termina como `PTHREAD_CANCELED`, e o token publicado depois permanece disponível para `sem_trywait`; CI #46331983716 aprovado.
- Build 85/100: `pthread_once` restaura o estado não inicializado quando a thread do inicializador é cancelada, acordando waiters para permitir retry; teste confirma `PTHREAD_CANCELED` e inicialização posterior. CI #46331666004 aprovado.
- Build 84/100: `tls_lookup` rejeita handles TLS com bits superiores fora do formato de 8 bits de slot + 16 bits de geração; testes impedem leitura/escrita com identificadores malformados. CI #46330815194, #46330804420 e #46330792947 aprovados.
- Build 83/100: validada a reutilização de slot TLS após exclusão; o identificador antigo permanece inválido e não lê nem sobrescreve o valor da nova chave. CI #46330351010 aprovado.
- Build 82/100: teste de `pthread_key_delete` enquanto outra thread ainda possui um valor associado; a exclusão impede a execução posterior do destrutor quando a thread termina. CI #46328782356 aprovado.
- Build 81/100: adicionado `pthread_exit` guest, encaminhado ao host; o cleanup handler executa destructors TLS e libera o slot guest antes de `pthread_join` receber o valor de saída. CI #46328020619 aprovado.
- Build 80/100: adicionados `__cxa_atexit` e `__cxa_finalize` com registro global, filtragem por DSO e execução LIFO fora do lock; handlers reentrantes testados; CI #46327798667 aprovado.
- Build 75/100: ampliados testes de `__cxa_thread_atexit_impl` para destructor reentrante durante execução de outro; LIFO verificado; CI #46326762695 e docs #46326775168 aprovados.
- Build 76/100: adicionados `__cxa_guard_acquire/release/abort` com tabela de guard objects; teste de inicializador único concorrente, release, abort/retry e argumentos nulos; CI #46327067726 aprovado.
- Build 77/100: testes de isolamento entre listas TLS de workers distintos; callbacks idênticos com objetos diferentes executam uma vez por thread; CI #46327168902 e docs #46327178698 aprovados.
- Build 78/100: teste de cancelamento com destructor TLS reentrante; cleanup drena ambos em ordem LIFO; CI #46327346082 e docs #46327355345 aprovados.
- Build 79/100: teste de iteração de destrutor `pthread_key` com callback que repovoa a mesma chave e é chamado novamente antes de `join`; CI #46327534769 e docs #46327547506 aprovados.
- Build 78/100: teste de cancelamento de worker durante execução contínua, em que um destrutor TLS registra outro destrutor reentrante; confirma que o cleanup de cancelamento drena ambos em ordem LIFO. CI #46327346082 aprovado após correção da asserção de ordem.
- Build 72/100: adicionados `pthread_attr_setscope/getscope`; `PTHREAD_SCOPE_SYSTEM` aceito e `PTHREAD_SCOPE_PROCESS` rejeitado com `ENOTSUP`; testes de default, set/get e argumentos inválidos; CI #46326300606 aprovado.
- Build 73/100: adicionados `pthread_attr_setaffinity_np/getaffinity_np`; round-trip da máscara de CPUs permitidas pelo runner e validação de argumentos; CI #46326402251 aprovado.
- Build 74/100: adicionados `__cxa_thread_atexit_impl` e alias `__cxa_thread_atexit`; destructors C++ registrados por thread e executados em LIFO no retorno normal/cancelamento; DSO unload com destructors pendentes explicitamente fora do escopo; CI #46326658010 aprovado.
- Build 71/100: adicionado `pthread_kill` com tradução do ID guest para a thread host; testes de `sig=0` para thread atual, ID inexistente e sinal inválido; correção de declaração com `<signal.h>`; CI #46326112046 aprovado.
- Build 70/100: adicionados `pthread_rwlockattr_init/destroy`, `pthread_rwlockattr_getpshared/setpshared`; `pthread_rwlock_init` aceita atributos guest traduzidos e rejeita `PTHREAD_PROCESS_SHARED`; testes de defaults, atributos inválidos e ciclo de vida; CI #46325886478 aprovado.
- Build 69/100: adicionado `pthread_getcpuclockid`; IDs guest traduzidos para threads host e clock ID consumido com `clock_gettime`; testes de thread atual, clock válido, ID inexistente e ponteiro nulo; CI #46325721750 aprovado.
- Build 68/100: adicionados `pthread_attr_getstack` e `pthread_attr_setstack`; consulta stack da thread principal via `pthread_getattr_np`, configura stack externa alinhada e valida endereço/tamanho e entradas inválidas; CI #46325583886 aprovado.
- Build 67/100: adicionado `pthread_getattr_np` para threads guest gerenciadas, preenchendo a tabela de atributos host; testes de stack size e guard size na thread principal e worker, thread inexistente e reutilização do objeto guest; CI #46325432285 aprovado.
- Build 66/100: adicionadas `pthread_mutexattr_set/getprotocol`, `pthread_mutexattr_set/getprioceiling`, `pthread_mutex_getprioceiling` e `pthread_mutex_setprioceiling`; testes de protocolo padrão, ceiling, argumentos inválidos e mutex sem protocolo PROTECT; CI #46325175914 aprovado.
- Build 65/100: adicionados `sem_init/destroy/wait/trywait/timedwait/post/getvalue`; semáforos guest mapeados para tabela host, `pshared` rejeitado com `ENOTSUP` e espera fora do registry lock; testes de EAGAIN, timeout, contador e sincronização de worker; CI final #46324977562 aprovado após correção do código de erro para objeto nulo.
- Build 64/100: adicionados `pthread_cancel`, `pthread_testcancel`, `pthread_setcancelstate` e `pthread_setcanceltype`; cleanup handler libera o slot guest em retorno, `pthread_exit` ou cancelamento; testes de cancelamento cooperativo, estados/tipos, `PTHREAD_CANCELED` e ID inexistente; CI #46324750426 aprovado.
- Build 63/100: adicionados atributos de mutex robusto e `pthread_mutex_consistent`; teste host comprova owner-death, `EOWNERDEAD` e recuperação. O QEMU user-mode retornou `ETIMEDOUT`, então somente o subteste de owner-death foi pulado no ARMHF emulado, com aviso explícito; restante da suíte ARMHF/QEMU e pacote passaram; CI #46324544642 aprovado. Execução física no R36S ainda pendente.
- Build 62/100: adicionados `pthread_barrierattr_*` e `pthread_barrier_init/destroy/wait`; barreira guest traduzida para host, `PTHREAD_PROCESS_SHARED` retorna `ENOTSUP` e wait bloqueia fora do registry lock; teste de duas threads e retorno serial; CI #46323969296 aprovado.
- Build 61/100: adicionados `pthread_spin_*` (init/destroy/lock/trylock/unlock); tabela host separada, `PTHREAD_PROCESS_SHARED` retorna `ENOTSUP` e lock libera o registry antes de bloquear; testes de ocupado/livre, concorrência com worker e ciclo de vida; CI #46323766616 aprovado.
- Build 60/100: adicionados `pthread_getschedparam`, `pthread_setschedparam`, `pthread_setschedprio` e `sched_yield`; IDs guest traduzidos para threads host gerenciadas; testes de policy/prioridade padrão, SCHED_OTHER, prioridade inválida, ponteiros nulos, IDs inexistentes e yield; CI #46323613460 aprovado.
- Build 58/100: adicionada tabela guest de `pthread_mutexattr_t`; `pthread_mutex_init` aceita atributos traduzidos; implementados init/destroy e get/set de type e pshared; testes de mutex recursivo, error-checking, defaults e rejeição de process-shared; CI código #46323131880 e suíte host/ARMHF/QEMU #46323287766 aprovados.
- Build 57/100: adicionadas APIs guest `pthread_rwlock_*` para init/destroy, read/write, try/timed lock e unlock; estado em tabela host separada. Operações bloqueantes liberam o registry lock antes de esperar; teste concorrente com leitor e escritor verifica que `unlock` não fica bloqueado; CI de código #46322921744 e suíte host/ARMHF/QEMU #46322969667 aprovados.
- Build 56/100: ampliadas APIs guest de `pthread_attr_t` com stack size, guard size, scheduling policy/parameters e inherit-sched; testes de defaults, set/get, limites e parâmetros inválidos; CI de código #46322684206 e suíte host/ARMHF/QEMU #46322709748 aprovados.
- Build 55/100: adicionada tabela guest de `pthread_attr_t` com init/destroy e get/set detach state; `pthread_create` aceita atributos inicializados, incluindo threads detached; testes de estado padrão, estado detached, criação e entradas inválidas; CI de código #46322481220 e suíte host/ARMHF/QEMU #46322549516 aprovados.
- Build 54/100: adicionados `pthread_setname_np` e `pthread_getname_np`; IDs guest traduzidos para threads host, incluindo thread atual e workers gerenciados; testes de nome principal, nome de worker, buffer curto, nome longo e ID inexistente; CI de código #46322309171 e suíte host/ARMHF/QEMU #46322329649 aprovados.
- Build 53/100: adicionados `mlock`, `munlock` e `mincore`; testes de bloqueio de página mapeada, residência da página, alinhamento inválido e vetor nulo; CI de código #46322139361 e suíte host/ARMHF/QEMU #46322152274 aprovados.
- Build 52/100: adicionado `mremap` com suporte validado a `MREMAP_MAYMOVE` e `MREMAP_FIXED`; testes de crescimento preservando conteúdo, relocação fixa e rejeição de flags/argumentos inválidos; CI de código #46322013996 e suíte host/ARMHF/QEMU #46322028557 aprovados.
- Build 51/100: adicionados `sysconf` e `getpagesize`; ampliada a capacidade da tabela de símbolos para 384 após a contagem atingir 258 e truncar exports pthread. Testes `_SC_PAGESIZE`, `_SC_OPEN_MAX` e selector inválido. CI #46321850623 e #46321862678 aprovados.
- Build 50/100: adicionados `mmap`, `mmap64`, `mmap2`, `munmap`, `mprotect`, `msync` e `madvise`; testes de mapeamento anônimo/arquivo, sync, proteção e offsets ARM32. CI #46321850623 e #46321862678 aprovados.
- Build 49/100: adicionado `memfd_create` e suporte de `fcntl` a `F_GET_SEALS`/`F_ADD_SEALS`; host testou criação, leitura, `CLOEXEC` e seals; ARMHF/QEMU registrou `ENOSYS` como limitação do emulador e seguiu sem simular a syscall. CI #46321850623 e #46321862678 aprovados.
- Build 23/100: adicionada a função `isatty` para descritores padrão e virtuais; testes para arquivo regular (`ENOTTY`) e descritor inválido (`EBADF`); CI #46318698984, #46318713324 e #46318724795 aprovados.
- Build 22/100: endurecida a validação de `readv` e `writev`: rejeita `iovcnt` negativo ou acima de `IOV_MAX` (`EINVAL`) e vetor nulo com contagem positiva (`EFAULT`); testes para contagem zero, limites e argumentos inválidos; CI #46318419432, #46318435402 e #46318448614 aprovados.
- Build 21/100: adicionados `readv` e `writev` para descritores virtuais, preservando a separação entre FDs guest e host; testes de vetores múltiplos, conteúdo e FD inválido; CI #46318156787, #46318160507 e #46318164065 aprovados.
- Build 20/100: adicionados `link`, `linkat` e `renameat2`; `linkat` aceita somente `AT_FDCWD` e flags zero, mantendo ambos os caminhos dentro do sandbox; `renameat2` aceita somente flags zero e delega à operação sandboxada `renameat`. Testes de hard links, flags, dirfd e traversal; CI #46317913455 e #46317929680 aprovados.
- Build 19/100: adicionados `mkdirat`, `unlinkat` e `renameat`, limitados a `AT_FDCWD` e caminhos resolvidos dentro do sandbox; `unlinkat` aceita somente flags zero ou `AT_REMOVEDIR`. Capacidade da tabela global de símbolos ampliada de 192 para 256. CI #46317562569 e #46317580119 aprovados.\n- Build 18/100: adicionados `fstatat` e `fstatat64` com ABI `TitanAndroidStat32`; aceita apenas `AT_FDCWD` e flags zero ou `AT_SYMLINK_NOFOLLOW`. Mantém rejeição de symlink final (`ELOOP`) para impedir escape do sandbox; CI #46317170736 aprovado.
- Build 17/100: adicionado `fchmodat` restrito a `AT_FDCWD` e flags zero; reutiliza `chmod` sandboxed, rejeitando traversal e symlink final. Testes de sucesso, dirfd inválido, flags não suportadas, traversal e symlink; CI #46316163041 aprovado.
- Build 16/100: adicionado `chmod` para alterar permissões por caminho; o destino final é aberto com `O_NOFOLLOW` antes de aplicar `fchmod`, mantendo a operação dentro do sandbox e rejeitando symlinks finais. Máscara de modo validada e testes de permissões, traversal, symlink e argumento inválido; CI #46314304044 aprovado.
- Build 1/100: `access()` agora abre o objeto final com `O_PATH|O_NOFOLLOW`, rejeita symlink final e usa `faccessat2(AT_EMPTY_PATH)` para verificar o descritor fixado, evitando seguir um link trocado após a validação. Em kernels sem suporte a essa interface, falha fechado com `EOPNOTSUPP`.
- Build 1/100: autoteste do filesystem cobre symlink final apontando para fora do sandbox; CI #285 aprovado, incluindo teste ARMHF/QEMU.
- Build 2/100: adicionados `pread/pread64/pwrite/pwrite64` com FD virtual isolado e testes para leitura/escrita posicional sem alterar o offset compartilhado; execuções de CI concluídas com sucesso.
- Build 3/100: adicionados `dup/dup2` restritos à tabela de FDs virtuais; testes verificam compartilhamento de offset, substituição segura e fechamento independente; três execuções de CI aprovadas.
- Build 4/100: adicionados `fdatasync/fchmod` restritos a FDs virtuais, com validação de máscara de permissões e testes de descritor inválido; quatro execuções de CI aprovadas.
- Build 5/100: adicionada estrutura explícita `TitanAndroidStat32` baseada no ABI Bionic ARM32 e exports `stat/stat64/lstat/lstat64/fstat/fstat64`; testes de conversão, sandbox, symlink e FD inválido; cinco execuções corrigidas de CI aprovadas.
- Build 6/100: adicionados `opendir/readdir/readdir64/closedir` com handles virtuais geracionais, conversão para `TitanAndroidDirent32`, limite de 32 streams e fechamento no shutdown; testes de enumeração, EOF, traversal e handles stale; CI #46308981627 aprovado; ainda não testado no R36S físico.
- Build 7/100: adicionados `rewinddir/telldir/seekdir` sobre handles virtuais; testes de cookies de posição, rewind, seek e rejeição de handles stale; CI #46310040550 aprovado (host JNI, ARMHF cross-compile e pacote DarkLauncher); ainda não testado no R36S físico.
- Build 8/100: adicionado `fcntl` limitado a FDs virtuais, com `F_GETFL`, `F_SETFL` (somente flags mutáveis) e `F_DUPFD`; CI #46310669750 aprovado.
- Build 9/100: ampliado `fcntl` com `F_GETFD`, `F_SETFD` (somente `FD_CLOEXEC`) e `F_DUPFD_CLOEXEC`; testes de flags e duplicação CLOEXEC; CI #46311317580 aprovado.
- Build 10/100: adicionados `truncate/truncate64` para truncar arquivos por caminho dentro do sandbox, com `O_NOFOLLOW`, rejeição de caminhos fora da raiz e testes de tamanho, comprimento negativo, traversal e symlink final; CI #46311714686 aprovado.
- Build 11/100: testes adicionais para `mkdir`, `rename`, `unlink` e `rmdir`, cobrindo operações dentro do sandbox, rejeição de traversal e remoção segura de symlink final com `unlinkat`; CI #46312083625 aprovado.
- Build 12/100: adicionado `ftruncate64` para ABI guest ARM32 e testes de truncamento por descritor, incluindo tamanho acima de 2 GiB, tamanho negativo e FD inválido; CI #46312276818 aprovado.
- Build 13/100: adicionado `faccessat` restrito a `AT_FDCWD` e flags zero, reutilizando a validação de permissões e o confinamento do sandbox; testes de acesso, traversal, symlink final e argumentos inválidos; CI #46312540469 aprovado.
- Build 14/100: adicionados `readlink` e `readlinkat`, com resolução confinada ao sandbox e teste de leitura do destino textual sem seguir o link; CI #46312908190 aprovado.
- Build 15/100: adicionados `symlink` e `symlinkat` para criar links simbólicos em destinos dentro do sandbox; o alvo é armazenado literalmente e `symlinkat` aceita somente `AT_FDCWD`. Testes de leitura posterior, duplicidade, traversal e dirfd inválido; CI #46313475905 aprovado.
- Tela de seleção com cards para Clash Royale e Brawl Stars.
- Tela de importação que detecta arquivos `.apk`, `.xapk` e `.apkm` em `./imports/`, associados pelo nome do arquivo (`clash`/`royale` e `brawl`/`stars`).
- Diagnóstico somente leitura para detectar interfaces de rede Wi-Fi `wlan*`/`wl*`.
- Interface SDL2 com tela inicial, detalhes por jogo e tela de controles.
- Navegação SDL GameController por D-pad, A, B, START e BACK.
- Adaptador de runtime separado: bloqueia a inicialização enquanto Android ART/runtime não estiver instalado.
- Perfis separados para Clash Royale e Brawl Stars.
- Perfis conceituais de controles para tap/deploy e dual-stick.
- Diagnóstico read-only para kernel, memória, GPU, input e bibliotecas do R36S.
- Código antigo do TitanRuntime migrado para `source/TitanRuntime/`, com documentação, headers, loader ELF, ABI JNI parcial, testes e patch so_util.
- Autoteste JNI no host: aprovado no GitHub Actions.
- Compilação ARMHF do launcher SDL2: aprovada no GitHub Actions.
- Compilação ARMHF dos objetos de código antigo Titan: aprovada no GitHub Actions.
- Binário ELF32 ARM EABI5 hard-float gerado e verificado com readelf.
- Pacote ZIP do launcher publicado como artefato do GitHub Actions.

## Estado real / sem promessas falsas
- Binário ARMHF do launcher: compilado; ainda não testado no R36S físico.
- ABI do binário: ELF32 ARM, EABI5, hard-float, ARMv7-A/VFPv3-D16.
- Compatibilidade GLIBC: o workflow verificou o teto configurado de GLIBC 2.30.
- Fontes TitanRuntime: compilam como objetos e o autoteste JNI host passa; o runtime antigo não foi linkado como executável completo nesta etapa.
- Arquivo binário auxiliar antigo `vendor/armhf-stage1-support.zip.b64`: intencionalmente não migrado; estava excluído pelo .gitignore original e contém objetos pré-compilados opacos.
- Execução no R36S: não testada.
- Controles por toque nos jogos: não implementados.
- APK oficial Clash Royale 160402017: análise estática ARM32 concluída; 14 bibliotecas mapeadas, dependências ELF e exports JNI iniciais documentados.
- ABI das bibliotecas Android ARM32: EABI5 com flag soft-float (0x05000200), diferente do launcher ArkOS ARMHF hard-float; exige fronteira de ABI antes de chamadas diretas.
- Loader Titan legado: ainda está configurado para o protótipo offline (libfmod.so, libg.so, liboffline.so); não carrega o conjunto oficial do Clash Royale.
- APKs oficiais online: não executáveis ainda; falta runtime Android compatível.
- Runtime Titan anterior: loader ELF/JNI parcial, não é Android ART e não executa os APKs oficiais.

- Preflight ART ARM32: validação estrutural de ELF32 little-endian ARM EABI5, bibliotecas ET_DYN, assinaturas ZIP dos JARs e distinção entre componentes ausentes/inválidos; testes host/QEMU pendentes nesta revisão.

## Próxima sequência
1. Instalar/testar o pacote no R36S e confirmar SDL2/ABI/GLIBC.
2. Executar o diagnóstico no aparelho e avaliar kernel, GPU, memória e input.
3. Obter e validar uma imagem Android ARM32 compatível (não incluída no pacote) e verificar a árvore completa de dependências do ART/Bionic.
4. Implementar um guest Android separado com linker, Binder e serviços mínimos; o preflight atual não inicia ART.
5. Manter Launch desabilitado até validação real.
6. Implementar touch bridge somente se houver mecanismo suportado e testável.

## Estado atualizado — Build 106 em validação

- Build 105: aprovada no GitHub Actions #670; validação de destinos `r_offset` em segmentos `PT_LOAD`.
- Build 106: auditor agora rejeita intervalos sobrepostos entre `DT_REL` e `DT_JMPREL`; CI pendente. O backend `so_util` ainda não foi integrado/validado nesta CI.

- Build 104: auditor estrutural de relocations ARM32 aprovado no GitHub Actions #663.\n- Build 105: auditor rejeita relocations cujo destino não está coberto por segmento `PT_LOAD`; testes de alvo inválido adicionados. CI em andamento.\n- Aplicação efetiva das relocations continua no backend `so_util`; ainda não há comprovação de carregamento das bibliotecas oficiais do Clash Royale.

## Histórico — Build 104\n

- Build 103: grafo recursivo e integração ao loader aprovados no GitHub Actions #653.
- Build 104: auditor estrutural de relocations ARM32 `DT_REL`/`DT_JMPREL` integrado antes do mapeamento ELF.
- O backend `so_util` ainda é responsável por aplicar relocations; a implementação completa do linker Bionic não está concluída.
- Testes host e ARMHF/QEMU da Build 104 aguardam CI.