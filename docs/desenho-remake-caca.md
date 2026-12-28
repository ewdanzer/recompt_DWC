# Desenho — A caça: lutar e escanear (frente c1)

Primeira parte da frente (c) do item 4 da fila pós-fatia (`docs/plano-remake-hd2d.md`, "Depois da fatia: a ordem da
fila"): a caça com mira e tensão da corda e a luta de treino entre os seus. Vem depois do b3
(`docs/desenho-remake-campeonato.md`, notas em `docs/notes/campeonato.md`). Escolhida em 2026-12-25 com a autonomia que
você me deu.

A frente (c) fica em três partes:

| Parte | O quê | Por que nessa ordem |
|---|---|---|
| **c1 — A caça** (este desenho) | portões com o parceiro, campo, Digimon selvagens, mira, a luta e o scan (a corda saiu na revisão abaixo), cartão de memória, a volta com os novos Digimon, e a fazenda com vários Digimon | sem ela o jogador nunca tem mais de um Digimon |
| c2 — A luta de treino entre os seus | o tipo 5 do original: dois times do próprio jogador | pede dois Digimon, que só a c1 traz |
| c3 — Loja e itens da caça | a loja (`ov017`), tiros, fios, armadilhas, bombas, radares, analisadores e cartões maiores, no menu radial (sem as cordas, que saíram) | a caça já funciona sem itens; os itens a enriquecem |

## Revisão de 2026-12-25: lutar e escanear

Você não gostou da corda com tensão e puxão ("não curto muito essas mecânicas estilo pesca"). Das três capturas que
propus no lugar dela, escolheu **lutar e laçar**, e pediu **scan** no lugar do laço ("para combinar com Digimon").
Esta seção vale sobre o resto do desenho onde os dois discordam. A corda do original (`ov000:0x0211C994`) continua
descrita mais abaixo, como fato sobre o jogo, mas não entra no remake. Saem com ela o arremesso com o anel, o medidor
de tensão, a resistência e as cordas por estágio nos dados.

As regras abaixo são inventadas (o original não tem luta na caça):

- **O parceiro:** na tela dos portões você escolhe qual dos seus Digimon vai junto. Só um Digimon que luta pode ir:
  nem ovo, nem Bebê, cuja espécie não tem dados de luta, e nem quem as lutas da fazenda recusariam (ferido, doente,
  quase morto ou na enfermaria; regra acrescentada na revisão final). A escolha começa no primeiro que pode. Se nenhum
  pode, Entrar fica desligado com "Nenhum dos seus Digimon pode lutar agora", e nada é cobrado. No campo, o parceiro anda atrás do
  tamer.
- **A mira** fica como estava: o alvo é o mais perto à frente, e L/R ou um clique trocam de alvo (o clique vale para
  qualquer um à vista, mesmo ao lado; o escolhido fica enquanto estiver à vista). Lutar e escanear pedem o alvo a até
  4 m.
- **Lutar:** A num selvagem de pé abre a luta, 1 contra 1, na cena de luta que já existe (velocidades, ordens, Pular).
  O parceiro começa com o HP cheio, como toda luta (a sonda do b3), e com o TP que tinha na caça. O selvagem começa com o
  HP que tem. O campo e o tipo são os das lutas livres. A semente vem do gerador da sessão. Selvagem acima do estágio do
  rank: "Forte demais para o seu rank", e não há luta nem scan.
- **O fim da luta:**
  - **vencida:** o selvagem cai e fica caído no campo até ser escaneado ou a caça acabar;
  - **perdida:** o parceiro cai e não luta mais nessa caça ("Seu parceiro precisa descansar"); o selvagem foge por
    3 s com o HP que ficou;
  - **tempo esgotado:** o selvagem foge por 3 s com o HP que ficou e pode ser enfrentado de novo.
  - **os minutos da luta acabam com a caça:** o resultado diz "O tempo acabou", e não manda escanear.

  Cada luta leva 10 minutos do relógio da caça. A ficha do parceiro na fazenda não muda: sem contadores de luta e sem o
  HP da luta.
- **Escanear:** A num selvagem caído o escaneia para o cartão, com um efeito de dados de 1 s. O cartão tem as mesmas
  5 casas e 32 G, e cheio diz "O cartão está cheio". Um Bebê selvagem é escaneado sem luta, porque Bebê não luta.
- **A alma a guardar** passa a ser esta: cada portão tem o seu povo; capturar pede vencer uma luta com um dos seus;
  perder custa o parceiro pelo resto da caça; o tempo é curto; e quem volta ocupa espaço na fazenda.
- **O que não pode acontecer:** no lugar da "captura que seja só apertar um botão na hora certa", entra "uma captura sem
  luta, a não ser a de um Bebê". Os outros itens da lista continuam.
- **O determinismo** continua: o mesmo save e as mesmas entradas dão as mesmas lutas.

## Por que

A alma do DWC é cuidar de **vários** Digimon. Hoje o remake começa com um Botamon e não tem como conseguir outro: não há
caça. O original diz "Caçar para recrutar Digimon selvagens em portões pelo mundo" (seção 5 do plano do remake), e a
caça é onde o jogador conhece as espécies que não nascem do ovo.

**A alma a guardar:** cada portão tem o seu povo, que muda com a estação e com a noite; laçar é uma disputa de força em
que a corda pode arrebentar; o tempo da caça é curto e acaba às 22:00; e quem volta para a fazenda ocupa espaço nela.

## O que o original faz (lido no código e sondado no port)

Os endereços são do original. Os números entram no remake pela camada `base`, extraída da ROM de quem joga, nunca no
repositório.

**Portões** (`arm9:0x020C9B68`, 17 registros de `0x24` bytes; o 17º é o tutorial):

| Campo | Conteúdo |
|---|---|
| `+0x00`, `+0x04`, `+0x08` | textos de `ui/txt/txt_list_txt.dat`: nome (574 a 590), identificador ("ID:031SD6JH", 591+) e descrição (608+) |
| `+0x0C` (u16) | taxa de entrada em bits (Dina Plains 0, Linka Ruins 4 000). `ov012:0x02117290` a desconta dos fundos (`+0x4D4` do tamer) e recusa se faltar; não cobra quando `*(estado) + 4000 ≠ 0` (tutorial) |
| `+0x0E` (u16) | ícone do portão no globo |
| `+0x10`, `+0x14` | como abre: 0 sempre (Dina Plains); 1 com o rank ≥ valor; 2 ao vencer o título de índice = valor (Boot Jungle 46, Mecha Plant 45, Snow Land 7); 3 por senha (nenhum portão) |
| `+0x18`, `+0x1C` | mapas de dia e de noite |
| `−0x04` | nome do terreno, na palavra antes do registro (`ov012:0x02114444` lê `0x020C9B64 + 0x24·portão`): ("Grass", "Savanna", "Forest", "Jungle", "Damp", "Seaside", "Canyon", "Mine", "Factory", "Sewer", "Ice", "Crag", "Volcano", "Desert", "Oasis", "Ruins") |

- Os portões abertos ficam em `+0x2B8 + 4·portão` do tamer. `ov008:0x02114A58` os marca quando o rank sobe (tipo 1) e
  quando um título é vencido (tipo 2). Ranks: Dina Plains 0; Modular Forest e Slippery Swamp 1; Sewer Road e Sizzling
  Desert 2; Drive Savanna e S. Bridge Valley 3; Wave Coast e Chrome Mines 4; Jagged Rocks 5; Magma Mountain e Clear
  Oasis 6; Linka Ruins 8.
- **Noite:** `ov012:0x02114C10` gira o sol do globo com a hora: `(hora − 7)` módulo 15, uma volta por dia jogado (7:00
  às 22:00). O portão que fica do lado escuro usa o mapa de noite. Sondado: Dina Plains está de dia às 9:00 e às 20:00,
  e de noite às 15:00.

**Quem vive em cada portão** (`arm9:0x020CCB04`): um ponteiro por (mapa, estação), com mapa = 2·portão + noite e as
estações de 0 (primavera) a 3 (inverno). Cada lista é de u16: `[quantos, n, entradas…]`, e cada entrada é
`espécie | peso << 12` (peso de 1 a 7). Exemplos:

- Dina Plains, primavera, dia: 12 Digimon de Nyokimon ×4, Punimon ×3, Tunomon ×3, Nyaromon ×1, Pyokomon ×2,
  Elecmon ×2, Gaomon ×2, Kunemon ×3. No inverno, 6 Digimon de outra lista.
- As listas batem com as descrições dos portões: dinossauros em Drive Savanna, aquáticos em Wave Coast, máquinas em
  Mecha Plant, sagrados em Linka Ruins. Modular Forest ganha o Pagumon à noite ("At night, rare Digimon appear").

**O sorteio** (`ov000:0x021216A4`, canais do sorteio `0xB2` e `0xB4`):
1. A lista se expande: cada espécie aparece tantas vezes quanto o peso.
2. Para cada vaga, sorteia-se uma posição da lista expandida. Uma posição já usada é sorteada de novo, até 100
   tentativas no total; depois disso, repetir é permitido. O peso é, então, a chance **e** o máximo de cópias.
3. O Petimon (espécie 19) só entra quando um sorteio módulo 10 dá 7.
4. Depois de cada Digimon criado, um sorteio módulo 3 igual a 0 cria outro da mesma espécie e aumenta o total em 1 (um
   bando). Visto em Dina Plains na primavera: 16 Digimon para uma lista de 12.
5. Os Digimon que o jogador soltou naquele portão (`+0x28` do estado) entram também. O remake ainda não solta Digimon.

**A ficha do selvagem** (`arm9:0x020618E8`, a mesma que cria qualquer ficha): para cada atributo, a base do nível da
espécie mais um sorteio abaixo de `(base do nível seguinte − base) / 2`; o HP em passos de 10. A natureza é sorteada
(canal `0xB5`), com um desvio pelo atributo da espécie. Os 16 de Dina Plains tinham HP de 200 a 670, e quatro Tunomon
tinham 360, 370, 390 e 390. A ficha do selvagem é igual à da fazenda (`0x1D0` bytes, a partir de `ov000:0x02137B00`).

**O tempo:** a caça dura `min(480, 1320 − agora)` minutos do jogo, ou seja, 8 horas ou até as 22:00. Sondado: começando
às 9:00, o relógio da caça mostrou 07:44, 07:20 e 06:56 a cada 600 quadros (25 quadros por minuto); começando às
15:00, acabaria às 22:00; às 20:00, sobrava 1:33 às 20:20. Quando o tempo acaba, o tamer volta sozinho ("you are
automatically recalled when time is up").

**A corda** (`ov000:0x0211C994`, a cada quadro, pela distância entre a caneta e o Digimon laçado):

| Distância | Resistência da corda (`+0x30`, até o máximo `+0x34`) | HP do Digimon |
|---|---|---|
| < 40 px | +10 | — |
| 40 a 80 px | −1 (−2 se o byte `+0x71` da ficha for 2) | cai pela taxa `+0x3C` |
| 80 a 160 px | −1 (−3 com o mesmo byte) | cai pela taxa dobrada |
| > 160 px | vai a 0 | — |

Com a resistência abaixo de 1, a corda arrebenta. Com o HP em 0, o ícone da mão e um toque capturam o Digimon para o
**cartão de memória** da caça. A parte de cima da tela tem 5 casas, e os cartões do original guardam 32, 64 ou 96 G
(itens "Memory Card"). Uma captura sem espaço diz "There is not enough space on the Hunt memory card". As cordas
são por estágio ("Rope used for In-Training Digimon. Durability: 10"), e a corda arrebentada pode ser usada de novo
(texto de ajuda).

**Na fazenda**, cada espécie ocupa o byte `+0x1D` da capacidade, que vem do rank (64 G no rank 0; o remake já a tem).

## Metas

1. **Portões:** a lista dos 16 portões, com nome, descrição, taxa, terreno, se está aberto (e, se não, o que o abre) e
   se agora é dia ou noite lá. Entrar desconta a taxa.
2. **O campo:** uma cena HD-2D por portão, montada com arte original, com o tamer, os Digimon selvagens andando e a
   luz do dia ou da noite.
3. **Os selvagens** vêm das listas do original, pela estação e pela noite, com o sorteio e a ficha do original.
4. **A corda:** travar no alvo, segurar e soltar no tempo certo para laçar; puxar com o analógico contra o Digimon,
   com as faixas de tensão do original; capturar com o HP em 0.
5. **O cartão de memória** com 5 casas e um limite em G.
6. **O tempo** da caça, com a saída a qualquer hora e a volta automática.
7. **A volta:** os capturados entram na fazenda dentro da capacidade; quem não cabe é solto pelo jogador numa tela de
   fim da caça. O guia de evolução registra as espécies capturadas.
8. **A fazenda com vários Digimon:** todos andam no cercado, a ficha troca de Digimon (botões de ombro, clique), e
   alimentar, limpar, treinar e descansar valem para o escolhido.

## Fora deste item

- A luta de treino entre os seus (c2) e a loja com os itens da caça (c3).
- Soltar Digimon num portão para viverem lá, e o ecossistema que muda com isso.
- O clima do campo (o texto de ajuda fala dele; as listas não dependem dele): entrou depois, só na imagem (docs/desenho-remake-clima.md).
- O tutorial da caça: o remake ensina com dicas na tela, não com a cena do Koromon.
- Os Digimon que atacam o tamer, caso o original tenha: não foram vistos.

## O que não pode acontecer

- Uma captura que seja só apertar um botão na hora certa, sem a disputa de força e sem a corda poder arrebentar.
- Perder dinheiro, Digimon ou o dia sem aviso (uma taxa cobrada sem entrar, um capturado que some na volta).
- Uma caça que não se pode encerrar, ou que passa das 22:00.
- A fazenda passando da capacidade por causa da caça.
- Um sorteio que mude entre duas partidas com o mesmo save e as mesmas entradas.
- Qualquer número ou texto do jogo no repositório, ou uma mecânica de toque.

## Restrições

- As regras do original entram pela camada `base` (extrator `remake/rom/`, formato 6); as regras inventadas citam este
  desenho.
- O núcleo não lê relógio nem sorteio do sistema: a caça recebe a semente do gerador da fazenda e as entradas da cena.
- Arte só original: o campo é montado com geometria simples e os materiais que o remake já tem.
- Godot 4.8, godot-cpp e o GDScript no estilo das cenas da batalha; os testes Godot nunca tocam `user://save`.

## Caminhos considerados

1. **Uma sessão de caça no núcleo; o movimento na cena** (escolhido). O núcleo guarda a sessão: o portão, os
   selvagens com as fichas, o tempo, o cartão e o estado da corda. A corda avança um passo por quadro com a tensão que a
   cena mede, como o original faz a cada quadro. A cena cuida de onde cada um está, da mira e do arremesso, e conta ao
   núcleo o que aconteceu (laçou, errou, capturou). As regras ficam testáveis no C++, e a cena continua livre para ser
   bonita.
2. **Tudo na cena; o núcleo só cria as fichas e recebe os capturados.** Descartado: a corda e o tempo iriam para o
   GDScript, sem testes de regra, e a semente se perderia.
3. **O campo inteiro no núcleo, com posições e a IA dos selvagens.** Descartado: amarraria a cena 3D a uma simulação
   2D do núcleo sem ganho de regra; o andar dos selvagens no original não foi lido.

## Escolhas do remake (o original não mostra, não foi lido ou muda com o fim do toque)

- **A noite** segue a ideia do globo: o mundo dá uma volta por dia jogado, e cada portão tem uma longitude (dado do
  remake, no repositório). Ele está de noite durante metade do dia jogado, numa janela de 7,5 horas. A longitude de
  Dina Plains põe a noite entre 11:30 e 19:00, como na sonda. As outras se espalham pelo globo. As posições do modelo do
  globo do original não foram lidas.
- **Mira:** o alvo travado é o selvagem mais perto à frente do tamer; os botões de ombro (ou Q e E, ou um clique)
  trocam de alvo. A corda alcança 8 m.
- **Arremesso:** segurar o gatilho faz um anel encolher em volta do alvo; soltar com o anel na faixa boa laça. Fora da
  faixa, erra, e o selvagem se assusta e corre por 2 s. A faixa estreita com a distância e com a velocidade do alvo.
- **Puxão** (as faixas são as do original; a escala é do remake): o selvagem puxa numa direção que muda de tempos em
  tempos, com arrancos avisados pela vibração. A tensão vem do analógico contra o puxão: o quanto ele aponta para o
  lado oposto e o quanto está inclinado, somados ao arranco do Digimon. Folga (tensão < 0,25) recupera a resistência
  em 10 por passo; puxar (0,25 a 0,5) gasta 1 e tira HP; puxar forte (0,5 a 1) gasta 1 e tira o dobro; acima de 1, a
  corda arrebenta. O byte `+0x71` não entra: não se sabe o que ele marca.
- **A resistência e a taxa de HP:** a corda é a do estágio do alvo, e o remake ainda não tem as cordas do original
  (vêm na c3). A resistência máxima por estágio e a taxa de HP ficam em dados do remake, calibradas para que um
  selvagem do estágio da corda caia em 8 a 15 s de puxão bom, com uma ou duas folgas.
- **Quem pode ser laçado:** um selvagem de estágio até o máximo que o rank permite (a regra de estágio que a fazenda
  já tem). Acima disso, a mira mostra "forte demais para o seu rank". No original, a loja limita as cordas pelo rank.
- **Corda arrebentada:** o selvagem fica com o HP que tinha e foge por 3 s; a corda volta a ser lançada depois de 1 s.
- **O cartão:** 5 casas e 32 G, o menor cartão do original. Os maiores vêm na c3.
- **A saída:** o menu da caça (B ou Start) tem "Encerrar a caça?", com o texto do remake.
- **A volta:** os minutos da caça passam no relógio sem a fazenda rodar, e a fazenda recebe uma volta à base
  (`come_home`) com eles, como depois de uma luta. O plano confere isso numa sonda: se o original fizer diferente, o
  plano registra e segue o original.
- **Quem chega:** com HP e TP cheios e a saciedade da ficha nova. O plano confere a ficha que chega à fazenda numa
  sonda: se o original mudar algo, o remake segue.
- **Fim da caça:** uma tela lista os capturados com o tamanho de cada um e a capacidade da fazenda. Se não couberem
  todos, o jogador escolhe quem soltar até caber. Soltar devolve o Digimon ao campo (perdido para o jogador).
- **O campo:** 48 × 32 m, montado a partir de uma semente fixa do portão (o mesmo portão tem sempre o mesmo campo). O
  terreno escolhe o chão, as peças (árvores, pedras, água, paredes de mina, canos) e a cor da luz. São oito temas
  para os 16 terrenos.
- **O andar dos selvagens:** vagar dentro do campo, com a velocidade pelo estágio. Os de natureza "Coward" e "Hasty"
  fogem quando o tamer chega a 4 m; os outros só se afastam quando laçados.
- **O tamer:** uma figura simples, de geometria, até haver arte. O analógico (ou WASD) anda, a câmera acompanha.
- **A fazenda com vários Digimon:** cada um anda no cercado com o seu caminho semeado. A ficha abre o escolhido, e
  L/R passam ao próximo. O clique escolhe quem está sob o cursor.
- **O save não muda de versão:** os capturados entram na lista de Digimon da fazenda, e a caça em curso não vai para o
  save (fechar no meio a perde, e a taxa paga fica paga).
- **A ficha selvagem no remake:** cada atributo (HP, TP, ataque, defesa, sabedoria, velocidade e os 5 AP) é a linha
  do nível da espécie na tabela de atributos que a camada `base` já traz (`rules.stat_table`, 25 linhas, com os níveis
  da espécie de `species.json`) mais um sorteio abaixo de `(linha seguinte − linha) / 2`, o HP em passos de 10, como
  `arm9:0x020618E8`. A natureza é sorteada entre as 8, sem o desvio pelo atributo (que o remake não carrega, como em
  `add_opponents`).
- **O resto da ficha de quem chega** (até a sonda dizer outra coisa), como o nascimento faz: espécie, estágio, os
  atributos e a natureza do selvagem, os parâmetros de cuidado da espécie, saciedade cheia, `next_hunger` =
  `kHungerAfterMeal`, relógio do estágio, fama, estresse, erros de cuidado, lutas, vitórias, afinidades, geração e SP
  em 0, sem prorrogação. O prazo da evolução conta, então, do começo do estágio.
- **Quem luta, treina e evolui com vários Digimon:** nada muda nas lutas. O menu de lutas do b1 já escolhe o time entre
  os Digimon da fazenda (até 3), e a volta à base de uma luta já roda a fazenda inteira. O estoque de comida é um só;
  cada Digimon tem as suas sujeiras; treinar é um comando por Digimon, como hoje.
- **Passos da corda e relógio da caça, no núcleo:** a corda avança em passos fixos de 1/60 s de jogo; a cena acumula o
  tempo real e chama um passo por vez, com a tensão como inteiro de 0 a 1 000 (milésimos). O relógio da caça avança em
  minutos inteiros que a cena passa, convertidos do tempo real pela mesma velocidade do relógio da fazenda. Com as
  mesmas chamadas, o resultado é o mesmo.
- **Pouco tempo:** a fazenda só existe das 7:00 às 22:00 (às 22:00 a noite passa sozinha), então `1320 − agora` nunca é
  negativo. Com menos de 30 minutos até as 22:00, entrar é recusado antes de cobrar ("não dá tempo de caçar hoje").
  O original deixaria; o remake evita uma caça de um minuto.
- **A fazenda durante a caça:** como numa luta, nada da fazenda roda enquanto se caça. Na volta, os minutos passam no
  relógio e a fazenda recebe as unidades e, se as 22:00 chegaram, a noite, como em `back_at_base`. O núcleo ganha uma
  entrada por minutos ao lado de `come_home`, que é por quadros de luta. A sonda confere isso no original.
- **Espécies sem arte ou sem evolução:** as listas guardam todas as espécies que a ROM nomeia (a camada `base` tem as
  228). Um selvagem sem arte aparece em silhueta, como já acontece. Um capturado sem caminho de evolução segue as
  regras que já existem para o prazo (prorroga com fama 50, senão volta a ovo).

## Como fica

### Extrator (`remake/rom/`, formato 6)

`hunt.json` na camada `base`:
- os 16 portões: nome e descrição (os textos do jogo), taxa, ícone, terreno e como abre (tipo e valor; o título pelo ID
  do remake);
- as listas: para cada portão, noite e estação, o total e as entradas (ID da espécie e peso).

### Núcleo (`remake/core/`)

- `hunt.hpp/.cpp`:
  - portões: aberto ou não, o que falta, dia ou noite agora;
  - começar a caça (taxa, sorteio e fichas, tempo);
  - a sessão (selvagens, tempo, cartão, corda), com o passo da corda e as respostas a laçou, errou, capturou e soltou;
  - encerrar (a volta à base com os minutos e quem entra na fazenda).
- Os dados inventados (longitudes, resistências, taxas) num arquivo do remake (`remake/data/remake/`), lido como os
  outros.

### Ponte (`remake/gdext/`)

`HuntCore` (como `BattleCore`), criado por `FarmCore.begin_hunt`, com o passo da corda e o estado para a cena;
`FarmCore` ganha `gates()` e `finish_hunt`.

### Godot

- Tela dos portões (pelo menu da fazenda, ao lado das lutas).
- Cena da caça: campo, tamer, selvagens, mira, anel, corda, medidor de tensão, resistência, HP do alvo, tempo e cartão;
  o menu da caça.
- Tela do fim da caça.
- A fazenda com vários Digimon e a ficha que troca.

## Como se confere

- **Extração:** com a ROM presente, os 16 portões (taxas, como abrem), a lista de Dina Plains na primavera de dia e a
  quantidade de cada estação.
- **Núcleo:** um teste por regra, com números inventados:
  - portões abertos por rank e por título; a taxa e a recusa sem dinheiro;
  - a noite pela hora e pela longitude;
  - o sorteio (pesos como máximo de cópias, as 100 tentativas, o Petimon, o bando) e o determinismo;
  - a ficha selvagem dentro da faixa;
  - o tempo `min(480, 1320 − agora)`;
  - as faixas da corda, o arrebentar e a captura;
  - o cartão (5 casas e G);
  - a volta (minutos e `come_home`, capacidade e soltar).
- **Contra o original:** sondas no port:
  - o sorteio com o mesmo estado do gerador. O remake tem gerador próprio, então se confere a forma: quantos e de que
    lista;
  - o tempo e a taxa;
  - a ficha que chega à fazenda;
  - o que a volta faz com os contadores.
- **Godot:** a tela dos portões, a cena da caça com entradas simuladas (travar, arremessar, puxar até o HP 0, capturar,
  sair), o fim da caça com soltar, e a fazenda com dois Digimon e a ficha trocando. Um aceite `remake_hunt_acceptance`
  parte do save novo, caça em Dina Plains pelo controle, volta e confere a fazenda e o save. Há imagens novas da caça
  e da fazenda com vários Digimon.

## Escolhas minhas, para conferir

1. A frente (c) em três partes: a caça com a corda, a luta de treino, e a loja com os itens.
2. A noite por longitudes inventadas, no espírito do globo.
3. A tensão pelo analógico contra o puxão, com as faixas do original e a escala do remake.
4. Só laça quem o rank permite; a corda é a do estágio do alvo até a c3.
5. O cartão de 5 casas e 32 G.
6. Quem não cabe na fazenda é solto na tela do fim da caça.
7. O save fica na versão 4.

## Leitura de quem constrói

Um revisor leu o desenho como quem vai construir e fez sete perguntas. Todas viraram texto acima, em "Escolhas do
remake": quem luta com vários Digimon, o resto da ficha de quem chega, a conta da ficha selvagem, os passos da corda e
o relógio, o pouco tempo antes das 22:00, a fazenda durante a caça e as espécies sem arte.

## O que fica para quem constrói

- A forma exata da sessão no núcleo e na ponte.
- O desenho das telas e do campo, no estilo do b1 e do b2.
- Os números calibrados da corda (dentro da meta de 8 a 15 s) e as longitudes.
- Como as sondas chegam ao campo, a partir de `remake/tools/` e `tools/player.py`.

## O domador

O original não mostra o domador: na ROM só há a mão e a caneta do tutorial. No remake ele era uma cápsula vermelha; agora é um desenho
próprio (`remake/tools/make_tamer.py`, que grava `remake/game/art/tamer/tamer.png`): visto de frente, de lado e de costas, parado e em
dois passos, na mesma escala dos Digimon. Vira para onde anda, dá um passo a cada 0,9 m e fica parado ao escanear (`tamer_sprite.gd`).

## O chão e as peças

O campo era de cor lisa. Agora cada tema tem um ladrilho em pixel art na sua cor: grama (a da fazenda), areia, pedra e neve, desenhados por
`remake/tools/make_tiles.py` em tons de cinza e coloridos por `FieldBuilder`. As copas têm folhas, e as rochas e pilares, pedra. A arena da
luta da caça continua o mesmo chão, um tom mais escura. O cristal e o lago seguem lisos.

## O que fica na frente

A câmera olha de cima e de frente, e uma copa, um pilar ou um arbusto pode cobrir quem está atrás dele. A peça que corta a linha entre a câmera e o
domador, o parceiro ou um selvagem a menos de 12 m fica com 25% dos pontos em 0,2 s, e volta a ser inteira quando sai da frente (`FieldVeil`). Vale também
para um selvagem escondido: a mira e o radar já o mostravam, e agora se vê em quem se mira. A luta dentro da caça não usa isso.
