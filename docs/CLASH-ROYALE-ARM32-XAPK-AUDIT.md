# Auditoria estática — Clash Royale XAPK ARM32

**Data:** 30 de novembro de 2026  
**Arquivo:** `C:\Users\User\Downloads\clash-royale-160402017.xapk`  
**Tamanho:** 960.906.812 bytes (aprox. 916 MiB)  
**Método:** leitura ZIP/ELF, hashes e metadados. Nenhum APK ou binário nativo foi instalado ou executado.

## Conteúdo do bundle

O XAPK contém 86 APKs internos. Foram encontrados três splits nativos por ABI, cada um com 14 bibliotecas:
- `config.armeabi_v7a.apk`: 53.347.570 bytes, 14 ELF32 ARM.
- `config.arm64_v8a.apk`: 64.066.774 bytes, 14 ELF64 AArch64.
- `config.x86_64.apk`: 65.672.364 bytes, 14 ELF64 x86-64.

O asset pack ocupa a maior parte do XAPK. Esta etapa concentrou-se no split ARM32, alvo do R36S. Manifest binário, package ID, min/target SDK, dependências dos splits e conteúdo DEX não foram decodificados nesta auditoria; não os considero validados.

## Inventário das bibliotecas ARM32

| Biblioteca | Imports indefinidos | Relocations |
|---|---:|---:|
| libQuagoTool.so | 7 | 10 |
| libandroidx.graphics.path.so | 8 | 56 |
| libapp.so | 0 | 0 |
| libc++_shared.so | 161 | 4.282 |
| libdatastore_shared_counter.so | 8 | 15 |
| libflutter.so | 492 | 32.280 |
| libfmod.so | 115 | 2.942 |
| libfmodstudio.so | 208 | 3.726 |
| libg.so | 499 | 117.327 |
| libimage_processing_util_jni.so | 23 | 59 |
| libscid_sdk.so | 138 | 3.432 |
| libsentry-android.so | 62 | 66 |
| libsentry.so | 129 | 2.374 |
| libsupercell_clashroyale.so | 172 | 15.469 |

`libapp.so` não expõe imports dinâmicos neste inventário e possui `DT_INIT`; isso não significa que seu código AOT Flutter possa ser ignorado nem que os construtores estejam executados.

## Relocations encontradas

Foram contabilizadas 182.038 entradas:
- `R_ARM_RELATIVE`: 171.796
- `R_ARM_ABS32`: 5.256
- `R_ARM_JUMP_SLOT`: 4.204
- `R_ARM_GLOB_DAT`: 710
- `R_ARM_NONE`: 72

Todos esses tipos já pertencem ao subconjunto suportado pelo linker Titan experimental. Não há evidência, neste conjunto específico, de que implementar outros tipos de relocation seja a prioridade atual.

Não foram detectados `DT_RELA`, Android packed relocations, `DT_RELR`, segmentos `PT_TLS` ou text relocations. A ausência de PT_TLS não elimina a necessidade de TCB/TLS Bionic correto nem das APIs pthread importadas.

## Imports e cobertura conhecida

- 2.022 entradas de símbolos dinâmicos indefinidos.
- 1.092 nomes importados distintos.
- 520 ocorrências coincidem com exports de outras bibliotecas ARM32 do próprio jogo.
- 835 ocorrências coincidem com nomes da tabela atual de 353 providers Titan.
- Há 10 ocorrências sobrepostas entre as duas categorias.
- Restam 677 ocorrências (392 nomes únicos) sem correspondência estática conhecida em qualquer dos conjuntos anteriores.

Esse cruzamento é baseado em nomes ELF e não garante que a assinatura, ABI, semântica ou implementação de um símbolo sejam compatíveis. Os 392 nomes faltantes agrupam-se aproximadamente em EGL/GLES (128), outros libc/Android (56), stdio/stdlib (36), Android NDK/plataforma (33), locale/wide-char (30), Bionic internals/dados ABI (26), processos/sinais (23), libm (21), filesystem/utilitários de processo (21), OpenSSL/Zstandard (7), zlib (7) e pthread/scheduler (4).

## Dependências DT_NEEDED

A closure direta observada inclui: `libc.so`, `libm.so`, `libdl.so`, `libandroid.so`, `liblog.so`, `libEGL.so`, `libGLESv2.so`, `libjnigraphics.so`, `libstdc++.so`, `libz.so`, `libscid_sdk.so`, `libsentry-android.so`, `libsentry.so`, `libfmod.so`, `libfmodstudio.so` e `libc++_shared.so`.

Essas dependências precisam ser fornecidas ou ter compatibilidade comprovada. Inserir apenas o nome na tabela de providers não basta: wrappers precisam respeitar assinaturas NDK/Bionic, convenção de chamada ARM guest e semântica de cada API.

## Versionamento ELF: bloqueio removido experimentalmente

Treze das 14 bibliotecas usam `DT_VERSYM`/`DT_VERNEED`; `libapp.so` não apresenta imports dinâmicos nesta coleta. Foram identificadas 1.257 ocorrências de imports versionados:
- `libc.so`: versões `LIBC` e `LIBC_N`.
- `libm.so`: versão `LIBC`.
- `libdl.so`: versão `LIBC`.
- `libstdc++.so`: versão `LIBC_O`.

O linker anterior rejeitava todos os ELF que declarassem metadados de versão e recusava imports cujo índice `VERSYM` não fosse unversioned. A Build 695 introduz parsing e validação de `VERNEED`/`VERDEF`, índices `VERSYM`, hashes ELF, checagem de `vn_file` contra `DT_NEEDED` e resolução condicionada por SONAME/versão. A política de aliases Bionic está limitada às famílias observadas; `LIBC_O` foi restrita a dois helpers C++ específicos, sem resolver nomes por correspondência cega.

A compilação e os novos fixtures host/ARMHF/QEMU ainda precisam passar na CI antes de considerar esse suporte aprovado.

## Próximos bloqueios

1. Confirmar CI host e ARMHF/QEMU da Build 695.
2. Resolver, com wrappers de ABI e semântica verificados, os 392 nomes únicos que ainda faltam.
3. Fornecer compatibilidade real para EGL/GLES, Android NDK, zlib e demais bibliotecas `DT_NEEDED`.
4. Integrar Bionic, TCB/TLS, unwinding EHABI, construtores e JNI_OnLoad somente depois do bootstrap correto.
5. Preparar ART/framework Android ARM32, Binder/serviços, áudio e input/touch.
6. Testar em hardware R36S.

**Conclusão:** o XAPK oficial foi inventariado e o bloqueio de metadados de versão ELF está sendo tratado no linker. A etapa ainda não inicia o Clash Royale: runtime Android, providers, APIs gráficas e validação física continuam pendentes.


## Nota posterior à auditoria — Build 697

A Build 697 adicionou 30 exports guest-PCS reais para a API zlib, com teste ARMHF/QEMU e gate ARM32 para zlib 1.2.11 e layout `z_stream` de 56 bytes. O relatório estático acima foi gerado antes dessa alteração e ainda não foi reexecutado contra a tabela Build 697. Portanto, os totais de imports/resolução desta auditoria permanecem históricos; nenhum símbolo ou ocorrência foi subtraído sem confrontar o arquivo `symbol-resolution-audit.json` exato. A nova implementação não carrega nem executa os ELF oficiais.
