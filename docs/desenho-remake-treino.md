# Desenho — A luta de treino entre os seus (frente c2)

Segunda parte da frente (c) do item 4 da fila pós-fatia (`docs/plano-remake-hd2d.md`, "Depois da fatia: a ordem da
fila"). Fica sobre a batalha (b1, b2, b3) e a caça (c1, `docs/desenho-remake-caca.md`, notas em `docs/notes/caca.md`).
Escolhida em 2026-12-25 com a autonomia que você me deu.

## Por que

A caça trouxe mais Digimon para a fazenda. Até agora, eles só lutam contra os times do jogo. O original tem uma luta
entre os seus: a "Practice Battle" (texto 668). O cubo do menu de lutas a apresenta como a luta em que os Digimon que
você treina se dividem em dois times (texto 674, resumido). Ela serve para comparar os seus Digimon e testar um campo,
sem dinheiro em jogo. Esta frente põe essa luta no remake.

## O que o original faz (lido no código e visto no port)

**No código** (`ov019:0x02115C90` [A], a recompensa de toda luta), com o tipo de luta 5 em `estado + 0xCE0`:
- Os **dois times** recebem a recompensa (o laço roda duas vezes; nos outros tipos, uma). Quem é "o jogador" está em
  `*0x02112D5C`: 1 é o time 0, 2 é o time 1 e 0 são os dois. No tipo 5 vale 0.
- Cada Digimon dos dois times ganha +1 luta. Quem caiu volta com HP 1 e +10 de estresse. O HP e o TP ficam como a luta
  terminou.
- O time que venceu ganha +1 vitória e a fama do tipo. A tabela de saltos `ov019:0x02116180` dá 0 de fama para o
  tipo 5. O time que perdeu ganha +10 de estresse. `+0x5ED4 = 4` é a vitória do time 0; qualquer outro valor dá a
  vitória ao time 1.
- Os contadores do tamer (`+0x4E4` lutas, `+0x4E6` vitórias) não sobem nos tipos 3 e 5. O sorteio de item depois da
  luta não acontece nos tipos 2 a 5.
- O texto de ajuda 155 confirma, resumido: a luta é entre os Digimon que você treina; as lutas e as vitórias contam, mas
  não há prêmio em dinheiro.

**No port** (sonda de telas, save da fatia com um Rookie escrito no lugar do Botamon, como em
`battle_probe.py rewards`):
- "Practice Battle" é uma face do cubo do menu de lutas, como "Free Battle" e "Title Match".
- A tela tem dois pódios, **Blue** e **Red** (textos 675 e 676), com "TOUCH!" em cada um. Entre eles há o campo, com
  nome e imagem ("Scary Place"). O texto de ajuda 1462 diz, resumido, que você divide os Digimon em dois times e
  pode trocar o campo.
- Tocar o campo abre um carrossel com as imagens dos campos.
- Tocar um pódio abre a página do time ("Team Blue"): três vagas, cada uma com barras de HP e TP e a estratégia
  ("Normal Attack"). O nome do time pode ser trocado. Ao escolher um Digimon, aparece a ficha dele.
- Com um time só preenchido, a tela não mostra o botão de lutar.
- Os nomes dos campos são imagens, não texto da ROM.

**Não visto:** uma luta de treino até o fim. O save da fatia tem um Digimon só. Também não foi visto se os dois times
podem ter tamanhos diferentes, nem quantos campos o carrossel oferece.

## Metas

- No menu de lutas, depois das ofertas do dia, uma entrada **Luta de treino**, presente todos os dias e a qualquer hora.
- A página da luta de treino mostra os Digimon da fazenda. Cada um entra no time **Azul**, no **Vermelho** ou em
  nenhum, com a sua estratégia. Cada time leva de 1 a 3 Digimon.
- O **campo** é escolhido entre os campos da tabela. Os Digimon escolhidos mostram se o campo os favorece ou os
  atrapalha.
- A luta é a mesma das outras: a mesma cena, 1×/2×/4×, pular, as ordens do time Azul e Rever.
- No fim, cada Digimon recebe a recompensa do tipo 5, no time em que lutou. Não há inscrição, prêmio, fama, título nem
  rank.
- O tempo da fazenda passa como numa luta livre (`come_home`), com o ferimento em casa de todos os que lutaram.

## Fora deste item

- O nome do time (o original deixa trocar). O remake mostra "Azul" e "Vermelho".
- Os nomes e as imagens dos campos: são imagens da ROM, que o remake não tem. O remake mostra "Campo N".
- A luta por senha (tipo 4 provável, texto 667) e a luta por rede (texto 666).
- Ordens para o time Vermelho.

## O que não pode acontecer

- Um Digimon nos dois times, ou duas vezes no mesmo.
- Uma luta de treino que mexa no dinheiro, no rank, nos títulos do ano ou na classificação.
- Uma luta de treino em que só um dos times receba a recompensa, ou em que um Digimon receba duas vezes.
- Um Digimon que não poderia entrar numa luta livre entrando no treino: ovo, Bebê (estágio abaixo de 2), ferido,
  doente, quase morto, na enfermaria ou sem dados de luta.
- Rever a luta de treino mudar a fazenda.

## Restrições

- Nada da ROM no repositório. Os testes usam números inventados.
- O save fica na versão 4: a luta de treino não guarda nada além do que as fichas já guardam.
- Toda regra no código cita a origem: o endereço, a sonda ou "invented: docs/desenho-remake-treino.md".
- O núcleo é determinístico. A semente da luta sai do gerador da fazenda, como nas outras lutas (decisão 10 do b1).

## Caminhos considerados

1. **Um caminho próprio no núcleo e na ponte** (escolhido). `core/practice.*` traz `can_practice`, `prepare_practice`
   e `finish_practice`. A ponte ganha `begin_practice`, e `finish_battle` reconhece a luta pela oferta `"practice"`. A
   entrada fica no fim da lista do menu de lutas, como a face do cubo no original. Reaproveita a luta, a cena, Rever,
   a última luta e o abandono. Separa o que tem dois times do que tem um.
2. **O treino como mais uma oferta de `titles.cpp`**, com os dois times num vetor só (Azul e depois Vermelho, com um
   corte). Escreve menos API, mas muda o sentido de "time" em `can_enter`, `prepare` e `finish`. Toda chamada dessas
   funções passaria a ter de saber do corte. Descartado.
3. **Uma tela própria, fora do menu de lutas** (um botão "Treino" na fazenda). O original põe o treino no cubo das
   lutas, e a tela nova repetiria a página do time. Descartado.

## Escolhas do remake (o original não mostra ou não foi visto)

- **Tamanhos diferentes:** cada time leva de 1 a 3 Digimon, e os tamanhos podem diferir (um contra três). O original
  mostra três vagas independentes por pódio, mas isso não foi visto com dois Digimon. Regra do remake.
- **Quem entra:** as mesmas recusas da luta livre, na ordem de `can_enter`. Primeiro os times: vazio (`NoTeam`), mais
  de 3 (`TooMany`), repetido dentro de um time ou entre os dois (`Repeated`). Depois cada Digimon, Azul antes de
  Vermelho: não existe, ovo, ferido/doente/quase morto, na enfermaria, estágio abaixo de `kFirstBattleStage`, sem dados
  de luta. Um campo fora da tabela é `NoSuchField` (recusa nova). Sem dados de luta carregados, `NoData`. Não há
  dinheiro, dia nem janela de horário: "a qualquer hora", como a luta livre (`ov010:0x02119E14`).
- **A entrada na lista:** sempre aparece. Com menos de dois Digimon que podem lutar agora, ela mostra o motivo: "Cada
  time precisa de um Digimon que possa lutar". A ponte propõe os dois times da entrada como as ofertas propõem o seu:
  o primeiro Digimon que pode lutar no Azul, o segundo no Vermelho.
- **A página:** cada linha de Digimon tem um botão que gira entre fora, Azul e Vermelho (A gira), e o botão da
  estratégia. Embaixo ficam o resumo dos dois times ("Azul: Koromon · Vermelho: Gabumon, Agumon") e o botão do campo,
  que gira de "Campo 1" a "Campo N". O botão Lutar fica desligado, com o motivo, enquanto `can_practice` recusa.
- **O campo:** todos os campos da tabela (`BattleData::fields`, 11 na ROM), começando no primeiro ("Campo 1", neutro).
  Um Digimon escolhido mostra ▲ quando o campo favorece o tipo da espécie dele (a linha da tabela é positiva: o golpe
  dele sobe 20 %, passo 5 da conta de dano em `docs/rom-facts.md`) e ▼ quando atrapalha (a linha é negativa: ele
  sofre 20 % a mais).
- **As ordens:** o jogador comanda o time Azul (lado 0, com o medidor). O Vermelho luta pelas estratégias, como um
  adversário. Num treino, um time sem ordens deixa o jogador assistir ou comandar.
- **O começo:** os dois times começam com HP cheio, porque `player_side` faz isso para toda luta (sonda do b3).
- **O resultado:** "Azul venceu!" ou "Vermelho venceu!", e "O tempo acabou" quando acabou. Depois, uma linha por
  Digimon, Azul primeiro, com o time na frente ("Azul — Koromon: Lutas +1 · Vitórias +1 · ..."). Não há linha de
  dinheiro nem de honras. Rever fica disponível.
- **O tempo:** os minutos da luta e a volta à base são os de qualquer luta (`come_home` com os ticks; os 19 minutos até
  a base). O ferimento em casa sorteia uma vez por Digimon que lutou, Azul e depois Vermelho.
- **O resultado no núcleo:** `BattleResult` ganha `rival`, os finais do lado 1 na ordem da montagem, preenchido em toda
  luta. Nas outras lutas, ninguém o lê.

## Como fica

### Núcleo (`remake/core/`)

- `battle.hpp`: `BattleResult::rival` (lado 1), preenchido em `Battle::result()`.
- `titles.hpp`: `EntryRefusal::NoSuchField`. `apply_result` separado em uma função por lado. A de agora passa a chamá-la
  com o lado 0 e `player_won`.
- `practice.hpp/.cpp` (novo):
  - `kPracticeKind = 5` e `kPracticeOffer = "practice"`;
  - `can_practice(farm, data, azul, vermelho, campo)`;
  - `prepare_practice(...)`: os dois lados por `player_side`, tipo 5, o campo escolhido, a semente espiada do
    gerador da fazenda;
  - `finish_practice(farm, data, growth, setup, result, after_rewards)`:
    - consome a semente;
    - aplica a recompensa ao lado 0 com `player_won` e ao lado 1 com o contrário;
    - sorteia o ferimento em casa de todos;
    - chama `come_home` e passa os minutos até a base.
- `tests/test_practice.cpp`: um teste por regra, com números inventados.

### Ponte (`remake/gdext/`)

- `FarmCore.offers()` põe no fim a entrada `{"id": "practice", "practice": true, "fields": N, "blue": [...], "red":
  [...], "refusal": ...}`.
- `FarmCore.can_practice(azul, vermelho, campo)` devolve a recusa em minúsculas.
- `FarmCore.begin_practice(azul, vermelho, estratégias do azul, estratégias do vermelho, campo)` começa a luta, como
  `begin_battle`.
- `FarmCore.field_marks(campo)` devolve, para cada Digimon da fazenda, 1, 0 ou −1.
- `finish_battle`, com a oferta `"practice"`, chama `finish_practice`. A resposta traz `"practice": true`, `"won"` (o
  Azul venceu) e, em `"fighters"`, os dois times, cada um com `"team"` 0 ou 1. A última luta guarda a oferta
  `"practice"`. Rever e o abandono funcionam como numa luta livre.

### Godot

- `match_menu.gd`: a entrada na lista e a página do treino (o giro do time, a estratégia, o resumo, o campo, ▲/▼ e
  Lutar).
- `battle_result.gd`: o título por time, as linhas com o time e nada de dinheiro ou honras.
- `battle_scene.gd`: passa a resposta do treino ao resultado. A luta em si não muda.
- `i18n/ui.csv`: os textos novos, em inglês e português.

### Save

Nada muda: as fichas já guardam lutas, vitórias, estresse, HP e TP.

## Como se confere

- **Núcleo:** um teste por regra:
  - as recusas e a ordem delas;
  - os dois lados pelo `player_side` (HP cheio), o tipo 5, o campo e a semente;
  - a recompensa dos dois times: lutas, vitórias sem fama, estresse da derrota, quem caiu;
  - o dinheiro e o rank iguais;
  - o ferimento em casa na ordem Azul e depois Vermelho;
  - os minutos iguais aos de uma luta livre com os mesmos ticks;
  - `rival` preenchido.
- **Ponte e Godot:**
  - a entrada na lista com e sem dois Digimon;
  - a página (girar, campo, ▲/▼, Lutar desligado com o motivo);
  - a luta até o fim, com o resultado por time e as fichas dos dois times mudadas;
  - Rever sem mexer na fazenda.
- **Aceite** (`remake_practice_acceptance`): parte de um save com dois Digimon fortes. Abre o menu pelo controle,
  monta um contra um, luta, pula, continua, e confere no save as lutas dos dois e a vitória de um só.
- **Imagens:** a página do treino e o resultado.
- **Contra o original:** a regra da recompensa vem da leitura do código (acima). Ela não foi sondada até o fim, porque
  isso pede um save do original com dois Digimon. Se um dia houver esse save, a sonda confere as fichas depois da luta.

## Escolhas minhas, para conferir

1. A luta de treino como caminho próprio (`core/practice.*`), não como mais uma oferta.
2. Tamanhos diferentes entre os times (de 1 a 3 cada).
3. O campo escolhido entre todos os da tabela, com ▲/▼ por Digimon no lugar do nome e da imagem do campo.
4. O jogador comanda o Azul, e o Vermelho luta sozinho.
5. "Azul"/"Vermelho" fixos, sem trocar o nome do time.
6. A entrada sempre na lista, com o motivo quando não há dois Digimon.

## Leitura de quem constrói

Um revisor leu o desenho como quem vai construir e não deixou pergunta importante. Ele apontou três detalhes, que
decidi assim:
- `after_rewards` traz as fichas dos dois times, Azul e depois Vermelho, na ordem da montagem. Um prazo nos minutos da
  luta pode mudar qualquer um deles.
- `finish_practice` confere `can_practice` de novo e recusa com `NotEntered` quando a entrada já não vale, como
  `finish`.
- A cena já guarda o nome de cada Digimon da fazenda pelo índice (`_team_names`), e os rótulos da luta vêm da espécie
  dos dois lados. Um lado 1 com índices da fazenda não pede mudança ali.

## O que fica para quem constrói

- A forma exata das funções novas do núcleo e da ponte, no estilo de `titles.*` e `farm_core.*`.
- O desenho da página do treino, no estilo da página do time do b1.
- Como o aceite monta o save com dois Digimon fortes (no estilo de `hunt_acceptance`, que troca o Botamon por um Koromon
  forte).
