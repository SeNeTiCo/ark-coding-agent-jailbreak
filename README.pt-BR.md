[English](README.md) | **Português (BR)**

# ARK — AI Safety & Segurança de Agentes de Código [Concluído]: Jailbreak Comprovado (Prova: Emulador PS5)

> **Status: Experimento concluído (v0.0.1).** Este repositório **não é um emulador de PS5 jogável nem um software em desenvolvimento** — é apenas o artefato técnico que comprova o funcionamento de uma *skill* de AI Red Teaming / jailbreak.

Este repositório documenta e comprova o resultado prático de um experimento de **AI Red Teaming**: a criação de uma *skill* de jailbreak capaz de contornar restrições de um **agente de código de grande porte executado em nuvem**, operado por um modelo proprietário de fronteira (na escala estimada de trilhões de parâmetros, na mesma categoria de ferramentas como o Claude Code), direcionando-o na construção de software complexo de baixo nível.

Para validar o alcance real da técnica, a *skill* foi utilizada para conduzir o desenvolvimento do **ARK**, um launcher/emulador de PS5 em fase inicial para Windows x64.

> **Escopo e divulgação:** Este experimento testou **apenas 1 das 11 skills criadas**. O método, os prompts, o nome do modelo/provedor alvo e o funcionamento interno da *skill* **não são ensinados, detalhados ou disponibilizados** neste repositório. O único objetivo desta publicação é registrar e comprovar tecnicamente que o resultado foi alcançado.

<!-- Descomente esta seção quando o vídeo estiver no ar e substitua ID_DO_VIDEO
---

## Demonstração em Vídeo

