# Desenho — Códigos de time em texto

Item P3 da tabela "Senhas de luta" (docs/plano-remake-hd2d.md, seção 5). O original troca senhas e luta pela rede; o
remake troca um texto, sem servidor.

## O que o jogador faz

- No menu de lutas, a linha **Luta com amigo** (antes da luta de treino) existe todos os dias, a qualquer hora.
- A página mostra os seus Digimon e estratégias, o time do amigo, o campo e dois botões:
  - **Copiar o código do meu time**: os escolhidos (1 a 3), com as estratégias, vão para a área de transferência.
  - **Colar o código do amigo**: lê a área de transferência e mostra o time, ou diz por que não serve.
- Lutar começa a luta contra a cópia do time do amigo, comandada pelo jogo. O amigo não precisa estar jogando.

## Regras

- O código leva, por Digimon: espécie (o ID em texto), HP e TP máximos, os quatro atributos, os cinco AP, os dois SP, a
  estratégia e a natureza. Não leva nome de jogador, fazenda nem data.
- O rival entra com HP e TP cheios e sem a força da proteína.
- As regras do fim são as da luta de treino (tipo 5), só para o seu time: a luta e a vitória contam, com o cansaço e o
  ferimento em casa. Sem inscrição, prêmio, fama, título ou rank. Assim, um código inventado não rende dinheiro.
  A exceção são os times famosos (docs/desenho-remake-cartas.md, "Presente por vencer um time famoso").
- Quem entra: as recusas da luta livre (estágio 2 ou mais, saudável, acordado).
- O time colado fica guardado (abaixo, "Times guardados"). O save não muda.
- Rever e Revanche funcionam. A revanche leva o mesmo time do amigo.

## Times guardados

Um código de três Digimon tem centenas de letras: digitá-lo no controle seria penoso. Em vez disso, cola-se uma vez só.

- Todo código bom que se cola fica guardado, o mais novo primeiro, até 8; ao entrar o nono, o mais antigo sai. Colar de novo o mesmo
  o traz para a frente.
- Ao lado do campo, **Time guardado: 1 de 3** passa para o próximo.
- **Nome:** o campo ao lado guarda até 20 letras para o time da página. Colar de novo o mesmo código mantém o nome. Cancelar enquanto se
  escreve volta ao nome de antes.
- **Apagar:** com o foco no time guardado, a ação de remover (Delete, ou X no controle) duas vezes, ou o ✕ com o mouse. Fica na página o
  próximo time, ou nenhum.
- Com o jogo aberto de novo, a página já traz o último colado.
- Ficam em `friends.txt`, junto das configurações, um time por linha (o código e, depois de um tab, o nome), e valem para todas as fazendas. Um time com uma espécie
  que esta versão do jogo não conhece continua no arquivo, sem aparecer.

## O formato

`DWC1-` e base32 de Crockford (sem I, L, O, U) em grupos de 5 separados por `-`. Na leitura, maiúsculas, espaços, quebras de
linha e `-` não importam; `O` vale 0, e `I` e `L` valem 1. Até 2 000 caracteres.

Os bytes: a quantidade (1 a 3); por Digimon, o tamanho e o texto do ID, e os números em varint (AP em zigue-zague); no
fim, o CRC-32 do que veio antes, com o byte menor primeiro. O número depois de `DWC` é a versão do formato.

Recusas, nesta ordem: vazio; não é um código; versão mais nova; estragado (caractere, CRC, tamanho, valor fora dos
limites); espécie que este jogo não tem ou que não luta.

Limites: HP 1 a 9999; TP e atributos 0 a 9999; AP -9999 a 9999; SP 0 a 29; natureza 0 a 7. A escrita corta nos limites, para que
o código do próprio jogo sempre seja lido.

## Caminhos considerados

1. **Texto com o ID da espécie** (escolhido): serve também para espécies de pacotes, e o tamanho não atrapalha quem cola.
2. **O número da espécie na ROM:** código mais curto, mas as espécies novas do remake não têm número.
3. **A semente junto, para os dois verem a mesma luta:** pediria os dois times nos dois lados. Fica fora.

## Fora

Digitar o código com o controle; QR; nome do jogador; luta ao vivo.

## Plano

1. Núcleo: `core/team_code.*` (escrever e ler), `core/practice.*` (`can_friend`, `prepare_friend`, `finish_friend`).
2. Ponte: `team_code`, `read_team_code`, `can_friend`, `begin_friend`, a linha em `offers()`, fim e revanche.
3. Menu, resultado e textos. 4. Suíte, revisão, notas e commit.
