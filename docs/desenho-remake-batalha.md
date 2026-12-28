# Desenho — A luta e os títulos no remake (frente b1)

Frente (b) do item 4 da fila pós-fatia (`docs/plano-remake-hd2d.md`, "Depois da fatia: a ordem da fila"): a batalha
automática, com o `ov019` como gabarito. Escolhida em 2026-12-23, com a autonomia que você me deu. O caminho foi
debatido num conselho de três vozes (skill consciousness-council). Os fatos do original estão em `docs/rom-facts.md`;
os desta pesquisa entram lá na primeira tarefa do plano.

A frente (b) é grande demais para um desenho só. Ela vira três itens, nesta ordem:

| Item | O que entra | Por que nesta posição |
|---|---|---|
| **b1 — A luta e os títulos** (este desenho) | a luta com os números do original, a cena, 2× e 4×, pular, as recompensas na ficha, os títulos do calendário, a luta livre e o rank | destrava a evolução: com o rank 0, todo Rookie volta a ovo no prazo |
| b2 — Ordens | o medidor, as quatro ordens e rever a luta | é desenho novo, sem gabarito; fica sobre uma luta já conferida |
| b3 — O resto das lutas | treino entre os seus, eliminatórias, campeonato e o final | dependem dos títulos e do rank do b1 |

## Por que

A frente (a) deixou quatro números parados: batalhas, vitórias, fama e rank. Os requisitos de evolução que dependem
deles são cobrados, mas nada os faz subir. O pior é o rank: ele limita o estágio, e com o rank 0 o teto é o Rookie.
Hoje um Rookie sempre volta a ovo no prazo e o jogo não passa daí.

No original, a luta é a outra metade do jogo: o jogador cria na fazenda e mostra nos títulos. O plano pede "Ordens na
luta automática (…) Luta em 2× e 4×, pular e rever" (P1). O b1 entrega a luta e o que ela rende; o b2 entrega as ordens.

## Metas

1. **A luta**, 1 a 3 Digimon de cada lado, automática, com os números do original: dano, golpes especiais, golpes de
   suporte, estratégias, campo e relógio.
2. **A cena HD-2D**: arena, sprites com as animações de luta do original, barras de HP e TP, dano, registro e relógio;
   velocidade 1×, 2× e 4×; pular até o fim.
3. **As recompensas na ficha**: batalhas, vitórias, fama, estresse e o HP e o TP com que a luta acabou.
4. **Títulos**: os do calendário do original, com dias, formatos, condições de entrada, inscrição, prêmio e medalha.
5. **Luta livre**: os times do original, que mudam a cada dia, com prêmio.
6. **Rank**: sobe com os títulos vencidos, como no original, e já limita o estágio e a capacidade (frente a).
7. **HP e TP entre lutas**: a volta natural do original para os dois e a enfermaria, para um Digimon caído voltar a
   lutar em dias, não em semanas.
8. **Save v3**, com migração da v2.
9. **Testes contra o original**: cada golpe e as recompensas exatos; cada luta por estatística.

## Fora deste item

- **b2:** ordens, o medidor, rever; a obediência pela natureza.
- **b3:** treino entre os seus (os dois times são do jogador), eliminatórias, campeonato, a recuperação de 30 % entre
  rodadas, o final e o desafio do "President".
- **Senhas e luta pela rede** (P3 e fora do plano).
- **O que o título destrava fora da luta:** itens novos na loja e portões de caça. O remake ainda não tem loja nem
  caça; o save guarda o título vencido, e quem fizer a loja e a caça lê dali.
- **Bônus de times especiais:** o original dá algo a mais quando vence com certos trios de espécies
  (`ov019:0x02115C90`, final). Fica anotado. (Lido depois: são times **adversários** por senha, e o que dão é um Digimon por carta;
  feito em docs/desenho-remake-cartas.md, "Presente por vencer um time famoso".)
