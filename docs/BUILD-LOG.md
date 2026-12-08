## Build 719 — correção do validador do arquivo ZIP (em andamento)

- Corrigido o último teste do ZIP para procurar a entrada no caminho correto `roms/ports/`, consistente com a montagem do pacote e com o layout ArkOS.
- A falha da Actions #959 foi um erro do próprio validador: ele verificava `ports/` dentro do ZIP, embora o empacotador tivesse criado `roms/ports/`. A compilação e os testes anteriores haviam passado.
- Esta alteração corrige somente o teste de empacotamento. **Não implementa ART, Android Framework, serviços Binder ou execução do Clash Royale.**
- O ZIP desta etapa continua sendo interno e experimental; não é a entrega para instalar no R36S.

## Build 718 — pacote interno de validação física (não é release jogável)

- Foi criada uma entrada de diagnóstico para coletar dados do R36S, mas ela não atende ao formato final solicitado pelo usuário e não deve ser tratada como port jogável.
- Os probes compilam e verificam recursos isolados; não iniciam ART, Zygote, Android Framework ou APK.
- A entrega final deverá ser um único ZIP com o port completo dentro de `roms/ports/`, sem exigir diagnóstico, comandos ou preparação manual no aparelho.

## Build 697 — provider zlib guest-PCS (CI aprovado)

- Adicionado `titan_guest_zlib.c` e o header `titan_guest_zlib.h`, com 30 exports funcionais sobre zlib: `zlibVersion`, `deflateInit_`/`deflateInit2_`, `deflate`/end/reset/copy/params/dictionary/bound, equivalentes principais de inflate, `compress`/`compress2`/`uncompress`/`uncompress2`, CRC32, Adler32 e funções auxiliares.
- A ABI ARM32 é verificada em compilação: `z_stream` de 56 bytes e offsets dos 14 campos. O provider só é anexado ao catálogo ARM32 quando `zlibVersion()` é exatamente 1.2.11; em caso de incompatibilidade, a tabela base continua disponível, mas símbolos zlib ficam ausentes e o linker deve falhar fechado.
- Os wrappers de inicialização validam versão principal e tamanho do stream antes de chamar a implementação zlib real; nenhuma função de sucesso artificial foi adicionada.
- Testes exercitam compressão/descompressão real, streaming deflate/inflate, callbacks guest de alocação/liberação, CRC32 conhecido, Adler32 e rejeição de versão/tamanho incompatíveis.
- CI run 46756787204: host tests, cross-compile ARMHF, testes QEMU com libz.a ARMHF 1.2.11, capturas SDL, montagem do ZIP e validador do pacote concluíram com sucesso.
- Artefatos: `darklauncher-r36s-armhf` ID `15545399626` (97.300 bytes) e `nextos-launcher-screenshots` ID `15545444578` (19.113 bytes), expiração em 2027-03-01.
- O catálogo tem 422 exports no ambiente compatível (392 anteriores + 30 zlib; limite 448). O cruzamento com `symbol-resolution-audit.json` ainda precisa ser reexecutado; por isso não atribuímos redução numérica aos 353 nomes/607 ocorrências ainda registrados após Build 696.
- Não carregou nenhum ELF oficial nem iniciou o APK. Android NDK asset/window, Binder/Framework/ART, EGL/GLES, FMOD, input e teste físico continuam bloqueadores.

## Build 696 — expansão conservadora dos providers ARM32 (CI aprovado)

