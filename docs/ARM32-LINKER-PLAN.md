# Plano de implementação do linker dinâmico ARM32

## Objetivo

Implementar um linker/carregador dinâmico ARM32 próprio para os módulos ELF compartilhados do Android (ABI armeabi-v7a), integrado ao TitanRuntime. Ele deverá mapear objetos ELF, aplicar todas as relocations encontradas nos módulos-alvo, resolver símbolos segundo as regras ELF/Android/Bionic, preparar TLS e executar a inicialização na ordem correta. O resultado precisa ser testável, reproduzível e seguro contra ELF malformado.

O escopo é o linker de bibliotecas nativas. Ele não substitui ART, Bionic, Binder, Android Framework, EGL/GLES, áudio ou os serviços Android. A conclusão do linker é um requisito importante do runtime, mas não torna um APK Android executável por si só.

## Entrega incremental — linker ARM32 integrado (Build 690)

A implementação experimental está em `source/TitanRuntime/src/titan_elf32_linker.c` e `source/TitanRuntime/include/titan_elf32_linker.h`. A API opt-in `titan_native_loader_init_clash_royale_elf32()` integra o namespace novo ao TitanNativeLoader. O caminho antigo baseado em `so_util` continua preservado e não é substituído automaticamente. A Build 690 passou nos self-tests host e ARMHF/QEMU e na regressão do loader legado.

**O que este núcleo implementa:**
- Mapeamento ELF32 LE EM_ARM ET_DYN por segmentos PT_LOAD, alinhamento, BSS anônimo zerado, validação dos limites e staging RW sem RWX. Após o link, mprotect define permissões finais por página e páginas W+X são rejeitadas.
- Parsing de PT_DYNAMIC, DT_STRTAB/STRSZ, DT_SYMTAB/SYMENT, SysV DT_HASH e GNU DT_GNU_HASH, DT_REL/DT_JMPREL e imports/exports de .dynsym.
- Resolução em escopo guest por ordem de dependências, depois provedores explícitos; símbolos globais precedem weak, local/hidden/internal não vazam. Não há fallback para dlopen/dlsym do host.
- Aplicação transacional de relocations REL: R_ARM_NONE, RELATIVE, ABS32, REL32, GLOB_DAT, JUMP_SLOT, TLS_DTPMOD32 e TLS_DTPOFF32. R_ARM_TLS_TPOFF32 só é aceito quando o chamador configura um offset TP estático ABI-correto. Destinos e duplicatas são validados antes de gravar.
- PT_TLS recebe IDs de módulo e blocos de dados independentes por thread, com cópia do template e zero-fill; ponteiros de função mantêm o bit Thumb.
- PT_ARM_EXIDX é validado, associado ao módulo e consultável por PC.
- O loader oferece uma API opt-in que monta os 14 roots conhecidos do Clash Royale através do grafo DT_NEEDED, publica find/dladdr/exidx e não executa constructors nem JNI_OnLoad.

**Limites que continuam abertos (mesmo após os testes da Build 690):**
- A matriz real de relocation types das 14 bibliotecas ainda depende dos arquivos .so originais do split oficial. A auditoria estática no repositório não contém os binários completos.
- RELA/RELR, Android packed relocations, symbol version resolution, IFUNC/IRELATIVE, COPY, TLSDESC, R_ARM_CALL/THM_CALL e outros branch relocations de instrução são rejeitados. Não há unwinder completo: PT_ARM_EXIDX é disponibilizado ao runtime, mas não realiza unwinding sozinho.
- O TLS implementado fornece blocos e DTPMOD/DTPOFF; não conecta ainda o thread pointer/TCB real do Bionic. TPOFF requer offset estático fornecido pelo chamador.
- A rota nova exige provedores Android reais em guest-PCS. Até ter uma tabela completa de provedores, imports fortes desconhecidos abortam o link.
- A rota não é ativada automaticamente para o APK oficial e não representa ART, Android Framework ou jogo funcionando no R36S.

## Ponto de partida verificado no repositório

- O parser atual valida ELF32 little-endian ARM ET_DYN e a metadata DT_REL / DT_JMPREL em formato REL, incluindo limites de arquivo, destinos dentro de PT_LOAD e rejeição de tabelas sobrepostas.
- O grafo DT_NEEDED calcula dependências recursivas, detecta ciclos e dependências ausentes e produz uma ordem topológica.
- O TitanNativeLoader ainda usa as chamadas so_load, so_relocate e so_resolve do backend so_util. O auditor de relocations não aplica as relocations; a integração atual não deve ser tratada como um linker Bionic completo ou como validação de compatibilidade dos módulos reais do Clash Royale.
- O processo host do R36S é ARMHF hard-float, enquanto os módulos Android ARM32 podem usar a convenção soft-float/softfp. O linker deve preservar os endereços e bits de estado ARM/Thumb; a fronteira de chamadas entre ABI host e guest continua sendo responsabilidade explícita do bridge ABI.

