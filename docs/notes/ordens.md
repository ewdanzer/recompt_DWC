# As ordens na luta no remake (b2)

Item 4, frente (b), da fila pós-fatia de `docs/plano-remake-hd2d.md`, segunda parte (b2). O desenho está em
`docs/desenho-remake-ordens.md` e o plano em `docs/plano-remake-ordens.md`. A luta em que as ordens entram é a do b1
(docs/notes/batalha.md).

O original não tem comandos durante a luta: o treinador prepara e o Digimon luta. As ordens são do remake e ajustam a
luta; não viram uma luta perdida. Sem nenhuma ordem, a luta é a do b1, evento por evento.

## O que entrou

- **O medidor** do time do jogador, de 0 a 100: começa em 30 e enche com o tempo de luta e com os golpes.
- **As quatro ordens**, no núcleo (`remake/core/battle.*`, `orders.hpp`):
  - **Focar**: o time mira um adversário;
  - **Golpe forte**: o Digimon usa já o especial mais forte que o TP paga;
  - **Recuar**: o Digimon se afasta (ou fica onde está, se já está longe) e não golpeia por 3 s;
  - **Animar**: o Digimon perde o estado (medo, raiva e os outros).
- **A obediência pela natureza**: cada natureza ignora algumas ordens às vezes, por uma tabela do remake. A raiva e o
  medo bloqueiam algumas ordens sempre. Uma ordem ignorada custa metade e não muda a luta.
- **Rever a luta**: o núcleo guarda o registro (o `BattleSetup` e as ordens aceitas, com o tick de cada uma) e monta a
  mesma luta de novo. A obediência sai de um gerador próprio, então a luta revista é igual, evento por evento.
- **Na tela** (`remake/game/`):
  - o medidor dourado embaixo, no centro, com uma marca em cada custo;
  - o botão **Ordens** ao lado de 1×/2×/4× e Pular (tecla E ou Y do controle);
  - o menu das ordens pausa a luta em qualquer velocidade. Cada ordem mostra o custo, e uma que não cabe mostra o
    motivo (o medidor, ordem pendente, nenhum especial que o TP pague, nenhum rival). Depois da ordem, o menu pergunta
    qual Digimon, só se houver mais de um de pé, e qual rival, para focar com mais de um de pé;
  - o balão sobre as barras do Digimon (a ordem, ou "Ignorou!") e a linha no registro ("Agumon: Recuar!",
    "Agumon ignora Recuar");
  - **Rever** na tela de resultado e **Rever a última luta** no menu de lutas. A luta revista tem a etiqueta "Rever",
    Pausar, 1×/2×/4×, Pular e Voltar, e não tem menu de ordens. A fazenda espera enquanto se revê;
  - do resultado, o fim ou Voltar trazem o mesmo resultado de antes; do menu de lutas, a cena fica no último quadro até
    Voltar.

## Onde está cada parte

| Parte | O que faz |
|---|---|
| `remake/core/orders.hpp` | As constantes: medidor, custos, durações, a tabela da natureza, o sal da semente das ordens |
| `remake/core/battle.{hpp,cpp}` | `order`, `refusal`, `meter`, `cost`, `orders`, `schedule`; o medidor em `tick`; o efeito na escolha (`choose`) e no alvo (`step`) |
| `remake/core/tests/order_policy.hpp` | A política gulosa das medidas (animar num estado, golpe forte quando cabe, focar com dois rivais ou mais) |
| `remake/core/tests/battle_report.cpp` | `--orders greedy` e `--strategy normal\|special\|support` |
| `remake/gdext/battle_core.*` | `order`, `order_refusal`, `meter`, `costs`, `is_replay`; o evento `order`; o medidor e a ordem de cada lutador no `snapshot` |
| `remake/gdext/farm_core.*` | `last_battle`, `replay_battle` (a luta registrada em `finish_battle`) |
| `remake/game/ui/orders_menu.*` | O menu das ordens |
| `remake/game/scripts/battle_scene.gd`, `scenes/battle.tscn` | O medidor, o botão, o balão, o registro, o modo de rever |
| `remake/game/ui/battle_result.*`, `ui/match_menu.*`, `scripts/farm.gd` | Rever e Rever a última luta |

## As regras (todas do remake)

