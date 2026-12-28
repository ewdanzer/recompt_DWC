# Desenho — A loja e os itens da caça (frente c3)

Terceira parte da frente (c) do item 4 da fila pós-fatia (`docs/plano-remake-hd2d.md`, "Depois da fatia: a ordem da
fila"). Fica sobre a batalha (b1, b2, b3), a caça com luta e scan (c1, `docs/desenho-remake-caca.md`, notas em
`docs/notes/caca.md`) e a luta de treino (c2). Escolhida em 2026-12-25 com a autonomia que você me deu.

A frente tem duas partes, com um desenho só e um plano para cada uma, nesta ordem:

| Parte | O que traz | Por que nesta ordem |
|---|---|---|
| **c3a — A loja e o kit** | a loja com comida, os itens da caça e as melhorias; os cartões maiores; os analisadores e os radares na caça; o kit de 5 espaços; os tiros e as bombas | a fazenda gasta comida e não tem onde comprar; os itens de mira só precisam do alvo que a caça já tem |
| **c3b — Os itens de chão** | fios, iscas de carne, chamarizes, luzes, minas e as armadilhas de captura | pedem que os selvagens reajam a objetos no campo, um comportamento novo |

## Por que

- A fazenda começa com 50 de comida e cada Digimon come várias vezes por dia. Com os Digimon que a caça traz, a comida
  acaba em poucos dias, e o remake não tem onde comprar mais.
- A caça funciona sem itens. No original, o equipamento leva o HP do Digimon a 0 e então ele é capturado (texto de
  ajuda 104, resumido). As melhorias mostram dados do Digimon ou o põem no radar (texto 94, resumido), e uma carta de
  dica diz que um tamer experiente usa outros itens além da corda e arma ciladas (carta 54, resumida).
- A c1 trocou a corda pela luta e pelo scan. Esta frente traz o resto do equipamento para essa caça: ele prepara a luta,
  ou a substitui, pagando por isso.

## O que o original faz (lido no código e visto no port)

**A tabela da loja** (`arm9:0x020E1670` [dados], 118 registros de `0x38` bytes, lida por `ov017` e pelo ARM9):

| Campo | O que é |
|---|---|
| `+0x00` | o grupo: 0 cuidado, 1 equipamento de caça, 2 melhoria, 3 instalação |
| `+0x04`, `+0x08` | o tipo dentro do grupo e o número dentro do tipo. No grupo 1: 1 corda, 2 tiro, 3 fio, 4 carne, 5 chamariz, 6 luz, 7 bomba, 8 mina, 9 armadilha de captura, 10 cartão. No grupo 2: 1 analisador, 2 contador, 3 radar, 4 contador de memória |
| `+0x0C` | o nome do ícone, em `ui/` (docs/rom-facts.md, "Loja") |
| `+0x10`, `+0x14` | quando entra à venda: 0 sempre; 1 com o rank em pelo menos o valor; 2 com o título de número igual ao valor vencido; 3 por senha (nenhum registro usa) |
| `+0x18` | a quantidade com que o jogo novo começa |
| `+0x1C`, `+0x20` | a compra mínima (sempre 1) e o máximo guardado (99 nos que se gastam, 1 nos outros) |
| `+0x24`, `+0x28` | os textos do nome e da descrição (`ui/txt/txt_list_txt.dat`) |
| `+0x2C`, `+0x30` | o preço por unidade e o preço da melhoria de uma instalação |

- **À venda:** `ov008:0x02114968` [A] marca à venda os registros do tipo 1 quando o rank sobe até o valor deles e os do
  tipo 2 quando o título deles é vencido. A marca fica em `*(estado + 4) + 0x2FC + 4·registro` e nunca volta a 0.
  `arm9:0x0208F804` [A] faz o mesmo para o tipo 3 com uma senha.
- **Comprar:** `arm9:0x0208BD80` [A] soma a quantidade e corta no máximo do registro. `arm9:0x02066AF8` [A] diz onde
  fica a contagem de cada registro.
- **Na caça:** o jogador leva 5 espaços de equipamento (`ov000:0x0211E394` [A], pares tipo e número em
  `*(estado + 4) + 0xA0C`).
