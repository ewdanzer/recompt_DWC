# Personalidade que puxa a evolução — desenho

Proposta P2 de docs/plano-remake-hd2d.md, seção 5, no espírito do carma de *Digimon Survive*. É invenção do remake: no original só a
natureza (que não muda) marca o temperamento, e ela não entra na evolução.

## Para quê

Hoje a evolução depende de contadores que o treino enche. O modo de tratar o Digimon não pesa. Com a personalidade, quem luta muito
e quem cuida muito chegam a formas diferentes com o mesmo treino. Em 101 das 178 origens com caminhos na ROM os destinos têm
atributos (vírus, vacina, dados) diferentes, então a escolha existe em mais da metade delas.

## Regra

Cada Digimon tem dois valores, de 0 a 100: **bravo** e **manso**.

| O que acontece | Bravo | Manso |
|---|---|---|
| Luta vencida | +8 | |
| Luta perdida | +4 | |
| Treino com cansaço 50 ou mais | +4 | |
| Carinho recebido até o fim | | +6 |
| Curativo ou remédio que funciona | | +8 |

- O que passa de 100 num valor é tirado do outro: uma vida longa não enche os dois.
- **Tendência**: bravo (puxa para **vírus**) com bravo ≥ 40 e 20 ou mais acima do manso; manso (puxa para **vacina**), ao contrário;
  **equilibrado** (puxa para **dados**) com os dois ≥ 40 e menos de 20 entre eles; sem isso, nenhuma.
- **Puxar**: num caminho que não é o padrão, cujo destino tem o atributo da tendência, os mínimos de afinidade e de batalhas caem
  para três quartos (arredondados para cima). Vale só quando nenhum caminho cumprido pelo preço normal pode ser seguido agora.
- Um caminho já cumprido nunca é trocado por outro. O puxado pode chegar antes de um que ainda falta cumprir. Sem tendência, tudo é como no original, e as comparações com ele seguem valendo.
- Ao evoluir, os dois caem pela metade. O ovo começa do zero.
- Nenhum sorteio novo.

## Caminhos considerados

| Caminho | Contra | Decisão |
|---|---|---|
| Mudar a natureza com o trato | Ela decide obediência, raiva e gosto pelos cercados: mudaria a luta e a fazenda | Não |
| Caminhos novos só da personalidade | Exige escolher destinos para 178 origens à mão | Não agora |
| Desconto e preferência pelos atributos | A preferência tornava alguns caminhos impossíveis (um Koromon manso nunca chegaria a Vmon) | Não |
| Só o desconto | Não ajuda origens com um só atributo | **Escolhido** |

## Na tela

- Ficha: linha **Personalidade** ("Bravo 48 · Manso 12"), com a tendência; a dica diz o que mexe nela e para onde puxa.
- Guia: o caminho puxado mostra "Combina com ele" e os mínimos já com o desconto. Só aparece se o destino já foi visto, para o guia
  não entregar o atributo de uma forma desconhecida.

## Save v10

`fierce` e `gentle` (0 a 100) em cada Digimon. Um save v9 recebe zeros.

## Plano

1. Núcleo: `personality.hpp/.cpp`; os cinco acontecimentos; `decide`, `evolve`, `guide_view`; testes em `test_personality.cpp`.
2. Save v10: esquema, leitura, escrita, migração.
3. Ponte e telas: ficha e guia.
4. Suíte, oráculos, notas, revisão, commit.

## Atenção

- O carinho interrompido (noite, ou uma luta) não conta; o de um doente conta.
- As lutas da caça não contam, como já não contam nas batalhas da ficha.
- Um caminho puxado que o rank ou o espaço barra não conta: vale a decisão de sempre.
- Num destino não visto, o guia marca o requisito cumprido com desconto, mas esconde o número: ele entregaria o atributo.
- Espécie sem atributo ou com "livre" nunca é puxada.
- Um contador de afinidade negativo não cumpre nada com o desconto.
