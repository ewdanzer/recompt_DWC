# Desenho — As ordens na luta (frente b2)

Segunda parte da frente (b) do item 4 da fila pós-fatia (`docs/plano-remake-hd2d.md`, "Depois da fatia: a ordem da
fila"), depois do b1 (`docs/desenho-remake-batalha.md`, notas em `docs/notes/batalha.md`). Escolhida em 2026-12-24 com
a autonomia que você me deu; as dúvidas foram debatidas num conselho de três vozes (skill consciousness-council),
resumido em "Caminhos considerados".

## Por que

O plano do remake pede, como P1, "Ordens na luta automática (como o *order power* de *Next Order*): um medidor que
enche durante a luta e permite poucas ordens (focar um alvo, usar o golpe forte, recuar, animar). Luta em 2× e 4×,
pular e rever". O b1 entregou a luta, a velocidade e o pular. Faltam o medidor, as ordens, rever a luta e "a
obediência pela natureza".

**O original não tem nada disso.** Na rota (`build/m6/bat17.png` a `bat19.png`), o jogo diz "Select [Battle] and the
auto-battle will begin"; durante a luta as duas telas mostram a arena, o relógio e o registro, sem nenhum botão. O
jogador só escolhe o time e a estratégia de cada Digimon antes. As ordens são uma camada do remake sobre uma luta que
continua sendo a do original.

**A alma a guardar:** "o tamer prepara, o Digimon luta" (plano, seção 5). As ordens são um empurrão em momentos
escolhidos, não um controle do Digimon. O que decide uma luta continua sendo o treino, o time e a estratégia.

## Metas

1. **O medidor**, um só para o time do jogador, que enche com o tempo e com os golpes, e paga as ordens.
2. **Quatro ordens**: focar um alvo, golpe forte, recuar e animar.
3. **A obediência pela natureza**: cada uma das 8 naturezas do original tem uma chance de ignorar cada ordem.
4. **A interface**: o medidor na tela, um menu de ordens que pausa a luta, a escolha do Digimon e do alvo, e o
   aviso de quem obedeceu ou ignorou.
5. **Rever a luta** depois do resultado, com as ordens dadas, em 1×, 2× e 4×, pausar e pular.
6. **A luta sem ordens é a mesma do b1**, evento por evento: as conferências contra o original continuam valendo.

## Fora deste item

- **Disciplina e vínculo** (P2 no plano): pesariam na obediência. Ficam para quando existirem na ficha.
- **Ordens dos adversários.** No original ninguém dá ordens; os adversários continuam sem elas.
- **Trocar a estratégia no meio da luta.** `Battle::set_strategy` existe, mas a estratégia é a preparação, e o plano não
  a lista entre as ordens.
- **Guardar lutas no save** para rever depois de fechar o jogo, e voltar no tempo dentro do rever (arrastar a linha do
  tempo). Rever usa a última luta, na memória. (Os dois foram feitos depois: as duas últimas seções.)
- **Uma opção para desligar as ordens.** O remake ainda não tem menu de opções; quem quiser a luta do original só não
  dá ordens, e a luta é a mesma. (Feita depois: "Ordens na luta", nas opções. Desligada, a luta não mostra o medidor
  nem o botão, e a tecla não faz nada; vale a partir da luta seguinte.)
- **Som** (o remake ainda não toca som) e efeitos próprios por ordem além de um balão e partículas simples. Os dois vieram depois: docs/desenho-remake-som.md e "Os efeitos de cada ordem", no fim.
- **O b3** (eliminatórias, campeonato, títulos de várias rodadas). As ordens valem em qualquer luta que o b3 trouxer.

## O que não pode acontecer

- **Uma luta sem ordens diferente da do b1.** Nenhum sorteio novo, nenhum estado novo que mude a escolha ou o dano
  quando ninguém dá ordem. Os testes contra o original (`remake_battle_hits`, `remake_battle_stats`,
  `remake_battle_rewards`) não mudam.
- **Uma ordem que vence sozinha.** Um Rookie sem treino contra três Rookies (o "Tough Digitizer" do relatório do b1,
  0 em 200) continua perdendo com ordens. Se as ordens viram um confronto perdido, elas substituíram o treino.
- **Rever diferente do que se viu.** Rever refaz a luta a partir do começo, da semente e das ordens; tem de dar os
  mesmos eventos, golpe a golpe.
- **Uma regra inventada apresentada como do original.** Todas as regras deste desenho são do remake e dizem isso no
  comentário do código.
- **Tabela da ROM no repositório** (regra do b1). Este desenho não usa tabela nova da ROM: a natureza já está na ficha.

## Restrições

- O núcleo continua determinístico (sem relógio, sem `rand`): o medidor, a obediência e as ordens são estado da luta.
- A luta só avança em ticks inteiros; uma ordem entra entre dois ticks e fica registrada com o tick em que entrou.
- A cena não guarda regra: o custo, o ganho, a obediência e os efeitos ficam no núcleo; a cena mostra e pede.
- O que vale para o resto do remake: textos traduzíveis (`tr`), teclado e controle, tela 16:9, testes da Godot em
  `user://test_save_<nome>`, nunca no save do jogador.

## Caminhos considerados

| Caminho | O que é | Ganha | Perde |
|---|---|---|---|
| A. Ordens livres, sem medidor | a qualquer momento, sem custo, com uma espera entre ordens | simples | o jogador passa a pilotar o Digimon; contra a alma do original |
| **B. Um medidor do time, quatro ordens, a luta pausa no menu** (escolhido) | o medidor enche com o tempo e os golpes; o menu de ordens para a luta; cada ordem vai para um Digimon (o foco vai para o time) | poucas decisões, pensadas; funciona em 2× e 4×; um medidor só para ler | menos tensão que escolher com a luta correndo |
| C. Um medidor por Digimon, sem pausa | como em *Next Order*, escolher com a luta andando | tensão | três barras para ler num 3 contra 3; em 4× não dá tempo; pede reflexo, não preparo |

**O conselho** (Estrategista, Minimalista e Empático, as três vozes simuladas por mim):

- **Estrategista:** as ordens devem virar lutas apertadas, não lutas perdidas. A régua é medida: num confronto de
  cerca de 50 %, uma política simples de ordens sobe as vitórias de 10 a 30 pontos; num confronto perdido, fica abaixo
  de 10 %. Sem essa régua, o medidor vira enfeite ou trapaça.
- **Minimalista:** um medidor só, quatro ordens e nenhum dado novo no save. A obediência é uma tabela 8 × 4 de chances.
  Rever não precisa de arquivo: a luta é determinística, basta guardar a semente e as ordens.
- **Empático:** uma ordem ignorada que custa tudo frustra; uma que não custa nada vira repetição. Meio custo, com um
  balão que diz "ignorou", explica a natureza sem texto longo. Pausar no menu respeita quem joga sem pressa e quem joga
  em 4×.

Ponto em aberto que o conselho deixou: os números do medidor (ganho e custo) são calibrados na execução, contra a
régua do Estrategista. Os valores abaixo são o ponto de partida.

## Regras (todas do remake)

### O medidor

- Vai de 0 a 100 e é do time do jogador (lado 0). Começa em **30**.
- Ganha **+2 por segundo** de luta (1 a cada 30 ticks), **+6** por golpe que um Digimon do jogador sofre (com ou sem
  dano) e **+3** por golpe que um deles acerta. Para em 100.
- O ganho por golpes vem dos eventos que a luta já produz (`Hit`, `NoDamage`), um por evento: um especial que pega três
  adversários dá três vezes. Nenhum evento muda.
- Nada enche quando a luta acaba. O medidor não passa de uma luta para outra.

### As ordens

Uma ordem tem um tipo, um Digimon do jogador (de pé) e, no foco, um adversário (de pé). Ela é aceita se o medidor paga
o custo, o Digimon pode recebê-la e não há outra ordem dele pendente; recusada, nada muda e a resposta diz por quê.
Aceita, sorteia-se a obediência (abaixo): obedecida, o custo sai inteiro e o efeito começa no próximo tick; ignorada,
sai metade do custo (para baixo) e nada mais acontece.

| Ordem | Custo | Efeito | Recusada quando |
|---|---|---|---|
| **Focar** | 40 | por 10 s (600 ticks), todos os Digimon do jogador de pé escolhem o alvo escolhido em vez do mais próximo, enquanto ele estiver de pé | o alvo caiu |
| **Golpe forte** | 60 | na próxima escolha do Digimon, que acontece já (como depois de uma ação que acaba, `decide`), ele usa o especial de ataque (as vagas 1 e 2, nunca um SP de suporte) de maior poder cujo custo cabe no TP inteiro, sem a fatia da estratégia e da fase; empate, a vaga 1; se a recarga não zerou, espera por ela | o Digimon não tem especial de ataque ou o TP não paga nenhum |
| **Recuar** | 30 | por 3 s (180 ticks), o Digimon só anda, para a maior distância da linha de andar da estratégia (`Pace::keep_at` mais longe), e não golpeia nem usa SP | — |
| **Animar** | 50 | tira o estado do Digimon (medo, raiva e os outros: `buff2` = 0) e ele escolhe já (`decide`) | — |

- **Quem recebe:** o foco vale para o time; o golpe forte, recuar e animar, para um Digimon. Num 1 contra 1 a cena não
  pergunta.
- **Ordem pendente:** uma por Digimon (o golpe forte até a escolha acontecer; recuar até o fim dos 3 s). O foco do time
  é um só: um foco novo troca o anterior.
- **Um golpe já começado** (entre o início e o impacto) não é interrompido: a ordem entra na escolha seguinte. Andar é
  interrompido.
- **Como o efeito entra:** a ordem só marca o lutador (o foco, a ordem pendente, `decide`); o efeito acontece dentro do
  próximo `tick()`, pelo caminho normal da escolha. Uma ordem obedecida pode mudar os sorteios da luta dali em diante (a
  escolha que ela provoca sorteia o andar, por exemplo): isso é a ordem fazendo efeito, e rever a repete no mesmo tick.
  Uma ordem ignorada não marca nada e não toca o gerador da luta.
- **As durações** (os 10 s do foco, os 3 s de recuar) contam ticks da luta: com o menu aberto, a luta e elas param.
- **A raiva e o medo** (estados 1 e 2): com raiva, o Digimon ignora focar e recuar sempre; com medo, ignora focar e o
  golpe forte sempre. Animar sempre funciona nos dois (é para isso que ele serve). Fora disso vale a tabela da
  natureza.

### A obediência pela natureza

Chance de ignorar, em %, por natureza (o `+0x18` da ficha, de 0 a 7, texto 452 + n; o mesmo `Combatant::nature` que
escolhe o limiar de raiva, com o mesmo corte: um valor acima de 7 conta como 7) e ordem. Os nomes vêm do original; os
números são do remake, puxados pelo nome:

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

- O sorteio da obediência sai de um gerador próprio das ordens, semeado pela semente da luta (splitmix64 de
  `seed ^ constante`). O gerador da luta não é tocado: uma ordem ignorada não muda nada do resto da luta.
- O foco do time sorteia por Digimon que o recebe: cada um obedece ou não. Custa uma vez; se todos ignoram, sai metade.

### Os adversários

Nunca dão ordens nem têm medidor, como no original.

## Rever a luta

- O núcleo guarda o **registro** de cada luta: o `BattleSetup` (com a semente) e a lista de ordens aceitas, cada uma com
  o tick em que entrou, o tipo, o Digimon e o alvo. As recusadas não entram.
- **Rever** monta uma luta nova a partir do registro e aplica cada ordem antes do tick em que entrou (o `ticks()` da luta
  quando foi dada). O sorteio da obediência sai do
  mesmo gerador, então o resultado é o mesmo; o teste confere evento por evento.
- A tela de resultado ganha **Rever**. A luta revista não dá recompensa, não mexe na fazenda nem no relógio, mostra as
  ordens como aconteceram (o balão e a linha do registro) e não tem menu de ordens. Tem 1×, 2× e 4×, pausar, pular e
  voltar ao resultado.
- O registro fica na memória da fazenda até a próxima luta (e, desde o save v15, também no save: "Rever depois de fechar"); o menu de lutas pode oferecer "Rever
  a última luta" enquanto ele existir. Só uma luta que chegou a `finish_battle` vira a última; uma abandonada, não.
- Rever usa a mesma cena da luta, num modo só de ver.

## Como fica

### Núcleo (`remake/core/`)

- **`battle.hpp`:** `enum class OrderKind { Focus, Strong, Retreat, Cheer }`; `struct Order { uint32_t tick; OrderKind
  kind; uint32_t fighter; int32_t target; }`; `struct OrderAnswer { bool accepted, obeyed; std::string refusal;
  int32_t cost; }`.
- **`Battle`:** `OrderAnswer order(OrderKind, uint32_t fighter, int32_t target)` entre ticks; `uint32_t meter() const`;
  `uint32_t cost(OrderKind) const`; `const std::vector<Order>& orders() const`; `BattleEventKind::Order` (ator, alvo,
  tipo e se obedeceu) para a cena e o registro. `FighterView` ganha a ordem em andamento.
- **Rever:** `static std::optional<Battle> replay(const BattleSetup&, const std::vector<Order>&, …)`, ou uma luta
  comum que aplica as ordens no `tick()` quando o tick chega. A escolha é de quem constrói; o teste é o mesmo.
- **Regras em constantes** num lugar só (`orders.hpp` ou o topo de `battle.cpp`), cada uma com "remake" no comentário:
  o medidor, os custos, as durações e a tabela da natureza.

### Ponte (`remake/gdext/`)

- `BattleCore.order(kind: String, fighter: int, target: int) -> Dictionary` (`accepted`, `obeyed`, `refusal`, `cost`);
  `meter()` e `costs()`; `snapshot()` ganha `meter` e, por lutador, a ordem em andamento; `battle_event` ganha o tipo
  `order`.
- `BattleCore.record()` e um `BattleCore` de rever, montado do registro, sem token da fazenda: `finish_battle` e
  `abandon_battle` o recusam.
- `FarmCore.last_battle()` (o registro da última luta, ou vazio) e `FarmCore.replay_battle()` (o `BattleCore` de rever).

### Godot

- **Cena da luta:** o medidor embaixo, no centro, com as marcas dos custos; um botão **Ordens** e uma tecla (e um botão
  do controle) que abre o menu. O menu pausa a luta, lista as quatro ordens com custo (as que não cabem ficam apagadas,
  com o motivo), pede o Digimon quando há mais de um e o alvo no foco, e fecha com cancelar. Sobre o Digimon, um balão
  curto: a ordem ou "ignorou". O registro ganha uma linha por ordem.
- **Pular** corre até o fim de uma vez, sem ordens depois dele; com o menu aberto, pular e a velocidade não respondem.
- **Resultado:** o botão **Rever** (`battle_result`), que abre a cena em modo de rever.
- **Menu de lutas:** "Rever a última luta", enquanto houver registro.
- **Textos novos** em `remake/game/i18n/ui.csv`, como os do b1: as ordens, os custos, os motivos de recusa,
  "ignorou", "Rever", "Rever a última luta".

### Save

Nada muda: o medidor e as ordens vivem só na luta, e o registro, na memória. O save continua v3.

## Como se confere

| O quê | Como | Onde |
|---|---|---|
| A luta sem ordens é a do b1 | antes de mudar o núcleo, gravar o resumo (soma dos eventos) de lutas com várias sementes e formatos no fixture; depois de cada tarefa, o mesmo resumo | `remake_core_battle` |
| Os testes contra o original | `remake_battle_hits`, `remake_battle_stats`, `remake_battle_rewards` passam sem mudança | suíte longa |
| O medidor | o ganho por tempo e por golpe, o teto, o começo, o fim da luta | `remake_core_orders` (novo) |
| Cada ordem | o efeito no núcleo: o foco escolhe o alvo, o golpe forte sai na escolha seguinte, recuar não golpeia por 3 s, animar tira o estado; as recusas | `remake_core_orders` |
| A obediência | o dócil sempre obedece; a raiva e o medo; numa amostra grande, cada chance da tabela a ±5 pontos; a ignorada custa metade; o gerador da luta não muda | `remake_core_orders` |
| Rever | registro → rever → os mesmos eventos e o mesmo resultado, com ordens obedecidas e ignoradas | `remake_core_orders` |
| A régua do conselho | uma política fixa de ordens ("gulosa": golpe forte quando cabe, senão focar o adversário mais ferido; animar com medo ou raiva) contra a luta sem ordens, 200 sementes: num confronto do fixture de cerca de 50 %, +10 a +30 pontos; quantas ordens cabem numa luta mediana (de 2 a 4) | `remake_core_orders` |
| Com a camada real | `battle_report --orders guloso`: os títulos de primavera continuam vencidos; o "Tough Digitizer" fica abaixo de 10 % | `battle_report` (manual, anotado nas notas) |
| A ponte | `order`, `meter`, `snapshot`, o evento `order`, o rever recusado por `finish_battle` | `remake_godot` (`test_battle_core`) |
| A cena | o menu pausa a luta, apaga o que não cabe, pede Digimon e alvo, o balão e a linha; rever mostra as mesmas linhas do registro | `remake_godot` (`test_battle_scene`, `test_battle_orders`) |
| As imagens | o medidor, o menu aberto, o balão de "ignorou", a tela de resultado com Rever | `remake_battle_shots` |
| De ponta a ponta | do menu de lutas: uma luta com ordens pela interface, o resultado, Rever até o fim com o mesmo registro | `remake_battle_acceptance` (estendido) |

## Escolhas minhas, para conferir

- Um medidor só, do time, e a luta parada enquanto o menu está aberto (caminho B).
- Os números de partida do medidor e das ordens, e a régua que os calibra. Na calibração, os ganhos, o começo e os
  custos podem mudar à vontade (cada mudança vira decisão no registro da execução); o formato das ordens e a tabela da
  natureza ficam. A calibração vem logo depois das ordens no núcleo e antes da interface, para não refazer telas.
- A tabela da natureza, puxada pelos nomes do original.
- Raiva e medo travando ordens, e animar como a saída.
- A ordem ignorada custando metade.
- Um gerador próprio para a obediência, para que a luta sem ordens e a luta com ordens ignoradas sejam a mesma.
- Rever só a última luta, na memória.

## O que fica para quem constrói

- Se rever é uma função própria ou uma luta que aplica as ordens no tick.
- A tecla e o botão do controle do menu de ordens, sem colidir com os da fazenda nem com os da luta.
- O desenho do menu (lista ou radial) e do balão, dentro do tema da interface.
- A ordem das tarefas, desde que o resumo da luta sem ordens seja gravado antes da primeira mudança no núcleo.

## Rever depois de fechar

A última luta terminada vai no save (v15), ao lado da fazenda: `last_battle`, com a montagem da luta (os dois lados, o
campo, a semente), as ordens dadas e como ela acabou. Rever e Revanche, no menu de lutas, valem também depois de
fechar o jogo.

- **A mesma luta, ou nenhuma.** Ao abrir o save, o jogo joga a luta até o fim sem mostrá-la (menos de 1 ms) e compara o
  resultado, o tempo e o HP e o TP de cada um com os guardados. Se um pacote ou uma versão nova a mudaria, ela não é
  oferecida; fica no save como está, e volta quando os dados voltam.
- **Nunca custa a fazenda.** O registro tem um esquema próprio (`battle_record.schema.json`), lido à parte: um registro
  estragado é largado, e o save abre como antes.
- **Revanche no menu.** O botão fica ao lado de Rever, com a inscrição quando há, só quando a luta pode recomeçar agora;
  um evento entra pela sua linha, e o desafio de uma carta é uma vez só.
- **No meio de um evento** o save é a fazenda de antes dele, e a última luta também.
- **Quem saiu da fazenda.** Vendido ou fundido um Digimon, os outros mudam de lugar na lista, e o registro muda com eles;
  quem saiu fica sem lugar, e a Revanche não aparece.
- **Outra fazenda.** Um jogo novo ou outro espaço de save não herda a luta de antes.
- **Versão do save.** Sobe para v15 porque uma versão anterior do jogo tomaria o campo novo por um save estragado; assim
  ela diz que o save é de uma versão mais nova.

Conferido em `remake_core_record`, `remake_core_save` e `test_kept_battle.gd`. Com os dados da ROM, 12 lutas (livres, de
treino e contra um amigo) voltaram iguais depois de fechar; uma do campeonato não foi conferida com esses dados.

## Voltar no tempo

O rever tem uma linha do tempo sobre os botões, com o ponto atual e a duração. O mouse arrasta; com o foco nela (para
cima, a partir dos botões), esquerda e direita pulam 5 segundos. A luta não tem linha do tempo: só o rever.

- **Como volta.** A luta é refeita do começo até o ponto pedido (`BattleCore.seek`), sem som nem números: uma luta inteira
  leva menos de 1 ms. O estado em cada ponto é o mesmo de quem assistiu até ali, e o registro mostra as linhas de então.
- **Pausado continua pausado**, e tocando continua tocando; enquanto o mouse segura a linha, a luta espera.
- **O fim não se alcança arrastando:** a linha para um instante antes, e o fim é tocado. Do fim, no rever aberto pelo menu
  de lutas, dá para voltar; no aberto pela tela de resultado, o fim mostra o resultado, como antes.

Conferido em `test_replay_seek.gd` e numa imagem com os dados da ROM.

## Os efeitos de cada ordem

Cores e movimentos são inventados. Só o Digimon que obedece os mostra, na hora em que a ordem é dada e também no rever.

- **Focar:** uma seta dourada sobre as barras do alvo, enquanto alguém do time estiver com o foco (até 10 s, ou até o alvo cair).
- **Golpe forte:** faíscas laranja que sobem depressa.
- **Recuar:** faíscas azul-claras que se espalham rente ao chão.
- **Animar:** faíscas verdes que sobem devagar em volta dele.