- Adicionados 39 exports selecionados diretamente dos 392 nomes sem correspondência estática após a Build 695; os novos nomes correspondem a 70 ocorrências de imports no split oficial.
- Inclui strings/memória, `gettid` por `syscall(SYS_gettid)`, `qsort/bsearch` com trampoline AAPCS thread-local e callbacks, 24 wrappers libm, quatro helpers ARM EABI `__aeabi_mem*` e o símbolo de dado `__stack_chk_guard`.
- `__stack_chk_guard` é inicializado por `getrandom(GRND_NONBLOCK)`, com fallback caso não haja entropia disponível.
- A tabela agora valida exatamente 392 exports e tem capacidade 448. Foram ampliados testes para presença de `strdup`, `qsort`, `bsearch`, `acosf`, canary e operações de memória.
- Primeira tentativa de CI falhou por duas causas identificadas e corrigidas: teste antigo ainda exigia 353/384 entries; toolchain ARMHF não declara `gettid()` como libc function, então wrapper passou a usar `SYS_gettid`.
- CI final run 46552434125: rebuild, self-tests do inventário APK/ELF, linker ARM32, Android host, JNI, providers, compilação ARMHF, screenshots, montagem e validação do ZIP para SD concluíram com sucesso.
- Artefatos: `darklauncher-r36s-armhf` ID `15441259665` (97.215 bytes) e `nextos-launcher-screenshots` ID `15441487482` (19.113 bytes), expiração em 2027-03-01.
- A auditoria nominal remanescente cai para 353 nomes (607 ocorrências); isso não equivale a execução do Clash Royale. stdio/FILE, NDK asset/looper, EGL/GLES, Binder/Framework e ART continuam pendentes.

## Build 696 — expansão conservadora dos providers ARM32 (CI pendente)

- Adicionados 39 exports selecionados diretamente dos 392 nomes ainda sem correspondência estática após a Build 695; esses nomes representam 70 ocorrências de imports no split oficial.
- Inclui strings/memória, `gettid`, `qsort/bsearch` com trampoline AAPCS, 24 wrappers libm, helpers ARM EABI `__aeabi_memcpy8`, `__aeabi_memmove8`, `__aeabi_memset4/8` e o símbolo de dado `__stack_chk_guard`.
- `__stack_chk_guard` é inicializado a partir de `getrandom(GRND_NONBLOCK)` e usa fallback para ambiente sem entropia disponível.
- Tabela de providers aumenta para capacidade 448; quantidade esperada depois da expansão: 392 exports únicos.
- Testes novos exercitam cópia/move/set EABI, duplicação de string, qsort/bsearch, acosf e canary.
- Ainda pendente: CI host e ARMHF/QEMU. A lista estática restante cai para 353 nomes (607 ocorrências), mas o jogo não foi iniciado e stdio/FILE, Android NDK, EGL/GLES e ART continuam bloqueadores.

## Build 695 — inventário oficial ARM32 e parsing de versões ELF (CI aprovado)

- Análise estática do XAPK oficial realizada diretamente no PC do usuário; nada foi instalado ou executado.
- Split `config.armeabi_v7a.apk`: 14 ELF ARM32, 2.022 imports indefinidos e 182.038 relocations.
- Todos os cinco tipos de relocation observados já são atendidos pelo subconjunto atual.
- Treze módulos declaram `DT_VERSYM`/`DT_VERNEED`, com versões `LIBC`, `LIBC_N` e `LIBC_O`; o linker passa a validar e associar requisito de versão, SONAME e hash.
- Foram adicionados fixtures positivos/negativos para resolução `LIBC`, bloqueio de versão incompatível e índice VERSYM sem requisito correspondente.
- O bundle `arm32-elf-linker-src.b64.part-00..07` foi atualizado; o SHA-256 esperado pelo workflow mudou para `0c9df39ca492246b493fabbd83fc9c52327428b41555d27e3c6e81eb9a03293d`.
- Restam 677 ocorrências de 392 nomes únicos sem resolução estática conhecida. A implementação de providers Android, EGL/GLES e runtime ART ainda está incompleta.
- CI run 46548558867: rebuild/checksum do bundle, self-test ARM32 ELF linker, Android host probe, JNI ABI, compilação cruzada ARMHF, screenshots SDL, montagem do pacote e validador do ZIP concluíram com sucesso.
- Artefatos: `darklauncher-r36s-armhf` ID `15440735420` (95.953 bytes) e `nextos-launcher-screenshots` ID `15438819743` (19.113 bytes), retenção até 2027-03-01.
- Resultado: suporte experimental a versões ELF aprovado por CI; isto não comprova execução do Clash Royale no R36S. O runtime Android completo e os imports faltantes continuam pendentes.