Os números são os do desenho; a calibração não mudou nenhum.

- **O medidor:** começa em 30. Ganha +1 a cada 30 ticks (2 por segundo), +6 por golpe que um Digimon do jogador sofre
  (com ou sem dano) e +3 por golpe que um deles acerta. Para em 100 e não enche depois do fim.
- **Os custos e as durações:**

  | Ordem | Custo | Dura |
  |---|---|---|
  | Focar | 40 | 600 ticks (10 s) |
  | Golpe forte | 60 | até o especial começar |
  | Recuar | 30 | 180 ticks (3 s) |
  | Animar | 50 | instantânea |

- **Recusas, na ordem em que são conferidas:** a luta acabou; o Digimon não existe, não é do jogador ou caiu; o alvo do
  foco não é um rival de pé, ou (golpe forte e recuar) o Digimon já tem golpe forte ou recuo pendente; o golpe forte sem
  especial que o TP pague; o medidor. Animar nunca espera por outra ordem. Uma recusa não muda nada. Na ponte, um tipo
  que não é um dos quatro é recusado com `kind`.
- **A obediência:** tabela de chance de ignorar, em %, por natureza (0 a 7, acima de 7 conta como 7):

  | Natureza | Focar | Golpe forte | Recuar | Animar |
  |---|---|---|---|---|
  | 0 dócil | 0 | 0 | 0 | 0 |
  | 1 egoísta | 40 | 10 | 30 | 0 |
  | 2 apressado | 10 | 0 | 50 | 0 |
  | 3 preguiçoso | 30 | 40 | 0 | 10 |
  | 4 zeloso | 0 | 10 | 10 | 0 |
  | 5 frio | 20 | 20 | 20 | 30 |
  | 6 ousado | 10 | 0 | 60 | 0 |
  | 7 covarde | 30 | 40 | 0 | 0 |

  Com raiva, focar e recuar são ignorados sempre; com medo, focar e o golpe forte. O sorteio sai de um gerador próprio
  (splitmix64 de `seed ^ 0x6F72646572730000`), uma vez por Digimon que recebe a ordem; o gerador da luta não é tocado.
  Ignorada por todos, a ordem custa a metade (para baixo).
- **O efeito:** a ordem só marca o lutador; o efeito entra no próximo `tick()`, pelo caminho normal da escolha. Andar é
  interrompido; um golpe já começado, não. O evento `order` sai no começo do tick seguinte. A resposta da ordem diz,
  Digimon por Digimon, quem obedeceu, como os eventos dirão.

## O relatório do `battle_report`

`build/dev/remake/battle_report --base build/dev/remake/extract-test/a --orders greedy`, com a camada `base` real, o
mesmo Agumon do b1 (HP 600, TP 30, os outros atributos 30), 200 lutas por dia; saída em `build/battle/report-orders.txt`.
A política gulosa dá a ordem que cabe assim que cabe: nunca recua.

**Os seis títulos do b1, estratégia Normal, dia 1:**

| Título | Sem ordens | Com ordens | Ordens por luta |
|---|---|---|---|
| Ace of Spring | 200/200 | 200/200 | 1,11 |
| Bit Agent (o Agumon sozinho contra três) | 200/200 | 200/200 | 7,20 |
| Challenge Gears | 159/200 | 199/200 | 2,29 |
| Small Challenger | 199/200 | 197/200 | 2,42 |
| Tough Digitizer (sozinho contra três Rookies) | 0/200 | 0/200 | 3,60 |
| Wild Hunters (sozinho contra três Rookies) | 0/200 | 0/200 | 2,80 |

**Por espécie e estratégia, dia 1** (vitórias sem → com ordens, em %; ordens por luta):