- **O sorteio depois da vitória** que escreve `+0xD4` do estado (talvez um Digimon que se junta ao time). Não foi
  entendido.
- **Som e música:** o remake ainda não toca som.
- **Efeitos visuais dos golpes do original** (`e000_effect`, os modelos 3D como `atkup.nsbmd`): no b1, partículas
  próprias por elemento.

## O que não pode acontecer

- **Nenhuma tabela da ROM no repositório.** Golpes, títulos, times, a tabela de níveis e a de campos vão para a camada
  `base`, no cache de quem joga. No git ficam endereços, nomes e poucos exemplos, como em `rom-facts.md`.
- **Uma regra inventada apresentada como do original.** Cada regra diz de onde vem. O movimento e a escolha de alvo são
  do remake, e o documento e o código dizem isso.
- **O núcleo ler o relógio ou um gerador do sistema.** A luta usa o gerador da fazenda, com estado no save. A guarda
  `remake_core_determinism` continua valendo.
- **A mesma luta dar resultados diferentes.** Com o mesmo save e a mesma semente, assistir em 1×, em 4× ou pular dá o
  mesmo vencedor, o mesmo dano e as mesmas recompensas.
- **Perder ou corromper um save v2** na migração. Vale a mesma cadeia do item 2, com a cópia `farm.v2.json` antes.
- **O cuidado e a evolução mudarem de resultado.** Os testes contra o original da frente (a) continuam passando.
- **A fazenda travar sem saída:** sem título no dia, a luta livre está lá; sem Digimon apto, a tela diz por quê.

## Restrições

- C++20 no núcleo, sem dependência nova; Godot 4.8 e godot-cpp 10.
- Os esquemas continuam cobrados pelo validador próprio. Uma palavra nova de JSON Schema só entra com teste.
- O extrator lê a ROM de quem joga; o site nunca leva dados do jogo.
- Documentos em português; código, identificadores e mensagens de commit em inglês.

## Caminhos considerados

| Caminho | Ganha | Custa |
|---|---|---|
| A. Réplica fiel da simulação do `ov019`, conferida quadro a quadro | a luta é a mesma do original | meses de engenharia reversa em 326 funções sem nome; um sorteio fora de ordem e a luta toda diverge; a primeira ordem do b2 quebra a comparação |
| **B. Os números do original numa simulação própria, espacial e mais simples** (escolhido) | dano, golpes, estratégias, campo, relógio e recompensas do original; as ordens cabem sem brigar com o gabarito | o movimento e o alvo são do remake; as lutas precisam de calibração contra o original |
| C. Regras próprias, só com os atributos | sem engenharia reversa | perde a alma; as escalas (HP na casa dos milhares) e os requisitos de vitória são do original e pediriam calibração do mesmo jeito |

**O conselho.** Duas vozes foram de B. A terceira testou a premissa de que os números são a alma e achou o furo: os
números do original foram afinados para a simulação dele, e numa simulação diferente as lutas podem ficar longas,
curtas ou acabar no tempo. Por isso B tem dois níveis de conferência (seção "Como se confere"): cada golpe exato e
cada luta por estatística.

**Por que espacial.** Golpes de área (um especial do original acertou os três adversários), "recuar" e "focar" no b2
precisam de posição. Uma fila de turnos com a cena só animando perderia isso.

## Regras e de onde vêm

Marcas:
- **verificada**: sonda no original, que vira teste;
- **lida**: lida no código, com o endereço;
- **vista**: observada rodando o port;
- **a descobrir**: o plano acha, com o método dito; se não achar, vale a regra do remake indicada, marcada como tal;
- **do remake**: decisão minha.

