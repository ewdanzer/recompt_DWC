# Conforto no remake

Desenho: docs/desenho-remake-conforto.md. Plano: docs/plano-remake-conforto.md. Tudo aqui é invenção do remake; as regras do
jogo não mudam.

## O que faz

- **Relógio da fazenda** (`ui/clock_bar`, no alto à direita): ½×, 1×, 2× e 4×, parar e **pular até acontecer algo** (carta,
  fome com saciedade 2 ou menos, primeira sujeira, doença, evolução, dia novo…). Para no minuto exato do acontecimento e diz
  por quê. Com um menu aberto, no máximo 1×, e ele interrompe o pulo; a caça não acelera.
  Controle: direcional; teclado: `,` `.` `P` `N`.
- **Opções também na fazenda** (Esc, B ou o botão): som, texto, cores, controles e "Salvar e ir para o título".
- **Controles** (`ui/controls_menu`): cada ação, no teclado e no controle. Uma tecla já usada na mesma tela troca de lugar com
  a outra ação. Enter, Esc, setas, direcional dos menus e analógico são fixos, para ninguém ficar preso. As dicas mostram o
  botão que vale agora, do último aparelho usado.
- **Três saves**: o 1 é a pasta de sempre (`user://save`), o 2 e o 3 ficam em `slot_2` e `slot_3` dentro dela. Continuar abre
  o salvo por último; Carregar mostra os três; Novo jogo pergunta onde, e de novo se já houver um save ali.
- **Texto** a 100, 115 ou 130 %; um painel maior que a tela encolhe inteiro. **Cores para daltônicos** (Okabe e Ito) em
  barras, estados, elementos dos golpes e radar, que ganha o número do estágio.

- **Apagar, copiar e recuperar saves** (em Carregar, à direita de um espaço). O que um jogo novo ou o apagar tira fica em
  `farm.replaced.json`, e os mais antigos em `farm.replaced-<n>.json`.
- **Revanche** no resultado da luta (`FarmCore.rematch`); quando não dá, a tela diz por quê. Depois de cair, o Digimon está à
  beira da morte e não pode lutar: na prática ela serve mais a quem venceu.
- **Idioma** nas Opções do título.
- **Os menus lembram a posição** enquanto a fazenda está aberta: ficha, treino, cuidar, loja (aba e item de cada aba), cercados,
  portões (e o parceiro) e lutas. Desenho: docs/desenho-remake-cursor.md; testes: `test_menu_memory`.
- As dicas abertas mudam na hora ao trocar de teclado para controle. A hora guardada no save é UTC (nos antigos, a local).

Tudo fica em `user://settings.cfg`, ao lado do som. Um arquivo estragado vale o padrão. Os testes e as imagens não leem o
arquivo do jogador; `--settings ARQUIVO` indica outro.

## Como é conferido

- `remake_godot`: `test_clock`, `test_save_care`, `test_battle_core`, `test_battle_scene`, `test_settings`, `test_controls_menu`, `test_slots`, `test_text_and_colors`, `test_title`.
- `remake_comfort_acceptance` (com janela): só com o controle, muda a velocidade, pula, aumenta o texto, troca o botão da
  loja e o usa, volta ao título, começa no espaço 2, fecha e continua de lá;
  depois copia e apaga um save e muda o idioma. Imagens em `build/dev/remake/comfort-acceptance/`.
- Imagens das outras telas com texto maior: `godot --path remake/game res://tests/<battle|hunt|shop|cage>_shots.tscn --
  --render-1080p --shots-dir DIR --settings ARQUIVO`.

## Ficou de fora

Remapear o analógico.
