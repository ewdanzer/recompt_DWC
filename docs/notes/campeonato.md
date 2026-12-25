# Eliminatórias, campeonato e o final no remake (b3)

Item 4, frente (b), da fila pós-fatia de `docs/plano-remake-hd2d.md`, terceira parte (b3). O desenho está em
`docs/desenho-remake-campeonato.md` e o plano em `docs/plano-remake-campeonato.md`. As rodadas são lutas do b1
(docs/notes/batalha.md), com as ordens do b2 (docs/notes/ordens.md).

## O que entrou

- **A classificação** na fazenda e no save (v4, com a migração da v3):
  - o rank 4 dá a classificação 1, com a linha "Classificado para as eliminatórias!" no resultado do título;
  - vencer as eliminatórias dá a 2;
  - vencer o campeonato dá a 3 e o rank 8;
  - no rank 8, com os 61 títulos do ano vencidos, o rank vai a 9.
- **Os dois eventos** no menu de lutas, no dia 5 do outono, das 7:00 às 15:10:
  - o ano decide qual: o campeonato no quarto ano em diante, as eliminatórias nos outros;
  - a linha mostra as rodadas no lugar da inscrição ("Championship · 5 lutas"), e sem a classificação vem o motivo
    "Ainda não classificado".
- **As rodadas:**
  - um adversário sorteado por rodada, entre os times da rodada;
  - as recompensas de toda luta a cada rodada;
  - a fama por rodada vencida;
  - entre as rodadas, a volta de `3 × (máximo / 10)` do HP e do TP;
  - o prêmio no fim, só com todas as rodadas vencidas.
- **Toda luta começa com o HP cheio e o TP como está.** É um achado da sonda (abaixo): o núcleo do b1 começava a luta
  com o HP da ficha. A regra vale para os títulos, as lutas livres e as rodadas (`player_side`). A ficha continua
  guardando o HP com que a luta acabou.
- **A tela entre as rodadas** (`RoundPanel`):
  - "Rodada 1 de 5" e "Rodada vencida! O TP voltou um pouco, e o HP enche na próxima luta";
  - o HP e o TP de cada Digimon do time como a próxima rodada os começa: o HP cheio e o TP depois da volta (a ficha
    guarda o HP depois da volta, que vale depois do evento);
  - a chave do torneio: "✓" e o nome de cada time vencido, "▶" e o nome do próximo, "?" nas rodadas depois dele;
  - "Próximo adversário: Skull Fish (Skullmammon, Hangyomon, Gigaseadramon)";
  - os botões Próxima rodada (com o foco, A) e Desistir. B não desiste.
- **O resultado do evento:**
  - o título é "Vitória!" com a última rodada vencida e "Eliminado" com uma perdida ou depois de Desistir;
  - as honras: "Campeão Digimon!", "Classificado para o campeonato!" e "Novo rank: 8".
- **O final**, depois do campeonato vencido e antes do resultado:
  - "Parabéns!" com os três Digimon do time e os nomes;
  - os créditos do remake (`remake/game/credits.txt`, em inglês e em português), que rolam;
  - A ou B passa cada página.
- **Rever** revê a última rodada. **O evento não vai para o save:** fechar o jogo no meio dele volta ao save de antes
  da inscrição, que é grátis.

## Onde está cada parte

