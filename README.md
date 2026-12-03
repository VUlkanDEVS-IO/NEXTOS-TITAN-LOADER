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
- `scripts/`: build, diagnóstico do R36S e inventário ELF ARM32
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

**Isso ainda não executa ART, Zygote, serviços Android ou Clash Royale.** A inspeção estrutural da imagem Android não equivale a iniciar o runtime; as sondas Binder/GLES também não implementam o framework Android nem a superfície do jogo. O botão Launch permanece bloqueado.

## Screenshots
A galeria das quatro telas SDL2 do launcher (640×480) está em [`docs/screenshots/`](docs/screenshots/README.md). São prévias visuais da interface, não capturas do jogo em execução nem prova de teste físico no R36S.

## Inventário para o linker ARM32

A ferramenta `scripts/inventory-arm32-elf.py` analisa recursivamente uma pasta com bibliotecas `.so` extraídas do split `armeabi-v7a` e gera JSON com hash SHA-256, cabeçalho ELF, `DT_NEEDED`, tags dinâmicas, relocations por tipo, imports/exports de `.dynsym`, segmentos e informações de versão.

Exemplo em Linux com GNU binutils instalado:

```sh
python3 inventory-arm32-elf.py --input-dir ./config.armeabi_v7a/lib/armeabi-v7a --output arm32-elf-inventory.json
```

A ferramenta apenas inspeciona arquivos; não carrega nem altera bibliotecas. O relatório precisa ser executado sobre os `.so` exatos da versão do APK antes de implementar a matriz final de relocations.

## Limite técnico importante
O R36S usa Linux ARMHF. APKs Android oficiais não iniciam diretamente no Linux. É necessário um runtime Android compatível e completo, incluindo ART, Bionic, serviços Android, rede e integração gráfica. O protótipo TitanRuntime existente é apenas um loader ELF/JNI parcial e NÃO executa os APKs oficiais.

O projeto não modifica APKs, não contorna autenticação, não burla anti-cheat e não interfere nos servidores da Supercell. O botão de iniciar fica bloqueado até existir um runtime comprovado.

## Build
O pacote `darklauncher-r36s-armhf.zip` é montado e validado pelo GitHub Actions. Ele contém o launcher SDL2 ARMHF, probes de diagnóstico, scripts, perfis e documentação. Não inclui APKs de jogos, ART, Bionic ou Android Framework. Requer as bibliotecas SDL2/ARMHF disponíveis no firmware do aparelho. O artefato pode ser baixado na aba Actions do repositório.

Consulte `docs/STATUS.md`, `docs/OFFICIAL-APK-COMPATIBILITY.md` e `docs/ARM32-LINKER-PLAN.md` antes de instalar ou avançar no runtime. O linker ELF32 ARM novo é experimental e opt-in; não torna o APK executável por si só.