| Espécie, título | Normal | Especial |
|---|---|---|
| Agumon, Challenge Gears | 79,5 → 99,5 (2,29) | 100 → 100 (1,48) |
| Gabumon, Challenge Gears | 66 → 98 (2,28) | 100 → 100 (1,42) |
| Gomamon, Challenge Gears | 75 → 94 (2,69) | 100 → 100 (1,69) |
| Palmon, Challenge Gears | 1 → 44,5 (3,10) | 51 → 85 (2,43) |
| Patamon, Challenge Gears | 6,5 → 78 (3,04) | 99,5 → 99,5 (2,02) |
| Palmon, Small Challenger | 29,5 → 92 (3,21) | 92,5 → 99 (2,17) |
| Agumon, Access Trooper | 19,5 → 78,5 (2,60) | 98,5 → 98,5 (1,74) |
| Palmon, Access Trooper | 4 → 17,5 (2,92) | 38,5 → 65 (2,48) |
| Patamon, Access Trooper | 10 → 41 (3,06) | 74 → 90 (2,12) |
| Agumon, Tough Digitizer | 0 → 0 (3,60) | 0 → 0 (3,62) |
| Agumon, Wild Hunters | 0 → 0 (2,80) | 0 → 0 (2,92) |

**O que isso diz:**

- Quase todo o efeito é do **golpe forte**: só animar não muda nada. Os especiais de um Rookie real batem 3 a 4 vezes
  um golpe normal e custam 5 a 10 de TP. O orçamento da estratégia Normal (0 % do TP na primeira fase de 15 s) os deixa
  de fora no começo da luta, e o golpe forte os traz.
- Com a estratégia Normal, lutas 1 contra 1 que pareciam perdidas viram (Patamon em Challenge Gears, de 6,5 a 78 %).
  Com a estratégia Especial, escolhida antes da luta como no original, as mesmas já são vencidas sem ordens (Patamon
  99,5 %, Palmon 51 %). Então o golpe forte faz durante a luta o que a escolha da estratégia faz antes.
- Sob a melhor preparação (a estratégia Especial), as lutas perto de 50 % ganham de 16 a 34 pontos (Palmon em Access
  Trooper, de 38,5 a 65; Palmon em Challenge Gears, de 51 a 85), com 2,1 a 2,5 ordens por luta.
- Uma luta perdida pela força continua perdida: um Rookie sozinho contra três fica em 0 %, com ou sem ordens, nas duas
  estratégias.
- Só as constantes não seguravam as viradas da estratégia Normal abaixo de 10 %: com o golpe forte a 100 e o medidor
  começando em 0, o Patamon ainda ia de 6,5 a 45 %.

**No fixture** (`test_orders.cpp`, a régua do plano): a luta equilibrada (Koromon nível 4 contra Tokomon nível 7, HP
1 000) vai de 58 a 73,5 % com 2,84 ordens por luta em 200 sementes; a luta perdida (Koromon nível 3 contra três Andromon
nível 8) fica em 0 de 200 com e sem ordens.

## Decisões tomadas na execução

- **A régua de "perdida":** uma luta perdida é perdida sob a melhor preparação (a estratégia certa). O golpe forte fica
  como desenhado, e nenhuma constante mudou. Se o golpe forte pesar demais com a estratégia Normal, o caminho é
  prendê-lo ao orçamento de TP da fase seguinte.
- **O golpe forte** fica marcado até o especial começar (um golpe sofrido na aproximação não o perde). Com a recarga
  correndo, o Digimon espera por ela; sem especial que o TP pague, a ordem caduca.
- **Recuar** é andar até a linha mais longe da estratégia pelo resto dos 180 ticks, escolhido antes da estratégia; só
  para longe: mais longe que a linha (o começo da luta), o Digimon fica parado (achado da revisão).
- **Focar** troca também o alvo de cada passo de ataque. Quem provoca ganha do foco, e o foco some quando o alvo cai.
- **As durações** descontam no fim do tick: um foco de 600 vale por 600 ticks inteiros.
- **A obediência** sorteia uma vez por Digimon que recebe a ordem, mesmo com chance 0 ou com o estado decidindo.
- **Numa ordem do registro** que chega atrasada ou é recusada ao rever, a luta segue sem ela e o `stderr` diz por quê.
  Isso nunca acontece com as ordens como foram gravadas.
- **O menu** mostra uma ordem habilitada quando algum Digimon de pé a aceitaria. No passo do Digimon, quem a recusaria
  aparece desabilitado com o motivo.
- **Animar** nunca é recusado por uma ordem pendente: sob medo, depois de um golpe forte que ainda não saiu, é quando ele
  mais serve (achado da revisão).
