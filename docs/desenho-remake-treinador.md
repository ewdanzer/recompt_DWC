# Desenho — O treinador da rotina

O que faltou da "Fazenda que cresce" (docs/plano-remake-hd2d.md, seção 5, P2): instalações que treinam os Digimon enquanto
você caça. Fica sobre a rotina (docs/desenho-remake-rotina.md).

## O que o jogador faz

- **Loja, aba Fazenda, "Rotina da fazenda":** a terceira máquina, o **Treinador**, com três níveis: uma, duas e três sessões
  por dia (10:00; também 16:00; também 20:00). Preços 2000, 4000 e 8000 bits; ranks 0, 2 e 4.
- **Ficha, Treinar:** o botão **Treinar aqui todo dia** marca o cercado escolhido para aquele Digimon. Apertar de novo tira.
  A lista mostra qual é o do dia a dia. Sem o Treinador, o botão explica onde comprar.

## Regras

- Cada sessão é o mesmo treino do painel: os mesmos sorteios, ganhos, custos e recusas.
- A sessão pula quem o treino recusa (ovo, ferido, doente, na enfermaria, fraco, cercado guardado), quem está com saciedade 0
  e quem tem estresse 50 ou mais (há cercado que só cobra estresse, e a rotina não pode adoecer ninguém).
- Quem tem cansaço 30 ou mais descansa nessa sessão: perde 5 de cansaço em vez de treinar. Só o curativo tira o cansaço, e só
  de um ferido; sem o descanso, a rotina de um Digimon saudável pararia para sempre. O limite de 30 segura o risco de
  ferimento depois das lutas, que cresce com o cansaço.
- O plano continua marcado e volta a valer quando der.
- A ordem na mesma volta: limpeza, comida, treino.
- As sessões perdidas durante uma luta ou caça são feitas na volta, uma só, também com a noite no meio.
- O treino à mão continua sem limite por dia e é quem escolhe a hora: é o bônus de quem cuida de perto.
- O plano fica com o Digimon quando ele evolui. O ovo começa sem plano.
- A fazenda avisa uma vez por volta que houve treino. Pular não para por isso.

## Onde

`Routine.trainer` (0 a 3) e `Digimon.plan` (o ID do cercado, ou vazio). Save v12: migração sem treinador e sem planos.

## Caminhos considerados

1. **Uma máquina na loja e um plano por Digimon** (escolhido): usa a loja, as rondas e o painel que já existem.
2. **Treinar sozinho no cercado em que mora:** sem botão, mas quem mora num lugar pelo gosto treinaria o que não quer.
3. **Treino só durante a caça:** pediria saber quem saiu, e o relógio da fazenda ficaria com duas regras.

## Fora

Escolher horas; planos de vários cercados; parar numa meta; desenhar o Treinador no campo.
