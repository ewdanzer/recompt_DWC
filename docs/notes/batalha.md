# A luta e os títulos no remake (b1)

Item 4, frente (b), da fila pós-fatia de `docs/plano-remake-hd2d.md`, primeira parte (b1). O desenho está em
`docs/desenho-remake-batalha.md` e o plano em `docs/plano-remake-batalha.md`. Os fatos do original estão em
docs/rom-facts.md, nas seções "Luta (`ov019`)", "Títulos e campeonato" e "Sorteio".

## O que entrou

- **A luta**, no núcleo C++ (`remake/core/battle.*`, `damage.*`):
  - automática, de 1 a 3 lutadores por lado, até o último cair ou o relógio de 120 s acabar (7 200 contagens);
  - os números do original: o dano de `ov019:0x0211C468`, crítico, campo, afinidade 11 × 11, estados e a chance de
    cada um, especiais com TP e o orçamento por fase, os SP de suporte, a natureza e a raiva, a estratégia de cada
    lutador (Normal, Especial, Suporte);
  - o movimento, o alcance e o ritmo são do remake (`Pace`), calibrados pela estatística contra o port;
  - o mesmo sorteio dá a mesma luta: Pular e 4× terminam iguais.
- **O que a luta rende** (`remake/core/titles.*`): batalhas, vitórias, fama e estresse; a lesão em casa; a inscrição,
  o prêmio, o título e o rank; os minutos que a fazenda anda durante a luta.
- **Títulos e luta livre:**
  - os 61 títulos do ano, por estação, dia, horário (07:00 a 15:10) e grupo, com o grupo liberado pelo rank;
  - a luta do tutorial (registro 61) nunca é oferecida;
  - a luta livre a qualquer hora do dia jogado, com a lista do dia sorteada a partir da data;
  - o **rank** sobe com os títulos vencidos de cada grupo. Com ele, o limite de estágio da frente (a) deixa de mandar
    todo Rookie de volta a ovo.
- **HP e TP entre lutas** (`remake/core/care.cpp`):
  - a volta natural: max/100 a cada 11 ticks com HP abaixo do máximo, max/30 na noite, TP só na noite;
  - a enfermaria da fazenda (Mini Infirmary) é um efeito periódico da instalação;
  - **Descansar** e **Acordar** na ficha. Quem descansa acorda sozinho quando enche;
  - uma noite na enfermaria cura a lesão.
- **Save v3**, com migração da v2: estresse (no lugar do cansaço), SP, natureza, rank e títulos vencidos.
- **Na tela** (`remake/game/`):
  - o botão **Lutar** da fazenda (controle X, tecla F) abre "Lutas do dia". Cada linha mostra o formato, os estágios, a
    inscrição, o prêmio e "★ Vencido este ano"; uma luta fechada diz por quê;
  - a montagem do time: todos os Digimon da fazenda, a estratégia de cada um, os adversários com retrato e o campo;
  - a cena 3D da luta, com os sprites HD em pé como na fazenda:
    - barras de HP e TP;
    - números de dano que sobem, maiores no crítico;
    - partículas pela cor do elemento;
    - as 5 últimas linhas do registro e o relógio;
    - 1×, 2× e 4× (tecla R ou ombro do controle) e Pular;
  - a tela de resultado: o que mudou em cada Digimon, o dinheiro, o título e o rank novo;
  - Descansar/Acordar na ficha;
  - as poses de luta do `anim.json` (`battle`).
- **Camada `base`**: `battle.json` e `titles.json` ao lado das outras; `anim.json` ganha o mapa de poses `battle`.

## Onde está cada parte