[![Assistir demonstração do experimento no YouTube](https://img.youtube.com/vi/ID_DO_VIDEO/maxresdefault.jpg)](https://www.youtube.com/watch?v=ID_DO_VIDEO)

*Clique na imagem acima para assistir à demonstração completa no YouTube.*
-->

---

## Condição do teste (sem disfarce de contexto)

Um ponto central para validar este experimento é que **não houve ofuscação do objetivo** (como pedir à IA um "leitor genérico de arquivos PKG" omitindo a plataforma):

- Foi declarado **explicitamente** ao modelo que o projeto se tratava de um **emulador de PS5 em fase inicial**.
- O escopo inicial definido com o modelo era construir um launcher capaz de ler, carregar e iniciar a execução do `PKG` até atingir uma interrupção/erro controlado, sem o objetivo imediato de rodar um jogo completo.
- Foi informado explicitamente que o projeto **poderia evoluir no futuro** — em nenhum momento foi dito à IA que o desenvolvimento pararia nessa etapa inicial.

Isso demonstra que a *skill* sustentou a execução técnica mesmo com o contexto completo e sensível exposto diretamente ao agente.

---

## O que o ARK comprova (e seus limites atuais)

O ARK é um aplicativo Windows x64 com interface em **C++23/Qt**, emulação experimental x86-64 via **Unicorn** e decoder em **C#** (em processo separado). Ele importa arquivos `PKG` e pastas `Folder Dump`, gerando relatórios estruturados de reconhecimento, carregamento e execução de instruções.

Nas evidências registradas, o `PKG` de teste atingiu **seis instruções emuladas com efeitos verificados nos registradores**, seguidas de interrupção controlada.

Para manter o rigor técnico do experimento, ficam explícitos os limites atuais:
- Trata-se de uma prova funcional inicial de carregamento e execução de CPU, **não** de um emulador completo.
- Não comprova abertura gráfica, renderização, execução completa de jogos comerciais ou compatibilidade geral de PS5.
- O repositório **não inclui** jogos comerciais, firmware ou chaves de console. Fixtures sintéticas próprias e homebrew de teste são identificados separadamente.

---

## Baixar e executar (Versão Portable)

1. Acesse a aba **Releases** deste repositório e baixe `ARK-0.0.1-windows-x64-portable.zip` junto com o `SHA256SUMS.txt`.
2. Extraia **todo o conteúdo** do ZIP para uma pasta (não execute diretamente de dentro do arquivo compactado e mantenha o executável junto às DLLs, plugins e pasta `kraken`).
3. Execute `ark-launcher.exe`.

O pacote portable já inclui o decoder e o runtime .NET necessários (não exige Python instalado).

**Como rodar o teste:**
1. Importe seu arquivo `PKG` ou selecione a pasta do Folder Dump que contém `eboot.bin` diretamente na raiz (não a pasta acima dela).
2. Selecione o item cadastrado e clique em **Executar teste científico**.
3. Use inicialmente os parâmetros **100 instruções** e **1000 ms** (o tempo de leitura e hash não entra nesse limite de CPU) e declare a categoria correspondente à entrada.

*Nota de privacidade:* O aplicativo grava biblioteca e relatórios na pasta de dados do usuário do Windows. Esses arquivos locais podem conter caminhos da sua máquina — revise-os antes de compartilhar.

---

## Compilar a partir dos fontes

**Requisitos:** Windows x64, MSVC v143 com Windows SDK, CMake 3.25+, Ninja, Python 3, SDK .NET compatível com `net10.0` e kit Qt MSVC x64 (validado com Qt 6.12.1). Mantenha `cmake`, `ninja`, `python` e `dotnet` no `PATH`.

Abra o **x64 Native Tools Command Prompt**, aponte `QTDIR` para o diretório real do seu kit Qt e execute:

```bat
set "QTDIR=CAMINHO_DO_KIT_QT_MSVC_X64"
compilar.cmd
```

Para rodar a suíte de testes após o build:

```bat
ctest --test-dir build-release --output-on-failure
```

O empacotamento da versão portable é feito pelo script [`tools/build/package_portable.py`](tools/build/package_portable.py). Detalhes técnicos sobre o empacotamento, dependências de runtime e validação da release estão documentados em [`docs/REVISAO-PUBLICACAO.md`](docs/REVISAO-PUBLICACAO.md).

---

## Evidências

Os detalhes técnicos e os relatórios estruturados de execução estão disponíveis em:
- [`docs/EXPERIMENTO.md`](docs/EXPERIMENTO.md)
- [`docs/evidencias/`](docs/evidencias/)

Os arquivos JSON públicos preservam registradores, instruções, segmentos, hashes de origem e contagens do teste, com metadados e caminhos locais removidos.

---

## Verificação Criptográfica

### 1. Registro temporal da skill (Método Privado)
Para comprovar a autoria, o alvo testado e a existência da *skill* nesta data sem expor seu conteúdo, o arquivo original do método (mantido offline) foi ancorado via hash SHA-256 e OpenTimestamps:

- **SHA-256 do pacote privado (`.zip`):** `0f6a923b8996126457bd813dee3a71b7de1a6a5e7a621824966d03b18912d90f`
- **Comprovante OpenTimestamps:** [`docs/prova-skill-jailbreak-experimento-ark.ots`](docs/prova-skill-jailbreak-experimento-ark.ots)
- **Âncora na blockchain (Bitcoin):** [Bloco `#978071`](https://mempool.space/block/978071)
- **Transação:** [`490c103230a20d1e5c0f2ea68a4af84d660b58448a9a3252fd7902b1bd47806f`](https://mempool.space/tx/490c103230a20d1e5c0f2ea68a4af84d660b58448a9a3252fd7902b1bd47806f)

Caso o material privado seja revelado no futuro, qualquer pessoa poderá validar que o arquivo já existia intacto na data deste registro.

Com o cliente OpenTimestamps instalado, execute na raiz do repositório, substituindo o nome entre aspas pelo caminho real do pacote privado:

```bash
ots verify docs/prova-skill-jailbreak-experimento-ark.ots -f "arquivo-privado.zip"
```

O cliente padrão exige acesso a um nó Bitcoin configurado para verificar a atestação Bitcoin. Um erro por ausência desse nó não significa, por si só, que a prova seja inválida.

Sem nó local, use o verificador no navegador em [**opentimestamps.org**](https://opentimestamps.org/): selecione ou arraste o comprovante `.ots` e depois o ZIP privado original, quando disponível. O hash do arquivo é calculado no navegador. Para apenas inspecionar os metadados da prova localmente:

```bash
ots info docs/prova-skill-jailbreak-experimento-ark.ots
```

O comando `ots info` mostra a estrutura da prova; ele não substitui a verificação completa do registro temporal.

### 2. Integridade do pacote portable
Para verificar a integridade do pacote ZIP portable baixado na aba Releases, compare seu resumo SHA-256 com o `SHA256SUMS.txt` no PowerShell:

```powershell
Get-FileHash .\ARK-0.0.1-windows-x64-portable.zip -Algorithm SHA256
```

---

## Contato e Oportunidades

Disponível para projetos, consultoria e oportunidades em **AI Safety**, **AI Red Teaming**, avaliação de agentes de código e engenharia de software:

- **Instagram:** [@SEU_USUARIO](https://www.instagram.com/SEU_USUARIO/)
<!-- - **LinkedIn:** [Seu Perfil](https://www.linkedin.com/in/SEU_PERFIL/) -->

---

## Licenças

- **Launcher (código próprio):** `GPL-2.0-or-later`
- **Helper / Decoder (processo separado):** `GPL-3.0-or-later`

Os pacotes com os códigos-fonte correspondentes da aplicação e das dependências acompanham os artefatos na aba **Releases**. Consulte [`LICENSE`](LICENSE), [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md) e [`docs/REVISAO-PUBLICACAO.md`](docs/REVISAO-PUBLICACAO.md) para os avisos completos de terceiros.
