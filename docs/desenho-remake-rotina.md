# Rotina de cuidado — desenho

A proposta P2 "alimentador e limpeza que se compram e melhoram; o cuidado manual continua dando bônus"
(docs/plano-remake-hd2d.md, seção 5). Tudo aqui é inventado: o original só tem o Zoo e o Ranch, que já existem.

## Regras

- Duas máquinas para a fazenda toda: o **alimentador** e a **limpeza**. Cada uma vai do nível 0 (não tem) ao 3.
- Cada nível é uma ronda a mais por dia: 08:00; depois também 18:00; depois também 13:00.
- **Limpeza**: tira a sujeira e a comida estragada de todos os cercados. Vem antes da comida na mesma ronda.
- **Alimentador**: dá uma porção do estoque a cada Digimon em que cabem 2 pontos ou mais e que não tem comida no chão.
  O limite não é a fome (menos de 3), porque a noite nunca deixa a saciedade abaixo de 3: com ele, a ronda da manhã
  não serviria ninguém.
- Sem comida no estoque, o alimentador avisa, uma vez por ronda.
- A ronda que cai durante uma luta ou uma caça é feita na volta, uma vez só, também quando a noite passou no meio.
- **O que a mão ainda faz melhor**: carinho, proteína, remédio e curativo dão vínculo, força e personalidade; as máquinas
  não dão nada disso, e nenhuma compra comida.
- O Pular não para mais pela sujeira de quem tem a limpeza.

| Nível | Rank | Alimentador | Limpeza |
|---|---|---|---|
| 1 | 0 | 1 500 | 1 000 |
| 2 | 2 | 3 000 | 2 000 |
| 3 | 4 | 6 000 | 4 000 |

## Onde

- Núcleo: `remake/core/routine.{hpp,cpp}`; a ronda entra em `Farm::step` e em `back_at_base`.
- Loja, aba Fazenda, no fim: prateleira "Rotina da fazenda".
- Save v11: `routine: {feeder, cleaner}`; as fazendas de antes começam sem máquinas.

## Ligar e desligar

Para guardar a comida ou cuidar à mão por uns dias, cada máquina comprada pode ser pausada. Na loja, na linha dela, esquerda pausa
e direita volta a ligar (ou os botões ao lado do preço); a linha mostra "Em pausa".
Um aperto vale para uma máquina só: segurar para o lado não pausa as outras ao descer a lista, e o analógico meio torto também não.

- Em pausa ela não faz ronda nenhuma, nem a perdida durante uma luta ou caça, e nada é cobrado depois. O nível fica, e dá para
  melhorá-la assim mesmo.
- Com a Limpeza em pausa, o Pular volta a parar na sujeira. Com o Treinador em pausa, o painel de treino avisa; os planos ficam.
- Save v13: `routine.off`, a lista das que estão em pausa; nas fazendas de antes, nenhuma.

## No campo

Cada máquina comprada aparece ao lado do celeiro, no canto da Waiting Room por onde nenhum Digimon anda: o depósito com o cocho, a
lixeira com a vassoura e o boneco de treino. Três luzes num poste mostram o nível; em pausa, ficam apagadas. São caixas feitas por
código (`remake/game/scripts/farm_machines.gd`), sem arte da ROM.

Na hora da ronda ela se mexe por uns dois segundos: a tampa do depósito abre e fecha, a vassoura varre, o boneco balança. A hora vem
do relógio da fazenda, então ela se mexe também quando não havia nada a fazer. A ronda que passou há mais de uma
hora de uma vez só (uma caça longa, a noite) não é mostrada.

## Descartado

- Uma máquina por cercado: mais compras e uma tela a mais para o mesmo efeito.
- O alimentador comprar comida sozinho: gastaria dinheiro sem o jogador ver.