**A pesquisa vem antes do código que a usa.** Cada fato "a descobrir" tem uma tarefa de sonda no começo do plano, e
o resultado entra em `rom-facts.md`. Dois fatos não têm regra de reserva, porque a reserva seria inventar dados de
jogo em massa: **a tabela de golpes** e **a tabela de títulos com os times**. Se um deles não sair, o b1 para antes da
cena e eu te trago o que achei. As duas devem sair: a estrutura do golpe chega à função do dano em tempo de execução
(dá para despejá-la e procurar os bytes na ROM), e a lista do dia é montada pelo `ov010` a partir dos índices dos
nomes. Se os times dos títulos forem gerados pelo jogo (a partir do time do jogador, por exemplo) e não tabelados, o
remake segue o gerador do original e `titles.json` guarda os parâmetros dele; a tarefa de pesquisa registra a mudança.

### Dano (lida: `ov019:0x0211C468` [A])

Para cada acerto, nesta ordem, em inteiros:

1. **Níveis.** O ataque do atacante e a defesa do alvo entram como níveis (0 a 26), não como o valor do atributo. Uma
   tabela do `ov019` (`0x0211D134`, linhas de 16 bytes) dá o número de cada nível: uma coluna para o ataque, outra
   para a defesa contra golpes físicos e outra para os AP. Certos estados somam 1 ao nível, até 26.
2. **Base:** `(ataque × 5 / 2 − defesa) × poder do golpe / 100`. Num golpe com elemento (calor, frio, trovão, luz,
   trevas), a "defesa" é o AP do alvo naquele elemento.
3. **Ajuste geral** do estado da luta (`+0x4846C`), em porcentagem. O valor normal e quem o muda (talvez as condições
   dos títulos) estão a descobrir.
4. **Campo:** uma tabela de campo × tipo da espécie (`ov019:0x0211D148`, 11 por campo). Se o campo favorece o atacante,
   ×1,2; se desfavorece o alvo, ×1,2 de novo.
5. **Sem dano** se o resultado não passa de 0 (o original toca o som de "sem efeito"; com a defesa 3 níveis acima, uma
   animação de defesa).
6. **Crítico:** um sorteio (canal 216, 0 a 102) contra uma tabela de 4 chances, indexada pelo byte `+0x3B` da
   espécie (0 a 3, +1 em certo estado). Crítico: ×1,5.
7. **Variação:** outro sorteio do canal 216; soma `dano × (sorteio mod 100) / 1000`, de 0 a 9,9 %.
8. O dano sai do HP atual; abaixo de 1, o lutador cai.

No remake, `damage()` é uma função pura que recebe os dois sorteios. O teste contra o original lê, a cada golpe do
original, os dois números que o canal 216 deu e os passa à função.

**Os níveis saem dos atributos** (vista). A ficha guarda nove níveis de luta (`+0x8C`..`+0xAC`: ataque, defesa,
sabedoria, velocidade e os 5 AP). Até a primeira luta, eles são os níveis da espécie. Ao entrar num título, o jogo
os recalcula a partir dos valores: no Koromon do teste do título, com ataque, defesa, sabedoria e velocidade escritos
como 999, os quatro foram a 24; os AP (13, 11, 10, 10, 10, não escritos) foram a 1, 0, 0, 0, 0. O treino, portanto,
conta na luta. A regra exata (qual tabela e onde corta) está a descobrir; a hipótese é a tabela de atributos
`arm9:0x020CA60C` (25 linhas). O remake calcula os níveis da mesma forma, ao montar a luta, e não os guarda.

### Golpes

- **Ataque normal:** um golpe físico de cada espécie. O poder e a área estão na tabela de golpes (a descobrir).
- **Especial:** um por espécie, com elemento, poder, custo de TP e área (a descobrir). Gasta TP; sem TP, não sai. O
  texto de ajuda do jogo diz o mesmo.
- **Suporte (SP):** cada Digimon tem dois, guardados na ficha: `+0x134` e `+0x138` (vista: o WarGreymon da rota tem 11
  e 19, "Powerful All" e "Resist Fire A"). São 29 golpes no texto do jogo; o SP n é o texto 1276 + n da lista de
  textos (o 0, "nenhum", é o 1276): provocar, curas (uma e todas), "refresh", ataque, defesa, velocidade e sentidos
  (um e todos), resistência a cada elemento e ressurreição. O efeito, o custo e a duração de cada um estão a
  descobrir. Se algum não sair, ele fica sem efeito e sem custo, e o registro diz o nome.
