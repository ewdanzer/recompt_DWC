# Notas da caça: lutar e escanear (frente c1)

Desenho: [docs/desenho-remake-caca.md](../desenho-remake-caca.md). Plano: [docs/plano-remake-caca.md](../plano-remake-caca.md).

## Sondas no original (tarefa 7)

Todas partem do save da fatia na base (`continue_to_base.txt`) e entram em Dina Plains pelo menu de acesso, pela caça
e pelo globo. Script: `remake/tools/hunt_probe.py`. As saídas (JSON e imagens) ficam em `build/hunt/`.

| Sonda | Comando | Esperado | Visto | Regra que fica |
|---|---|---|---|---|
| taxa | `hunt_probe.py fee` | com a taxa de Dina Plains escrita em 500 e 100 de dinheiro, a entrada é recusada; com 600, entra e desconta | recusada, sem o overlay 0 e com o dinheiro igual; com 600, entrou e ficou com 100 | `can_hunt` recusa `NoMoney` antes de cobrar; `begin_hunt` desconta (`ov012:0x02117290`) |
| sorteio | `hunt_probe.py spawn` | `count` + bandos, só espécies da lista do portão para a estação e a noite | 16 selvagens para uma lista de 12 (primavera, dia), todos da lista; os cinco `--rtc` deram o mesmo sorteio (a semente não vem dos segundos do relógio) | a forma do `draw_wild` (`ov000:0x021216A4`) |
| volta | `hunt_probe.py home` | os minutos da caça no relógio, a fazenda parada, as unidades ao abrir a base | a fazenda não muda durante a caça; "End Hunt" leva a uma tela com os Digimon da fazenda, Release, capacidade (`012G/ 64G`) e Return (overlay 14), que ainda corre o relógio; ao abrir, a base soma ao relógio do estágio e ao contador das sujeiras os minutos desde que foi deixada (83 = 632 − 549) | `clock_away_minutes` com `away_units(saída, minutos)` e `back_at_base`, sem minutos extras: no remake, a tela dos portões e a do fim não correm o relógio |
| à tarde | `hunt_probe.py noon` | a conta das unidades da luta (`ov019:0x02118340`) dá `22:00 − saída` quando `minutos + saída` passa de `22:00 − saída`; a caça faz igual? | não: das 13:00, 83 unidades, os minutos fora (a conta da luta daria 522) | a caça soma só os minutos (`clock_away_minutes` não usa `away_units`) |
| até as 22:00 | `hunt_probe.py late` | a caça acaba às 22:00 e a noite passa depois das unidades | o relógio da caça parou em 1320; a base abriu às 22:00 com as unidades (109 = 1320 − 1211) e depois veio o dia seguinte, às 07:00 (overlay 1) | `back_at_base`: as unidades e depois a noite |
| captura | `hunt_probe.py capture` | uma captura com HP 0 e a mão, e a ficha que chega à fazenda | sem captura: tocar com a mão cada ponto da tela, com o HP dos selvagens zerado, não capturou (a mão deve pedir o laço, que é por toque e não foi reproduzido) | a ficha de quem chega segue o desenho ("Quem chega"). Depois da revisão o remake não tem laço, então essa sonda não volta |

O que a sonda da volta também mostrou: a tela do fim do original é a lista da fazenda com os recém-chegados, com o
botão de soltar e a capacidade usada e total. É o que a tela do fim do remake faz (tarefa 13).

## A revisão: por que a corda saiu

As tarefas 1 a 13 fizeram a caça com a corda do original (`ov000:0x0211C994`): o arremesso com o anel, o medidor de
tensão, a resistência e as cordas por estágio. Ao ver a caça pronta, você disse que não curte "essas mecânicas estilo
pesca". Escolheu **lutar e laçar** entre as três capturas propostas, e pediu **scan** no lugar do laço, para combinar
com Digimon. O desenho ganhou a seção "Revisão de 2026-12-25: lutar e escanear", e o plano, as tarefas 15 a 19.

Saíram: `core/rope.*` com os testes, as cordas de `hunt.json` e do esquema, o arremesso, o puxão e o medidor da cena.
Ficaram: portões, sorteio, campo, mira, cartão, o fim da caça e a fazenda com vários Digimon.

## Como ficou

