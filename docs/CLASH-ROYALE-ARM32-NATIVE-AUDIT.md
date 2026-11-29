# Auditoria nativa — Clash Royale 160402017 (ARM32)

Atualizado em 2026-11-29. Análise estática do XAPK fornecido pelo usuário, executada localmente no PC. Nenhum APK ou arquivo .so foi enviado ao repositório.

## Identificação do pacote

- Pacote Android: com.supercell.clashroyale
- VersionCode / versionName: 160402017
- APK base: com.supercell.clashroyale.apk
- Split analisado: config.armeabi_v7a.apk
- Android mínimo declarado: API 29 (Android 10)
- targetSdk declarado: API 35 (Android 15)
- DEX no APK base: classes.dex e classes2.dex, ambos DEX 037
- O XAPK contém 86 APKs: base, pacote de assets install_time_asset_pack.apk e splits de ABI, densidade e idioma.

## ABI efetiva das bibliotecas ARM32

As 14 bibliotecas do split armeabi-v7a são ELF32, little-endian, ET_DYN, máquina ARM (EM_ARM = 40). Todas apresentam e_flags = 0x05000200: EABI versão 5 e flag de ABI de ponto flutuante soft (não hard-float).

**Implicação crítica:** o launcher ArkOS/R36S é ARMHF (hard-float). O fato de ambos serem ARM32 não torna a ABI de chamadas compatível. O runtime não deve chamar funções Android diretamente a partir de código ARMHF como se fossem bibliotecas Linux hard-float. Precisamos de uma fronteira de ABI comprovada (guest ARM Android soft-float/softfp e host ARMHF), ou de um processo guest com ABI Android apropriada. Não basta trocar o nome do diretório ou copiar as .so.

## Inventário e dependências ELF

Tamanhos e dependências DT_NEEDED observados:

| Biblioteca | Tamanho aproximado | Dependências |
|---|---:|---|
| libQuagoTool.so | 4 KB | 7 imports indefinidos; libandroid, liblog, libm, libdl, libc |
| libandroidx.graphics.path.so | 7 KB | 8 imports indefinidos; libm, libdl, libc |
| libapp.so | 11,5 MB | 0 imports dinâmicos indefinidos; sem DT_NEEDED declarado |
| libc++_shared.so | 852 KB | 161 imports indefinidos; libc, libm, libdl |
| libdatastore_shared_counter.so | 4 KB | 8 imports indefinidos; libm, libdl, libc |
| libflutter.so | 7,6 MB | 492 imports indefinidos; libc, libdl, libm, libandroid, libEGL, libGLESv2, liblog, libjnigraphics |
| libfmod.so | 971 KB | 115 imports indefinidos; liblog, libstdc++, libm, libdl, libc |
| libfmodstudio.so | 718 KB | 208 imports indefinidos; liblog, libfmod, libstdc++, libm, libdl, libc |
| libg.so | 22,5 MB | 499 imports indefinidos; libscid_sdk, liblog, libandroid, libEGL, libfmod, libfmodstudio, libdl, libsentry-android, libsentry, libm, libc++_shared, libc |
| libimage_processing_util_jni.so | 20 KB | 23 imports indefinidos; liblog, libandroid, libjnigraphics, libm, libdl, libc |
| libscid_sdk.so | 1,4 MB | 138 imports indefinidos; libandroid, liblog, libm, libc++_shared, libdl, libc |
| libsentry-android.so | 13 KB | 62 imports indefinidos; libsentry, libm, libdl, libc |
| libsentry.so | 493 KB | 129 imports indefinidos; libdl, liblog, libm, libc |
| libsupercell_clashroyale.so | 4,8 MB | 172 imports indefinidos; liblog, libz, libm, libdl, libc |

As dependências como libc.so, libm.so, libdl.so, liblog.so, libandroid.so, libEGL.so, libGLESv2.so e libjnigraphics.so são bibliotecas de plataforma Android; não são APKs ausentes. Elas precisam ser fornecidas pelo ambiente Android/Bionic e pela camada gráfica.

Dependências entre bibliotecas do próprio split incluem:
- libfmodstudio.so → libfmod.so
- libg.so → libscid_sdk.so, libfmod.so, libfmodstudio.so, libc++_shared.so, libsentry-android.so, libsentry.so
- libsentry-android.so → libsentry.so

## JNI observado

A inspeção da tabela dinâmica encontrou exports JNI em bibliotecas como:
- libQuagoTool.so: detecção de root/log.
- libdatastore_shared_counter.so: operações de contador persistente.
- libfmod.so e libfmodstudio.so: integração de áudio.
- libimage_processing_util_jni.so: operações de imagem/bitmap.
- libsentry-android.so: integração de telemetria.
- libflutter.so e libsupercell_clashroyale.so: exportam JNI_OnLoad.

A tabela dinâmica também revelou 499 imports indefinidos em libg.so e 492 em libflutter.so, além dos demais imports listados acima. O núcleo Titan em libg.so exporta métodos JNI para o ciclo de vida GameApp: criação, start/resume/pause/stop/destroy, eventos de superfície, toque, teclado, mouse, notificações, billing, HTTP e serviços Titan. Isso confirma que o JNI Titan real é muito maior que um pequeno conjunto de stubs.

A lista de símbolos não é uma especificação de implementação JNI; cada assinatura precisa ser associada às classes e métodos do DEX e às APIs Android correspondentes.

## O que isso muda no Titan Loader

O loader legado em source/TitanRuntime/src/titan_native_loader.c está configurado para um protótipo antigo: carrega exatamente libfmod.so, libg.so e liboffline.so, com capacidade fixa para três módulos. Ele **não** carrega o conjunto oficial do Clash Royale. Não devemos substituir essa lista às cegas: primeiro é necessário obter a ordem real de System.loadLibrary/carregamento do APK e resolver a incompatibilidade soft-float Android vs hard-float ArkOS.

Próximas tarefas técnicas:
1. Extrair a tabela completa de símbolos indefinidos e versões ELF de cada .so, inclusive GNU hash.
2. Decodificar os pontos de carregamento no DEX e determinar a ordem real de inicialização.
3. Definir uma fronteira de ABI ARM Android compatível, sem misturar chamadas soft-float e hard-float.
4. Implementar stubs somente para APIs Android identificadas e documentadas; não retornar sucesso falso para serviços não implementados.
5. Testar relocations e dependências em ambiente isolado antes de executar construtores ou JNI_OnLoad.
6. Só depois integrar EGL/GLES, áudio, rede e ciclo de vida Titan.

## Limitações

- Análise estática; nenhum código do jogo foi executado.
- Não confirma que o RK3326 consiga executar o jogo com desempenho aceitável.
- Não confirma compatibilidade do driver GLES do R36S com os requisitos do app.
- Não confirma login, serviços online, compras, integridade ou controles.
- A ordem completa de carregamento ainda não foi estabelecida.