- **Da espécie** (lido na tabela `arm9:0x020C1978`, conferido com 17 e com 25 espécies conhecidas, depois inferido para o
  resto):
  - o atributo é a palavra `+0x10`: 1 vacina, 2 vírus, 3 dados, 4 livre. O nome é o texto 468 + n. É a mesma palavra que
    puxa a natureza (`docs/rom-facts.md`, "Natureza");
  - as famílias são os bits de `+0x18`: o bit k é o texto 444 + k (Beast, Machine, I.Plant, Bird, Dragon, Aquatic, Holy,
    Dark).
- **Textos** (resumidos): cada analisador revela partes da ficha (textos 315 a 323). Cada radar mostra no radar os
  Digimon de um estágio, de um atributo ou de uma família (329 a 343). Os contadores mostram quantos itens de cada tipo
  há (324 a 328), e o de memória, a capacidade do cartão (344). Os cartões guardam 32, 64 ou 96 G durante a caça (440 a
  442). O texto de ajuda 93 descreve dois tipos de armadilha de dano: uma explode sozinha depois de posta, e a outra
  quando é pisada.

**No port** (sonda com o save da fatia na base, rank 0, em `build/shop/`):
- Menu de acesso, "Shop": três bandeiras. "Training Goods" tem a comida e os outros itens de cuidado. "Hunt Item" se
  divide em "Upgrade" (Analyzer, Tool Checker, Radar, Memory), "Wire & Rope", "Shot" e "Trap" (Trap e Damage Trap).
  "Cage" tem as instalações.
- Comprar mostra o preço vezes a quantidade, o total e o dinheiro. ▲ para no máximo guardado menos o que já se tem
  (44 com 55 de comida) e no dinheiro dividido pelo preço (2 com 12 bits). Cheio, a loja avisa que não se pode carregar
  mais. Cinco de comida custaram 25 (de 10 000 para 9 975).
- O relógio da fazenda fica parado na loja (542 do começo ao fim).
- À venda no começo: só os registros que entram sempre (tipo 0), num total de 15. São os quatro de cuidado, duas cordas,
  o primeiro tiro, a carne comum, o cartão de 32 G, o primeiro analisador, o primeiro radar e quatro instalações.

**Não visto:** os efeitos dos itens na caça do original (quanto tempo um tiro segura o Digimon, quanto tira de HP).
Eles pertencem à caça com a corda, que o remake não tem. Os efeitos abaixo são do remake.

## Metas

**c3a**
- Um botão **Loja** na fazenda abre a loja, com três abas: **Cuidado** (comida), **Caça** (tiros, bombas e cartões) e
  **Melhorias** (analisadores e radares). Os preços, o máximo guardado e o que destrava cada item vêm da tabela.
- Comprar escolhe a quantidade, desconta o dinheiro e guarda os itens no save.
- A caça usa o **maior cartão** que a fazenda tem: 32, 64 ou 96 G, sempre com 5 casas.
- Os **analisadores** mostram, embaixo do nome do alvo, as linhas que revelam.
- Os **radares** põem um mapa do campo no canto, com os selvagens que eles cobrem.
- O **kit**: até 5 itens de gastar escolhidos nos portões. Na caça, um botão troca o espaço e outro usa o item.
- **Tiros e bombas** acertam o alvo: tiram HP, seguram o selvagem por um instante e podem pôr sono, paralisia ou
  cegueira. Um selvagem levado a 0 cai e pode ser escaneado sem luta. O sono e a paralisia entram na luta.

**c3b**
- Fios, carnes, chamarizes, luzes, minas e armadilhas de captura, postos no chão à frente do tamer. Os selvagens
  reagem a eles: param no fio, vão até a isca, seguem o chamariz, pisam na mina, caem na armadilha.

## Fora deste item

- As **instalações** (bandeira "Cage"): ficam com a frente "Fazenda que cresce".
- As **cordas** (saíram na c1).
- Os **contadores** (de tiro, fio, armadilha, de dano, de tudo e de memória). A caça do remake mostra sempre as
  quantidades do kit e o uso do cartão.
- **Proteína, curativo e remédio:** vieram depois, com o cuidado completo (docs/desenho-remake-cuidado-completo.md).
- **Vender** itens e os itens por senha.
- **Arte dos itens.** Os ícones vieram depois (docs/desenho-remake-icones.md); no campo de caça, continuam formas simples.

## O que não pode acontecer

