# O Database no remake

Desenho: docs/desenho-remake-database.md. A lista sai de `album` (`remake/core/guide.{hpp,cpp}`); a tela é
`remake/game/ui/album_panel.{gd,tscn}`.

## O que faz

- **Guia de evolução, botão Database:** todas as espécies que uma fazenda pode ter, uma página por estágio, com quantas já foram vistas.
  Com a ROM e as receitas de fusão do repositório são 216.
- **Vista:** imagem, nome, atributo, família e caminhos percorridos; escolher abre os caminhos dela no guia.
- **Não vista:** silhueta e "???". A ponte nem entrega o nome à tela.
- As imagens são lidas uma por quadro, da folha original, para a página abrir na hora.
- O save não muda de versão.

## Como é conferido

- `ctest --preset dev -R remake_core_fusion` (`test_the_album`): quem entra na lista e o que conta como visto e percorrido.
- `remake_godot` (`test_album_panel`): a ponte, as páginas pelo controle, e a ida ao guia e a volta.

## Onde vive

`habitats` (`remake/core/hunt.cpp`) junta as listas da caça por portão; o Database as escreve embaixo da espécie vista. Testes:
`remake_core_hunt` (`habitats_by_gate`) e `test_album_panel` (`test_where_it_lives`). Com a ROM, 142 espécies vivem em algum portão.

## Achar uma espécie

"Mostrar" troca entre todas, as vistas e as que têm caminhos por percorrer; a busca procura nos nomes das vistas, em todos os
estágios. Uma espécie não vista nunca sai numa busca. Testes: `test_album_panel` (`test_the_selections`,
`test_the_search`, `test_the_keyboard_writes_at_once`, `test_cancel_on_a_key_one_writes_with`). Os da busca usam
`Input.parse_input_event`: o `push_input` não diz ao `Input` o que está apertado, e escondia que o controle não começava a escrever.
O teclado do sistema, no Steam Deck, não foi testado. Cada letra refaz a grade: com as 220 espécies achadas, até 28 ms de uma vez no
computador de desenvolvimento (2026-12-27); no Steam Deck, não medido.

## Prêmios

Bits ao chegar a 10, 25, 50, 100, 150 e todas as espécies vistas, um de cada vez e uma vez por fazenda. Pegam-se no botão ao lado de
Voltar; o do guia avisa quando há um à espera. A regra é `claim_prize` (`remake/core/guide.cpp`); o save (versão 14) guarda quantos já
saíram. Testes: `remake_core_guide` (`test_album_prizes`), `remake_core_save` (`test_v13_to_v14`) e `test_album_panel`
(`test_a_prize_not_reached_yet`, `test_taking_a_prize`). Os valores são escolha nossa, sem uma partida longa que os prove.

## Ficou de fora

As descrições do original; prêmios por caminhos percorridos.
