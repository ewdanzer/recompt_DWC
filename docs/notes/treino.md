# Notas da luta de treino entre os seus (frente c2)

Desenho: [docs/desenho-remake-treino.md](../desenho-remake-treino.md). Plano:
[docs/plano-remake-treino.md](../plano-remake-treino.md).

## O que o original mostrou

**No código** (`ov019:0x02115C90` [A], a recompensa de toda luta, com o tipo 5 em `estado + 0xCE0`):
- os dois times recebem a recompensa: +1 luta para cada um; quem caiu volta com HP 1 e +10 de estresse;
- o time que venceu ganha +1 vitória e a fama do tipo, que é 0 no tipo 5 (`ov019:0x02116180`); o que perdeu ganha
  +10 de estresse;
- `+0x5ED4 = 4` é a vitória do time 0; qualquer outro valor dá a vitória ao time 1. No tempo esgotado, vence o lado com
  a maior fração de HP, e o empate é do time 1 (docs/rom-facts.md, "Fim por tempo");
- os contadores do tamer não sobem nos tipos 3 e 5, e não há sorteio de item nos tipos 2 a 5.

**No port** (sonda de telas, `practice_probe.py` no rascunho da sessão, com o save da fatia e um Rookie no lugar do
Botamon; as imagens não entram no repositório):
- "Practice Battle" é uma face do cubo do menu de lutas;
- a tela tem os pódios Blue e Red e, entre eles, o campo com nome e imagem; tocar o campo abre um carrossel;
- tocar um pódio abre a página do time: três vagas, cada uma com HP, TP e estratégia; o nome do time pode ser trocado;
- com um time só, não aparece o botão de lutar.

**Não visto:** uma luta de treino até o fim (o save da fatia tem um Digimon só), se os times podem ter tamanhos
diferentes e quantos campos o carrossel oferece. O remake inventa essas partes, como o desenho diz.

## Como ficou

- **No menu de lutas:** a última linha é "Luta de treino · Os seus em dois times · sem prêmio". Ela aparece sempre;
  sem dois Digimon que possam lutar, a linha diz "Cada time precisa de um Digimon que possa lutar".
- **A página:** cada Digimon tem um botão que gira entre Fora, Azul e Vermelho (pulando um time com três) e a
  estratégia ao lado. Embaixo vêm o resumo ("Azul: Koromon · Vermelho: Agumon") e o botão do campo, que gira entre
  todos os campos. Um Digimon escolhido ganha ▲ quando o campo o favorece e ▼ quando o atrapalha. Lutar fica desligado
  com o motivo na dica enquanto os times não valem. A página abre com o primeiro Digimon que pode lutar no Azul e o
  segundo no Vermelho, no primeiro campo.
- **A luta:** a cena de luta de sempre. Você comanda o Azul (o medidor e as ordens), e o Vermelho luta sozinho. Os dois
  começam com o HP cheio, como toda luta do remake.
- **O resultado:** "Azul venceu!" ou "Vermelho venceu!" (no tempo esgotado, o lado com mais HP; o empate é do
  Vermelho), com uma linha por Digimon, na ordem dos times: "Azul — Koromon: Batalhas +1 · Vitórias +1 · ...". Não há
  dinheiro, título, rank nem fama. Rever funciona como depois de uma luta livre.
- **Depois:** os dois times voltam para casa com os minutos da luta, e a lesão em casa vale para cada um que lutou.
  O save não muda de versão.

## Decisões tomadas durante a execução

Cada uma está no registro do plano com o custo se estiver errada:

- A ponte usa o leitor de estratégias que já existia (`strategies_of`), em vez de criar outro a partir do
  `begin_battle`.
- A última linha do registro da luta continua "Vitória!" ou "Derrota", do lado do Azul (que você comanda). A tela de
  resultado diz qual time venceu.
- Os botões de time da página ficaram mais largos, para as estratégias se alinharem (visto nas imagens).
- O aceite roda uma vez por pasta e lê o save que o fim da luta gravou, sem reabrir pelo título.
- As imagens põem o Koromon forte contra o primeiro Rookie da ROM com sprite, e giram o campo até aparecer uma marca.

## Verificação

- `./build/dev/remake/test_practice`: o núcleo (recusas, preparo, os dois times recompensados, o tempo esgotado, os
  mesmos passos feitos à mão, os minutos de uma luta livre e a recusa quando os times deixam de valer).
- `ctest --preset dev -R remake_godot`: os testes do Godot, entre eles a ponte (`test_practice_core`), a página
  (`test_match_menu`) e o resultado (`test_battle_scene`).
- `ctest --preset dev -R remake_practice_acceptance`: duas passadas iguais, só pelo controle. Do título, com um Koromon
  forte e um fraco: X, ↓ até o treino, A, Lutar, Pular, "Azul venceu!", Continuar. O save fica com uma luta para cada
  um, a vitória do primeiro e o mesmo dinheiro.
- `ctest --preset dev -R remake_practice_shots` (com a ROM): a página, a luta e o resultado, em
  `build/practice/shots/`.