- Comprar além do máximo guardado, com dinheiro insuficiente, ou um item que ainda não está à venda.
- Dinheiro negativo, ou um item comprado que some ao salvar e abrir.
- Pôr no kit um item que a fazenda não tem, ou o mesmo item duas vezes.
- Usar um item fora da caça, numa luta, com o tempo da caça acabado, ou num selvagem caído ou escaneado.
- Um item que deixe o HP de um selvagem negativo ou acima do máximo.
- Uma recusa que gaste o item. (Uma bomba aceita que não acerta ninguém foi gasta: errar faz parte.)
- Uma armadilha de captura (c3b) que escaneie um selvagem que o scan recusaria (forte demais ou cartão cheio).

## Restrições

- Nada da ROM no repositório. A tabela da loja e os textos são lidos da ROM em tempo de execução, como as outras
  camadas. Os testes usam números inventados.
- O save passa para a **versão 5** (os itens e o kit). Um save da versão 4 abre com o kit inicial (abaixo).
- Toda regra no código cita a origem: o endereço, a sonda ou "invented: docs/desenho-remake-loja.md".
- O núcleo é determinístico. Usar um item não sorteia nada.

## Caminhos considerados

1. **O kit de caça em duas partes** (escolhido). A c3a traz a loja, os dados e os itens que só pedem o alvo de hoje.
   A c3b traz os itens que pedem comportamento novo no campo. A comida chega cedo, e cada parte é conferida sozinha.
2. **Itens só dentro da luta** (como as ordens do b2: jogar uma bomba no menu de pausa). Escreve menos campo, mas perde
  o preparo da caça, que é a alma do equipamento no DWC. A luta da caça já tem as ordens. Descartado.
3. **Tudo numa parte só.** O plano ficaria do tamanho da c1 inteira e a comida esperaria os fios e as iscas.
   Descartado.

Duas escolhas que mudam o jogo foram pesadas num conselho de perspectivas (ver "Escolhas minhas"):
- **Levar a 0:** os itens de dano podem derrubar o selvagem, que então é escaneado sem luta. É o que o texto 104
  descreve. A força é em pontos de HP, e os selvagens têm centenas (Rookie) ou milhares de HP. A luta continua o caminho
  barato, e o item é o caminho pago, para quando o parceiro caiu ou perderia para o selvagem. A outra opção, um piso
  de HP 1, deixaria os itens só como ajuda e esconderia a regra do original.
- **Só comida no cuidado:** vender proteína, curativo e remédio sem uso seria um botão morto.

## Escolhas do remake (o original não mostra, não foi visto ou não cabe na caça com luta)

### A loja

- **Onde:** um quarto botão na fazenda, **Loja**, ao lado de Caçar, com a tecla L e o Start do controle (livre na
  fazenda; na caça, o Start abre o menu da caça). Enquanto a loja está aberta, o relógio da fazenda fica parado (sonda).
- **Abas e grupos:** Cuidado (comida); Caça (Tiros, Bombas, Cartões; a c3b acrescenta Fios, Iscas, Minas e Captura);
  Melhorias (Analisadores, Radares). Na ordem da tabela dentro de cada grupo. As bombas estão na "Damage Trap" do
  original.
- **Cada linha:** o nome (da ROM), o preço por unidade e quanto a fazenda tem ("12/99"; nas melhorias e nos cartões,
  "Tem" ou o preço). Um item que ainda não está à venda aparece apagado, com o que o destrava ("Rank 3" ou o nome do
  título), como os portões fechados da c1.
- **A linha escolhida:** a descrição do remake (os efeitos mudaram, então o texto é nosso, em português e inglês) e a
  quantidade: "5 × 3 = 15 bits", com o dinheiro. ◀ ▶ mudam a quantidade, que fica entre 1 e o máximo que se pode comprar.
  A compra. B fecha.
- **À venda:** sempre (tipo 0); rank da fazenda ≥ valor (tipo 1); o título do valor vencido em qualquer ano (tipo 2;
  `titles_won`, como o portão por título da c1). O original guarda uma marca que nunca volta. Calculada assim, a regra dá
  o mesmo resultado, porque o rank não desce e um título vencido fica na lista.
- **Comprar** (sonda e `arm9:0x0208BD80`):
  - o máximo que se pode comprar é `min(máximo − tem, dinheiro / preço)`. Com 0, a linha diz por quê: "Você não pode
    carregar mais deste item" ou "Dinheiro insuficiente";
  - recusas, nesta ordem: não existe, não está à venda, quantidade 0 ou acima do máximo guardado, dinheiro;
  - aceita, o dinheiro cai `preço × quantidade` e a contagem sobe. A comida é o estoque que a fazenda já tem
    (`Stock::food`).