| Parte | O que faz |
|---|---|
| `remake/rom/battle_tables.*` | `EventEntry`; os eventos na camada `titles` (formato 5): rodadas, prêmio e os times de cada rodada |
| `remake/core/battle_data.*` | `EventTeam`, `EventData`, `events()`, `event(id)` |
| `remake/core/farm.hpp`, `farm_json.cpp`, `save.*` | `classification`, o evento `Qualified`, o save v4 (`v3_to_v4`) |
| `remake/core/events.*` | `EventRun`, `begin_event`, `prepare_round`, `finish_round`, `end_event`, `round_recovery` e as constantes |
| `remake/core/titles.*` | A recusa `NotQualified`, a oferta do evento, `player_side` (o HP cheio), os ranks 4 e 9, o relógio longe da base de várias rodadas (`AwayClock`, `clock_away`, `back_at_base`) |
| `remake/gdext/farm_core.*` | `begin_event`, `finish_round`, `next_round`, `give_up`, `event_state`; a classificação no `snapshot`; `qualified` em `finish_battle` |
| `remake/game/ui/round_panel.*` | A tela entre as rodadas |
| `remake/game/scripts/finale.gd`, `scenes/finale.tscn`, `credits.txt` | O final |
| `remake/game/scripts/battle_scene.gd`, `ui/battle_result.gd`, `ui/match_menu.gd` | As rodadas na cena, o resultado do evento, a linha do evento no menu |
| `remake/tools/battle_probe.py event` | A sonda no port |
| `remake/core/tests/battle_report.cpp` | `--event qualifiers\|championship` |

## As regras e as origens

Os números entram pela camada `base`, extraída da ROM de quem joga.

- **A inscrição** (`ov010:0x02119950`):
  - no dia 5 do outono, das 7:00 até antes das 15:10 (literal `ov010:0x02119D80`);
  - no ano 3 ou depois é o campeonato, que pede a classificação 2; nos outros, as eliminatórias, que pedem a 1. O ano
    do original para em 3, e o do remake continua: depois do quarto ano, segue o campeonato (decisão do remake);
  - não há inscrição a pagar;
  - o time segue a regra dos títulos (`ov010:0x0211798C`), até três Digimon;
  - quem perde pode se inscrever de novo no mesmo dia.
- **Os eventos:**
  - são registros de `0x10` bytes, `arm9:0x020AA210` (eliminatórias) e `arm9:0x020AA200` (campeonato), com rodadas,
    prêmio, um campo de valor 118 e a lista das rodadas;
  - os times de cada rodada são os registros 71 a 98 da tabela de adversários (`arm9:0x020EEE64`), na ordem dos
    eventos (o `__sinit_0209a058` os copia; conferido na RAM);
  - a luta é no campo 10 (`ov010:0x02118B00`).
- **O adversário** (`ov010:0x02118518`): um sorteio mod o número de times da rodada. O remake usa o gerador da
  fazenda, uma vez por rodada; preparar de novo não sorteia de novo.
- **Depois de cada rodada** (`ov019:0x02115C90`):
  - as recompensas do b1: lutas +1; quem caiu volta com HP 1 e chance de ferimento +10; a derrota soma +10 à chance;
    a vitória soma vitórias +1;
  - a fama por rodada vencida: +3 nas eliminatórias e +10 no campeonato (`ov019:0x02116180`);
  - numa rodada vencida com outras pela frente, o HP e o TP sobem `3 × (máximo / 10)`, até o máximo. Como a luta
    seguinte enche o HP, só a volta do TP pesa na próxima rodada. A do HP fica na ficha.
- **O fim** (`ov008:0x02114B48`):
  - nas eliminatórias, o prêmio e a classificação 2;
  - no campeonato, o prêmio, a classificação 3 e o rank 8, seguidos do final;
  - uma rodada perdida encerra o evento sem prêmio e sem classificação.
- **A classificação** (`*(estado + 4) + 0x4D8`) só sobe. A virada do ano não a zera.
- **O rank 9:** no rank 8, com os 61 títulos vencidos (`docs/rom-facts.md`, "Rank"). Cada título conta uma vez, em
  qualquer ano.
- **O HP no começo da luta:** cheio, e o TP como está (`battle_probe.py event`; também numa luta livre).
- **Do remake** (`invented: docs/desenho-remake-campeonato.md`):
  - o mesmo time e as mesmas estratégias em todas as rodadas;
  - Desistir encerra o evento como uma derrota;
  - a chave é uma lista, não uma árvore;
  - os minutos de cada rodada passam sem a fazenda rodar. No fim, a fazenda volta à base uma vez só e faz uma noite
    só, mesmo que os minutos somados passem de um dia;
  - o final e os créditos.

## A sonda contra o original

