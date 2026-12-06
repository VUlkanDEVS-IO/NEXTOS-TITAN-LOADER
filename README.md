# NEXTOS TITAN LOADER

Launcher nativo experimental para o R36S (RK3326), com perfis separados para os APKs oficiais online de Clash Royale e Brawl Stars.

## Plataforma-alvo

- Dispositivo: R36S
- Sistema pretendido: NextOS / ArkOS4Clone
- SoC: Rockchip RK3326
- Userspace pretendido: ARMHF hard-float
- Interface: SDL2
- Entrada do launcher: SDL GameController

## Estrutura

- `launcher/`: interface SDL2 e adaptador de runtime
- `profiles/`: perfis dos jogos, runtime e controles
- `assets/`: recursos visuais
- `docs/`: arquitetura, compatibilidade e estado
- `scripts/`: build e diagnóstico do R36S
- `builds/`: binários locais
- `source/`: checkout do protótipo TitanRuntime anterior
- `.github/workflows/`: build ARMHF automatizado

## O que existe nesta etapa

- Tela inicial com cartões dos dois jogos.
- Navegação por D-pad e botões A/B no SDL GameController.
- Tela de detalhes por jogo e tela de controles.
- Adaptador de runtime que bloqueia a inicialização com uma mensagem clara.
- Perfis iniciais de controles, ainda sem injeção de toque.
- Script de diagnóstico read-only para o R36S.

## Limite técnico importante

O R36S usa Linux ARMHF. APKs Android oficiais não iniciam diretamente no Linux. É necessário um runtime Android compatível e completo, incluindo ART, Bionic, serviços Android, rede e integração gráfica. O protótipo TitanRuntime existente é apenas um loader ELF/JNI parcial e NÃO executa os APKs oficiais.

O projeto não modifica APKs, não contorna autenticação, não burla anti-cheat e não interfere nos servidores da Supercell. O botão de iniciar fica bloqueado até existir um runtime comprovado.

## Build ARMHF

O build automatizado está em `.github/workflows/build-launcher-armhf.yml`. Ele deve ser executado em um repositório GitHub que contenha esta pasta na raiz. O artefato resultante é apenas o launcher SDL2, não inclui os jogos nem um runtime Android.

Build local em Linux com toolchain ARMHF e SDL2:
```sh
PKG_CONFIG_LIBDIR=/usr/lib/arm-linux-gnueabihf/pkgconfig:/usr/share/pkgconfig \
  ./scripts/build-launcher-armhf.sh
```

Para coletar informações do aparelho sem alterar arquivos do sistema, execute `scripts/diagnose-r36s.sh` no R36S.
Consulte `docs/STATUS.md` e `docs/OFFICIAL-APK-COMPATIBILITY.md` antes de tentar instalar.

## Recursive ELF dependency analyzer

`scripts/resolve-elf-dependencies.py` is a read-only ELF metadata tool. It follows `DT_NEEDED` recursively, reports missing or ambiguous libraries, detects cycles, and emits a dependency-first load order. It accepts explicit platform-library directories/names and does not load or execute native code.

Run its deterministic ELF32 ARM fixture tests:

```sh
python3 scripts/resolve-elf-dependencies.py --self-test
```

This analyzer is not yet wired into the C native loader and does not make official Android APKs executable.


## Build 4 ? Titan native dependency order

The recursive ELF analyzer can now emit a dependency-first shared-library filename manifest with
the --load-order-output option. It refuses to emit a manifest if any dependency is
missing/ambiguous, a cycle exists, or scanning fails. The Titan native loader
has a manifest-based initialization API with strict basename validation and a
64-module cap. The legacy three-library API remains for compatibility.

The GitHub workflow compiles the ARMHF loader object with warnings as errors.
This is compile-only: it does not link so_util, execute relocations, or make
the official online Android APKs runnable. See docs/BUILD-04-PLAN.md.