## Inventário concreto do alvo Clash Royale 160402017

A auditoria versionada em docs/CLASH-ROYALE-ARM32-NATIVE-AUDIT.md descreve o XAPK fornecido para análise:

- Pacote: com.supercell.clashroyale; versionCode 160402017.
- Android mínimo API 29; targetSdk 35; DEX 037.
- Split nativo: config.armeabi_v7a.apk.
- As 14 bibliotecas nativas são ELF32 little-endian, ET_DYN, EM_ARM, EABI5, com e_flags 0x05000200 e ABI float soft.
- A soma das entradas de imports indefinidos inventariadas é 2.022; esse total conta ocorrências por biblioteca, não símbolos necessariamente únicos.

| Biblioteca | Imports indefinidos |
|---|---:|
| libQuagoTool.so | 7 |
| libandroidx.graphics.path.so | 8 |
| libapp.so | 0 |
| libc++_shared.so | 161 |
| libdatastore_shared_counter.so | 8 |
| libflutter.so | 492 |
| libfmod.so | 115 |
| libfmodstudio.so | 208 |
| libg.so | 499 |
| libimage_processing_util_jni.so | 23 |
| libscid_sdk.so | 138 |
| libsentry-android.so | 62 |
| libsentry.so | 129 |
| libsupercell_clashroyale.so | 172 |
| **Total de ocorrências** | **2.022** |

Pontos obrigatórios para o desenho:
- libg.so tem 499 imports indefinidos; a análise estática encontra 225 nomes fornecidos por outras bibliotecas do pacote e 274 que não aparecem nesses provedores irmãos. Esses 274 não devem ser rotulados automaticamente como ausentes: cada um precisa ser classificado contra Bionic, bibliotecas de plataforma, exports do próprio processo e APIs Android.
- libflutter.so tem 492 imports indefinidos e depende de libc, libdl, libm, libandroid, libEGL, libGLESv2, liblog e libjnigraphics.
- Há dependências internas conhecidas: libfmodstudio.so → libfmod.so; libg.so → libscid_sdk.so, libfmod.so, libfmodstudio.so, libc++_shared.so, libsentry-android.so e libsentry.so; libsentry-android.so → libsentry.so.
- A ordem real de carregamento por Java/System.loadLibrary ainda não foi verificada. O grafo DT_NEEDED é necessário, mas não prova sozinho a sequência de inicialização do app.
- O relatório atual ainda não fornece uma matriz completa das relocation types por biblioteca. A Fase 0 deve produzi-la antes de escolher a matriz final de implementação.
- O host hard-float não pode chamar diretamente funções guest soft-float/softfp como se fossem a mesma PCS. Antes de executar qualquer relocation que resulte em chamadas, é obrigatório escolher um guest Android com ABI coerente ou validar uma ponte PCS/AAPCS em assembly com testes de argumentos inteiros e floating-point, retorno, structs, callbacks e stack alignment.

## Regras de projeto

1. Nenhum sucesso silencioso. Tipo de relocation, símbolo, versão, flag ou tag dinâmica sem suporte deve produzir erro explícito com nome do módulo, índice/offset e tipo.
2. Sem dlopen do host para resolver símbolos guest. Símbolos de um objeto Android devem ser resolvidos somente no namespace guest e em provedores explicitamente registrados.
3. Validar antes de escrever. Todo endereço, tamanho, alinhamento, tabela, índice, símbolo, addend e destino precisa ser validado antes de alterar memória mapeada.
4. W^X. Mapear segmentos inicialmente com permissões temporárias mínimas, aplicar relocations em páginas graváveis e, depois, estabelecer permissões finais sem deixar código executável e gravável ao mesmo tempo.
5. Carregamento transacional. Falha em qualquer etapa desfaz mappings, símbolos, referências e estado parcial; nenhum construtor roda em um grafo incompleto.
6. Compatibilidade guiada por evidência. A lista de recursos obrigatórios será derivada de relatórios readelf / llvm-readobj de cada .so da versão exata do APK, não de suposições sobre todos os jogos Android.