- **De onde vêm os dois SP** de um Digimon que nasce ou evolui: a descobrir (o texto de ajuda diz que dependem do tipo
  e da natureza; a espécie tem três pares em `+0x50`..`+0x64`). Se não sair, o SP fica o da ficha até a próxima
  evolução, e a evolução sorteia um dos pares da espécie (do remake).
- **Método para os golpes:** o golpe em uso é a estrutura que `ov019:0x0211C468` recebe em `param_2 + 0x20` (poder em
  `+0x4A`, classe em `+0x50`, elemento em `+0x58`). Seguir de onde ela vem até a tabela.

### Estratégias

Três, escolhidas por Digimon antes da luta (vista; o texto de ajuda descreve): **Normal** equilibra, **Especial** usa
mais especiais, **Suporte** usa mais SP. Os pesos estão a descobrir no `ov019`. Se não saírem, o remake usa pesos
próprios, calibrados pela estatística por luta.

### Movimento, alvo e ritmo (do remake)

A simulação do original anda e mira num espaço contínuo (posições em ponto fixo). O remake não copia isso:

- arena plana, em coordenadas `fx32` do núcleo, com os times começando em lados opostos;
- cada lutador escolhe um alvo (o mais próximo; um adversário que usou "provocar" puxa os ataques), anda até o
  alcance do golpe e golpeia;
- o tempo entre golpes cai com a velocidade;
- a área de um golpe pega quem estiver no raio.

Os números (velocidade de andar, alcance, intervalo) são calibrados para a duração e o vencedor ficarem perto do
original na conferência por estatística.

### Relógio e fim

- O contador começa em 120 e desce (vista). Na rota ele cai cerca de uma unidade por segundo e para durante a animação
  dos especiais. No remake, são 120 segundos de luta no relógio do núcleo, que não para.
- A luta acaba quando um lado não tem ninguém de pé ou quando o tempo acaba. **Quem vence no tempo** está a
  descobrir. Método: uma luta longa no port, com HP alto escrito na ficha. Se não sair: vence o lado com a maior
  fração de HP somado; empate é derrota do jogador (do remake).
- **O relógio da fazenda anda durante a luta** (vista): 49 minutos no "Ace of Spring", uma luta de cerca de 1 600
  frames (fora da luta, 1 600 frames seriam uns 160 minutos). Se é por frame de luta ou por luta, está a descobrir com
  uma segunda luta de outra duração; o remake avança o mesmo. Se a regra não sair, cada luta avança 49 minutos (do
  remake, a partir do visto).

### Recompensas (lida: `ov019:0x02115C90`)

Para cada Digimon do jogador que lutou:

- batalhas no estágio +1 (`+0x24`);
- quem caiu (HP abaixo de 1) volta com HP 1 e estresse (`+0x48`) +10, até 100;
- na derrota, estresse +10 (o campo que a frente (a) chamou de cansaço é o **Stress** do texto de ajuda; o nome no
  código passa a `stress`);
- na vitória, vitórias no estágio +1 (`+0x28`) e fama (`+0x20`) pelo tipo de luta (estado `+0xCE0`), até 100. A
  tabela de saltos (`ov019:0x02116180` [A]) dá: tipo 0, +3 ou +10 conforme a rodada do evento (estado `+0xCE8`: 0 ou
  1; −1, nada); tipo 1, +3; tipo 2, +1; tipos 3 a 5, nada. O tipo 5 é o treino entre os seus (o único em que os dois
  times recebem). No "Ace of Spring" a fama subiu 3 (vista). Qual tipo é título e qual é luta livre (hipótese: 1 e 2)
  o plano confirma;
