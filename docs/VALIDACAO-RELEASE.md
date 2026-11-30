# Validação da preparação 0.0.1

- Código C++ de produção e CMakeLists.txt preservados, com comparação dos arquivos originais.
- Mesmos conjuntos de flags do compilador nos builds original e público; C++23, Ninja e Release mantidos. Nenhuma otimização adicional.
- Quatro suítes automatizadas aprovadas, incluindo 44 casos do loader e o fluxo de widgets.
- Portable aberto em diretório isolado, PATH limitado ao System32, sem QTDIR ou configuração global de plugins.
- Qt, Unicorn e runtime C++ observados dentro da pasta portable pela enumeração dos módulos carregados.
- Decoder executado com o runtime .NET empacotado.
- Mesmo PKG local testado: seis instruções e efeitos verificados, antes de interrupção controlada. O arquivo de entrada não acompanha a Release.
- Não houve teste em outro computador ou máquina virtual Windows limpa. O teste de isolamento foi realizado no computador de preparação.
- Não houve commit, push ou publicação remota. O repositório Git da cópia pública começa sem histórico.
- Conversas, prompts, logs privados, configurações pessoais e caminhos do operador foram excluídos da cópia pública. As evidências JSON são cópias sanitizadas; os resultados científicos relevantes foram mantidos.
- Nomes e e-mails existentes em avisos de copyright de terceiros foram preservados. Não pertencem aos dados privados do operador e não são históricos de desenvolvimento.
- O auxiliar foi compilado usando o caminho anônimo P:, com os mesmos argumentos do comando existente. Binaries não foram editados para retirar strings. Nenhuma referência ao diretório real de trabalho ou ao nome do operador permanece nos binários próprios verificados.