`python3 -I remake/tools/battle_probe.py event --native build/dev/dwc-native --rom rom/YDIE.nds --save <save da fatia>`
(ctest `remake_battle_event`, rótulo `long`, cerca de 10 s). A saída fica em `build/battle/event.json`.

O que a sonda faz:
- na base, escreve no save da fatia o dia do evento, a classificação 1 e um Digimon com HP 100 de 320 e TP 2;
- inscreve-se nas eliminatórias pelo cubo do menu de lutas;
- deixa o ataque do Digimon alto e zera o ataque, a defesa e os AP dos adversários, com HP 1;
- 200 quadros depois de a luta encher o HP, sobe o máximo para 5 000, para a volta não bater no teto. Subido no mesmo
  quadro, a luta enche até o máximo novo. Com o máximo em 1 000, a cura do próprio Digimon (SP, +300 por vez) levava o
  HP ao teto.

| Conferido | Valor |
|---|---|
| A inscrição | tipo 0, `+0xCE8` 0, 3 rodadas, prêmio 50 000 |
| O HP no começo | 100 escrito na base, 320 (o máximo) quando a luta começa; TP 2 continua 2 |
| A rodada 0 vencida | a tela entre as rodadas (`ov010`), `+0xCEC` = 1, `+0xCF4` = 1 |
| A volta do HP | 890 no fim da rodada → 2 390 = 890 + 3 × (5 000 / 10) |
| A volta do TP | 2 → 5 = 2 + 3 × (11 / 10) |
| A fama | +3 |
| Os times | a rodada 0 entre os registros 71 a 76; a rodada 1 entre os 77 a 82 |

## O balanço (tarefa 9)

`build/dev/remake/battle_report --base build/dev/remake/extract-test/a --event qualifiers --seeds 200` (e
`--event championship`), com a camada `base` real; saída em `build/battle/report-events.txt`.

Os números de cada rodada são vitórias em %, a média sobre os times da rodada. Os Digimon são as espécies mais fortes
de cada estágio: Coredramon (Ten), Wingdramon e Slayerdramon. Cada um tem os atributos do modelo mais alto da rodada, e
o trio leva um Digimon de cada estágio.

**Eliminatórias** (3 rodadas, 50 000 bits):

| Rodada | Modelo mais alto | Champion | Ultimate | Mega | Trio |
|---|---|---|---|---|---|
| 1 (6 times) | Crescemon | 3,2 | 0,5 | 0,2 | 99,8 |
| 2 (6 times) | Metaletemon | 55,6 | 49,6 | 19,8 | 100 |
| 3 (4 times) | Crossmon | 52,2 | 24,1 | 4,2 | 100 |
| O evento inteiro, no nível do Metaletemon | | 50,0 | 27,5 | 4,0 | 100 |

**Campeonato** (5 rodadas, 300 000 bits):

| Rodada | Modelo mais alto | Champion | Ultimate | Mega | Trio |
|---|---|---|---|---|---|
| 1 (4 times) | Piemon | 5,2 | 1,5 | 0 | 99,8 |
| 2 (3 times) | MetalGarurumon | 5,5 | 2,3 | 0 | 99,7 |
| 3 (2 times) | MirageGaogamon | 2,5 | 1,5 | 0 | 100 |
| 4 (2 times) | Bantyoleomon | 11,0 | 2,5 | 0 | 99,8 |
| 5 (o Death & Laws) | Apollomon | 1,0 | 0 | 0 | 100 |
| O evento inteiro, no nível do MirageGaogamon | | 0 | 0 | 0 | 100 |

**O que isso diz:**

- O campeonato é um evento de três contra três: um trio no nível dos adversários vence sempre, e um Digimon sozinho
  quase nunca passa de uma rodada.
- Sozinho, um Champion forte ainda vence as eliminatórias na metade das vezes, porque a rodada 1 é fácil em média. Os
  números baixos da rodada 1 vêm do nível do Crescemon, mais baixo que o dos outros times.
- Com o HP cheio em cada luta, o Champion sozinho foi de 40,5 % a 50 % nas eliminatórias. No campeonato, a regra não
  mudou nada.

## Decisões tomadas na execução