- o HP e o TP ficam como a luta terminou (o dano é escrito na ficha);
- dois campos de estado voltam a 0 (`+0x4C` byte e `+0x4E`). Talvez seja o efeito da proteína; ficam guardados no
  núcleo como estão.

A chance de ferimento numa luta (o texto de ajuda diz que existe) está a descobrir. Se não sair, a luta não fere.

### HP e TP entre lutas

Hoje o núcleo devolve só HP, +1 a cada 8 minutos e +10 na noite (medido no Botamon, 320 de HP), e nunca devolve TP.
Com isso, um Rookie de HP na casa dos milhares que cai na luta (volta com HP 1) levaria mais de uma semana para lutar
de novo, e não poderia treinar (o treino recusa com HP até 1/10 do máximo). O b1 precisa da volta do original:

- **A volta natural do HP e do TP** (a descobrir). Método: a sonda `hp_regen` da frente (a), refeita num Digimon de
  estágio alto e HP alto, medindo o HP e o TP ao longo de um dia e da noite. Assim se vê se o +1 a cada 8 minutos é
  fixo ou proporcional ao máximo, e se o TP volta. O núcleo segue o que sair. Se o TP não voltar sozinho no original,
  ele volta só pela enfermaria e pela noite, como lá.
- **A enfermaria** (a descobrir): no original, ela cura enquanto o Digimon fica nela (a frente (a) a deixou de fora
  porque o momento da cura não foi visto). Método: pôr um Digimon de HP baixo na enfermaria da fazenda da fatia e
  medir o HP e o TP a cada hora e na manhã seguinte. No remake vira um comando da ficha, **Descansar**, que leva o
  Digimon à enfermaria até ele sair ou ficar cheio. Se a regra não sair, a enfermaria enche o HP e o TP às 07:00
  seguintes (do remake).
- Curativo e remédio continuam tratando ferimento e doença (fora, como na frente (a)).

### Títulos (a descobrir; o que já se sabe)

- São 62 no texto do jogo (índices 675 a 736 da lista de textos), cada um com descrição, formato ("1 vs. 1",
  "3 vs. 2", "3 vs. 3") e às vezes um limite de estágio ("Rookie only").
- As datas são fixas no ano (texto de ajuda); o ano do remake tem 32 dias (8 por estação).
- Entrada vista: "Ace of Spring" no dia 3 da primavera, inscrição 100 bits, prêmio 5 300 bits e medalha, com um só
  Digimon no time (`tests/check_title.py`). O original cobra a inscrição ao entrar e paga o prêmio depois da medalha.
- Recusas vistas no texto: ovo, Mega em certos títulos, ferido, doente ou à beira da morte.
- Os títulos podem impor condições ao campo e aos Digimon (texto de ajuda).
- **Time menor que o formato.** Até a caça existir, o jogador do remake tem um Digimon só. O remake aceita de 1 até o
  formato do título (um Digimon num "3 vs. 3"). Se o original aceita também está a descobrir (o "Ace of Spring"
  entrou com um, mas o formato dele não foi visto); se não aceitar, a regra é do remake e o documento diz isso. A
  montagem de até 3 e as lutas de vários contra vários entram mesmo assim: os adversários já usam, e o treino entre
  os seus (b3) e a caça vão usar do lado do jogador.
- **Método:** o menu de lutas (`ov010`) monta a lista do dia. Seguir a leitura a partir do índice do nome (675 + n)
  até a tabela: dia, horário, formato, condições, time adversário (espécies, atributos, níveis, estratégias), campo,
  inscrição, prêmio e o que destrava.

### Luta livre (a descobrir)

"Pode entrar a qualquer hora; os times mudam a cada dia; dá prêmio" (texto de ajuda, resumido). Os nomes dos times
estão no texto (índices 1248 a 1271). **Método:** o mesmo do título, a partir da tela da luta livre. O remake segue a
rotação diária do original. Se a rotação não sair (os times saindo), o time do dia é o de índice
`dia do ano mod número de times` (do remake).

### Rank