- **O jogo novo** começa com as quantidades da tabela para os itens do remake: 20 Shot α e o cartão de 32 G (c3a). A
  c3b acrescenta 10 de carne comum para os jogos novos. Um save sem a chave de um item tem 0 dele.

### O cartão

- A caça usa o maior cartão que a fazenda tem: 96, 64 ou 32 G (textos 440 a 442). Sem cartão (impossível num save
  feito pelo remake), 32 G. As 5 casas não mudam (c1).
- O HUD da caça mostra o uso, como hoje ("12/64 G").

### O kit

- **Escolher:** os portões ganham o botão **Kit**. A página lista os itens de gastar que a fazenda tem (contagem > 0),
  com a quantidade, e também os que já estão no kit com 0, para poder tirá-los. A põe ou tira do kit, até 5, na ordem
  em que entraram. Fica guardado na fazenda (save) e vale para as próximas caças.
- **O começo:** o jogo novo e um save migrado têm o kit com o Shot α. Comprar um item de gastar que não está no kit o põe
  lá, se houver espaço livre. Fora isso, o kit só muda por quem joga: um kit esvaziado continua vazio.
- **Na caça:** embaixo, à esquerda, os 5 espaços com o nome e a contagem; o escolhido fica marcado. **Y** (tecla R)
  passa ao próximo espaço com item, e **X** (tecla F) usa o escolhido. Um espaço que acabou fica apagado.
- Um item gasto até 0 continua no kit, apagado. Ele volta a valer quando a fazenda comprar mais.

### Os analisadores (melhorias: uma vez comprados, valem para sempre)

O nome e a barra de HP do alvo continuam sempre visíveis (c1); o HP Analyzer acrescenta os números. Embaixo do nome, as linhas que os analisadores da fazenda revelam, sem
repetir:

| Analisador | Linhas |
|---|---|
| Gen-Analyzer | estágio |
| Family Analyzer | família |
| Attribute Analyzer | atributo |
| HP Analyzer | HP / HP máximo |
| Nature Analyzer | natureza |
| Memory Analyzer | tamanho no cartão (G) |
| DigiAnalyzer α | estágio, família |
| DigiAnalyzer β | estágio, família, atributo |
| DigiAnalyzer Ω | todas as acima, mais ataque, defesa, sabedoria e velocidade |

A família vem dos bits da espécie (uma espécie com mais de um bit mostra as famílias separadas por vírgula). O atributo
vem da palavra `+0x10`. Uma espécie que só existe no remake, sem esses dados, mostra "—".

### Os radares (melhorias)

- Sem radar, nada muda. Com pelo menos um, um mapa do campo fica no canto de cima, à direita: o retângulo do campo, o
  tamer e os selvagens que algum radar da fazenda cobre. O alvo tem um anel. Um selvagem caído fica cinza, e um
  escaneado some.
- **Quem cada um cobre:** Gen-Radar α os estágios 1 e 2 (In-Training); β os Rookies (3); γ os Champions (4); Ω os
  Ultimates (5). Data Search os de atributo dados ou livre (texto 333); Vaccine Search os de vacina; Virus Search os de
  vírus. Cada radar de família (Dragon, Animal, Sky, Aqua, Saint, Dark, Nature, Metal) cobre os que têm o bit da família
  (Dragon, Beast, Bird, Aquatic, Holy, Dark, I.Plant, Machine).
- A cor do ponto é a do estágio (uma por estágio, só no radar). O anel do alvo continua a dizer o que A faz (c1).

### Tiros e bombas (c3a)

Os números são do remake. A força dos textos ("Power: 10", "40") vale como pontos de HP. O original não tem luta na
caça, e a corda que dava sentido a esses números saiu.

- **Alcance:** um alvo de pé, não escaneado, à vista e a até **10 m** do tamer (mais que os 4 m da luta e do scan).
  Um selvagem forte demais para o rank recusa o item, como recusa a luta e o scan: derrubá-lo não serviria para nada.
- **Um acerto** tira a força em HP (sem passar de 0) e segura o selvagem parado por **2 s**.
- **Os tiros:**