- **O HP cheio no começo de toda luta** veio da sonda, não do desenho. O núcleo do b1 começava a luta com o HP da
  ficha, uma suposição que nenhum desenho decidiu. A correção é global (`player_side`) e cita a sonda; foi decidida
  num conselho rápido. Se estiver errada, as lutas do remake ficam mais fáceis que as do original. O `test_titles`
  (`test_a_battle_starts_with_full_hp`) e o `test_events` (um Digimon caído luta a rodada seguinte cheio) a fixam.
- **O registro de um evento** tem `0x10` bytes, não `0x14`. O "+0x10" do desenho (6 e 3) é o primeiro byte do que vem
  depois na memória, e nada o lê.
- **A luta do evento** é no campo 10, escrito por `ov010:0x02118B00`, não no `+0x10` do registro.
- **O núcleo recusa um evento** em `prepare` e em `finish`: um evento só se luta pelo `EventRun`.
- **A ponte:**
  - `finish_battle` recusa uma rodada ("no_battle"), e `next_round` responde "busy" com uma rodada em curso;
  - a oferta de um evento tem `rivals` vazio, porque os adversários saem rodada a rodada;
  - o fim de um evento devolve a rodada lutada (em `give_up`, a rodada da desistência);
  - `event_state` guarda os times vencidos ("beaten") e a espécie de cada Digimon do time;
  - em `give_up`, os lutadores são as fichas do time, e o resultado mostra o que as rodadas vencidas deram.
- **O relógio:** uma volta à base só faz uma noite, mesmo com dois dias começados (um campeonato de cinco rodadas que
  começa às 14:00), como diz o desenho.
- **O sorteio** do adversário sai uma vez por rodada; preparar a rodada de novo não sorteia de novo nem gasta o gerador.
- **As lesões em casa** (`injury_at_home`) não emitem evento, como no b1.
- **O resultado:** "Eliminado" é o título para um evento perdido; as honras ficam na linha de baixo, com a classificação
  que um título dá no rank 4.
- **O final:** o time do final é o lado do jogador no retrato da última rodada; o `skip()` da cena passa as páginas do
  final.
- **Os créditos** ficam num arquivo só, com as metades `[en]` e `[pt]`. O jogo ainda não tem preset de exportação, e
  um preset futuro precisa incluir `credits.txt` (`include_filter`), ou os créditos saem vazios.
- **A sonda e o balanço:** o comando da sonda é `event --native …`, e o do plano não cabia nos argumentos do script.
  "A espécie mais forte de um estágio" é a de maior soma dos topos das faixas de ataque, defesa, sabedoria e
  velocidade. "O nível do modelo mais alto" são os atributos desse modelo copiados.
- **Os testes do `EventRun`** fecham as rodadas com resultados feitos à mão, como o `test_titles`, e lutam uma rodada
  de verdade com `Battle`.
- **O esquema da fazenda** aceita rank até 9, e os testes que fixavam o save v3 como atual seguem a v4.
- **Da revisão final:**
  - o painel entre as rodadas mostrava o HP da ficha e dizia que o HP tinha voltado, mas a rodada seguinte começa
    cheia. Agora ele mostra o HP e o TP da luta já preparada da próxima rodada, e a nota diz que o HP enche;
  - os adversários das rodadas depois da primeira são espécies novas, e a fazenda só extraía da ROM os sprites da
    primeira: sem pacote de arte, eles apareciam como silhuetas. A cena agora avisa cada rodada nova
    (`round_starting`) antes de desenhá-la, e a fazenda extrai o que falta, como na primeira;
  - o trio do teste das ordens do b2 passou a escrever o HP máximo junto com o HP, porque a luta enche o HP.

## O que fica

- **A luta de treino entre os seus** (o tipo 5 do original) vai para a frente da caça: ela pede dois Digimon, e o
  remake tem um só até a caça trazer outros.
- **O desafio do "President"** vai para o item novo **cartas e desafios**, com as cartas dos rivais, dos desafiantes,
  as dicas e os presentes.