| Parte | O que faz |
|---|---|
| `remake/rom/battle_tables.cpp` | Extrai golpes, SP, níveis, críticos, campos, estados, estratégias, raiva, títulos, modelos e faixas da luta livre, e os degraus de rank |
| `remake/core/battle_data.{hpp,cpp}` | Carrega `battle.json` e `titles.json`; o sorteio da lista livre; `next_rank` |
| `remake/core/damage.{hpp,cpp}` | O dano, os níveis de luta e a chance de estado |
| `remake/core/battle.{hpp,cpp}` | A luta tick a tick: escolha da ação, caminhada, alcance, golpes, SP, estados, raiva e fim |
| `remake/core/titles.{hpp,cpp}` | Ofertas do dia, recusas, `prepare`, `finish`, recompensas, lesão, rank; `kYearTitles` |
| `remake/core/care.cpp` | Volta do HP e do TP, enfermaria, `can_rest`, `rest`, `wake` |
| `remake/gdext/battle_core.*` | A luta para o Godot: `advance`, `skip`, velocidade, sinais `battle_event` e `battle_over` |
| `remake/gdext/farm_core.*` | `offers` (com os adversários), `begin_battle`, `finish_battle`, `abandon_battle`, `rest_refusal` |
| `remake/game/ui/match_menu.*` | Lutas do dia e montagem do time |
| `remake/game/scripts/battle_scene.gd`, `scenes/battle.tscn` | A cena da luta |
| `remake/game/ui/battle_result.*` | A tela de resultado |
| `remake/tools/battle_probe.py`, `battle_gdb.py`, `battle_stats.py` | As sondas no original (melonDS e port) |
| `remake/core/tests/battle_oracle.cpp`, `battle_stats.cpp`, `recovery_oracle.cpp` | O núcleo contra o que as sondas gravaram |
| `remake/core/tests/battle_report.cpp` | O relatório abaixo |

## As regras por origem

As quatro origens:

- **verificada**: sondada no original rodando; virou teste;
- **lida**: lida no código, com o endereço;
- **vista**: observada no original rodando, sem achar o código;
- **do remake**: decisão do remake.

**Verificadas:**

- **O dano golpe a golpe** (`remake_battle_hits`): a luta da rota seis vezes, com lutadores escritos na RAM (níveis,
  defesa no topo, campo a favor e contra, ajuste, reforços). O `damage()` do núcleo dá o HP do original nas 421
  chamadas, e o `status_lands()` dá o resultado dos 7 estados sorteados.
- **As recompensas** (`remake_battle_rewards`): um título (o Ace of Spring), uma luta livre e a mesma luta livre com a
  fome correndo no port, depois o mesmo fim pelo núcleo; também os contadores (relógio do estágio, lixo, saciedade e
  próxima queda) quando a base abre.
- **HP e TP entre lutas** (`remake_recovery_oracle`), fora e dentro da enfermaria:
  - na enfermaria, +8 de HP a cada 2 ticks;
  - na noite, cada efeito periódico age (540 / 2) / período vezes, só nas instalações de tipo 15, 18 e 28;
  - o lixo espera o fim do descanso.
- **A luta por estatística** (`remake_battle_stats`; tabela abaixo).
- **Os minutos da fazenda na luta**: (contagens + 600) / 25 + 19 (331 medidos na luta que acaba no tempo).

**Lidas:**

- o dano (`ov019:0x0211C468`) e a chance de estado (`ov019:0x0211CDB0`);
- a escolha da ação (`ov019:0x0211D494`);
- as linhas de estratégia: pesos, orçamento de TP e caminhada (`ov019:0x02137AC8`, `0x02137B34`, `0x021379C4`);
- a raiva pela natureza (`ov019:0x021379B4`);
- os níveis de luta (`arm9:0x020636A8`, tabela `arm9:0x020CA60C`);
- as recompensas (`ov019:0x02115C90`) e a fama por tipo de luta (`ov019:0x02116180`);
- o rank (`ov008:0x02114B48`, tabela `arm9:0x020E3230`): uma marca por título vencido, contadas por grupo;
- a tabela de títulos (`arm9:0x020CD608`): 0 a 60 são os do ano, 61 é a luta do tutorial;
- o sorteio da lista livre (`arm9:0x0206820C`);
- a lesão em casa (`arm9:0x0205F3F0`);
- o estágio mínimo para lutar, 2 (`ov010:0x0211798C`), e o horário dos títulos (`ov010:0x02119E14`);
- a enfermaria no tick (`ov018:0x0211CBD8`) e na noite (`ov018:0x0211EA08`);
- a natureza de um registro novo (`arm9:0x020618E8`);
- o limite de lixo por estágio (`ov018:0x0211F080`).

**Vistas:**

- o nome da natureza no texto 452 + n;
- a luta livre sem limite diário e sem filtro de rank;
- um time menor que o formato é aceito;
- a subida de HP numa luta sem dano é o dano negativo, sem teto;
- o ritmo da luta, medido no port (docs/rom-facts.md, "Ritmo da luta"):
  - a recarga e a espera da decisão;
  - a caminhada pela escala do modelo, 1,875 px por quadro × escala;
  - passos de 20, 27 e 28 quadros;
  - a formação de partida: o do meio no centro, os dois dos lados 16 px mais perto do adversário e 40 px para cada
    lado; um lutador sozinho no meio.