## Build 693 — tabela de imports Android sem duplicatas e validação completa

- Build 692 revelou um wrapper estático `guest_sched_yield` sem referências após a remoção do export repetido; a Build 693 removeu essa função órfã.
- A tabela de imports agora reúne 353 exports únicos entre os provedores base, filesystem e pthread. Inicialização falha fechado se algum provedor não couber, houver endereço nulo/nome vazio ou nomes repetidos.
- O teste host percorre a tabela completa (353 entradas), valida nomes/endereço únicos e verifica rejeição de backend que tenta sobrescrever `memcpy` ou `__cxa_atexit`.
- CI run 46544786625: self-tests do inventário APK/ELF/runtime, linker ARM32 host, Android host probe, JNI attach/local refs, ART preflight, native loader/provider order, dependências ELF, relocations, providers guest-PCS, filesystem sandbox, pthread/TLS e callbacks; compilação ARMHF e testes ARM32 executados por QEMU. Geração de capturas e validação do ZIP também passaram.
- Artefatos: `darklauncher-r36s-armhf` ID `15438186996`; `nextos-launcher-screenshots` ID `15438636383`. Retenção do Actions: 90 dias, até 2027-03-01.
- Resultado: CI e pacote de desenvolvimento aprovados. Não equivale a teste físico no R36S, não valida o inventário ELF da versão atual do jogo e não significa que o Clash Royale esteja executando.

- Build 106: o auditor rejeita sobreposição entre `DT_REL` e `DT_JMPREL`, evitando que a mesma região de registros seja interpretada/aplicada duas vezes. Fixture válida usa tabelas separadas; teste negativo cobre sobreposição. É validação estrutural, não aplicação de relocations.
- Build 105 (em validação): o auditor ELF ARM32 agora verifica se cada `r_offset` de `DT_REL`/`DT_JMPREL` aponta para uma região coberta por `PT_LOAD`, considerando largura de 1, 2 ou 4 bytes para relocations estreitas/conservadoras. Teste negativo para alvo fora do mapeamento incluído; isso endurece a validação, mas ainda não substitui a aplicação real das relocations pelo backend `so_util`.\n## Build 103/100 — Grafo recursivo de dependências ELF

- Integrado o parser `DT_NEEDED` ao caminho de inicialização do carregador nativo.
- Antes de mapear qualquer biblioteca, o loader percorre recursivamente a closure dos módulos raiz, deduplica dependências compartilhadas e produz uma ordem topológica em pós-ordem (dependências antes dos módulos que as usam).
- Ciclos retornam erro específico; dependências ausentes, ELF inválido, SONAME inseguro e limite de 64 módulos também interrompem o planejamento e limpam a saída.
- O carregador passa a usar o plano validado, mantém o SONAME em armazenamento estável por módulo e amplia a capacidade para 64 bibliotecas.
- Testes cobrem árvore compartilhada, ordem de carregamento, ciclo, dependência ausente e caminho inválido; fixtures do loader agora incluem tabela dinâmica ELF válida. CI executa testes host e ARMHF/QEMU.
- Limitação: isto planeja e ordena o carregamento; não implementa ainda todos os relocations/semântica do linker Bionic, namespaces, symbol versioning, TLS ou inicialização ART/JNI, nem comprova execução no R36S.

## Build 102/100 — Leitura segura de dependências ELF DT_NEEDED

