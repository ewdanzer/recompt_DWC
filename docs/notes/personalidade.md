# Personalidade que puxa a evolução

Desenho: docs/desenho-remake-personalidade.md. É invenção do remake, no espírito do carma de *Digimon Survive*.

## O que faz

- Cada Digimon tem **bravo** e **manso**, de 0 a 100. Luta vencida +8, perdida +4 e treino com cansaço 50 ou mais +4 o deixam
  bravo; carinho até o fim +6 e tratamento que funciona +8, manso. O que passa de 100 sai do outro.
- **Tendência**: bravo puxa para vírus, manso para vacina, os dois altos para dados (`leaning`).
- Um caminho puxado (nunca o padrão) pede três quartos da afinidade e das batalhas, quando nenhum caminho cumprido pelo preço
  normal pode ser seguido. Um caminho já cumprido nunca é trocado; o puxado pode chegar antes de um que ainda falta cumprir.
- As lutas da caça não contam.
- Ao evoluir os dois caem pela metade; o ovo começa do zero. Save v10.
- Ficha: linha **Personalidade**. Guia: "combina com ele" no caminho puxado, só se a forma já foi vista.

Código: `remake/core/personality.cpp`; `decide` em `evolution.cpp`; `guide_view`; `_fill_personality` em `status_menu.gd`.

## Como é conferido

- `remake_core_personality`, `remake_core_save` (`test_v9_to_v10`), `remake_godot` (`test_status_menu`:
  `test_personality_on_the_sheet_and_in_the_guide`).
- Os oráculos contra o original (`remake_growth_oracle` e os outros) continuam passando: sem tendência nada muda.

## Ficou de fora

Caminhos que só a personalidade abre; a personalidade nas ordens da luta; os selvagens da caça já terem uma.