- O que são as palavras `+0x4DC` e `+0x4E0` do tamer (vão a 0 nas vitórias dos eventos) e o campo de valor 118 do
  evento.
- O que o rank 8 destrava fora da luta (as lojas e os portões da caça): o remake ainda não tem loja nem caça.
- **O HP cheio no começo da luta** muda o papel da enfermaria e do descanso: eles servem ao TP e ao treino (que recusa
  com HP até 1/10 do máximo), não à luta seguinte.
- Rever uma rodada só: um evento inteiro não tem registro.
- Um preset de exportação precisa incluir `credits.txt`.
- **O HP cheio num título** é inferido: a sonda o viu numa luta livre e na rodada 0 das eliminatórias. Falta conferir
  num título (o modo `rewards` da sonda já entra em um).
- Pequenos achados da revisão final, adiados:
  - a velocidade volta a 1× em cada rodada;
  - o rank 9 só é conferido depois de um título: quem venceu os 61 títulos antes do campeonato fica no rank 8 até o
    próximo título;
  - os ranks 8 e 9 usam a linha do rank 7 da camada de regras (a capacidade da fazenda, entre outros);
  - o texto da regra do evento (textos 801 e 802) é extraído e não aparece;
  - uma recusa de `finish_round` abriria o painel como uma rodada vencida (não acontece pelo jogo);
  - `start`, `start_new` e `start_new_game` não limpam um evento em curso (cada fazenda tem a sua ponte);
  - o `test_come_home_is_unchanged` compara `come_home` com ela mesma, e o `test_event_core` não tenta
    `finish_round` com outra luta viva no meio da rodada nem confere que uma chamada recusada não muda a fazenda;
  - o sorteio único do adversário em `prepare_round` não tem a etiqueta `invented:`;
  - `docs/notes/batalha.md` ainda lista o acúmulo das unidades entre as rodadas como fora do núcleo;
  - o teste da camada confere o nome do último time, não o do primeiro, e o número de membros só nas eliminatórias;
  - em 2008, a publicadora se chamava Namco Bandai Games (nos créditos está "Bandai Namco").

## Testes

| Teste | O que cobre |
|---|---|
| `remake_core_events` (`test_events.cpp`) | O evento de ponta a ponta no fixture: inscrição, rodadas, sorteio, recompensas, volta entre as rodadas, prêmio, classificação, rodada perdida, desistência, o relógio longe da base, um Digimon caído que segue |
| `remake_core_titles`, `remake_core_battle_data`, `remake_core_farm_json`, `remake_core_save` | A recusa e a oferta do evento, os ranks 4 e 9, o HP cheio no começo; os eventos da camada; a classificação no JSON; o save v4 e a migração da v3 |
| `remake_battle_layer`, `remake_extract` (`test_battle_layer.cpp`, `test_extract.py`) | Os eventos extraídos da ROM: rodadas, prêmio, os times 71 a 98 e o formato 5 |
| `remake_godot` (`test_event_core`, `test_event_scene`, `test_match_menu`, `test_save_files`) | A ponte (ordem das chamadas, salvar no meio, desistir, não classificado); as rodadas na cena, o painel com o começo da próxima rodada, o aviso da rodada nova antes de desenhá-la, o resultado, Rever só no fim, o final, os créditos com o jogo original; a linha do evento no menu |
| `remake_battle_event` (`long`) | A sonda no port |
| `remake_battle_shots` (display) | Onze imagens em `build/battle/shots/`, com `round` (o painel) e `finale` (os parabéns) |
| `remake_event_acceptance` (display) | O campeonato inteiro só com o controle, pela fazenda de verdade: o menu, o time de três, cinco rodadas a 4×, Próxima rodada, o final com A duas vezes, o resultado; a classificação 3, o rank 8, o prêmio e o save, e de novo depois de Continuar |

## Para conferir com os olhos

```bash
ctest --preset dev -R "remake_battle_shots|remake_event_acceptance"
```

Depois, veja `build/battle/shots/round.png` (o painel entre as rodadas) e `finale.png` (os parabéns). O aceite abre uma
janela e joga o campeonato em cerca de 10 s.