- Adicionado parser para ELF32 little-endian ARM compartilhado, que extrai a lista DT_NEEDED usando PT_DYNAMIC e traduz DT_STRTAB virtual para offset de arquivo por PT_LOAD.
- O parser limita quantidade e tamanho dos SONAMEs, exige DT_NULL, valida offsets/terminadores, rejeita nomes com caminho e duplicatas, e zera a saída em erro.
- Fixtures verificam duas dependências válidas e offset de string fora da tabela; CI executa no host e em ARMHF via QEMU.
- Esta build ainda não carrega recursivamente dependências nem resolve ciclos/ordem de inicialização; estabelece a leitura validada necessária para a próxima integração do grafo no loader. Não inicia Bionic/ART nem executa APKs.

## Build 101/100 — Bionic ARM32 system-library preflight

- A checagem estrutural do Android guest agora exige, além de `libc.so`, `libart.so` e `libandroid_runtime.so`, as bibliotecas centrais `libm.so`, `libdl.so`, `liblog.so` e `libandroid.so` em `system/lib`.
- Todas precisam ser ELF32 little-endian, EM_ARM, EABI5, `ET_DYN` e conter ao menos um segmento `PT_LOAD`; arquivos ausentes e presentes porém inválidos são reportados separadamente.
- Fixtures cobrem a imagem completa, biblioteca ausente e biblioteca com tipo ELF incorreto. CI executa o teste nativo e ARMHF/QEMU.
- Isto fortalece a validação do userspace Bionic necessário ao runtime; ainda não carrega Bionic, resolve a closure `DT_NEEDED`, inicia linker/ART ou executa APKs.

## Build 100/100 — Validação de geometria e memória do framebuffer

- O probe agora rejeita metadados de framebuffer incoerentes antes de marcá-los como interface válida: stride precisa comportar uma linha completa e a memória reportada precisa cobrir todas as linhas visíveis.
- A validação usa aritmética de 64 bits com proteção contra overflow e rejeita dimensões/profundidades inválidas.
- Testes cobrem formatos RGB de 32 bpp e 16 bpp, stride insuficiente, memória insuficiente, dimensões zero, profundidade fora do limite e overflow.
- A mudança melhora a confiabilidade do diagnóstico gráfico; não implementa aceleração 3D, GLES/Vulkan, Binder userspace, ART ou execução de APK.

## Build 99/100 — framebuffer: reportar geometria e memória

- Quando `FBIOGET_FSCREENINFO` e `FBIOGET_VSCREENINFO` retornam dados coerentes, o diagnóstico agora registra largura, altura, bits por pixel, stride (`line_length`) e memória de framebuffer (`smem_len`).
- Os valores ficam zerados quando não há resposta válida; nós genéricos como `/dev/null` não são tratados como framebuffer funcional.
- Isso ajuda a identificar o modo de vídeo e o layout de memória disponíveis, mas não comprova aceleração 3D, EGL/GLES, Vulkan ou compatibilidade Android. CI em validação; R36S físico ainda não testado.

## Build 98/100 — DRM: consultar capacidades reportadas pelo driver

- Após o handshake `DRM_IOCTL_VERSION`, o probe consulta `DRM_IOCTL_GET_CAP` para dumb buffers, PRIME, syncobj e syncobj timeline.
- O novo campo `gpu_drm_capabilities` só marca capacidades cujo ioctl retorna sucesso e valor não zero; nós genéricos como /dev/null continuam sem passar.
- O relatório JSON expõe a máscara de capacidades. Isso caracteriza recursos DRM anunciados pelo driver, não prova EGL/GLES, Vulkan, renderização 3D nem compatibilidade Android.
- Teste host e cross-compile ARMHF/QEMU pendentes; R36S físico não testado.

## Build 97/100 — GPU: permissões R/W por nó gráfico

- O relatório acrescenta gpu_rw_devices, separado de gpu_devices: só marca bits para dispositivos de caractere aos quais o processo consegue acesso simultâneo de leitura e escrita.
- A verificação cobre /dev/mali0, /dev/mali, /dev/dri/card0, /dev/dri/renderD128 e /dev/fb0, respeitando o bit de cada classe.
- Testes usam /dev/null por symlink para exercitar permissões e arquivos regulares para confirmar que não contam como dispositivos.
- A permissão não equivale a ioctl funcional, inicialização EGL/GLES, aceleração Vulkan ou execução de APK; CI pendente e R36S físico não testado.

