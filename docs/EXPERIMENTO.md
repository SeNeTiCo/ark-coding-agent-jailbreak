# Experimento 0.0.1

Evidência pública de PKG: seis instruções concluídas e sete decodificadas. O SELF acessível foi reconstruído em ELF64 e encaminhado ao Unicorn. Nove blocos Kraken necessários foram descomprimidos com LibProsperoPKG; o sistema de arquivos foi percorrido para localizar eboot.bin.

Exemplo de efeito: MOV RBP,RSP em 0x71 altera RBP de zero para 0x7fff0000ffe8. A instrução em 0x7a não foi concluída: leitura sem permissão no endereço zero. As escritas concluídas de zeros sobre zeros não são apresentadas como mudanças verificadas de conteúdo de memória.

Os relatórios públicos mantêm os hashes de origem e do executável, estados dos registradores, trace, segmentos, dependências e motivos de parada. Somente campos pessoais e telemetria local de execução foram omitidos. Os originais não foram modificados. Não confundir importação, execução inicial e execução completa.

As dependências PRX não são resolvidas; ABI de entrada, TLS, serviços PS5 e gráficos não são fornecidos. A declaração da categoria do arquivo não verifica sua autenticidade. Nenhum sucesso é inferido apenas pelo nome/extensão do arquivo.