## Fases de implementação

### Fase 0 — Inventário reproduzível dos ELF reais

Ferramenta inicial implementada em `scripts/inventory-arm32-elf.py`. Ela usa GNU readelf sem carregar ou modificar o binário e produz JSON com os hashes, ELF headers, PT_LOAD/TLS/EXIDX, DT_NEEDED/tags, tabelas de relocation, imports/exports de .dynsym e trechos de version info. O CI roda `python3 scripts/inventory-arm32-elf.py --self-test`. A execução sobre os 14 .so originais continua pendente até que o diretório extraído do split `config.armeabi_v7a.apk` esteja disponível.

Comando de uso:

```sh
python3 scripts/inventory-arm32-elf.py --input-dir ./lib/armeabi-v7a --output arm32-elf-inventory.json
```



- Congelar a versão e o hash do APK analisado; extrair somente os módulos armeabi-v7a para a análise local, sem incluir APKs proprietários no repositório.
- Gerar para cada biblioteca: ELF header, program headers, dynamic tags, DT_NEEDED, SONAME, hash tables, dynamic symbols, symbol versions, relocation tables, TLS, ARM exidx e imports/exports.
- Criar um relatório agregado com a contagem de cada relocation e a lista completa de tags dinâmicas usadas por cada .so.
- Classificar cada recurso como obrigatório no alvo, extensão opcional ou formato explicitamente rejeitado.
- Critério de saída: inventário completo e repetível de todos os módulos necessários ao grafo real do Clash Royale.

### Fase 1 — Modelo de objeto carregado e mapeamento ELF

- Criar uma estrutura de módulo com SONAME, path canônico, load bias, intervalos de cada PT_LOAD, permissões finais, dynamic table, dynstr, dynsym, hash tables, relocation tables, TLS metadata, ARM exidx, init/fini e estado de referência.
- Validar ELFCLASS32, little-endian, EM_ARM, ET_DYN, EABI esperado, e_phentsize, e_phnum, tamanhos e offsets usando aritmética de 64 bits com checagem de overflow.
- Respeitar p_align, alinhamento de página, p_filesz <= p_memsz, zero-fill de BSS, ranges de arquivo e ranges de memória. Rejeitar segmentos conflitantes, ranges impossíveis e headers duplicados/ambíguos.
- Calcular load bias sem assumir que p_vaddr começa em zero; não usar um único span como substituto dos intervalos efetivamente mapeados.
- Não executar código antes de terminar mapping e validação.

### Fase 2 — Parser da tabela dinâmica e símbolos

- Fazer parsing limitado por tamanho de PT_DYNAMIC e exigir DT_NULL.
- Implementar leitura e validação de DT_STRTAB, DT_STRSZ, DT_SYMTAB, DT_SYMENT, DT_HASH e DT_GNU_HASH; determinar limites confiáveis da dynsym e conferir cada st_name.
- Interpretar st_bind, st_type, st_visibility, st_shndx, st_value e st_size, incluindo símbolos indefinidos, absolutos, weak e símbolos locais.
- Tratar STT_FUNC, STT_OBJECT, STT_NOTYPE, TLS e IFUNC somente com semântica implementada; rejeitar classes desconhecidas quando possam afetar a resolução.
- Implementar versões ELF via DT_VERSYM, DT_VERNEED e DT_VERDEF se o inventário do APK ou dos provedores as exigir. Não aceitar uma versão incompatível como se fosse uma correspondência simples pelo nome.
- Critério de saída: índice de símbolos validado sem depender de section headers, que podem não existir em objetos carregáveis.

### Fase 3 — Escopos e resolução de símbolos

- Definir explicitamente os escopos global, grupo de dependências, objeto local e provedores de plataforma; documentar a ordem de busca e a precedência.
- Resolver símbolos por nome e, quando presente, versão; respeitar STB_GLOBAL, STB_WEAK, STB_LOCAL, visibilidade DEFAULT, PROTECTED, HIDDEN e regras de preempção.
- Implementar semântica de símbolo weak não resolvido por tipo de relocation: não tratar weak como strong ausente e não retornar endereços arbitrários.
- Tratar símbolos SHN_ABS e SHN_COMMON corretamente ou rejeitá-los em contexto incompatível.
- Separar símbolos guest de símbolos host. Provedores libc.so, libm.so, libdl.so, liblog.so, libandroid.so, EGL/GLES e demais bibliotecas devem expor apenas funções realmente implementadas; não registrar uma biblioteca como provider vazio para mascarar imports ausentes.
- Implementar cache de lookup com invalidação por mudança de namespace, carga ou descarga de módulo.
- Critério de saída: cada import forte do grafo tem uma definição única e justificável; cada import weak segue a regra ABI; nenhum símbolo não resolvido chega aos construtores.

