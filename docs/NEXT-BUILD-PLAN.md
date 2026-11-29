# NEXTOS TITAN — próxima build (etapas 1, 2 e 3)

## Objetivo
Preparar a análise dos APKs oficiais de Clash Royale e Brawl Stars, avaliar a viabilidade de um runtime Android no userspace ARMHF do R36S e ampliar o Titan JNI somente com evidência extraída dos pacotes oficiais.

## Etapa 1 — auditoria dos APKs
- Usar `scripts/analyze-apks.py` em APK/XAPK/APKM oficiais fornecidos pelo usuário.
- Relatar cada APK interno, DEX, diretórios ABI, bibliotecas `.so`, cabeçalho ELF e SHA-256.
- Não inferir ABI apenas pelo nome/extensão do arquivo.
- O auditor é somente leitura e não altera nem executa APKs.
- A análise de manifest binário, package ID, min/target SDK, split dependencies, DEX methods e imports ELF detalhados permanece uma etapa adicional; não declarar esses campos analisados se não forem efetivamente decodificados.

## Etapa 2 — ART/runtime
- Usar `scripts/probe-android-runtime.py RUNTIME_ROOT` para verificar a presença estrutural de ART, linker, Bionic e framework Java.
- Um resultado positivo não significa que ART inicializa: ainda é necessário Android framework, serviços, linker namespace, propriedades, permissões, SELinux, binder e integração gráfica/áudio.
- Não copiar apenas `libart.so` e chamar isso de runtime. ART é parte de um userspace Android integrado.
- A seleção final do runtime fica pendente até receber os APKs e validar o kernel/userspace do aparelho. Nenhum runtime Android é incluído nesta build.

## Etapa 3 — JNI/Titan
- O JNI em `source/TitanRuntime` é um subconjunto ABI experimental auditado contra um APK beta antigo, não contra os APKs oficiais Supercell.
- O CI continua testando os slots JNI já implementados e a compilação ARMHF.
- Não ativar `JNI_OnLoad`, construtores ELF ou o botão Launch.
- Após a auditoria oficial, mapear classes, assinaturas nativas, slots JNI e callbacks observados. Implementar somente os métodos necessários e testar com CheckJNI/ambiente equivalente.
- Não declarar Java/ART funcional por passar em autoteste de tabela JNI.

## Entrada necessária
Enviar os arquivos oficiais APK/XAPK/APKM de Clash Royale e Brawl Stars. Se forem pacotes divididos, fornecer o conjunto completo de splits baixado da fonte oficial. Não incluir arquivos no repositório público; a auditoria pode ser executada localmente e seus relatórios JSON compartilhados.