| Item | Acertos | Força de cada | Efeito |
|---|---|---|---|
| Shot α / β | 1 | 10 / 20 | — |
| Rapid Shot α / β | 3 | 10 / 20 | — |
| Sleep Shot α / β | 1 | 10 / 20 | sono |
| Stun Shot α / β | 1 | 10 / 20 | paralisia |
| Shot Burst α / β | 6 (texto 411) | 10 / 20 | — |
| Stunshot α / β | 6 | 10 / 20 | paralisia |

- **O ritmo:** depois de um uso, o próximo espera **1 s**. Os acertos de um uso são aplicados de uma vez no núcleo; a cena os
  mostra em sequência dentro desse segundo.
- **As bombas:** são jogadas no lugar do alvo e explodem **1 s** depois (a armadilha de dano que explode sozinha, do
  texto 93). A bomba é gasta ao ser jogada, mesmo que ninguém esteja perto na explosão. Com o pavio aceso, o tamer anda, mas
  A e X esperam. O menu da caça para o pavio, e o fim da caça o apaga (a bomba continua gasta). Cada selvagem de pé e não escaneado a até **3 m** da explosão leva 40 e o efeito. Normal: nenhum efeito;
  Sleep: sono; Stun: paralisia; Flash: cegueira.
- **Os estados no campo:**
  - sono: o selvagem não anda até levar outro acerto, começar uma luta ou passarem 60 s;
  - paralisia: não anda por 10 s, a duração dos estados da luta (600 quadros, `ov019:0x02137A0C`);
  - cegueira: anda sem rumo e não foge do tamer por 10 s.
  Um selvagem dormindo ou paralisado não foge. Um estado novo troca o anterior.
- **Na luta:** um selvagem dormindo ou paralisado começa a luta com o estado 3 da luta (a próxima ação dele vira uma
  animação; `docs/rom-facts.md`, "Estados"). Um cego começa com o estado 2 (a linha do medo). O estado do campo acaba
  quando a luta começa.
- **Caído:** com o HP em 0, o selvagem cai como depois de uma luta perdida. O HUD diz "Escaneie X!" e o anel fica azul.
- **O custo:** cada uso gasta 1 item e nenhum minuto além do relógio, que continua a correr. O item é gasto na hora: sair do
  jogo no meio da caça não o devolve, como a taxa do portão.
- **Recusas**, nesta ordem: a caça acabou; uma bomba com o pavio aceso; nenhum item no espaço ou acabou; sem alvo; alvo
  escaneado; forte demais; caído; longe demais (esta, da cena). A recusa aparece como as da c1 ("Longe demais", "Acabou"), e nada é gasto.

### Os itens de chão (c3b)

Postos a 1,5 m à frente do tamer. Não podem ficar em cima de um selvagem nem de outro item de chão (texto 91,
resumido). Os fios, as iscas e os chamarizes duram 60 s (o texto 91 diz que quebram depois de um tempo). As minas e as
armadilhas de captura ficam até serem pisadas ou a caça acabar.

| Item | No remake |
|---|---|
| Normal Wire α / β | um segmento de 2 m / 4 m (os comprimentos 24 / 48 dos textos) atravessado à frente do tamer. Selvagens não passam por ele |
| Magnet Wire α / β | o mesmo; um selvagem que encosta fica preso 10 s |
| Spark Wire α / β | o mesmo; tira 10 / 20 de cada selvagem que encosta, uma vez por selvagem |
| Normal / Large Meat | os selvagens a até 6 m / 12 m vão até a carne. O primeiro a chegar come por 5 s, e a carne acaba |
| Poison / Paralysis Meat | o mesmo, e quem come fica envenenado (−3 % do HP máximo a cada 3 s, por 10 s; na luta, o estado 7) ou paralisado |
| Decoy / Decoy EV | um brinquedo que anda a 1,5 m/s numa direção sorteada por 20 s / 40 s. Os selvagens a até 6 m / 12 m o seguem |
| Yellow / Blue Light | só de noite (textos 427 e 428). Entra 1 / 2 selvagens novos da lista do portão para a noite e a estação, que andam da borda até a luz |
| Normal / Huge Mine | tira 50 / 70 do primeiro selvagem que pisa a até 0,75 m |
| DigiCatch | o primeiro selvagem de pé, até o estágio Rookie, que pisa nela vai direto para o cartão, se o scan o aceitaria |
| DigiPrison | o mesmo, para qualquer estágio ("eficaz contra muitos Digimon", texto 436, resumido) |

