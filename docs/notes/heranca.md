# Herança no renascimento

Desenho: docs/desenho-remake-heranca.md. É invenção do remake: no original o ovo só guarda a geração e a natureza.

## O que faz

- Ao voltar a ovo (prazo vencido ou falta de cuidado), o ovo herda **um quarto** da posição de cada um dos 11 atributos na faixa
  da espécie (no máximo 25 %, em qualquer geração) e **um golpe de apoio**: o primeiro do próprio Digimon ou, sem nenhum, o que ele
  mesmo herdou.
- O bebê nasce nessa posição na faixa dele, arredondada ao mais próximo. `evolve` já conserva a posição, então a vantagem acompanha.
- O golpe herdado fica a vida toda: a cada evolução entra no lugar do segundo SP sorteado, se o sorteio não o trouxe.
- Nenhum sorteio novo. Save v9 (`legacy`, `legacy_sp`); um save v8 recebe zeros.
- Ficha: linha **Herança** no ovo (média e golpe; a dica lista os atributos) e em quem herdou um golpe.

Código: `lose`, `hatch` e `evolve` em `remake/core/evolution.cpp`; `_fill_legacy` em `remake/game/ui/status_menu.gd`.

## Como é conferido

- `remake_core_evolution` (`test_legacy_stats`, `test_legacy_move`), `remake_core_save` (`test_v8_to_v9`),
  `remake_godot` (`test_status_menu`: `test_the_egg_shows_its_legacy`).
- `remake_legacy_shots` (com janela, dados da ROM): um Koromon bem criado e sem cuidado vira ovo, a ficha mostra a herança, e quem
  choca nasce acima do mínimo com o mesmo golpe. Imagens em `build/legacy/shots/`.

## Ficou de fora

Escolher o que herdar; herdar afinidades ou itens; mostrar a herança antes de o prazo vencer.