- O rank sobe pelo **número de títulos vencidos** (texto de ajuda). O primeiro título não o muda (vista: nenhuma
  escrita na palavra do rank, `tamer + 0xF4`, ao vencer "Ace of Spring").
- A subida mostra "capacidade máxima subiu para N G" (textos 1312 a 1320: 64, 74, 96, 112, 160, 168, 180, 192 e 200).
- **Os limiares estão a descobrir.** Método: vigiar a palavra do rank (`--watch-write`) vencendo títulos com o
  `tools/player.py`, com a força escrita na ficha, e ler o código que escreve. Se não sair, o remake usa um título a
  mais por rank (do remake), e o documento diz isso.
- Os efeitos já existem desde a frente (a): o estágio máximo e a capacidade. Pela tabela do estágio máximo (3, 3, 4,
  4, 5, 5, 6, 6), um Rookie só evolui para Champion a partir do **rank 2**: duas subidas, não uma.

## Como fica

### Camada `base` (extraída; `kBaseLayerExtractor` = 4)

- `battle.json` (esquema novo `battle.schema.json`):
  - a tabela de níveis (27 linhas);
  - a tabela de crítico (4 chances);
  - a tabela de campos (campo × tipo);
  - os golpes: normal e especial de cada espécie, com poder, classe, elemento, custo de TP e área;
  - os 29 SP, com efeito, custo e duração.
- `titles.json` (esquema novo): títulos, times da luta livre e a rotação, e os limiares do rank. Os nomes vêm do
  texto do jogo, como os das espécies.
- `species.json` ganha `battle`: tipo, atributo (vacina, vírus, dado, livre), nível de crítico, golpe normal, especial
  e os três pares de SP.
- `anim.json` de cada conjunto de sprites ganha os nomes das animações da luta (parado, andar, golpe, especial,
  apanhar, cair, vencer). **Método:** ver no port qual índice de animação a luta usa em cada momento. Se uma espécie
  não tiver uma delas, a cena usa a de andar com um efeito.

### Núcleo (`remake/core/`)

- **`Digimon`** ganha `sp` (dois índices) e `nature`. Os níveis de luta não são guardados: saem dos atributos ao
  montar a luta. `fatigue` passa a se chamar `stress`.
- **`Farm`** ganha os títulos vencidos (`{id, ano}`), as medalhas e as lutas livres do dia, se o original limitar.
- **`battle.hpp`:**
  - `damage(atacante, alvo, golpe, campo, ajuste, sorteio_crítico, sorteio_variação)`: pura;
  - `Battle`: montada com os dois times (cópias dos Digimon, com a estratégia de cada um), o campo, as regras do
    título e uma semente tirada do gerador da fazenda;
  - avança em ticks de 1/60 s; devolve eventos (golpe, dano, sem dano, crítico, suporte, caiu, tempo esgotado, fim) e
    um retrato (posição, HP, TP e animação de cada lutador, e o relógio);
  - `run_to_end()` para pular; dá o mesmo resultado que avançar tick a tick;
  - a estratégia de cada lutador é estado da luta, que o b2 vai poder mudar no meio.
- **`titles.hpp`:** os títulos de um dia; se um time pode entrar (com a recusa); inscrição; e, no fim, prêmio,
  medalha, rank e os eventos (título ganho, rank subiu).
- **`apply_result(Farm&, resultado)`:** as recompensas da seção acima.
- **Cuidado:** a volta do HP e do TP segue a sonda (seção "HP e TP entre lutas"); `rest(digimon)` põe o Digimon na
  enfermaria e `wake(digimon)` o tira. Recusas: não existe, é ovo, a fazenda não tem enfermaria.

### Save v3

- `version` 3. A migração v2 → v3:
  - renomeia `fatigue` para `stress`;
  - dá a cada Digimon os SP e a natureza do `new_game.json` (os do Botamon da fatia, lidos da ficha da fatia) ou, se a
    espécie mudou, os da regra de evolução acima;
  - começa os títulos vencidos e as medalhas vazios, e ninguém na enfermaria;
  - guarda `farm.v2.json` antes, como nas migrações anteriores.