As regras de borda (recusas, quem é atraído, o fio contornado, o limite das luzes) foram fechadas em
docs/plano-remake-itens-chao.md, "Regras fechadas aqui".

## Como fica

### Dados (`remake/rom/`, `remake/data/`)

- **Extrator** `shop_tables.*` (novo): lê os 118 registros e devolve a camada `shop.json`. Para cada registro: o
  número, o grupo, o tipo, o número no tipo, o destravamento (com o título resolvido em id, como os portões em
  `hunt_tables.cpp`), a quantidade inicial, o máximo, o preço e o nome.
- **Espécies:** o extrator da tabela de espécies passa a escrever `attribute` (de `+0x10`) e `families` (de `+0x18`) em
  cada espécie, também nas que não lutam. O `battle.attribute` do esquema, que ninguém usava, sobe para a espécie. A luta não os lê: o dano do remake não usa o atributo (b1).
- **Camada do remake** `remake/data/remake/items.json` (nova, embutida): cada item do remake com o id, o registro da
  tabela, o grupo da loja e o efeito (acertos, força, estado, raio, o que o analisador revela, o que o radar cobre). Os
  efeitos são todos inventados e citam este desenho.

### Núcleo (`remake/core/`)

- `shop.hpp/.cpp` (novo):
  - `ShopData` (a junção de `shop.json` com `items.json`);
  - `on_sale(farm, item)`, `most_to_buy(farm, data, id)`, `can_buy(farm, data, id, quantidade)` e
    `buy(farm, data, id, quantidade)`, com a recusa `BuyRefusal { None, NoSuchItem, NotOnSale, BadQuantity, Full,
    NoMoney }`;
  - `card_capacity(farm, data)`.
- `farm.hpp`: `Farm::items` (id → contagem, sem as de 0) e `Farm::kit` (até 5 ids). O estoque de comida continua em
  `Stock`.
- `save.cpp` e `farm_json.cpp`: versão 5. A migração da 4 põe o kit inicial: `items = {shot_a: 20, memory_card_32:
  1}`, kit com o `shot_a`. O jogo novo começa igual.
- `hunt.hpp/.cpp`:
  - a capacidade do cartão vem de `card_capacity` em `begin_hunt` e fica na sessão. `kCardCapacity` vira o piso;
  - `Wild::status` (nenhum, sono, paralisia, cegueira; a c3b acrescenta veneno);
  - `HuntSession::use_item(farm, data, id, alvo)` gasta 1 da fazenda. Um tiro aplica os acertos e o estado na hora; uma
    bomba fica acesa na sessão, e `explode(data, alvos)` aplica depois, a quem a cena disser que está perto. Assim gastar e
    aplicar são separados, como os itens de chão da c3b pedem. `use_refusal` é a mesma conta, sem usar.
    `clear_status(selvagem)` é para quando o tempo do estado passa na cena;
  - `fight()` passa o estado do campo para a luta e o apaga.
- `battle.hpp/.cpp`: `Combatant::status`, posto por `set_status` no começo da luta. Com 0, nada muda nas outras lutas.
- `tests/test_shop.cpp` e mais testes em `tests/test_hunt.cpp`: uma regra por teste, com números inventados.

### Ponte (`remake/gdext/`)

- `FarmCore`:
  - `shop()` devolve as abas com as linhas: id, nome, grupo, preço, tem, máximo, à venda, o destravamento e o máximo que
    se pode comprar agora;
  - `buy(id, quantidade)` devolve a recusa em minúsculas;
  - `kit()`, `set_kit(ids)` e `kit_choices()`;
  - `use_item(caça, id, alvo)`: aqui e não no `HuntCore`, que só tem uma cópia da fazenda.
- `HuntCore`:
  - `explode(alvos)` devolve os acertos, como `use_item`: `[{"wild", "hp", "down", "status"}]`;
  - `wild_info(selvagem)` devolve as linhas dos analisadores da fazenda;
  - `radar()` devolve quem os radares cobrem;
  - `clear_status(selvagem)`.

### Godot

- `ui/shop_menu.gd/.tscn` (novo): as abas, as linhas, a descrição, a quantidade e a compra. O botão Loja e a ação
  `open_shop` na fazenda. O relógio fica parado com a loja aberta.
