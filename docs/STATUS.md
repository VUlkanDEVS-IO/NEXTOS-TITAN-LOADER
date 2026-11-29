# Estado do projeto

Atualizado em 2026-11-29.

## Concluído na base inicial
- Interface SDL2 com tela inicial, detalhes por jogo e tela de controles.
- Navegação SDL GameController por D-pad, A, B, START e BACK.
- Adaptador de runtime separado: bloqueia a inicialização enquanto Android ART/runtime não estiver instalado.
- Perfis separados para Clash Royale e Brawl Stars.
- Perfis conceituais de controles para tap/deploy e dual-stick.
- Diagnóstico read-only para kernel, memória, GPU, input e bibliotecas do R36S.
- Política de não modificar APKs, autenticação, anti-cheat ou memória dos jogos.

## Estado real / sem promessas falsas
- Código do launcher escrito: sim.
- Compilação ARMHF: ainda não executada.
- Execução no R36S: não testada.
- Controles por toque nos jogos: não implementados.
- APKs oficiais online: não executáveis ainda; falta runtime Android compatível.
- Runtime Titan anterior: loader ELF/JNI parcial, não é Android ART e não executa os APKs oficiais.

## Próxima sequência
1. Configurar build ARMHF automatizado.
2. Compilar e testar o binário no R36S; confirmar SDL2/ABI/GLIBC.
3. Executar o diagnóstico no aparelho e avaliar kernel, GPU, memória e input.
4. Investigar runtime Android tecnicamente compatível com kernel e userspace.
5. Manter Launch desabilitado até validação real.
6. Implementar touch bridge somente se houver mecanismo suportado e testável.