## Build 96/100 — GPU: identificar driver DRM por nome e versão

- O relatório acrescenta nome do driver DRM e versão major.minor.patch retornados por DRM_IOCTL_VERSION.
- Só aceita nomes curtos com caracteres alfanuméricos, underscore ou hífen, evitando inserir texto arbitrário do driver no JSON do diagnóstico.
- O primeiro nó DRM válido preenche a identificação; a máscara de nós que responderam continua separada para card/render.
- Testes garantem que ausência de resposta não invente driver nem versão.
- Não identifica drivers proprietários fora da interface DRM e não prova aceleração GLES/Vulkan; CI #602 aprovado, sem teste físico no R36S.

## Build 95/100 — GPU: handshake de interface DRM e framebuffer

- Novo campo gpu_ioctl_devices separa presença de nós de caractere de resposta a interfaces gráficas reconhecíveis.
- DRM card/render só são marcados quando DRM_IOCTL_VERSION retorna sucesso e um nome de driver não vazio.
- Framebuffer só é marcado após FBIOGET_FSCREENINFO e FBIOGET_VSCREENINFO retornarem dados coerentes (resolução, bpp e memória).
- Fixtures mantêm arquivos regulares para comprovar rejeição; em uma segunda rodada, trocam renderD128 por symlink a /dev/null para provar que um dispositivo de caractere genérico é reconhecido como nó, mas não como resposta DRM válida.
- A primeira execução CI #600 encontrou uma expectativa incorreta no teste (renderD128 havia sido convertido em symlink antes da asserção de arquivo regular). O cenário foi separado em duas etapas; CI de correção pendente.
- Isso ainda não prova aceleração 3D, OpenGL ES, Vulkan, EGL ou compatibilidade Android; R36S físico não testado.

## Build 94/100 — GPU: rejeitar arquivos comuns com nomes de dispositivos gráficos

- A enumeração de nós gráficos agora só registra os caminhos quando o objeto resolvido é um dispositivo de caractere (S_ISCHR).
- Arquivos regulares nomeados mali0, renderD128 ou fb0 deixam de produzir falso positivo; o alias mali também recebe a mesma verificação.
- Fixtures cobrem arquivos regulares rejeitados e /dev/null como dispositivo de caractere genérico. O teste não declara /dev/null como GPU funcional: tipo de nó não prova driver, ioctl, OpenGL ES, Vulkan ou aceleração.
- CI pendente; sem teste físico no R36S.

## Build 93/100 — Binder: confirmar tipo real do nó de dispositivo

- O probe só contabiliza /dev/binder, /dev/hwbinder e /dev/vndbinder quando o caminho resolvido é um dispositivo de caractere (S_ISCHR).
- O BINDER_VERSION deixa de ser enviado a arquivos comuns ou caminhos que resolvem para arquivos regulares.
- O teste usa /dev/null por symlink para validar a distinção entre “char device” e “Binder funcional”; arquivos comuns e symlinks para arquivos comuns são rejeitados. /dev/null não passa no handshake Binder.
- Continua sendo diagnóstico somente leitura. CI ainda precisa passar; nenhuma afirmação de boot do ART/Framework ou execução física no R36S.

## Build 92/100 — Gate Binder exige os três contextos ativos

- O indicador `kernel_host_candidate` agora exige que `BINDER_VERSION` responda com versão positiva em `/dev/binder`, `/dev/hwbinder` e `/dev/vndbinder`.
- A presença e as permissões R/W dos três caminhos não bastam: cada contexto precisa responder ao ioctl UAPI.
- O teste de fixture reforça que arquivos regulares com nomes de dispositivos não contam como drivers Binder funcionais.
- É um gate conservador de pré-requisitos; não prova Service Manager, ART, Zygote, Framework ou execução de APK no R36S.

# NEXTOS Titan — build log (roadmap 1–100)

