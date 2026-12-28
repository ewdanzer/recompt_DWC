# Desenho — Eliminatórias, campeonato e o final (frente b3)

Terceira parte da frente (b) do item 4 da fila pós-fatia (`docs/plano-remake-hd2d.md`, "Depois da fatia: a ordem da
fila"), depois do b1 (`docs/desenho-remake-batalha.md`, notas em `docs/notes/batalha.md`) e do b2
(`docs/desenho-remake-ordens.md`, notas em `docs/notes/ordens.md`). Escolhida em 2026-12-25 com a autonomia que você
me deu.

## Por que

O objetivo do jogo é um só: "Win the Digimon Championship!" (texto do original). O remake já tem títulos, luta livre,
o rank até 7 e as ordens, mas não tem eliminatórias, campeonato nem fim. Hoje um jogador que sobe o rank não tem para
onde ir.

**A alma a guardar:** o campeonato é o ápice de quatro anos de preparo. Ele acontece num dia só do ano, o dia 5 do
outono, e só para quem já mostrou valor. Ganhar dá a medalha de campeão, o rank 8 e o final.

## O que o original faz (lido no código)

Os endereços são do original. Os números entram no remake pela camada `base`, extraída da ROM de quem joga, nunca no
repositório.

**Inscrição** (`ov010:0x02119950`):
- O dia é o 5 do outono (estação 2, dia 4 contando de 0). A inscrição vai das 7:00 até antes das 15:10 (910 minutos,
  literal `ov010:0x02119D80`).
- O ano (estado `+0x08`, de 0 a 3) decide o evento. No quarto ano (3) é o campeonato, que pede classificação ≥ 2. Nos
  outros anos são as eliminatórias, que pedem classificação ≥ 1.
- Fora disso, a mensagem diz que não há campeonato hoje ou que o tamer não pode entrar.
- Nada guarda as tentativas: quem perde pode se inscrever de novo no mesmo dia, dentro da janela, se o time ainda puder
  lutar. O remake faz o mesmo.
- O time segue a regra dos títulos (`ov010:0x0211798C`): estágio 2 ou mais, sem ferida, doença nem beira da morte, e
  até três Digimon ("3 vs. 3", textos do original).
- Não há inscrição a pagar: o registro do evento não tem esse campo.

**Os eventos.** São dois registros de `0x14` bytes, `arm9:0x020AA210` (eliminatórias) e `arm9:0x020AA200`
(campeonato):

| Campo | Eliminatórias | Campeonato |
|---|---|---|
| `+0x00` rodadas (byte) | 3 | 5 |
| `+0x04` prêmio | 50 000 | 300 000 |
| `+0x08` | 118 | 118 |
| `+0x0C` lista das rodadas, 8 bytes cada: quantos times (byte) e ponteiro | | |
| `+0x10` | 6 | 3 |

- `+0x08` e `+0x10` não foram identificados. O 118 deve ser um texto; o `+0x10` talvez seja a arena.
- **Os times de cada rodada** são os registros 71 a 98 da tabela de adversários dos títulos (`arm9:0x020EEE64`, `0x14`
  bytes cada), em ordem. O `__sinit_0209a058` (`arm9:0x0209A058`) os copia para a BSS ao iniciar, por isso os ponteiros
  das rodadas apontam para a memória e não para a ROM. Conferido num despejo da RAM do port depois do boot.
  - Eliminatórias: 6, 6 e 4 times por rodada.
  - Campeonato: 4, 3, 2, 2 e 1 time por rodada; a última rodada tem um time só, o "Death & Laws".
  - Os nomes dos times são os textos dos títulos, `803 + n`.
  - Os modelos usam os níveis da tabela de modelos, de 10 a 15 nas eliminatórias e até 23 na final.

**O adversário de cada rodada** (`ov010:0x02118518`): no começo da rodada sai um time da lista da rodada (gerador
canal 0, `sorteio mod quantos`). O time vira ficha como os dos títulos. A primeira rodada é montada na inscrição; as
seguintes, na tela entre as rodadas (`ov010:0x02118B00`), que também põe o campo 10.

**Depois de cada rodada** (`ov019:0x02115C90`), as recompensas de toda luta:
- lutas +1;
- quem caiu volta com HP 1 e chance de ferimento +10;
- na derrota, chance de ferimento +10;
- na vitória, vitórias +1 e a fama: +3 por rodada nas eliminatórias e +10 no campeonato (`ov019:0x02116180`, tipo 0
  pelo evento).
- Numa rodada vencida com outras pela frente, o HP e o TP de cada Digimon do time sobem `3 × (máximo / 10)`, até o
  máximo.

**O fim do evento** (`ov008:0x02114B48`, tipo 0): ele só conta com todas as rodadas vencidas.
- **Eliminatórias:** o prêmio, e a classificação vai a 2 se estiver abaixo. O resultado diz "You qualified for the
  Championship!".
- **Campeonato:** o prêmio, a classificação vai a 3 e o rank a 8 (se estiverem abaixo). Depois vêm o `ov002`
  ("Congratulations!"), o `ov011` (créditos) e o resultado com o rank novo.
- Uma rodada perdida encerra o evento sem prêmio e sem mudar a classificação.
- As palavras `+0x4DC` e `+0x4E0` do tamer vão a 0 na vitória das eliminatórias e na do campeonato, respectivamente.
  O save as guarda num campo de 2 bits. O que significam não foi descoberto.

**A classificação** (`*(estado + 4) + 0x4D8`):
- Ela só sobe, e apenas três lugares a escrevem:
  - o jogo novo, que a zera (`arm9:0x02067150`);
  - o carregador do save;
  - o `ov008`, quando o rank chega a 4 (classificação 1, "You qualified for the Preliminaries!") e nas vitórias acima.
- A carta de dica fala em vencer as eliminatórias "nos três anos antes", mas o código não zera nada na virada do
  ano: quem se classificou uma vez continua classificado.

**O rank 9**: no rank 8, com os 61 títulos do ano vencidos, o rank vai a 9 (`docs/rom-facts.md`, "Rank").

## Metas

1. **Eliminatórias e campeonato** como no original: o dia, o ano, a classificação, a janela de inscrição, as rodadas,
   o adversário sorteado por rodada, as recompensas e a recuperação entre as rodadas, a fama por rodada, o prêmio no
   fim e a classificação.
2. **A classificação na fazenda e no save** (v4, com migração da v3). O rank 4 classifica para as eliminatórias, e o
   resultado avisa cada classificação.
3. **O final:** a tela de parabéns com o time campeão, os créditos do remake e o resultado com o rank 8.
4. **O rank 9** depois de todos os títulos no rank 8.
5. **A interface:**
   - o evento no menu de lutas, no dia;
   - a tela entre as rodadas: a rodada, o resultado, o HP e o TP depois da recuperação, o próximo adversário,
     "Próxima rodada" e "Desistir";
   - o resultado do evento;
   - o final.

## Fora deste item

- **A luta de treino entre os seus** (o tipo 5 do original, "Divide Digimon you are training into two teams and
  battle!") vai para a frente da caça. Ela pede dois Digimon, e o jogador do remake tem um só até a caça trazer
  outros. Feita agora, seria uma tela que ninguém alcança.
- **O desafio do "President"** vai para um item novo, **cartas e desafios**. Ele chega por carta depois do campeonato
  ("I am the founder of this tournament. Show me what a champion is made of!!"). O original tem um sistema de cartas
  inteiro: rivais que desafiam ("Hey there, rival! … It's the usual challenge!"), desafiantes de outros países, dicas
  e presentes. O President é um caso desse sistema, que o remake ainda não tem.
- O que o rank 8 destrava fora da luta (todas as lojas e portões de caça): o remake não tem loja nem caça.
- Os créditos do original: o remake não copia a lista da equipe. Ele mostra os seus próprios créditos, com uma linha
  que reconhece o jogo original.
- O que são `+0x4DC`, `+0x4E0` e os campos `+0x08` e `+0x10` do evento.
- Os bônus de trios de espécies (já anotados no b1).

## O que não pode acontecer

- Uma rodada perdida dar prêmio ou classificação, ou o evento seguir depois dela.
- A fazenda andar entre as rodadas: ela espera o evento inteiro, como numa luta só.
- A luta de uma rodada sem ordens ser diferente da luta do b1 com o mesmo começo.
- Um Digimon caído quebrar o evento: ele segue com HP 1, como no original.
- Um save v3 deixar de abrir.
- Classificar quem ganhou as eliminatórias em uma rodada só, ou quem desistiu.

## Restrições

- O núcleo continua determinístico: sem hora do sistema nem `rand`. O sorteio do adversário usa o gerador da fazenda.
- Cada regra no código cita a origem: o endereço do original, ou "invented: docs/desenho-remake-campeonato.md".
- Nada da ROM no repositório; os testes do núcleo usam o fixture com números inventados.
- Os testes da Godot nunca tocam `user://save` nem `user://packs`.

## Caminhos considerados

1. **Um evento no núcleo** (escolhido). Uma corrida (`EventRun`) guarda o evento, a rodada, as vitórias, o time, as
   estratégias e os minutos acumulados longe da base. O núcleo monta cada rodada, aplica as recompensas e a recuperação
   no fim dela, e fecha o evento uma vez (ferimento em casa, prêmio, classificação, rank e a volta à base). A cena só
   encadeia as telas. As regras ficam testáveis no C++, como as do b1.
2. **Cada rodada como uma oferta comum, fechada com `finish`.** Descartado: `finish` volta para a base a cada luta.
   Isso rodaria a fazenda, a noite e o sorteio de ferimento entre as rodadas, o que o original não faz.
3. **A cena encadeia as rodadas e conta à fazenda só no fim.** Descartado: as regras iriam para o GDScript, e as
   recompensas de cada rodada precisam do núcleo de qualquer jeito.

## Escolhas do remake (o original não mostra ou não foi conferido)

- **Entre as rodadas** vêm o mesmo time e as mesmas estratégias, sem nova escolha. A tela do original entre as rodadas
  não foi vista.
- **"Desistir"** encerra o evento como uma derrota, sem lutar a rodada seguinte e sem recompensas dela. A tecla de
  voltar do original nessa tela não foi conferida.
- **A chave do torneio** é uma lista das rodadas (vencida, a atual, as próximas com "?"), não uma árvore. O original
  sorteia cada adversário na hora, e o remake não inventa as outras lutas.
- **Rever** revê a última rodada; cada rodada é uma luta.
- **As ordens** valem em cada rodada, e cada uma começa com o medidor em 30.
- **O evento não vai para o save.** Fechar o jogo no meio dele o perde, e o save é o de antes da inscrição (que é
  grátis).
- **O tempo:**
  - os minutos de cada rodada passam no relógio sem a fazenda rodar;
  - as unidades longe da base se somam como `away_units` já faz com o que guardou;
  - no fim, uma volta à base só (`come_home`), com os minutos somados.

  O original acumula `+0xC4` entre as rodadas, mas isso não foi medido. Se os minutos somados passarem das 7:00 do dia
  seguinte (cinco lutas até o fim do tempo), o remake ainda faz uma noite só, como numa volta à base.
- **O final:**
  - uma tela "Parabéns!" com os três Digimon do time (desde 2026-12-28 eles mesmos, num pódio no meio da arena, com a plateia de pé e
    papel picado; o pódio fica atrás dos créditos e do resultado, e "Rever" devolve a arena);
  - os créditos do remake, que rolam e podem ser pulados (o texto fica num arquivo do repositório);
  - o resultado com "Novo rank: 8" e a linha "Campeão Digimon!".
- **Os nomes dos ranks** continuam números, como hoje.

## Como fica

### Núcleo (`remake/core/`)

- `BattleData` ganha os dois eventos: nome, rodadas, prêmio, campo e, por rodada, a lista de times (cada um com o nome
  e os membros, como `Title::team`). O fixture ganha dois eventos inventados, menores.
- `Farm` ganha `classification` (0 a 3).
- As ofertas do dia ganham `event:qualifiers` ou `event:championship`, conforme o ano. `can_enter` ganha a recusa
  "não classificado". A janela de inscrição, o time e o dia seguem as regras acima.
- A corrida do evento tem três passos:
  1. começar, a partir da oferta, do time e das estratégias;
  2. montar a rodada: o `BattleSetup` com o adversário sorteado do gerador da fazenda;
  3. fechar a rodada com o resultado: recompensas, recuperação e os minutos. Vencida a última rodada, perdida uma ou
     escolhido "Desistir", o evento termina: ferimento em casa, prêmio, classificação, rank, volta à base.
- Ao subir para o rank 4, a classificação vai a 1. No rank 8, com os 61 títulos vencidos, o rank vai a 9.
- Save v4: `classification`. A migração da v3 dá 1 a quem já tem rank ≥ 4 e 0 aos outros (antes da v4 ninguém pôde
  vencer as eliminatórias).

### Extrator (`remake/rom/`)

`battle_tables.cpp` lê os dois registros e os registros 71 a 98 da tabela de adversários, com os nomes dos times. Eles
entram na camada `base`, com o esquema JSON atualizado. O extrator confere as quantidades (6, 6, 4 e 4, 3, 2, 2, 1) e os
prêmios contra o que está acima.

### Ponte (`remake/gdext/`)

`FarmCore` ganha:
- o começo do evento;
- o estado da corrida (rodada, rodadas, vitórias, o próximo adversário, o HP e o TP do time);
- a próxima rodada, que devolve um `BattleCore`;
- o fecho da rodada;
- "Desistir".

### Godot

- O menu de lutas mostra o evento no dia, com as rodadas e o prêmio. Fora dos requisitos, a linha aparece desabilitada
  com o motivo.
- A cena da luta encadeia as rodadas: depois de cada uma, a tela entre as rodadas; no fim, o resultado do evento.
- O final é uma cena nova com os parabéns e os créditos.
- Os textos novos vão para `i18n/ui.csv`, em inglês e português.

## Como se confere

- **Extração:** um teste com a ROM presente confere as quantidades, os prêmios, os modelos de cada rodada e os nomes do
  primeiro e do último time.
- **Núcleo:** um teste por regra:
  - a inscrição (dia, ano, classificação, janela, time);
  - o sorteio por rodada (determinístico e dentro da lista);
  - a recuperação de `3 × (máximo / 10)`, só com rodadas pela frente;
  - a fama de +3 e +10;
  - a derrota que encerra;
  - o prêmio só no fim;
  - a classificação e o rank 8;
  - a classificação 1 no rank 4 e o rank 9;
  - a fazenda parada entre as rodadas e uma volta à base só;
  - o save v4 e a migração.
- **Contra o original:** uma sonda no port (`remake/tools/battle_probe.py`) parte de um save com a classificação
  escrita e um time forte, entra nas eliminatórias e vence a primeira rodada. Ela confere a recuperação do HP e do TP,
  a fama e que o adversário veio da lista da rodada. Se os menus do evento não se deixarem percorrer num tempo razoável,
  o plano registra isso e fica a leitura do código.
- **Balanço** (só medição, para as notas): o `battle_report` contra os times das eliminatórias e do campeonato, com um
  Digimon e com um trio fortes.
- **Godot:**
  - o evento no menu no dia certo;
  - a tela entre as rodadas, "Desistir" e o final pulável;
  - um aceite `remake_event_acceptance` que parte de um save preparado (classificação 2, quarto ano, dia 5 do outono e
    um time forte), joga o campeonato inteiro pelo controle e confere o final, o rank 8 e o save;
  - imagens novas em `battle_shots`: entre as rodadas e o final.

## Escolhas minhas, para conferir

1. A luta de treino vai para a frente da caça, e o desafio do President para um item novo, "cartas e desafios".
2. O mesmo time e as mesmas estratégias em todas as rodadas; "Desistir" encerra como derrota.
3. A chave do torneio é uma lista das rodadas, sem árvore inventada.
4. O evento não vai para o save.
5. Os créditos são os do remake, com uma linha para o original.
6. A classificação nunca desce, como no código (e não como diz a carta de dica).

## Leitura de quem constrói

Feita por mim, como se fosse construir. Duas perguntas viraram texto acima: a nova inscrição no mesmo dia e os minutos
que passam da manhã seguinte. O resto (o campo 10 na arena do remake, o lugar do arquivo de créditos, os nomes dos
eventos do registro da fazenda) fica para quem constrói decidir, no estilo do que já existe.

## O que fica para quem constrói

- A forma exata da corrida no núcleo e na ponte.
- O desenho das telas entre as rodadas e do final, no estilo das telas do b1 e do b2.
- O formato do arquivo dos créditos.
- Como a sonda contra o original chega às eliminatórias, a partir das ferramentas de `remake/tools/`.
