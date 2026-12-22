# Remake no navegador: a prova do M0

Data: 2026-12-21. Tarefa 3 do plano da fatia vertical (docs/plano-remake-hd2d.md, seção 15).

## Pergunta

A extensão C++ do remake (GDExtension) carrega numa exportação web da Godot 4.8 servida como o GitHub Pages serve,
sem os cabeçalhos de isolamento entre origens (COOP/COEP)?

## Como foi testado

- **Projeto de prova:** `remake/web/probe/` é um projeto Godot à parte, para não mexer na cena principal nem nas
  configurações do jogo. Usa o renderizador Compatibility. A cena `probe.tscn` imprime `RemakeInfo <versão>` quando
  a classe da extensão existe, e `RemakeInfo missing` quando não existe.
- **Preset Web** (`remake/web/probe/export_presets.cfg`): *Extensions Support* ligado, *Thread Support* desligado,
  PWA ligado com *Ensure Cross Origin Isolation Headers*.
- **Build:** `bash remake/web/build_gdext_web.sh` compila a extensão como *side module* (`-sSIDE_MODULE=1`,
  godot-cpp 10.0.1 sem *threads* nem exceções) e exporta para `build/remake-web/`.
- **Verificação:** `python3 -I remake/web/check_probe.py build/remake-web` serve a pasta sem cabeçalhos especiais e
  abre a página no Chromium e no Firefox do Playwright.

## Resultado

| Exportação | Chromium | Firefox |
|---|---|---|
| Com PWA | `RemakeInfo 0.1.0` | `RemakeInfo 0.1.0` |
| Sem PWA | `RemakeInfo 0.1.0` | `RemakeInfo 0.1.0` |

- `window.crossOriginIsolated` ficou falso nas quatro execuções. Na 4.8, a exportação de uma *thread* carrega
  extensões sem isolamento. A documentação ainda diz o contrário, mas o comportamento medido é este. O PWA não é
  necessário para isso.
- **Emscripten:** os modelos da 4.8 foram feitos com o **6.0.12** (`EM_VERSION` em
  `.github/workflows/web_builds.yml` da tag `4.8-stable`). A extensão foi compilada com o **7.0.5** que já estava em
  `build/emsdk` e carregou assim mesmo. Com uma extensão maior, que use mais da biblioteca C, a diferença de versão
  pode aparecer. Quando a web virar alvo, fixar o 6.0.12.
- **Tamanho:** o motor com suporte a extensões (`godot.side.wasm`) tem 36 MB, cerca de 10 MB com gzip, igual no
  debug e no release. A extensão mínima tem 0,8 MB.

## Decisão

**Extensão GDExtension também na web**, quando a web entrar na fila (depois da fatia, seção 15):

- sem PWA obrigatório;
- sem módulo de motor próprio;
- Emscripten fixado na versão dos modelos da Godot.

O que a web não terá, como já previsto: o Forward+ (lá só há o Compatibility, com versões reduzidas dos efeitos) e a
`OracleBridge`, que precisa de um processo à parte.
