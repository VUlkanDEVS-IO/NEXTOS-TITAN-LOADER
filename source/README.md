# Royale Offline — NextOS Titan (R36S / ArkOS)

Projeto experimental para investigar a execução do APK Royale Offline beta3 no R36S (RK3326, ARM32/ARMHF) por meio de um adaptador nativo baseado no loader NextOS/KOTOR.

## Estado real

**Bootstrap ARMHF criado; uma base parcial de JavaVM/JNIEnv está em desenvolvimento; o port ainda não é jogável.**

O APK usa bibliotecas nativas `armeabi-v7a` (`libfmod.so`, `libg.so`, `liboffline.so`) e a engine Supercell Titan. O runtime Unity/AArch64 de outros ports NextOS não carrega essas bibliotecas diretamente.

O executável `royale-offline-nextos` é um ELF32 ARM EABI5 hard-float PIE. Ele inicializa a tabela básica Android/Bionic e uma tabela JNI 1.6 parcial, valida os três módulos ELF e tenta aplicar relocations/resolver imports pela ordem observada no APK. Os construtores ELF e `JNI_OnLoad` continuam desativados; o jogo não é iniciado.

### Base JNI implementada nesta etapa

A análise de `JNI_OnLoad` real identificou chamadas a `JavaVM.GetEnv`; `libfmod.so` também chama `FindClass` para `org/fmod/AudioDevice`, `org/fmod/MediaCodec` e `org/fmod/FMOD`, e guarda referências com `NewGlobalRef`. A ponte de leitura FMOD utiliza `GetByteArrayElements` e `ReleaseByteArrayElements`.

Foi criada uma tabela ABI parcial para esses slots, handles explícitos dessas classes e armazenamento de byte arrays. O CI executa um autoteste no host e compila a mesma base para ARMHF. Isso **não** é ART/JVM: não há class loader geral, strings Java, IDs de métodos/campos, invocação de métodos, exceptions, objetos Android gerais ou callbacks Java completos.

## Limites atuais

Ainda faltam o bridge Bionic/POSIX completo exigido por `liboffline.so`, objetos/callbacks Android e AssetManager compatível com o APK, contexto EGL e as 65 importações GLES2 de `libg.so`, backend de saída de áudio FMOD e ciclo de vida Titan `GameApp`. O ABI parcial JNI ainda não foi validado executando os `JNI_OnLoad` reais no R36S.

O programa continua parando com código 78 antes do gameplay. Ele **não inicia o jogo e não deve ser anunciado como port jogável**. Só será considerado jogável depois de iniciar/renderizar no R36S, aceitar controles e passar por um teste repetível.

## Estrutura

- `TitanRuntime/src/royale_offline_nextos_main.c` — entrypoint e modo `--jni-selftest`.
- `TitanRuntime/src/titan_native_loader.c` — validação, relocations e resolução dos ELF ARM32.
- `TitanRuntime/include/titan_native_loader.h` — API do loader.
- `TitanRuntime/include/titan_android_compat.h` — API da tabela Android/Bionic básica existente.
- `TitanRuntime/include/titan_jni_runtime.h` e `TitanRuntime/src/titan_jni_runtime.c` — subconjunto ABI JNI 1.6.
- `TitanRuntime/src/titan_jni_runtime_test.c` — autoteste do subconjunto JNI.
- `TitanRuntime/include/titan_native_methods.h` — 62 assinaturas nativas extraídas do APK beta3.
- `TitanRuntime/src/titan_jni_abi_probe.c` — checagens de compilação das assinaturas JNI.
- `TitanRuntime/vendor/armhf-stage1-support.zip.b64` — objetos ARMHF de suporte usados para linkar o bootstrap, verificados por SHA-256 no CI.
- `TitanRuntime/docs/stage-1-executable.md` e `stage-2-jni-foundation.md` — escopo e limites atuais.
- `TitanRuntime/docs/apk-beta3-native-audit.md` — dependências ELF, JNI, Android, GLES2, POSIX e FMOD.

## Build

A workflow **Build ARMHF Titan stage-1 runtime** faz primeiro o autoteste JNI no host, depois compila o executável ARMHF usando um sysroot Debian Buster/glibc 2.28 e verifica o limite GLIBC do R36S. O artefato contém o executável e documentação; não contém o APK nem assets proprietários.

[Workflow ARMHF](https://github.com/enzolas140-ai/royale-offline-nextos-titan/actions/workflows/build-armhf.yml)

## Próximas etapas técnicas

1. Expandir o JNI com strings, IDs, objetos Android e callbacks apenas quando confirmados nos call sites reais.
2. Completar a resolução dos imports Bionic/POSIX exigidos por `liboffline.so`.
3. Validar as bibliotecas EGL/GLES2 e criar um contexto real no R36S antes de ligar os 65 imports GL.
4. Ligar FMOD a uma saída de áudio real e testar leitura de mídia.
5. Recuperar no DEX/Java o fluxo e os argumentos de `GameApp.init/createGameMain/start/update/stop/deinit`.
6. Só então executar constructors, `JNI_OnLoad` e o lifecycle, com validação real no aparelho.

## APK e direitos

Não coloque APKs, chaves, dumps privados ou bibliotecas de terceiros sem autorização no repositório. O workflow não baixa APK de fontes desconhecidas.

[executed on device: SnyX-PC (cde0589c-0418-41c7-a0c5-371e66fb4eb6)]