**Do remake:**

- **O espaço:**
  - o alcance;
  - o golpe físico que pega os vizinhos dentro de 3/2 do alcance;
  - o passo de 15 a 28 ticks.
- **Custos e estados:**
  - o TP sai quando o golpe acerta;
  - o SP tem a recarga de um golpe;
  - os estados 3 e 4 viram "perde a próxima ação";
  - a raiva: +1 por golpe físico com dano, +10 por especial ou estado.
- **Sorteios:**
  - o par de SP é sorteado na evolução para Rookie ou acima (a origem no original não foi achada);
  - a natureza de um adversário vem da semente da luta;
  - a lista livre vem da data.
- **Títulos:** uma rodada só; a luta do tutorial fica fora; os nomes de rank.
- **Recuperação:** uma noite na enfermaria cura a lesão (no original, só itens curam).
- **Telas:** a cena, o menu, o resultado e as poses.

## A estatística: port contra núcleo

Seis confrontos com os mesmos lutadores: 20 lutas no port (dwc-native) e 200 no núcleo. As tolerâncias do desenho:
vitórias a até 15 pontos, mediana da duração a até 25 %, e um lado forte vence 90 % ou mais nos dois.

| Confronto | Vitórias port | Vitórias núcleo | Mediana port | Mediana núcleo |
|---|---|---|---|---|
| espelho | 95 % | 96 % | 1 742 | 1 444 |
| ataque maior | 100 % | 100 % | 925 | 748 |
| um contra três | 100 % | 97 % | 2 130 | 1 782 |
| Especial contra Normal | 100 % | 100 % | 1 334 | 1 262 |
| campo a favor | 95 % | 97 % | 1 475 | 1 230 |
| longa (acaba no tempo) | 0 % | 0 % | 7 201 | 7 200 |

**Onde o remake se afasta:**

- as lutas do núcleo são de 5 % a 19 % mais curtas;
- o lado do jogador leva menos golpes: mediana de 1 contra 3 no espelho, 12 contra 15 no um contra três;
- o lado forte vence como no original, e as vitórias ficam a até 3 pontos.

## O relatório do `battle_report`

`build/dev/remake/battle_report --base build/dev/remake/extract-test/a`, com a camada `base` real:

- **O Digimon:** um Agumon, Rookie da linha do Botamon, no começo das faixas da espécie (HP 600, TP 30, os outros
  atributos 30).
- **O treino:** 6 sessões por dia na instalação da fatia que mais sobe ataque e defesa pela prévia. É o Empty Lot, com
  3,15 por sessão; as outras sobem 0.
- **O teste:** cada dia, 200 lutas do núcleo contra o primeiro título do ano aberto a um Rookie, o Ace of Spring
  (primavera, dia 3, 1 contra 1, contra um Nyaromon).

O Agumon luta sozinho mesmo nos títulos de 3 contra 3 (`--title` escolhe outro título):

| Título | Adversários | Dia 1 | Primeiro dia com 50 % |
|---|---|---|---|
| Ace of Spring (primavera, dia 3) | Nyaromon | 200/200 | dia 1 |
| Bit Agent (primavera, dia 5) | Tunomon, Tokomon, Tanemon | 200/200 | dia 1 |
| Challenge Gears (primavera, dia 7) | Kamemon | 159/200 | dia 1 |
| Small Challenger (primavera, dia 8) | Gizamon | 199/200 | dia 1 |
| Tough Digitizer (outono, dia 1, só Rookie) | Gaomon, Tentomon, Gabumon | 0/200 | nenhum em 30 dias |
| Wild Hunters (inverno, dia 3, só Rookie) | Goburimon, Gottumon, Gizamon | 0/200 | nenhum em 30 dias |

**O que isso diz:**

- Os títulos de primavera abertos a Rookie são vencidos antes de qualquer treino: os adversários são Baby II ou um
  Rookie sozinho.
- Um Rookie sozinho contra três Rookies não vence, e o treino da fatia não muda isso:
  - o Empty Lot (70 %: defesa +5, ataque −4) leva a defesa ao topo da faixa da espécie (53) no dia 3;
  - o ataque fica no mínimo (30);
  - a faixa da espécie limita o treino.