- O resultado de uma luta só entra no save quando a luta acaba. Fechar o jogo no meio da luta perde a luta, sem
  recompensa e sem inscrição cobrada (do remake: o original cobra ao entrar; o remake grava a inscrição e o
  resultado juntos, no fim).

### Godot

- **Fazenda:** um botão **Lutar** abre o menu de lutas. A ficha ganha **Descansar** (e **Acordar**, quando o
  Digimon está na enfermaria).
- **Menu de lutas:** os títulos do dia (nome, formato, condições, inscrição, prêmio; os já vencidos marcados) e a luta
  livre (os times do dia). Um título fechado mostra por quê ("só Rookie", "hoje não", "Digimon ferido").
- **Montar o time:** até 3 Digimon aptos, a estratégia de cada um, e o adversário e o campo à vista.
- **Luta:** arena 3D com os sprites HD em pé (billboards), como a fazenda; barras de HP e TP; números de dano; o
  registro das últimas linhas; o relógio; 1×, 2×, 4× e **Pular**.
- **Resultado:** vitória ou derrota, o que cada Digimon ganhou, a medalha, o prêmio e o rank novo.
- Controle, teclado e mouse; pt e en.

## Como se confere

- **`ctest` do núcleo, sem Godot:**
  - `damage()` com sorteios fixos: cada passo (nível, base, ajuste, campo dos dois lados, sem dano, crítico, variação);
  - as recompensas: vitória, derrota, Digimon caído, os limites de 100;
  - títulos: dia, recusas, inscrição, prêmio, medalha e a subida do rank;
  - a volta do HP e do TP e a enfermaria;
  - determinismo: a mesma semente dá a mesma luta; 1 tick por vez e `run_to_end()` dão o mesmo resultado;
  - a ida e volta do save v3 e a migração da v2.
- **Com a ROM:**
  - a camada `base` passa nos esquemas;
  - 62 títulos, 29 SP e 27 linhas de níveis;
  - "Ace of Spring": dia 3 da primavera, inscrição 100 e prêmio 5 300;
  - o golpe especial e os SP do WarGreymon da rota.
- **Contra o original, golpe a golpe (exato):** `remake/tools/battle_probe.py` (novo) monta lutas no port com o
  `tools/player.py`, escrevendo os times na memória. Para cada golpe ele registra o atacante, o alvo, o golpe, o campo,
  o ajuste geral, os dois sorteios do canal 216 e o dano. O `damage()` do núcleo dá o mesmo número. Pelo menos 300
  golpes, com especiais, críticos, sem dano e campo a favor e contra.
- **Contra o original, recompensas (exato):** depois de um título e de uma luta livre no port, as diferenças na ficha e
  no estado (batalhas, vitórias, fama, estresse, HP, TP, dinheiro, medalha) são as mesmas do núcleo.
- **Contra o original, HP e TP (exato):** a volta natural e a enfermaria, no padrão do `care_day_oracle` (os mesmos
  valores escritos nos dois lados e comparados depois de horas e de uma noite).
- **Contra o original, por luta (estatística):** 6 confrontos com os times escritos na memória, cada um com 20 sementes
  no port (a semente vem do `--rtc`) e 200 no núcleo:
  - quem vence: a fração de vitórias do núcleo fica a até 15 pontos da do port;
  - quanto dura: a mediana do núcleo fica a até 25 % da do port. A duração se mede no tempo de luta: no port, as
    unidades que o contador desceu (ele para nos especiais); no núcleo, os segundos do relógio da luta;
  - num confronto desigual, o lado forte vence em pelo menos 90 % nos dois.

  As 20 sementes por confronto no port levam tempo: o teste `remake_battle_stats` é longo, como o
  `remake_growth_facts`, e trava o fim do b1.

  **Se a calibração não chegar às tolerâncias:** primeiro, ler no `ov019` como o original escolhe o alvo e o
  intervalo entre golpes e aproximar o remake disso (uma tarefa, com prazo). Se ainda não chegar, as tolerâncias
  passam a ser a diferença medida mais uma margem, o teste fixa esses números (para pegar regressão) e a nota do b1
  diz quanto o remake se afasta do original em cada confronto.
