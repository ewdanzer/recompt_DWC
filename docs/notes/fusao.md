# A fusão no remake

Desenho: docs/desenho-remake-fusao.md. O núcleo está em `remake/core/fusion.{hpp,cpp}`; as receitas, em
`remake/data/remake/fusions.json`.

## O que faz

- **Guia de evolução, botão Fusões:** 15 duplas do mesmo estágio, cada uma com uma forma do estágio seguinte ("???" até ser vista).
- **Pede** vínculo 50 nos dois, saúde, rank e espaço. Aperta-se duas vezes, porque não tem volta.
- **O novo** fica no cercado de quem fica, com o melhor lugar dos dois em cada atributo; o outro sai da fazenda.
- O save não muda de versão.

## Como é conferido

- `ctest --preset dev -R remake_core_fusion`: a lista, quem pode, o que passa para o novo e o que some com o outro.
- `ctest --preset dev -R remake_fusions_data`: as 15 receitas contra as espécies da ROM de quem desenvolve.
- `remake_godot` (`test_fusion_panel`): a ponte, as escolhas pelo controle, os avisos e o caminho pela ficha.

## Ficou de fora

Desfazer; espécies novas; animação própria. As receitas em pacotes vieram depois (docs/desenho-remake-fusao.md).
