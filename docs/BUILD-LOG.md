# NEXTOS Titan — build log (roadmap 1–100)

Esta contagem é a sequência de etapas de engenharia combinadas com o usuário; não é o número do GitHub Actions.

## Build 1/100 — Filesystem: final symlink hardening

- Substituída a verificação de `access()` baseada em `faccessat(parent, leaf, ...)`, que seguia o symlink final.
- A nova implementação fixa o objeto final com `O_PATH | O_NOFOLLOW`, rejeita symlinks finais (`ELOOP`) e consulta permissões no descritor fixado com `faccessat2(..., AT_EMPTY_PATH)`.
- Em kernels sem `O_PATH`, `AT_EMPTY_PATH` ou `SYS_faccessat2`, a função falha fechado com `EOPNOTSUPP`, em vez de voltar ao caminho vulnerável.
- Adicionado teste para symlink final que aponta para arquivo fora da raiz do sandbox.
- CI #285: compilação ARMHF e empacotamento aprovados; o teste do sandbox passou em QEMU ARMHF.
- Build 1 encerrada com sucesso após a correção de compatibilidade com toolchains antigos; commit de correção `9cbc97a`.
- Não significa que o filesystem Android esteja completo nem integrado ao launcher.

## Build 2/100 — Filesystem: positional I/O

- Adicionados exports guest-ABI `pread`, `pread64`, `pwrite` e `pwrite64`.
- As operações usam exclusivamente o descritor host associado ao FD virtual; descritores padrão 0–2 e FDs inválidos são rejeitados.
- Adicionados testes de escrita/leitura em offset explícito e de preservação do offset compartilhado do arquivo.
- CI da Build 2 aprovado; ainda não há teste no R36S físico.

## Build 3/100 — Filesystem: duplicação de descritores virtuais

- Adicionados exports guest-ABI `dup` e `dup2`.
- `dup2` só aceita destinos na faixa virtual, não expõe nem substitui descritores do host e faz a troca sob lock.
- Descritores duplicados compartilham a descrição de arquivo/offset e podem ser fechados independentemente.
- Testes cobrem compartilhamento do offset, substituição do destino e contagem de FDs virtuais.
- CI #46307894419, #46307925221 e #46307941291: aprovados; ainda não há teste físico no R36S.

## Build 4/100 — Filesystem: sincronização e permissões por FD

- Adicionados exports guest-ABI `fdatasync()` e `fchmod()` para descritores virtuais.
- As operações validam a tabela de descritores e nunca aceitam FDs do host.
- `fchmod()` limita os bits de modo aplicados a `0777`; bits fora da máscara permitida são rejeitados.
- Testes cobrem alteração de modo, sincronização e descritor inválido.
- CI #46308137311, #46308151062, #46308162749 e #46308172635: todas as execuções concluídas com sucesso; ainda não há teste físico no R36S.

## Build 5/100 — Filesystem: metadados com ABI Android ARM32

- Adicionada estrutura `TitanAndroidStat32`, separada de `struct stat` do host, seguindo o layout LP32 ARM documentado pelo Bionic.
- Implementados exports `stat`, `stat64`, `lstat`, `lstat64`, `fstat` e `fstat64`; conversão explícita dos campos, timestamps e tamanhos.
- Consultas por caminho resolvem o diretório pai dentro do sandbox e rejeitam symlink final (`ELOOP`) para não permitir saída da raiz.
- Consultas por FD aceitam somente descritores virtuais; ponteiro de saída nulo retorna `EFAULT`.
- Testes adicionados para tamanho, modo, inode/dispositivo, caminho fora do sandbox, symlink final e FD inválido.
- CI pendente; não testado no R36S físico.

## Próxima build

Aguardar CI da Build 5 e, se aprovado, avançar para operações de diretório (`opendir/readdir/closedir`) com handles virtuais.
