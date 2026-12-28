# Menus que lembram a posição — desenho

A parte que faltava da proposta P1 "Base com abas (L/R), cursor que lembra a posição" (docs/plano-remake-hd2d.md, seção 5).

## Regra

Ao reabrir, cada menu da fazenda volta para onde estava, se aquilo ainda existe; senão, para onde sempre abriu.

| Menu | Lembra |
|---|---|
| Ficha (pelo botão) | o último Digimon visto; clicar num Digimon abre o dele |
| Treino | a instalação, também de um Digimon para outro |
| Cuidar | o botão (curativo, remédio, proteína, carinho) |
| Loja | a aba, e o item de cada aba; a quantidade volta a 1 |
| Cercados | o cercado |
| Portões | o portão e o parceiro |
| Lutas | a luta da lista, também ao voltar da página do time |

- As cartas continuam abrindo na primeira não lida, e as Opções, no começo.
- Fica na memória enquanto a fazenda está aberta; não vai para o save nem para as configurações.
- A linha lembrada aparece na lista, mesmo que a rolagem tenha mudado. Passar o mouse numa linha conta como escolher.
- Vendido um Digimon, a ficha e os portões seguem com o mesmo; se foi ele o vendido, voltam ao primeiro.
- Só o foco é lembrado: nada é comprado, usado ou confirmado sozinho.

## O foco não sai do menu

Com um painel aberto sobre outro (treino, guia, cuidados, Database e fusões sobre a ficha; controles e pacotes sobre as opções; as
telas do título; ordens, rodada e resultado sobre a luta), o de baixo deixa de receber foco (`MenuFocus.cover`). Uma direção sem para
onde ir fica onde está. Antes, ela chegava a um botão coberto, e Confirmar o apertava. `test_focus_stays` abre os menus sobre a fazenda
e pergunta ao Godot aonde cada direção levaria. O pedido da ROM sobre os
saves está em `test_rom_panel`. A caça e o final do campeonato ficaram sem teste.

Caminho descartado para a lembrança: guardar em `user://settings.cfg`. Os três saves dividiriam a lembrança, e o ganho é de um toque por sessão.
