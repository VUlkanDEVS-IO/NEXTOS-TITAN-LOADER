# NEXTOS Titan — build log (roadmap 1–100)

Esta contagem é a sequência de etapas de engenharia combinadas com o usuário; não é o número do GitHub Actions.

## Build 1/100 — Filesystem: final symlink hardening

- Substituída a verificação de `access()` baseada em `faccessat(parent, leaf, ...)`, que seguia o symlink final.
- A nova implementação fixa o objeto final com `O_PATH | O_NOFOLLOW`, rejeita symlinks finais (`ELOOP`) e consulta permissões no descritor fixado com `faccessat2(..., AT_EMPTY_PATH)`.
- Em kernels sem `O_PATH`, `AT_EMPTY_PATH` ou `SYS_faccessat2`, a função falha fechado com `EOPNOTSUPP`, em vez de voltar ao caminho vulnerável.
- Adicionado teste para symlink final que aponta para arquivo fora da raiz do sandbox.
- Testes host e ARMHF/QEMU estão definidos no workflow existente; aguardando execução desta revisão.
- Não significa que o filesystem Android esteja completo nem integrado ao launcher.

## Próxima build

Continuar a cobertura do filesystem Android com operações de metadados/descritores e testes de compatibilidade, preservando a separação entre descritores virtuais do guest e descritores do host.