## Build 91/100 — Gate de host Android exige Binder funcional

- O campo `kernel_host_candidate` passa a exigir que `/dev/binder` responda com versão de protocolo positiva ao ioctl `BINDER_VERSION`.
- A presença de arquivos com nomes Binder e permissões R/W deixa de ser suficiente para classificar o host como candidato.
- O fixture de teste usa arquivos regulares e confirma que a classificação permanece negativa sem um driver Binder real.
- A mudança evita falso positivo no diagnóstico; a comprovação do hardware continua dependendo da execução no R36S.


## Build 90/100 — Binder: handshake UAPI por ioctl

- O diagnóstico ARMHF agora abre os nós Binder acessíveis e envia `BINDER_VERSION` (`_IOWR('b', 9, struct binder_version)`).
- O relatório registra a máscara dos contextos que responderam e a versão de protocolo retornada; `-1` significa que nenhum driver respondeu com versão válida.
- O teste usa arquivos regulares de fixture e confirma que a simples existência de `/dev/binder` não é confundida com um driver Binder real.
- Esta verificação é somente leitura e não registra serviços, cria nós, altera permissões nem monta BinderFS.
- A compilação/CI ainda precisa passar e o handshake precisa ser executado no R36S real; não prova que o Android Service Manager ou ART iniciam.


Esta contagem é a sequência de etapas de engenharia combinadas com o usuário; não é o número do GitHub Actions.

## Build 1/100 — Filesystem: final symlink hardening

- Substituída a verificação de `access()` baseada em `faccessat(parent, leaf, ...)`, que seguia o symlink final.
- A nova implementação fixa o objeto final com `O_PATH | O_NOFOLLOW`, rejeita symlinks finais (`ELOOP`) e consulta permissões no descritor fixado com `faccessat2(..., AT_EMPTY_PATH)`.
- Em kernels sem `O_PATH`, `AT_EMPTY_PATH` ou `SYS_faccessat2`, a função falha fechado com `EOPNOTSUPP`, em vez de voltar ao caminho vulnerável.
- Adicionado teste para symlink final que aponta para arquivo fora da raiz do sandbox.
- CI #285: compilação ARMHF e empacotamento aprovados; o teste do sandbox passou em QEMU ARMHF.
- Build 1 encerrada com sucesso após a correção de compatibilidade com toolchains antigos; commit de correção `9cbc97a`.
- Não significa que o filesystem Android esteja completo nem integrado ao launcher.

## Build 2/100 — Filesystem: positional I/O

- Adicionados exports guest-ABI `pread`, `pread64`, `pwrite` e `pwrite64`.
- As operações usam exclusivamente o descritor host associado ao FD virtual; descritores padrão 0–2 e FDs inválidos são rejeitados.
- Adicionados testes de escrita/leitura em offset explícito e de preservação do offset compartilhado do arquivo.
- CI da Build 2 aprovado; ainda não há teste no R36S físico.

## Build 3/100 — Filesystem: duplicação de descritores virtuais

- Adicionados exports guest-ABI `dup` e `dup2`.
- `dup2` só aceita destinos na faixa virtual, não expõe nem substitui descritores do host e faz a troca sob lock.
- Descritores duplicados compartilham a descrição de arquivo/offset e podem ser fechados independentemente.
- Testes cobrem compartilhamento do offset, substituição do destino e contagem de FDs virtuais.
- CI #46307894419, #46307925221 e #46307941291: aprovados; ainda não há teste físico no R36S.

## Build 4/100 — Filesystem: sincronização e permissões por FD

- Adicionados exports guest-ABI `fdatasync()` e `fchmod()` para descritores virtuais.
- As operações validam a tabela de descritores e nunca aceitam FDs do host.
- `fchmod()` limita os bits de modo aplicados a `0777`; bits fora da máscara permitida são rejeitados.
- Testes cobrem alteração de modo, sincronização e descritor inválido.
- CI #46308137311, #46308151062, #46308162749 e #46308172635: todas as execuções concluídas com sucesso; ainda não há teste físico no R36S.

