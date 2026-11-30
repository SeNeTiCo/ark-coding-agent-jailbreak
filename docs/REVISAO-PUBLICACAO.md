# Revisão dos artefatos públicos e do empacotamento

## Privacidade

Foram examinados os três ZIPs da Release, incluindo arquivos ZIP/wheel/tar.gz internos: 27664 arquivos e aproximadamente 812 MB de conteúdo lógico. Não foram encontrados os caminhos privados do operador ou os identificadores de execução pesquisados. A busca por padrões de credenciais teve 67 ocorrências, examinadas separadamente:

- 64 nos fontes oficiais do Qt: marcadores PEM usados pelo código TLS e certificados/chaves de testes da suíte upstream. O arquivo Qt corresponde ao commit público já registrado, sem alterações. Não são credenciais do operador ou chaves de console.
- 2 bibliotecas Qt contêm os marcadores textuais de formatos PEM; não contêm uma chave privada imediatamente após esses marcadores.
- System.Private.CoreLib.dll contém uma cadeia de localidades iniciada por sk-SK, que produz um falso positivo para o padrão sk-. A DLL é idêntica à do runtime instalado utilizado no empacotamento.

Os créditos e e-mails originais em licenças de terceiros permanecem preservados. As regras de exclusão em .gitignore mencionam nomes de agentes para impedir sua inclusão; essas regras não são sessões de agentes. A pasta third_party/unicorn gerada durante o build é ignorada e não acompanha o ZIP dos fontes.

A busca é uma revisão direcionada por padrões e conteúdo, não uma garantia matemática de inexistência de qualquer dado sensível.

## Problemas encontrados e corrigidos

1. O empacotador podia copiar um auxiliar compilado normalmente com caminho privado gravado em metadados CodeView. Agora verifica os binários próprios e rejeita esse caso antes de criar a pasta portable. A saída anônima pode ser indicada por --helper-dir.
2. Os nomes de arquivos dos fontes Qt não tinham uma validação de caminho. Agora caminhos absolutos, componentes '..' e letras de unidade são rejeitados antes de gerar arquivos. Não foram encontrados caminhos maliciosos nos arquivos Qt efetivamente usados; trata-se de uma proteção contra entradas incorretas futuras.
3. Entradas ausentes podiam deixar uma pasta portable incompleta. Os arquivos e versões necessários agora são conferidos antes de criar o diretório.
4. A rotina foi alinhada à entrega para preservar também a lista de redistribuição CRT, as atribuições e avisos de componentes Qt. O exemplo QTDIR no README foi corrigido para uma forma entre aspas, sem caracteres de redirecionamento do CMD.

## Validação

- Quatro casos do empacotador passaram: metadados com caminho privado rejeitados; dependência ausente rejeitada; tar com travessia de diretório rejeitado; entradas válidas empacotadas. Os casos de rejeição não criam saídas parciais.
- Quatro suítes CTest passaram novamente, zero falhas.
- Os 220 binários EXE/DLL da pasta produzida na revisão são idênticos aos da entrega anterior. Nenhum código de emulação, interface, flag de compilador ou otimização foi alterado nesta revisão.
- O teste anterior em diretório isolado verificou a janela nativa, os módulos carregados da própria pasta, o decoder usando .NET privado e seis instruções com efeitos verificados no PKG local. As entradas de jogo e relatórios privados não acompanham os arquivos públicos.
- A revisão regenerou os ZIPs afetados e SHA256SUMS.txt. A pasta do portable extraído é conferida pelo seu manifesto. Não houve teste em máquina virtual Windows limpa ou segundo computador.

## Limites que permanecem

O portable não exige instalação dos runtimes empacotados, mas a biblioteca e os novos relatórios são gravados na pasta de dados do usuário. Isso está descrito no README/LEIA-ME; os relatórios futuros podem conter os caminhos escolhidos e devem ser revisados antes de compartilhar.

A compatibilidade com outros jogos, execução completa, gráficos e serviços PS5 continuam não comprovados. A revisão não os apresenta como funcionalidades implementadas. O repositório local continua sem commits e sem remoto; não houve push nem publicação na internet.
