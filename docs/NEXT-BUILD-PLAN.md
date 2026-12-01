## Build 697 — zlib e validação guest-PCS (CI aprovado)

- 30 funções zlib reais adicionadas à tabela guest-PCS; total 422 exports quando o zlib ARM32 1.2.11 compatível está presente (limite 448).
- ARMHF/QEMU testou a implementação zlib estática 1.2.11, incluindo compressão, streaming, checksums, callbacks e layout `z_stream` de 56 bytes.
- O provider é omitido se a versão ARM32 não for 1.2.11; a dependência não é marcada como resolvida.
- CI run 46756787204 aprovou host, ARMHF/QEMU e validação do pacote DarkLauncher.
- Próxima prioridade: reexecutar `symbol-resolution-audit.json` contra a tabela Build697 e selecionar os imports NDK pelo nome/signatura real. Não criar stubs para `AAsset*`, `ANativeWindow_*`, EGL/GLES, ART ou Binder.

## Build 696 — prioridade após a expansão inicial

- CI aprovou 392 exports únicos na tabela e os novos wrappers; dos 392 nomes pendentes do cruzamento anterior, 39 foram selecionados e cobrem 70 ocorrências.
- Restam 353 nomes únicos (607 ocorrências) no cruzamento estático anterior. Regerar a lista após a próxima implementação, preservando os limites de versionamento ELF.
- Próximos grupos: Bionic locale/time/process apenas quando layouts e semântica forem verificáveis; Android properties e logging; NDK assets/looper; zlib/OpenSSL/Zstandard; EGL/GLES e superfície real.
- Não encaminhar `FILE*`, structs Android ou objetos JNI ao host por simples compatibilidade de nomes. Manter Launch bloqueado até o bootstrap ART/Bionic e os serviços reais funcionarem.

## Build 696 — prioridade de implementação

- A lista real remanescente após a seleção da Build 696 tem 353 nomes/607 ocorrências. Os 39 nomes preparados atendem 70 ocorrências da auditoria; só serão considerados cobertura confirmada depois da CI.
- Continuar com wrappers Bionic apenas quando assinatura/layout/semântica forem comprovados. Não encaminhar `FILE*`, structs Bionic ou objetos Android ao host por nome.
- Próximos grupos de maior impacto: propriedades Android e logging, APIs Android NDK asset/looper, dependências zlib/OpenSSL/Zstd e a arquitetura EGL/GLES real.
- EGL/GLES e `ANativeWindow` requerem backend de superfície/drivers compatível; stubs que fingem inicialização não são aceitáveis.
- Reavaliar a lista por módulo depois de Build 696 CI e priorizar o caminho de bootstrap das dependências oficiais.

# NEXTOS TITAN — próxima build (etapas 1, 2 e 3)

## Evidência oficial nova — auditoria ARM32 concluída

- O XAPK `clash-royale-160402017.xapk` foi lido diretamente em Downloads no PC do usuário. O split `config.armeabi_v7a.apk` contém 14 ELF ARM32, 2.022 imports e 182.038 relocations.
- Os cinco tipos de relocation encontrados já são implementados no subconjunto atual do linker. Não foram detectados RELA, Android packed relocations, RELR nem segmentos PT_TLS.
- Treze módulos têm `DT_VERSYM`/`DT_VERNEED` e importam versões Bionic `LIBC`, `LIBC_N` ou `LIBC_O`. A Build 695 acrescenta parsing e resolução condicionada por versão; aguarda CI.
- Restam 392 nomes únicos sem correspondência nos exports das bibliotecas do jogo e nos providers Titan atuais. A expansão deve ser guiada por biblioteca e pelo relatório `docs/CLASH-ROYALE-ARM32-XAPK-AUDIT.md`.

## Prioridade após Build 695

1. Fechar CI host e ARMHF/QEMU dos novos testes de versão ELF.
2. Resolver os imports restantes por biblioteca: Bionic/libc, libm/libdl, Android NDK, EGL/GLES, zlib e auxiliares.
3. Implementar fronteira guest ARM soft-float → host ARMHF hard-float por wrappers/PCS; não usar chamadas diretas incompatíveis.
4. Somente depois conectar construtores e JNI_OnLoad ao bootstrap Bionic/ART real. O botão Launch deve permanecer bloqueado.


## Objetivo
Preparar a análise dos APKs oficiais de Clash Royale e Brawl Stars, avaliar a viabilidade de um runtime Android no userspace ARMHF do R36S e ampliar o Titan JNI somente com evidência extraída dos pacotes oficiais.

## Etapa 1 — auditoria dos APKs
- Usar `scripts/analyze-apks.py` em APK/XAPK/APKM oficiais fornecidos pelo usuário.
- Relatar cada APK interno, DEX, diretórios ABI, bibliotecas `.so`, cabeçalho ELF e SHA-256.
- Não inferir ABI apenas pelo nome/extensão do arquivo.
- O auditor é somente leitura e não altera nem executa APKs.
- A análise de manifest binário, package ID, min/target SDK, split dependencies, DEX methods e imports ELF detalhados permanece uma etapa adicional; não declarar esses campos analisados se não forem efetivamente decodificados.

## Etapa 2 — ART/runtime
- Usar `scripts/probe-android-runtime.py RUNTIME_ROOT` para verificar a presença estrutural de ART, linker, Bionic e framework Java.
- Um resultado positivo não significa que ART inicializa: ainda é necessário Android framework, serviços, linker namespace, propriedades, permissões, SELinux, binder e integração gráfica/áudio.
- Não copiar apenas `libart.so` e chamar isso de runtime. ART é parte de um userspace Android integrado.
- A seleção final do runtime fica pendente até receber os APKs e validar o kernel/userspace do aparelho. Nenhum runtime Android é incluído nesta build.

## Etapa 3 — JNI/Titan
- O JNI em `source/TitanRuntime` é um subconjunto ABI experimental auditado contra um APK beta antigo, não contra os APKs oficiais Supercell.
- O CI continua testando os slots JNI já implementados e a compilação ARMHF.
- Não ativar `JNI_OnLoad`, construtores ELF ou o botão Launch.
- Após a auditoria oficial, mapear classes, assinaturas nativas, slots JNI e callbacks observados. Implementar somente os métodos necessários e testar com CheckJNI/ambiente equivalente.
- Não declarar Java/ART funcional por passar em autoteste de tabela JNI.

## Entrada necessária
Enviar os arquivos oficiais APK/XAPK/APKM de Clash Royale e Brawl Stars. Se forem pacotes divididos, fornecer o conjunto completo de splits baixado da fonte oficial. Não incluir arquivos no repositório público; a auditoria pode ser executada localmente e seus relatórios JSON compartilhados.
