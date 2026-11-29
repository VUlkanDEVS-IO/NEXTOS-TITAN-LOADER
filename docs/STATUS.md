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