- `ui/gate_menu.gd`: o botão Kit e a página do kit.
- `scripts/hunt_scene.gd`: o kit no HUD, `hunt_use` e `hunt_kit`, o tiro e a bomba (um rastro e um clarão simples), o
  selvagem parado, dormindo, paralisado ou cego, as linhas dos analisadores e o mapa do radar.
- `i18n/ui.csv`: os textos novos e as descrições dos itens, em inglês e português.

### Save

Versão 5: `items` e `kit`. Os testes de save da c1 e do b3 passam a esperar a versão 5.

## Como se confere

- **Núcleo:**
  - à venda: sempre, por rank (abaixo, igual e acima do valor) e por título (vencido em outro ano vale);
  - `most_to_buy` com o máximo guardado e com o dinheiro;
  - as recusas de compra e a ordem delas, e a compra que desconta e soma (comida no estoque, o resto em `items`);
  - a migração da versão 4 e a ida e volta do save com itens e kit;
  - o cartão: o maior entre os que a fazenda tem, e o piso de 32;
  - `use_item`: os acertos e a força, o piso 0 e o selvagem caído, cada estado, a bomba em vários alvos, as recusas e a
    ordem delas, nada gasto numa recusa;
  - o estado entra na luta (3 ou 2) e sai do campo.
- **Ponte e Godot:**
  - a loja: as abas, uma linha apagada com o destravamento, a quantidade presa no máximo, comprar e o dinheiro na tela,
    o relógio parado;
  - o kit: escolher até 5, sem repetir, guardado entre caças;
  - a caça: trocar de espaço, usar com e sem alvo, o HP do alvo cair, o selvagem caído escaneado sem luta, as linhas
    dos analisadores e o radar com e sem radares.
- **Aceite** (`remake_shop_acceptance`): só pelo controle. Do título, abre a loja, compra comida e um item, põe no kit,
  entra na caça, derruba um selvagem com itens, escaneia, encerra, e confere no save o dinheiro, os itens e o Digimon
  novo.
- **Imagens:** a loja (cada aba), a página do kit, a caça com o kit, os analisadores e o radar.
- **Contra o original:** `remake/tools/shop_probe.py` repete a sonda no port (compra, o máximo pelo que se tem e pelo
  dinheiro, o relógio parado, o que está à venda no começo). Também confere que o núcleo, com a camada lida da mesma
  ROM, dá os mesmos números.

## Escolhas minhas, para conferir

1. Duas partes (c3a e c3b), com um plano para cada uma.
2. Itens de dano levam o HP a 0 e o selvagem é escaneado sem luta; força em pontos de HP.
3. Só comida na aba Cuidado; proteína, curativo e remédio esperam a frente do cuidado.
4. Sem os contadores; o HUD mostra sempre o kit e o cartão.
5. O kit de 5 espaços escolhido nos portões, guardado no save.
6. As bombas jogadas no alvo, com 1 s de pavio, em vez de postas no chão.
7. O sono e a paralisia entram na luta como o estado 3, e a cegueira como o estado 2.
8. Os itens ainda trancados aparecem apagados, com o que os destrava.
9. Loja na tecla L e no Start do controle.
10. Atributo e família lidos da tabela de espécies por comparação com espécies conhecidas.

## Leitura de quem constrói

Um leitor sem contexto leu o desenho em 2026-12-25 e fez sete perguntas. As respostas são minhas e já estão no texto:

1. Item num selvagem forte demais: recusado.
2. A bomba é gasta ao ser jogada; gastar e explodir são duas chamadas.
3. Há 1 s entre dois usos.
4. O item é gasto na hora, na fazenda, e sair do jogo não o devolve.
5. O kit começa com o Shot α, mostra os itens com 0 para poder tirá-los e só se enche sozinho numa compra.
6. A barra de HP fica; o analisador acrescenta os números.
7. As cores por estágio são só do radar.

## O que fica para quem constrói

- A forma exata das funções novas, no estilo de `hunt.*`, `titles.*` e `farm_core.*`.
- O desenho da loja e da página do kit, no estilo dos menus de lutas e dos portões.
- Os efeitos visuais do tiro, da bomba e dos estados (formas simples, sem arte da ROM).
- Os ids dos itens em `items.json` (minúsculas, como `shot_a`, `memory_card_64`, `digianalyzer_o`).