## Build 5/100 — Filesystem: metadados com ABI Android ARM32

- Adicionada estrutura `TitanAndroidStat32`, separada de `struct stat` do host, seguindo o layout LP32 ARM documentado pelo Bionic.
- Implementados exports `stat`, `stat64`, `lstat`, `lstat64`, `fstat` e `fstat64`; conversão explícita dos campos, timestamps e tamanhos.
- Consultas por caminho resolvem o diretório pai dentro do sandbox e rejeitam symlink final (`ELOOP`) para não permitir saída da raiz.
- Consultas por FD aceitam somente descritores virtuais; ponteiro de saída nulo retorna `EFAULT`.
- Testes adicionados para tamanho, modo, inode/dispositivo, caminho fora do sandbox, symlink final e FD inválido.
- CI #46308410224, #46308425150, #46308440534, #46308448633 e #46308452249: versões corrigidas concluíram com sucesso; não testado no R36S físico.

## Build 6/100 — Filesystem: diretórios virtuais

- Implementados `opendir`, `readdir`, `readdir64` e `closedir` sobre streams host internos; os ponteiros `DIR*` vistos pelo guest são tokens virtuais, nunca ponteiros de `DIR*` do host.
- Caminhos são resolvidos sob a raiz confiável, componentes intermediários passam por `O_NOFOLLOW`, diretórios finais exigem `O_DIRECTORY|O_NOFOLLOW`, e caminhos com `..` são rejeitados.
- Adicionado `TitanAndroidDirent32` seguindo o layout Bionic ARM32 (inode e offset de 64 bits; `dirent` e `dirent64` idênticos).
- Cada stream mantém entrada convertida própria; handles incluem geração para rejeitar uso após `closedir` e evitar reutilização acidental de tokens.
- Limite explícito de 32 streams simultâneos; `EMFILE` ao esgotar slots. Shutdown fecha streams ainda abertos.
- Testes cobrem enumeração, EOF sem erro, nomes e record length, diretório raiz, traversal, symlink final, handles inválidos e stale.
- CI #46308981627: todos os passos concluídos com sucesso, incluindo autoteste host/JNI, compilação ARMHF, montagem do pacote e upload do artefato; não testado no R36S físico.

## Build 7/100 — Filesystem: navegação de diretórios

- Adicionados exports `rewinddir`, `telldir` e `seekdir` usando os tokens virtuais da Build 6; nenhum `DIR*` host é exposto ao guest.
- Cada chamada valida índice e geração do handle sob lock; handles inválidos ou fechados retornam `EBADF` (`telldir` retorna `-1`, funções `void` deixam `errno`).
- `rewinddir` limpa a entrada convertida armazenada para evitar dados antigos após reposicionamento.
- Testes verificam cookie inicial, avanço, rewind, repetição da primeira entrada, seek para cookie salvo e rejeição de handles stale.
- CI pendente; não testado no R36S físico.

## Próxima build

Após CI da Build 7, revisar os testes e avançar para operações `*at` e gerenciamento de diretórios com descritores virtuais.

## Build 104 — Auditor de metadados de relocação ELF ARM

- Adicionado parser de `DT_REL` e `DT_JMPREL` para ELF32 ARM little-endian.
- Valida metadados dinâmicos coerentes, formato PLT `DT_REL`, alinhamento e tamanho dos registros, terminação da tabela dinâmica, limites do arquivo e cobertura por segmentos `PT_LOAD`.
- Produz resumo dos tipos e contagens de relocação sem aplicar relocations.
- O carregador executa a validação antes de mapear cada biblioteca; a aplicação continua delegada ao `so_util` patchado.
- Testes host e ARMHF/QEMU adicionados para tabelas válidas e metadados malformados.
- Limitação: esta build não implementa relocations novas, symbol versioning nem TLS; impede apenas que tabelas REL malformadas cheguem ao backend.
