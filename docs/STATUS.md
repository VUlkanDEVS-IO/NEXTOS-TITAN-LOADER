# Estado do projeto

Atualizado em 2026-11-29.

## Concluído nesta etapa
- Tela de seleção com cards para Clash Royale e Brawl Stars.
- Tela de importação que detecta arquivos `.apk`, `.xapk` e `.apkm` em `./imports/`, associados pelo nome do arquivo (`clash`/`royale` e `brawl`/`stars`).
- Diagnóstico somente leitura para detectar interfaces de rede Wi-Fi `wlan*`/`wl*`.
- Interface SDL2 com tela inicial, detalhes por jogo e tela de controles.
- Navegação SDL GameController por D-pad, A, B, START e BACK.
- Adaptador de runtime separado: bloqueia a inicialização enquanto Android ART/runtime não estiver instalado.
- Perfis separados para Clash Royale e Brawl Stars.
- Perfis conceituais de controles para tap/deploy e dual-stick.
- Diagnóstico read-only para kernel, memória, GPU, input e bibliotecas do R36S.
- Código antigo do TitanRuntime migrado para `source/TitanRuntime/`, com documentação, headers, loader ELF, ABI JNI parcial, testes e patch so_util.
- Autoteste JNI no host: aprovado no GitHub Actions.
- Compilação ARMHF do launcher SDL2: aprovada no GitHub Actions.
- Compilação ARMHF dos objetos de código antigo Titan: aprovada no GitHub Actions.
- Binário ELF32 ARM EABI5 hard-float gerado e verificado com readelf.
- Pacote ZIP do launcher publicado como artefato do GitHub Actions.

## Estado real / sem promessas falsas
- Binário ARMHF do launcher: compilado; ainda não testado no R36S físico.
- ABI do binário: ELF32 ARM, EABI5, hard-float, ARMv7-A/VFPv3-D16.
- Compatibilidade GLIBC: o workflow verificou o teto configurado de GLIBC 2.30.
- Fontes TitanRuntime: compilam como objetos e o autoteste JNI host passa; o runtime antigo não foi linkado como executável completo nesta etapa.
- Arquivo binário auxiliar antigo `vendor/armhf-stage1-support.zip.b64`: intencionalmente não migrado; estava excluído pelo .gitignore original e contém objetos pré-compilados opacos.
- Execução no R36S: não testada.
- Controles por toque nos jogos: não implementados.
- APKs oficiais online: não executáveis ainda; falta runtime Android compatível.
- Runtime Titan anterior: loader ELF/JNI parcial, não é Android ART e não executa os APKs oficiais.

## Próxima sequência
1. Instalar/testar o pacote no R36S e confirmar SDL2/ABI/GLIBC.
2. Executar o diagnóstico no aparelho e avaliar kernel, GPU, memória e input.
3. Investigar runtime Android tecnicamente compatível com kernel e userspace.
4. Manter Launch desabilitado até validação real.
5. Implementar touch bridge somente se houver mecanismo suportado e testável.