### Fase 4 — Engine de relocations ARM32

O engine deve ler os addends de forma correta para o formato usado. Em REL, o addend está implicitamente no local de relocação; em RELA, o addend vem do registro. O tipo indicado em r_info determina largura, alinhamento, fórmula e bits modificados. A implementação começa pela matriz observada nos módulos reais e amplia a cobertura de forma controlada.

**Relocations dinâmicas prioritárias:**
- R_ARM_NONE: no-op validado.
- R_ARM_RELATIVE: aplicar load bias mais addend, sem lookup de símbolo.
- R_ARM_GLOB_DAT: preencher entrada GOT com o endereço resolvido do símbolo.
- R_ARM_JUMP_SLOT: preencher slot PLT com o símbolo resolvido; preferir resolução eager para o alvo Android até que a semântica lazy seja realmente implementada.
- R_ARM_ABS32: suportar a relocação absoluta ARM32 que o Bionic identifica como comum em DSOs.
- R_ARM_REL32: suportar quando presente, com cálculo PC-relative e regras de estado ARM/Thumb corretas.
- R_ARM_IRELATIVE: apenas depois de existir infraestrutura segura para executar resolver IFUNC no momento correto e validar o endereço retornado.
- R_ARM_COPY: tratar separadamente, porque depende de regras de cópia entre objetos e normalmente não é equivalente a uma relocação comum de DSO; implementar somente se o tipo de objeto e o inventário exigirem.

**TLS e extensões:**
- R_ARM_TLS_DTPMOD32, R_ARM_TLS_DTPOFF32, R_ARM_TLS_TPOFF32 e R_ARM_TLS_DESC dependem de um modelo TLS completo; não podem ser simuladas com endereços fixos.
- Avaliar DT_RELA / DT_RELASZ / DT_RELAENT, DT_RELR / DT_RELRSZ / DT_RELRENT e formatos Android compactados somente após detectar seu uso real e implementar seus limites/semântica.
- Relocations ARM/Thumb de instrução precisam validar a codificação, alcance, alinhamento e interworking; não podem ser tratadas como escritas genéricas de 32 bits.
- Qualquer tipo não suportado deve abortar o módulo antes de construtores, com diagnóstico preciso.

**Segurança e integridade:**
- Conferir que o destino está dentro de uma região PT_LOAD gravável adequada e que a largura inteira cabe no segmento.
- Evitar overflow em S + A, B + A, S + A - P e cálculos de branches; conferir truncamento e alcance.
- Impedir escrita em páginas fora dos ranges mapeados; validar múltiplas relocations no mesmo alvo e rejeitar combinações inválidas.
- Após a relocação, limpar instruction cache nas regiões modificadas e aplicar permissões finais W^X.
- Critério de saída: matriz de relocations suportadas coberta por fixtures positivas e negativas; nenhuma relocation desconhecida é ignorada.

### Fase 5 — TLS, ARM/Thumb e exceções

- Integrar o TLS guest ao runtime de threads: module IDs, DTV por thread, alinhamento, inicialização de template, zero-fill, destrutores e lifecycle de dlopen/dlclose.
- Definir e testar o layout do thread pointer e as variantes TLS esperadas pela ABI ARM usada pelo guest. Não reutilizar automaticamente o TLS do processo host hard-float.
- Preservar o bit Thumb em endereços de funções e aplicar regras de interworking para chamadas ARM/Thumb.
- Registrar e expor PT_ARM_EXIDX / .ARM.exidx por módulo para unwinding; validar tabelas antes de entregá-las ao mecanismo de exceções.
- Critério de saída: testes multi-thread com acesso a TLS isolado e unwind atravessando módulos guest.

### Fase 6 — Link/load lifecycle e API dinâmica