- **Portões:** o botão Parceiro escolhe quem vai junto, entre os Digimon que lutam (sem ovo e sem Bebê) e que as lutas
  da fazenda aceitariam (sem ferido, doente, quase morto ou na enfermaria). Sem nenhum, Entrar fica desligado com
  "Nenhum dos seus Digimon pode lutar agora".
- **Campo:** o parceiro anda 1,5 m atrás do tamer, mais escuro quando caiu. O anel do alvo é branco para lutar, azul
  para escanear e vermelho quando A não age. O motivo aparece embaixo do nome: "Chegue mais perto", "Forte demais
  para o seu rank", "Seu parceiro precisa descansar" ou "O cartão está cheio".
- **Luta:** A num selvagem de pé, a até 4 m, abre a cena de luta por cima do campo, que fica escondido e com o relógio
  parado. O parceiro tem o HP cheio e o TP da caça. Pular e Continuar voltam ao campo. A tela do resultado diz o que
  a luta significou: "Vitória!" com "Escaneie X!", ou "Derrota" com "Seu parceiro precisa descansar" ou "X fugiu".
  Se os 10 minutos da luta acabam com a caça, diz "O tempo acabou", e Continuar leva ao fim da caça.
- **Scan:** A num selvagem caído, ou num Bebê, sobe um anel de luz por 1 s e ele vai para o cartão.
- **Relógio:** cada luta leva 10 minutos da caça. A ficha do parceiro na fazenda não muda.

## Regras inventadas (docs/desenho-remake-caca.md, "Revisão de 2026-12-25")

O original não tem luta na caça. Tudo abaixo é do remake:

- o parceiro e quem pode sê-lo (a espécie com dados de luta);
- o alcance de 4 m;
- a luta 1 contra 1 no campo e no tipo das lutas livres, com a semente do gerador da sessão;
- o fim da luta (caído, parceiro fora da caça, fuga por 3 s);
- os 10 minutos por luta;
- o scan de 1 s, e o Bebê escaneado sem luta.

O cartão (5 casas, 32 G), o sorteio, as taxas, a volta e o relógio da caça seguem o original (sondas acima).

## Decisões tomadas durante a execução

Cada uma está no registro do plano com o custo se estiver errada. As que mudam o que o jogador vê:

- O controle: A (Espaço, R2) age; L1/R1, Q/E ou um clique trocam de alvo; B ou Start abrem o menu da caça; H, ou
  Back/Select no controle, abre os portões.
- "Perder" é o parceiro cair. No tempo esgotado com os dois de pé, o selvagem só foge, mesmo que a regra da fração de
  HP desse a vitória ao parceiro.
- O alcance é medido depois da recusa do núcleo: "Forte demais", "Seu parceiro precisa descansar" e "O cartão está
  cheio" aparecem antes de "Chegue mais perto".
- O núcleo escaneia no aperto de A. O selvagem some da tela depois do segundo de luz.
- Um selvagem assustado contorna as paredes do campo em vez de ficar preso num canto (o "círculo preso no canto" que
  você viu).
- Os textos sobre o campo têm o contorno escuro do HUD da fazenda, porque o estilo de dica, mais apagado, não se lia
  na grama clara do dia.
- O aceite e as imagens transformam o Botamon do save novo num Koromon forte, porque um Bebê não pode ser parceiro.
- Da revisão final: o parceiro segue a regra das lutas da fazenda (nem ferido, doente, quase morto ou na enfermaria);
  a luta que gasta os últimos minutos não manda escanear; e o clique mira qualquer selvagem à vista, não só os à
  frente.

## Verificação

- `./build/dev/remake/test_hunt`: o núcleo (sorteio, cartão, luta, scan, determinismo).
- `ctest --preset dev -R remake_godot`: 192 testes do Godot, entre eles a cena (`test_hunt_scene`), a ponte
  (`test_hunt_core`), os portões, o fim da caça e a fazenda com vários Digimon.
- `ctest --preset dev -R remake_hunt_acceptance`: duas passadas iguais, só pelo controle. Do título, com o Koromon de
  parceiro, ele anda até um selvagem, luta (Pular, Continuar), escaneia, encerra e volta. A fazenda fica com 2 Digimon e
  o relógio com os minutos da caça, de novo depois de reabrir pelo título.
- `ctest --preset dev -R remake_hunt_shots` (com a ROM): os portões com o parceiro, o campo de dia, a luta, o selvagem
  caído, o scan, o fim, o campo de noite e a fazenda com três, em `build/hunt/shots/`.