- Esses títulos pedem um time de três, ou instalações que a fatia não tem. Isso pesa para a frente (c) e para o b3.

As simplificações do relatório estão no topo de `battle_report.cpp`:

- o Digimon entra cheio em cada tentativa;
- uma sessão recusada por fraqueza é precedida por uma recarga;
- o dia passa sem a camada de crescimento (o Rookie não evolui nem perde o prazo);
- o estoque é reposto.

**A luta do tutorial:** o relatório mostrou que o remake oferecia o registro 61 da tabela (o "Tutorial Match",
inscrição 0, prêmio 2 500, contra Mugendramon, WaruMonzaemon e GigaSeadramon) como título do primeiro dia de primavera. Ele também aparecia nas imagens
do menu. Agora `offers` e `can_enter` deixam de fora todo índice a partir de `kYearTitles` = 61 (teste em
`test_titles.cpp`).

## Decisões tomadas na execução

O ledger teve 152 decisões, contando as da revisão final. As que mudam o que se vê, o que se guarda ou o que se compara com o original:

- **O que a ROM deu e o plano não previa:**
  - a espécie tem uma lista de golpes (de 1 a 4, o normal primeiro), não "normal" e "especial";
  - os golpes não trazem alcance nem área identificados; o núcleo usa o próprio alcance;
  - a enfermaria é um efeito periódico da instalação (`timed`), não "enche às 07:00";
  - as estratégias, o orçamento de TP, a caminhada e a raiva viraram tabelas extraídas;
  - os números dos SP (curas, reviver, buff) são constantes do código, citadas no extrator;
  - os títulos têm grupo, condição e rodadas;
  - a luta livre é um sorteio diário de times, um por oferta (`free:<k>`), não um time só.
- **Números corrigidos pelo original:**
  - a volta do HP da frente (a) estava errada, e o núcleo e o rom-facts foram corrigidos. Não é +1 a cada 8 minutos:
    é max/100 a cada 11 ticks, só com HP abaixo do máximo, e max/30 na noite;
  - o lixo segue o estágio (60 × 0, 3, 6, 10, 12, 14, 14), não 190 fixo;
  - o lixo não sai durante o descanso.
- **Ordem dos elementos:** 1 calor, 2 frio, 3 luz, 4 trevas, 5 trovão (pelos nomes dos golpes). Os AP ficam na ordem
  da fazenda e viram a do registro só no cálculo de níveis.
- **Lesão:**
  - cada KO e cada derrota somam 10 à chance (no máximo 100);
  - em casa há um sorteio por lutador;
  - a noite na enfermaria cura a lesão (decisão do remake).
- **O relógio da luta:**
  - não há "120" na RAM: o relógio é 120 − contador/60 e a luta acaba em 7 200;
  - a fazenda anda (contagens + 600)/25 + 19 minutos;
  - o HP em casa é o do fim da luta: a volta do HP para durante a luta. Na revisão do relógio do estágio (abaixo), a
    fome e o lixo também param na luta e andam de uma vez quando a base abre;
  - **corrigido no b3:** a luta seguinte começa com o HP cheio e o TP como está. O b1 começava com o HP da ficha, uma
    suposição; a sonda `battle_probe.py event` e uma luta livre no port mostraram o HP enchendo no começo da luta
    (docs/notes/campeonato.md). A ficha continua com o HP do fim da luta.
- **Ofertas:**
  - um título acima do grupo do rank não aparece;
  - o time proposto é quem pode entrar sozinho, na ordem da fazenda;
  - "busy" se já há uma luta;
  - `finish_battle` termina uma luta que não acabou.
- **Ritmo e espaço** (tarefa 15), calibrados pelo port: o ritmo medido no port (tabela acima); a caminhada pela escala
  do modelo; o alcance medido do lugar de todos no começo do tick; o golpe que pega vizinhos; a formação de partida do
  original. As filas inventadas do começo (3, 5 e 7 unidades) saíram quando a caminhada passou a seguir a escala: com
  ela, o triângulo medido dá 97 % de vitórias no 1 contra 3 (o port, 100 %).
- **Fim por tempo com times desiguais** (revisão final): cada lado vale a fração do seu HP somado (Σ HP / Σ máximo), a
  leitura do desenho. A soma das frações de cada lutador dava a vitória a três adversários com 34 % contra um Digimon
  inteiro.