- **Um foco novo ignorado** por um Digimon deixa o foco antigo dele: a ordem ignorada não marca nada.
- **Recuar no começo de um 1 contra 3** encosta o Digimon na parede do seu lado, e os três rivais chegam juntos. No
  aceite, a Spring Cup que o Numemon vence com 1 234 de 1 500 de HP é perdida com o recuo no tick 0 e vencida com 295
  de HP com o recuo no tick 1. Por isso o aceite dá a ordem na Rookie Cup, de 1 contra 1. É um risco da tática; a luta
  do b1 não tem como sair do canto.
- **Rever:**
  - do menu de lutas, a cena fica no último quadro até Voltar, para o jogador ver o último golpe;
  - do resultado, a fazenda também espera, como pelo menu (o desenho: rever não mexe no relógio);
  - Rever só é oferecido para a luta que a fazenda registrou: se `finish_battle` recusou o fim, não há Rever (ele
    reveria a luta anterior);
  - nada corre sob a tela de resultado;
  - a luta revista começa em 1×.
- **O balão** é 2D, sobre as barras do Digimon: em 3D, ele ficava pequeno e atrás das barras na imagem de 1080p. Um
  foco põe um balão sobre cada Digimon que o recebeu, com a obediência de cada um.
- **O registro da última luta** guarda os dados de luta com que ela foi lutada. Só uma luta que chegou a
  `finish_battle` vira a última; uma abandonada, não.

## O que fica

- O registro da última luta vive na memória da fazenda: fechar o jogo o perde (o save não o guarda). Rever usa as
  regras de crescimento de agora, não as da luta (hoje elas só carregam no começo).
- **O golpe forte e a estratégia Normal:** a decisão de manter o golpe forte como desenhado vale enquanto a estratégia
  Especial for a preparação certa; se ele pesar demais (o menu começa em Normal), o caminho é prendê-lo ao orçamento de
  TP da fase seguinte.
- Pequenos achados da revisão final, adiados:
  - num rever do menu de lutas, dois Voltar no mesmo quadro mandam `finished` duas vezes;
  - números, estouros e balões continuam sumindo enquanto o menu de ordens pausa a luta, e o foco pode ir aos botões
    do HUD;
  - o rever pelo menu de lutas em `farm.gd` (pausa e volta do relógio) não tem teste próprio;
  - o teste da régua (116 de 200 contra o teto de 120) está perto do limite, e `measure(balanced)` roda duas vezes.
- Os adversários nunca dão ordens, como no original.
- `Battle::set_strategy` existe e a cena não o usa: trocar a estratégia no meio da luta seria uma quinta ordem.
- O b3 (treino entre os seus, eliminatórias, campeonato, títulos de várias rodadas) recebe as ordens sem mudança. Rever
  uma luta de várias rodadas pede um registro por rodada.

## Testes

| Teste | O que cobre |
|---|---|
| `remake_core_orders` (`test_orders.cpp`) | O medidor, as recusas, a obediência (cada célula da tabela), a metade do custo, a raiva e o medo, cada ordem, a ordem que não muda a luta quando ignorada, rever igual evento por evento, a luta sem ordens igual à do b1 (o resumo de seis lutas), a régua da calibração |
| `remake_godot` (`test_battle_core`, `test_battle_orders`, `test_match_menu`) | A ponte (ordens, snapshot, rever que não muda a fazenda); o menu que pausa, as ordens desabilitadas com o motivo, sem pergunta com um Digimon só ou com os outros caídos, o balão e o registro, a ordem depois do fim; rever do resultado e do menu, Pausar, Voltar, rever duas vezes |
| `remake_battle_shots` (display) | Nove imagens em `build/battle/shots/`: as seis do b1, mais `orders` (o menu aberto), `order_balloon` e `replay` |
| `remake_battle_acceptance` (display) | Na Rookie Cup (1 contra 1): Y abre as ordens, A dá Recuar, o balão; no resultado, ← e A em Rever, 4× até o fim, o mesmo registro e o mesmo resultado, a fazenda esperando |

## Para conferir com os olhos

```bash
build/godot/godot --path remake/game -- --open-match
```

Na luta, Ordens (E ou Y) abre o menu: com o medidor em 30, só Recuar cabe. No resultado, Rever revê a luta com a ordem.
No menu de lutas, Rever a última luta faz o mesmo depois de Continuar.
