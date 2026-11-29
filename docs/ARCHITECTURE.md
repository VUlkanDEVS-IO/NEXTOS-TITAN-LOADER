# Arquitetura inicial — NEXTOS TITAN LOADER

## Separação em camadas

- **Launcher nativo:** menu SDL2, navegação por gamepad, foco visual, configurações e diagnóstico.
- **Game profile:** metadados do jogo, caminhos de dados e mapeamento de controle.
- **Runtime adapter:** interface abstrata para verificar dependências e iniciar uma build compatível.
- **Input backend:** SDL game-controller para botões físicos. Toque virtual só será ativado quando houver um mecanismo suportado no NextOS.
- **Graphics backend:** EGL/GLES consultado em tempo de execução; não expor opções que o driver não suporte.

## Requisitos do launcher

- ELF32 ARM EABI5 hard-float para o alvo atual.
- Interface legível em tela pequena, navegação integral por controles físicos.
- Sem dependência de terminal para o usuário final.
- Logs em arquivo e modo de diagnóstico separado.
- Falha segura: se o runtime ou os assets do jogo estiverem ausentes, exibir o motivo e voltar ao menu.

## Compatibilidade dos jogos

O launcher não converte APK em executável Linux. O suporte a cada jogo depende do runtime e das APIs exigidas pelo APK. O protótipo TitanRuntime existente é apenas uma base experimental de loader/JNI parcial e ainda não constitui ART.

## Critérios mínimos de aceite

1. Launcher abre no R36S.
2. Navegação por D-pad e botões funciona sem teclado.
3. Cada cartão mostra corretamente instalado / ausente / incompatível.
4. Configurações são salvas por jogo.
5. Uma build compatível inicia e retorna ao launcher sem travar.
6. Controles são testados no aparelho real antes de serem declarados funcionais.
