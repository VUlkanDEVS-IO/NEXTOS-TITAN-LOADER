# Estado do projeto

Atualizado em 2026-11-29.

## Concluído nesta etapa

- Projeto dedicado criado na Área de Trabalho.
- Repositório experimental TitanRuntime copiado para `source/`.
- Interface SDL2 com tela inicial, detalhes por jogo e tela de controles.
- Navegação SDL GameController por D-pad, A, B, START e BACK.
- Adaptador de runtime separado: bloqueia a inicialização com motivo explícito enquanto Android ART/runtime não estiver instalado.
- Perfis separados para Clash Royale e Brawl Stars.
- Perfis conceituais de controles para tap/deploy e dual-stick.
- Diagnóstico read-only para kernel, memória, GPU, input e bibliotecas do R36S.
- Política de não modificar APKs, autenticação, anti-cheat ou memória dos jogos.
- Workflow GitHub Actions preparado para cross-compile ARMHF e empacotamento.

## Estado real / sem promessas falsas

- Código do launcher escrito: sim.
- JSONs de perfis validados no Windows: sim.
- Compilação ARMHF: ainda não executada.
- Motivo: o PC Windows conectado não tem GCC/Clang, SDL2 dev package, Docker ou distribuição WSL instalada.
- Execução no R36S: não testada.
- Botões no launcher: implementados no código SDL2, aguardando compilação e teste físico.
- Controles por toque nos jogos: não implementados.
- APKs oficiais online: não executáveis ainda; falta runtime Android compatível.
- Runtime Titan anterior: loader ELF/JNI parcial, não é Android ART e não executa os APKs oficiais.

## Próxima sequência técnica

1. Executar o workflow ARMHF em um repositório GitHub que contenha este projeto.
2. Testar o binário no R36S e confirmar SDL2/ABI/GLIBC.
3. Executar `diagnose-r36s.sh` no aparelho e avaliar kernel, GPU, memória e input.
4. Investigar runtime Android que seja tecnicamente compatível com o kernel e o userspace do R36S.
5. Só então decidir se a execução oficial online é viável; manter Launch desabilitado até validação.
6. Implementar touch bridge apenas se o runtime suportar um método seguro e testável.

## Build 3 — recursive ELF dependency analysis

- Added `scripts/resolve-elf-dependencies.py`, a read-only ELF32/ELF64 dynamic-section parser.
- Reads `DT_NEEDED`, `DT_SONAME`, `DT_RPATH` and `DT_RUNPATH`.
- Resolves package libraries recursively, can distinguish explicitly supplied platform libraries, and reports missing/ambiguous imports.
- Detects dependency cycles and emits dependency-first load order only when the graph is acyclic.
- Includes a deterministic ELF32 ARM fixture self-test; the self-test passed on the connected Windows PC.
- Added the self-test to the GitHub Actions workflow and included the analyzer in the SD package.

**Boundary:** this is an analysis tool, not yet the native runtime loader. The current C loader still uses the fixed three-module sequence. This build does not execute an APK and does not make the port playable.

## Next technical sequence

1. Run the recursive analyzer against the exact official APK's extracted `armeabi-v7a` libraries and a verified Android platform library set.
2. Replace the C loader's fixed module sequence with the verified graph and dependency-first order.
3. Add ELF/relocation tests for each required dependency and stop on any unresolved import.
4. Complete and test real Bionic/JNI/ART and Android framework behavior; do not add fake success stubs.
5. Validate EGL/GLES, audio, network and input on the physical R36S.
6. Only then enable Launch and assemble a release ZIP; until then the existing package is launcher/diagnostics only.


## Build 4 ? integra??o do grafo ELF com o loader nativo (em implementa??o)

- O analisador agora pode exportar load-order.txt em ordem dependency-first.
- A exporta??o ? fail-closed: grafo com depend?ncia ausente, ambiguidade, ciclo ou erro n?o produz manifesto.
- O loader Titan recebeu API para consumir manifesto de nomes de arquivo, com valida??o de nomes, limite de 64 m?dulos e rejei??o de entradas duplicadas/caminhos.
- A sequ?ncia legada de tr?s m?dulos foi preservada como compatibilidade; a nova API permite ordem vari?vel.
- Nomes SONAME s?o copiados e mantidos at? o teardown, junto dos mapeamentos.
- Self-test local do analisador e py_compile passaram.
- Workflow atualizado para compilar o objeto C ARMHF com -Werror; esse teste ainda depende da execu??o do GitHub Actions.
- A compila??o do objeto n?o equivale a linkar o so_util, executar relocations ou validar o loader no R36S.
- Ainda n?o h? APK oficial analisado nesta m?quina; portanto n?o existe manifesto real para Clash Royale/Brawl Stars.

**Gate:** n?o habilitar Launch. A API consome uma ordem previamente gerada e validada; n?o substitui Bionic, ART, Binder, EGL/GLES, ?udio ou servi?os Android.