- Integrar a ordem topológica de DT_NEEDED ao carregamento e registrar relações de dependência e contagem de referências.
- Fazer o processo de load ser transacional: mapear, validar dynamic tags, construir símbolos, aplicar relocations, resolver imports, finalizar permissões, registrar unwind e somente então publicar o módulo.
- Executar DT_INIT e DT_INIT_ARRAY na ordem ABI correta depois que todas as dependências estiverem prontas; executar DT_FINI_ARRAY / DT_FINI em ordem inversa ao descarregar.
- Implementar ou delimitar com clareza dlopen, dlsym, dlerror, dlclose, dladdr e dl_iterate_phdr, incluindo handles inválidos, RTLD_LOCAL, RTLD_GLOBAL, RTLD_NOW e namespaces.
- Tornar operações concorrentes seguras: lock de namespace, cache e refcount; não executar construtores sob locks que possam causar deadlock.
- JNI_OnLoad permanece desabilitado até ART, class loader e contexto Android estarem realmente funcionais.

### Fase 7 — Integração Bionic e provedores Android

- Conectar o linker ao conjunto real de provedores Bionic, em vez de misturar dlsym do host com símbolos guest.
- Implementar versionamento, errno, TLS, pthread, libdl e propriedades específicas de Android que os imports reais exigirem.
- Criar tabela de cobertura por biblioteca: símbolo importado, módulo provider, assinatura/ABI, implementação, teste e status.
- Não declarar libandroid.so, EGL/GLES, OpenSLES, liblog.so ou outras bibliotecas como resolvidas até haver implementação funcional da função solicitada.

### Fase 8 — Testes de conformidade, segurança e desempenho

- Criar fixtures ELF32 ARM geradas por assembler/compiler cross ARM e pequenos DSOs com combinações conhecidas de símbolos, addends, PLT, weak, versões, TLS, ARM/Thumb e constructors.
- Testar host e ARMHF/QEMU; manter QEMU como teste de regressão, não como substituto do R36S físico.
- Criar corpus de ELF malformados: offsets fora do arquivo, overflow, strings sem NUL, hashes corrompidos, índices fora de faixa, alinhamento inválido, segmentos sobrepostos, ciclos, símbolo ausente, relocation desconhecida e destino read-only.
- Rodar fuzzing dos parsers de header, dynamic table, hash tables, dynsym e relocation tables; usar ASan/UBSan nos testes host.
- Fazer comparação diferencial das mesmas fixtures com linker Bionic de referência para os casos compatíveis.
- Medir tempo de parse, lookup e relocation para o conjunto real de módulos; otimizar somente depois de preservar os resultados corretos.

## Ordem de entregas e gates

| Entrega | Resultado obrigatório para avançar |
|---|---|
| L1 — Inventário | Relocation/tag/symbol report completo da versão exata do APK |
| L2 — ELF mapper | Mapeamento correto, BSS, alinhamento, ranges e W^X |
| L3 — Symbol tables | dynsym + SysV/GNU hash validados |
| L4 — Symbol resolver | Escopos, weak/global/local, visibilidade e versões |
| L5 — Relocations core | RELATIVE, GLOB_DAT, JUMP_SLOT, ABS32 e todos os demais tipos encontrados no inventário |
| L6 — TLS/ARM state | TLS real, ARM/Thumb e unwind por módulo |
| L7 — Lifecycle/API | Load/unload, constructors/destructors, refcounts e API dinâmica |
| L8 — Android integration | Provedores reais sem imports fortes pendentes |
| L9 — Device acceptance | Teste repetível no R36S com módulos oficiais e logs completos |

## Definição de concluído

O linker só será considerado pronto quando:
- todos os módulos nativos exigidos pelo grafo oficial analisado forem carregados sem tipo/tag/símbolo ignorado;
- todas as relocations presentes nesses módulos forem aplicadas de acordo com ARM ELF e regras Android/Bionic;
- não houver import forte pendente, escrita fora de segmento, permissão W+X residual ou execução prematura de constructor;
- TLS, ARM/Thumb, unwind e lifecycle passarem nos testes aplicáveis;
- a suíte host, ARMHF/QEMU e testes no hardware tiverem resultados reproduzíveis;
- o relatório de teste estiver ligado ao hash exato dos módulos e do runtime.

A aprovação deste plano não implica que o linker já exista. Cada fase exige código, fixtures e logs próprios.

## Referências técnicas primárias

- Arm ABI — AAELF32: https://github.com/ARM-software/abi-aa/blob/main/aaelf32/aaelf32.rst
- Android Bionic — relocation types ARM: https://android.googlesource.com/platform/bionic/+/refs/heads/android14-security-release/linker/linker_relocs.h
- Android Bionic — implementação do linker/relocations: https://android.googlesource.com/platform/bionic/+/main/linker/
- Android Bionic — linker legacy ARM32 e tratamento de símbolos weak: https://android.googlesource.com/platform/bionic/+/froyo/linker/linker.c