- **Godot:**
  - o menu de lutas com os títulos do dia e as recusas;
  - montar o time;
  - uma luta em 4× até o fim, e a mesma luta pulada, com o mesmo resultado;
  - a tela de resultado, com a medalha e a subida do rank;
  - descansar na enfermaria e acordar, pela ficha;
  - um save v2 que abre como v3.
- **Aceite com janela:** a partir de um save preparado (um Rookie forte, escrito pela ferramenta de teste, como os
  saves da frente (a)), vencer títulos até o rank 2, descansando na enfermaria entre as lutas, e ver o Rookie evoluir
  para Champion no prazo em vez de voltar a ovo. Num jogo novo, sem estado escrito, o b1 mede e relata quantos dias
  de treino um Rookie leva para vencer o primeiro título aberto a ele, sem cobrar um número.

## Escolhas minhas, para conferir

1. Os números do original numa simulação própria (caminho B), com a conferência em dois níveis.
2. A frente (b) em três itens; a luta livre entra no b1 para todo dia ter luta, e o treino entre os seus vai para o b3
   (pede dois Digimon, raro no começo do remake).
3. O relógio da luta não para durante os especiais (o original para): a cena mostra o especial rápido.
4. No tempo esgotado, se a regra do original não sair, vence a maior fração de HP; empate é derrota.
5. A inscrição entra no save junto com o resultado, no fim da luta (o original cobra ao entrar), para fechar o jogo
   no meio não custar nada.
6. Efeitos dos golpes com partículas próprias por elemento.
7. `fatigue` vira `stress`, o nome do jogo.
8. Os limiares do rank, se não forem achados: um título a mais por rank.
9. O SP de quem evolui, se a regra não for achada: um dos pares da espécie, sorteado.
10. A volta do HP e do TP e a enfermaria entram no b1, porque sem elas um Digimon caído fica mais de uma semana sem
    lutar. Se a enfermaria do original não sair, ela enche tudo às 07:00 seguintes.
11. Um time pode ter menos Digimon que o formato do título, porque até a caça o jogador tem um só.
12. As tabelas de golpes e de títulos não têm reserva: sem elas, o b1 para e volta para você.
13. Se a calibração não fechar, as tolerâncias viram a diferença medida, documentada, depois de uma tentativa de
    aproximar o alvo e o ritmo do original.
14. A rotação da luta livre, se não sair: dia do ano módulo o número de times. O relógio da fazenda, se não sair: 49
    minutos por luta.

## O que fica para quem constrói

- Os nomes de classes e funções; se a luta é uma classe nova da extensão ou métodos de `FarmCore`.
- A geometria da arena e os números do movimento, dentro da calibração.
- O texto exato do menu, do registro e do resultado, em pt e en, e o desenho das barras.
- A ordem das tarefas de pesquisa, desde que cada fato "a descobrir" tenha sua sonda antes do código que o usa.

## A arena

As lutas do dia, dos campeonatos e com amigo acontecem numa arena (`remake/game/scripts/arena_stands.gd`): um muro baixo de pedra, a
bandeira azul do lado do jogador e a vermelha do outro, e três degraus com plateia atrás. A plateia levanta os braços num golpe crítico
(0,8 s), numa queda (2 s) e no fim (4 s). As pessoas são desenho do remake (`make_tamer.py`). O treino entre os seus e a luta da caça não
têm arena nem plateia. O chão tem 9,6 m de largura, 0,8 m a mais de cada
lado do que os lutadores alcançam, para nenhum ficar em cima do muro. Nada disso muda a luta.
