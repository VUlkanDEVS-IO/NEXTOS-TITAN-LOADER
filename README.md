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
- `docs/`: arquitetura, compatibilidade e estado
- `scripts/`: build e diagnóstico do R36S
- `source/`: checkout do protótipo TitanRuntime anterior
- `.github/workflows/`: build ARMHF automatizado

## Etapa atual
- Tela inicial com cartões dos dois jogos.
- Navegação por D-pad e botões A/B no SDL GameController.
- Tela de detalhes por jogo e tela de controles.
- Adaptador de runtime que bloqueia a inicialização com uma mensagem clara.
- Perfis iniciais de controles, ainda sem injeção de toque.
- Script de diagnóstico read-only para o R36S.
- ZIP de SD-card validado na Build 680: launcher ARMHF, probe, scripts, perfis e documentação.

## Limite técnico importante
O R36S usa Linux ARMHF. APKs Android oficiais não iniciam diretamente no Linux. É necessário um runtime Android compatível e completo, incluindo ART, Bionic, serviços Android, rede e integração gráfica. O protótipo TitanRuntime existente é apenas um loader ELF/JNI parcial e NÃO executa os APKs oficiais.

O projeto não modifica APKs, não contorna autenticação, não burla anti-cheat e não interfere nos servidores da Supercell. O botão de iniciar fica bloqueado até existir um runtime comprovado.

## Build
O build automatizado ARMHF será configurado em `.github/workflows/`. O artefato será apenas o launcher SDL2, não inclui os jogos nem um runtime Android.

Consulte `docs/STATUS.md` e `docs/OFFICIAL-APK-COMPATIBILITY.md` antes de tentar instalar.