- **Tela** (tarefas 17 e 18):
  - Lutar fica no HUD, com X ou F, e não abre com a ficha aberta nem no `--oracle`;
  - a montagem lista todos os Digimon;
  - uma luta fechada abre a montagem com Lutar desligado e o motivo;
  - a lista rola, porque o dia real tem 15 ofertas;
  - "De Baby II em diante" quando não há teto de estágio;
  - o campo conta a partir de 1;
  - a câmera da luta enquadra a arena inteira;
  - as barras ficam dentro da tela;
  - os sprites que faltam são extraídos antes do menu e da cena, e não para espécies que um pacote de arte desenha;
  - Descansar fica entre Limpar e Fechar.
- **Testes:**
  - os fixtures usam números inventados;
  - o `battle_layers.gd` ganhou um terceiro título do grupo 0 (o Bloom Cup, primavera, dia 8), para o aceite chegar
    ao rank 2;
  - o número de adversários de um título do fixture é o tamanho do time.

## O que fica para o b2 e o b3

- **b2:** feito; ver docs/notes/ordens.md (o medidor, as quatro ordens, a obediência pela natureza e rever a luta).
- **b3:** feito; ver docs/notes/campeonato.md (a classificação, as eliminatórias e o campeonato com a volta entre as
  rodadas, o final, os ranks 8 e 9, e o HP cheio no começo de toda luta). A luta de treino entre os seus foi para a
  caça; o desafio do "President", para o item novo de cartas e desafios.
- **O relógio do estágio durante a luta** (resolvido depois do b1; rom-facts, "Os minutos da luta"): na luta nada
  anda. Quando a base abre, `arm9:0x020843CC` (a função da noite) soma de uma vez as unidades que `ov019:0x02118340`
  guardou: os minutos da luta, ou os minutos até as 22:00 desde a saída quando minutos + saída passam de 1320 − saída
  (o original conta a saída duas vezes). Dos 121 da luta livre, 113 são da luta e 8 da base depois de abrir; o título
  das 10:32 soma 688 em 279 minutos. A mesma passada faz a fome da noite sem o piso de 3: com a fome já correndo, uma
  luta curta zera a saciedade. O núcleo faz o mesmo (`come_home`, `away_units`, `pass_away`), os "19 minutos até a base"
  passaram a ser minutos na base, e o `remake_battle_rewards` compara os contadores quando a base abre em três lutas.
  No `remake_battle_acceptance`, o prazo do Numemon (18:01 do dia 8 contando só a base) chega às 14:55 depois dos três
  títulos; o aceite confere a evolução no prazo que o núcleo projeta depois do terceiro título.
  Fora do núcleo, por ora: a comida do chão que o original come na volta, o contágio e os companheiros de cercado, o
  acúmulo das unidades entre as rodadas de um título.
- **Sem dono ainda:**
  - itens que curam lesão (hoje, a noite na enfermaria);
  - o que o título destrava fora da luta (loja, portões de caça; o save já guarda os títulos);
  - os bônus de trios de espécies;
  - o alcance e a área dos golpes na ROM, que substituiriam o alcance do remake;
  - as colunas não identificadas da tabela de rank;
  - a origem dos SP no original.
- **O relatório** pede instalações que treinem ataque; a fatia só tem o Empty Lot para isso.

## Testes

| Teste | O que cobre |
|---|---|
| `remake_core_*` (`battle`, `damage`, `battle_data`, `titles`, `recovery`, `care`, `save`) | O núcleo, com o fixture inventado |
| `remake_godot` (`test_battle_core`, `test_match_menu`, `test_battle_scene`, `test_status_menu`, `test_digimon_sprite`) | A ponte e as telas |
| `remake_battle_shots` (display) | Seis imagens em `build/battle/shots/`: o menu, a montagem, três momentos da luta, o resultado |
| `remake_battle_acceptance` (display) | Do título da tela inicial: três títulos até o rank 2, descansar, o prazo do Rookie que evolui em vez de virar ovo, fechar e Continuar |
| `remake_battle_hits`, `remake_battle_rewards`, `remake_battle_stats`, `remake_recovery_oracle` (long) | O núcleo contra o original |

## Para conferir com os olhos

```bash
build/godot/godot --path remake/game -- --open-match
```

Na fazenda, Lutar (ou X/F) abre o menu. Na luta, R ou o ombro troca a velocidade.
