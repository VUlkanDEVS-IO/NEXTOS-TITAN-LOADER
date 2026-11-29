# Estado do projeto

Atualizado em 2026-11-29. Progresso incremental: Build 23/100 aprovada; Builds 24 e 25/100 aprovadas; Builds 26, 27 e 28/100 aprovadas; Builds 29 e 30/100 aprovadas; Build 31/100 aprovada; Build 32/100 em validação.

## Em validação
- Build 50/100: adicionados `mmap`, `mmap64`, `mmap2`, `munmap`, `mprotect`, `msync` e `madvise`; mapeamentos de arquivos traduzem FDs guest para host. Testes de mapeamento anônimo e de arquivo, sync, proteção, offset 64-bit e offset em páginas ARM32. CI pendente.
- Build 49/100: adicionado `memfd_create` com descritores virtuais e suporte de `fcntl` a `F_GET_SEALS`/`F_ADD_SEALS`; testes de escrita/leitura, `MFD_CLOEXEC`, seal de redução, flags inválidas e nome nulo. CI pendente.
- Build 48/100: adicionados `inotify_init`, `inotify_init1`, `inotify_add_watch` e `inotify_rm_watch`; o caminho guest é resolvido dentro do sandbox e o objeto final é fixado por FD antes de criar o watch. Testes de evento `IN_CREATE`, `IN_DONT_FOLLOW`, FDs e caminhos inválidos, e flags. CI pendente.
- Build 47/100: adicionados `timerfd_create`, `timerfd_settime` e `timerfd_gettime` com FDs virtuais; testes de flags, timer one-shot, leitura de expirações e argumentos inválidos. CI pendente.
- Build 46/100: adicionados `epoll_create`, `epoll_create1`, `epoll_ctl` e `epoll_wait` para FDs guest; testes de prontidão de pipe, transporte do campo `data`, `EPOLL_CLOEXEC`, remoção do registro e entradas inválidas. CI pendente.
- Build 45/100: adicionados `eventfd` e `eventfd2` com descritores virtuais; testes de contador, `EFD_NONBLOCK`, `EFD_CLOEXEC`, semântica `EFD_SEMAPHORE` e flags inválidas. CI pendente.
- Build 44/100: adicionados `sendmsg` e `recvmsg` com tradução segura de descritores guest e estrutura de mensagem compatível com ARM32; testes de dois vetores, transferência stream, `MSG_DONTWAIT`, FD inválido e mensagem nula. CI pendente.

- Build 38/100: adicionados `inet_pton` e `inet_ntop` para conversão textual IPv4/IPv6; testes de loopback, endereços inválidos e conversão reversa; CI #46319855875, #46319872509 e #46319889091 aprovados.
- Build 37/100: adicionados `getaddrinfo`, `freeaddrinfo`, `getnameinfo` e `gai_strerror`, encaminhando resolução de nomes ao resolver do host; teste de resolução `localhost` e conversão numérica sem depender de DNS externo; CI #46319804260, #46319821286 e #46319833779 aprovados.
- Build 36/100: adicionados `setsockopt`, `getsockopt` e `shutdown` com tradução dos FDs guest; testes de `SO_KEEPALIVE`, `TCP_NODELAY`, validação do ponteiro de tamanho e encerramento de meia conexão TCP. CI pendente.




- Build 31/100: adicionado `socketpair` restrito a `AF_UNIX`, usando alocação atômica de dois descritores virtuais reutilizável com `pipe`/`pipe2`; testes de comunicação bidirecional, `SOCK_NONBLOCK`, `SOCK_CLOEXEC` e rejeição de domínio/tipo/ponteiro inválidos. CI pendente.

- Build 29/100: implementados `pipe` e `pipe2` com alocação atômica dos dois FDs virtuais; testes de transferência de dados, `O_NONBLOCK`, `O_CLOEXEC`, flags inválidas e ponteiro nulo. CI da implementação #46319147013 e documentação #46319172403 aprovados; CI de testes #46319164180 pendente.
- Build 28/100: `fsync` e `fdatasync` agora encaminham stdin/stdout/stderr ao descritor host correspondente, preservando os resultados nativos do sistema; testes garantem que FDs padrão não sejam confundidos com `EBADF`; CI #46319068108, #46319078891 e #46319105201 aprovados.
- Build 27/100: `pread` e `pwrite` agora encaminham stdin/stdout/stderr ao host, preservando a semântica nativa do kernel; testes de I/O posicional sem efeitos com comprimento zero; CI #46319043959, #46319054808 e #46319105201 aprovados.
- Build 26/100: `dup`, `dup2` e `lseek` agora aceitam stdin/stdout/stderr como origem, mantendo destinos duplicados no espaço virtual; testes de duplicação e comportamento `lseek` sem tratar pipe/terminal como FD inválido; CI #46319002455, #46319012971 e #46319021479 aprovados.
- Build 25/100: `fstat` agora aceita stdin/stdout/stderr além dos descritores virtuais; teste de metadados do stdout. CI #46318935786, #46318944339 e #46318958461 aprovados.
- Build 24/100: ampliado `fcntl` para aceitar stdin/stdout/stderr diretamente, preservando duplicação para o espaço de FDs virtuais; testes de `F_GETFL`, `F_GETFD` e `F_DUPFD` no stdout. CI #46318867932, #46318887664 e #46318896756 aprovados.

## Concluído nesta etapa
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
