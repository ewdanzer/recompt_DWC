# Notas das cartas e dos desafios

Desenho: [docs/desenho-remake-cartas.md](../desenho-remake-cartas.md). Plano:
[docs/plano-remake-cartas.md](../plano-remake-cartas.md). As regras do original estão em docs/rom-facts.md,
"Cartas (`ov018`)".

## Como ficou

- **A caixa:** botão Cartas na fazenda (C, ou o ombro esquerdo no controle), com quantas há. Até 4 cartas; a quinta se
  perde, menos a do President, que espera um lugar.
- **O que chega:** a carta do dia (estação, dicas em ordem, conversas), o aviso de dia de título ou evento, as da
  primeira vez (fome, estresse, ferimento, beira da morte, evolução, ovo, capacidade), as ofertas por um Digimon, os
  desafios dos rivais das 13:00 às 18:00 e o President.
- **Responder:** mostrar o texto é ler. A na lista leva ao botão, e A de novo responde. Fechar tira as comuns já lidas.
- **Vender** tira o Digimon da fazenda na hora, com o save. O último não se vende.
- **Um desafio** abre a página de time do menu de lutas. Voltar não gasta a carta; terminar a luta, sim, ganhando ou
  perdendo.
- **O President** escreve depois do campeonato, e a carta abre sozinha uma vez. A revanche vem no primeiro dia de cada
  estação, ao meio-dia.
- **Os textos** são os da ROM do jogador, em inglês. Cinco cartas falam de itens que o remake não tem (82, 83, 85, 86 e
  92) e usam textos nossos, em `ui.csv`.

## Decisões tomadas durante a execução

- A oferta depois de um título também vem depois de se classificar num evento, e pede um dos que lutaram.
- A carta de doença (84) não é enviada: nada adoece um Digimon no remake.
- Uma dica que chega com a caixa cheia se perde, e o contador segue.
- A caixa cheia ao meio-dia do primeiro dia da estação perde a revanche daquela estação.
- O campo da luta do President é o 6, se a tabela de campos o tem.
- O aceite usa camadas inventadas, como os das outras frentes, para dar o mesmo resultado sempre e rodar sem a ROM. A
  camada da ROM é conferida por `remake_letter_layer` e pelas imagens.

## Verificação

- `ctest --preset dev -R remake_letter_layer` (com a ROM): registros, remetentes, lutas e preços.
- `ctest --preset dev -R "remake_core_(mail|titles|save)"`: as regras, com números inventados.
- `ctest --preset dev -R remake_godot`: a ponte, a caixa e a fazenda.
- `ctest --preset dev -R remake_mail_acceptance`: do título, só com o controle: recebe, vende, vence um desafio, deixa a
  carta do President na caixa, fecha e reabre; duas passadas.
- `ctest --preset dev -R remake_mail_shots` (com a ROM): as imagens em `build/mail/shots/`.

## O que falta

As cartas que dependem do que o remake não tem: aniversário, doença, fuga, ingresso livre, Digimon de presente e os itens
de cuidado achados.
