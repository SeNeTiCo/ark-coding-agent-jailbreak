# Componentes e licenças

- **Unicorn 2.1.4**: runtime GPLv2; cabeçalhos públicos LGPL2. Wheel oficial incluída, conferida pelo script de preparação. Fontes completos em third_party/research/unicorn-source.zip, com COPYING, COPYING.LGPL2 e CREDITS.TXT preservados. https://github.com/unicorn-engine/unicorn/tree/2.1.4
- **Qt 6.12.1**: módulos QtBase (Core, Gui, Widgets, Network, Concurrent e plugins usados) e QtSvg; os headers dos componentes utilizados oferecem GPL-2.0-only entre as opções. Binários de distribuição oficial, sem modificações locais. Os fontes dos commits identificados nos SBOMs instalados, configurações de build e avisos acompanham o pacote separado de fontes das dependências. https://doc.qt.io/qt-6/licensing.html
- **LibProsperoPKG**: copyright (C) 2026 SvenGDK, GPL-3.0-or-later. Commit 748eabf1b7d17819528cabf367d8e27109d8fce3. KrakenDecoder.cs e KrakenBitReader.cs inalterados. NOTICE upstream atribui a lógica derivada de ooz a Powzix. LICENSE, NOTICE e hashes em third_party/prospero-kraken. O adaptador ARK usa GPL-3.0-or-later e processo separado, sem ligação ao Unicorn. Nenhum módulo de criptografia/chaves foi incorporado. https://github.com/SvenGDK/LibProsperoPKG
- **ftpsrv PS5 v0.22**: John Törnblom, GPL-3.0-or-later; entrada homebrew de teste, não biblioteca ligada ao app. Binário original, licença e manifesto em tests/homebrew; fontes em third_party/research/ftpsrv-source.zip. https://github.com/ps5-payload-dev/ftpsrv
- **.NET**: runtime 10.0.15 e hostfxr 11.0.0, redistribuídos com LICENSE.txt e ThirdPartyNotices.txt originais na pasta kraken/runtime. https://github.com/dotnet/runtime
- **Microsoft Visual C++ Runtime**: DLLs redistribuíveis do conjunto Microsoft.VC143.CRT, junto dos avisos aplicáveis. Não são código deste projeto.
- **DirectX Shader Compiler**: DLL 1.9.2602.17, commit 21d28f727, copiada pelo deploy Qt. Licença upstream preservada em third_party/dxc-notices e licenses/dxc no portable.

Os pacotes de pesquisa anteriores, históricos de agentes, logs privados, binários de jogos e metadados pessoais não integram o repositório público. Créditos e avisos originais dos componentes efetivamente usados permanecem intactos.
