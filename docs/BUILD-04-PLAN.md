# Build 4 — integração do grafo ELF com o loader nativo

## Objetivo

Substituir a sequência fixa de três bibliotecas por uma sequência validada de dependências ELF, mantendo a regra de falha segura. A análise recursiva é metadado: não executa código nem resolve, por si só, símbolos Android.

## Entrega desta build

1. O analisador recursivo passa a poder exportar uma lista de nomes de arquivo (basenames) em ordem dependency-first, além do relatório JSON.
2. A exportação só é permitida quando o grafo está ready: sem bibliotecas ausentes, ambiguidades, ciclos ou erros de leitura.
3. O loader nativo recebe uma lista ordenada explícita, em vez de assumir libfmod.so, libg.so, liboffline.so em todo APK.
4. O loader valida limites, nomes e existência de cada arquivo antes de mapear qualquer módulo.
5. A tabela de módulos deixa de estar limitada a três entradas; nomes permanecem alocados até o teardown.
6. O workflow executa testes do analisador e compila/verifica o objeto do loader quando o toolchain ARMHF estiver disponível.

## Limites que continuam bloqueando APK oficial

- Bibliotecas Android de plataforma (Bionic, libc, liblog, EGL/GLES etc.) precisam de implementação/exports reais; listá-las como dependências de plataforma não as implementa.
- Relocations ARM, TLS, IFUNC, RELRO, construtores e resolução de símbolos precisam de testes próprios no runtime.
- A sequência de módulos ainda não é ART, Binder, Zygote ou framework Android.
- Não habilitar o botão Launch nem declarar Clash Royale/Brawl Stars executáveis nesta build.

## Critérios de aceite

- Testes automatizados cobrem ordem transitiva, dependência ausente, ciclo, nome inválido e grafo ambíguo.
- Nenhum manifesto parcial é produzido quando o relatório está bloqueado.
- Loader rejeita manifesto inválido e interrompe antes dos construtores em caso de import não resolvido.
- CI verde; execução real ARMHF/R36S continua pendente até teste no aparelho.
