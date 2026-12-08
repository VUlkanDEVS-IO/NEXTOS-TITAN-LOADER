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
- `docs/`: arquitetura, compatibilidade, estado e screenshots
- `scripts/`: build, diagnóstico do R36S, inventário ELF ARM32 e auditoria recursiva de dependências
- `source/`: checkout do protótipo TitanRuntime anterior
- `.github/workflows/`: build ARMHF automatizado

## Etapa atual
- Tela inicial com cartões dos dois jogos.
- Navegação por D-pad e botões A/B no SDL GameController.
- Tela de detalhes por jogo e tela de controles.
- Adaptador de runtime que bloqueia a inicialização com uma mensagem clara.
- Perfis iniciais de controles, ainda sem injeção de toque.
- Script de diagnóstico read-only para o R36S.
- Build 707: filesystem guest sandbox com `openat`/`openat64`, testes ARMHF/QEMU e pacote SD validado.
- Build 708: sondas de Binder UAPI, EGL/GLES2 (contexto pbuffer + `glReadPixels`) e preflight estrutural de imagem Android 10 ARM32. A Build 910 concluiu com sucesso a pipeline de compilação, testes host + ARMHF/QEMU e validação do pacote.
- Build 709: analisador recursivo de `DT_NEEDED` validado contra as 14 bibliotecas do XAPK oficial 160402017; 61 ocorrências externas ainda pendentes.
- Build 710: base software de slots TLS ARM32 e contexto por thread.
- Build 711: DTV ARM32, alocação lazy de `PT_TLS`, refresh de geração e provider `__tls_get_addr`; 605 exports. O TLS estático e o TPIDR Bionic real continuam pendentes.
- Build 712: layout inicial Variant-I de TLS estático e imagem software-only por thread; TCB privado, TPIDR guest e TLSDESC continuam pendentes.
- Build 713: protótipo de gate TPIDR ARMv7 para entrada guest e callback host; ainda não integrado a todos os imports e não é runtime Android completo.

**Isso ainda não executa ART, Zygote, serviços Android ou Clash Royale.** A inspeção estrutural da imagem Android não equivale a iniciar o runtime; as sondas Binder/GLES também não implementam o framework Android nem a superfície do jogo. O botão Launch permanece bloqueado.

## Prévia visual

As capturas abaixo são geradas pela CI e mostram a interface do launcher em 640×480. Clique em qualquer imagem para abrir em tamanho completo.

| Tela inicial | Detalhes do Clash Royale |
|:--:|:--:|
| [![NEXTOS Titan — tela inicial](docs/screenshots/01-home.png)](docs/screenshots/01-home.png) | [![NEXTOS Titan — detalhes do Clash Royale](docs/screenshots/02-clash-royale-details.png)](docs/screenshots/02-clash-royale-details.png) |
| Importador de APK | Configurações e controles |
| [![NEXTOS Titan — importador](docs/screenshots/03-importer.png)](docs/screenshots/03-importer.png) | [![NEXTOS Titan — configurações](docs/screenshots/04-settings.png)](docs/screenshots/04-settings.png) |

> **Importante:** são prévias visuais do launcher/importador, não capturas do Clash Royale em execução nem prova de teste físico concluído no R36S. O runtime Android ainda não está completo e o botão Launch permanece bloqueado.

[Ver galeria e notas das screenshots](docs/screenshots/README.md).

## Inventário para o linker ARM32

A ferramenta `scripts/inventory-arm32-elf.py` analisa recursivamente uma pasta com bibliotecas `.so` extraídas do split `armeabi-v7a` e gera JSON com hash SHA-256, cabeçalho ELF, `DT_NEEDED`, tags dinâmicas, relocations por tipo, imports/exports de `.dynsym`, segmentos e informações de versão.

Exemplo em Linux com GNU binutils instalado:

```sh
python3 inventory-arm32-elf.py --input-dir ./config.armeabi_v7a/lib/armeabi-v7a --output arm32-elf-inventory.json
```

A ferramenta apenas inspeciona arquivos; não carrega nem altera bibliotecas. O relatório precisa ser executado sobre os `.so` exatos da versão do APK antes de implementar a matriz final de relocations.

## Auditoria recursiva de dependências ELF

O `scripts/resolve-elf-dependencies.py` lê `DT_NEEDED`/`DT_SONAME`, percorre dependências recursivamente, detecta bibliotecas ausentes, nomes ambíguos e ciclos, e calcula a ordem dependência-primeiro. Ele não carrega, reloca nem executa `.so`. `package_order` é informativa; `load_order` só é preenchida quando todas as dependências informadas foram resolvidas. Nomes passados por `--platform-lib` são declarações/assunções, não prova de que a biblioteca ou seus exports existem no Android-alvo.

Auditoria real do Clash Royale 160402017: [relatório Build 709](docs/BUILD-709-RECURSIVE-ELF-DEPENDENCIES.md) e [grafo JSON](docs/audits/build709-clash-royale-160402017-dependencies.json). O resultado continua bloqueado sem uma imagem Android ARM32 correspondente para verificar os SONAMEs de plataforma.

## Limite técnico importante

O R36S usa Linux ARMHF. APKs Android oficiais não iniciam diretamente no Linux. É necessário um runtime Android compatível e completo, incluindo ART, Bionic, serviços Android, rede e integração gráfica. O protótipo TitanRuntime existente é apenas um loader ELF/JNI parcial e NÃO executa os APKs oficiais.

O projeto não modifica APKs, não contorna autenticação, não burla anti-cheat e não interfere nos servidores da Supercell. O botão de iniciar fica bloqueado até existir um runtime comprovado.

## Diagnóstico físico no R36S

O pacote inclui uma entrada de port para o EmulationStation: **Ports > NEXTOS TITAN - Diagnostico**. Ela executa sondas somente de leitura para Binder, EGL/GLES, memória, kernel e dispositivos e grava `roms/ports/nextos-r36s-diagnostic.txt`. Envie esse relatório para análise antes de habilitar qualquer tentativa de iniciar o APK.

O diagnóstico não executa ART, Android Framework ou Clash Royale; é a etapa de validação física do host.

## Créditos

- **Desenvolvimento e manutenção:** `darkzzz___` (Discord e redes sociais)
- **Reddit:** `enzolas140-ports`
- **Organização do projeto:** `VUlkanDEVS-IO`

## Build

O pacote `darklauncher-r36s-armhf.zip` é montado e validado pelo GitHub Actions. Ele contém o launcher SDL2 ARMHF, probes de diagnóstico, scripts, perfis e documentação. Não inclui APKs de jogos, ART, Bionic ou Android Framework. Requer as bibliotecas SDL2/ARMHF disponíveis no firmware do aparelho. O artefato pode ser baixado na aba Actions do repositório.

Consulte `docs/STATUS.md`, `docs/OFFICIAL-APK-COMPATIBILITY.md` e `docs/ARM32-LINKER-PLAN.md` antes de instalar ou avançar no runtime. O linker ELF32 ARM novo é experimental e opt-in; não torna o APK executável por si só.