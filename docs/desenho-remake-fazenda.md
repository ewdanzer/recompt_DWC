# Fazenda que cresce no remake — desenho

Cercados comprados na loja, onde os Digimon moram, com o que isso traz: lotação, contágio, companhia e gosto. Fatos do
original: `docs/rom-facts.md`, "Cercados e fazenda". Base: `docs/notes/{loja,cuidado,ciclo-treino}.md`.

## Por quê

Hoje a fazenda nunca muda: três instalações, todo Digimon no mesmo campo, e o dinheiro da loja acaba nos itens. O original
tem 35 cercados à venda e regras que fazem escolher quem mora com quem.

**Metas:** comprar, melhorar e pôr cercados no terreno; dar uma casa a cada Digimon; ver isso no campo; as regras do
original, visíveis antes de doerem. **Fora:** o quebra-cabeça de encaixe do original; treinar sozinho enquanto você caça (P2);
arte própria de cada cercado. **O que seria um fracasso:** um save de antes ficar pior sem aviso, ou um Digimon adoecer por
uma regra que a tela não mostra.

## Abordagens

1. Cercados como lista de compra, sem casa nem espaço: pequeno, mas nada do que depende de cercado entraria.
2. **Casa por Digimon e espaço contado em células (escolhida).** As regras do original cabem inteiras; o terreno vira uma
   conta (células livres), e o campo desenha os cercados em ordem.
3. O tabuleiro hexagonal do original: feito para a caneta, muita tela para pouca decisão.

## Regras

| Regra | Origem |
|---|---|
| Lotação, tamanho (lotação ÷ 2 células), famílias que gostam, preço, destravamento e melhoria de cada tipo | original |
| Espaço por rank, menos as 4 células da Sala de Espera, que não sai nem se compra; cada cercado, um só | original; sem encaixe é inventado |
| Só se treina num cercado que está no terreno. Comprado, ele entra se couber; senão fica guardado | original; entrar sozinho é inventado |
| Guardar um cercado manda quem mora nele, e a sujeira dele, para a Sala de Espera; quem descansa vai para outra enfermaria do terreno ou, sem outra, acorda | original; a sujeira e o acordar são inventados |
| Casa: qualquer cercado do terreno, mesmo cheio. Digimon novo mora na Sala de Espera | original |
| Depois de uma luta ele continua na casa (o original o manda para a Sala de Espera) | inventado: sem isso, seria refazer tudo a cada luta |
| Quem descansa está na enfermaria, não em casa: é lá que ele conta | inventado, segue o descanso que já existe |
| Lotação, aperto, solidão, companhia e contágio, com os contadores do original | original |
| O vínculo da companhia à noite é o de um dia, sem o ×12 do original | inventado: com ele, três noites enchem o vínculo |
| Reações com ritmo fixo no relógio do estágio: medroso +1 a cada 24 tiques, egoísta +1 a cada 56, preguiçoso −1 a cada 35, cercado de que gosta −1 a cada 78 | medido no original, onde é sorteio |
| A sujeira é do cercado: incomoda todos os que moram nele, e Limpar limpa o cercado inteiro | original; limpar tudo de uma vez é inventado |
| Zoo e Ranch: sem sujeira; com saciedade abaixo de 3, uma porção sai do estoque | original no que fazem; a hora e o gasto são inventados |
| Efeitos com tempo valem para quem mora no cercado (Hot Springs, Zoo, Ranch, enfermarias) | original |
| Descansar usa o cercado do terreno que dá mais HP por tique | inventado: no original se escolhe arrastando |

## Dados e save

- Camada 10: nomes certos dos tipos; `capacity` e `likes` nos cercados; `upgrade` na loja; 10 ranks, com `cells` e
  `cage_levels`.
- Save 8: `home`, `crowded`, `cramped`, `lonely`, `company` e `exposed` no Digimon; `cage` na sujeira; `placed` no cercado.
  Migração: `mini_ice` era a Sala de Espera, `mini_mountain` (a tampa) sai, tudo fica no terreno e todos moram na sala.

## A luz de quem muda de forma

Quem evolui, se funde ou sai do ovo fica por um instante dentro de uma coluna de luz, dourada (azul para quem nasce), que se afina
em menos de dois segundos. É desenhada por código (`remake/game/scripts/farm_glow.gd`), cobre só aquele Digimon e não pisca. Com um
menu aberto ela espera: a fusão é feita dentro de um. Uma forma ainda sem imagem extraída segura a
luz cheia até a imagem chegar. Quem muda de forma fica onde estava, e quem sai da fazenda não tira os outros do lugar.

## Tela

- **Loja**, aba nova **Fazenda**: os cercados à venda e os que se podem melhorar, com espaço, lotação, quem gosta e o que
  treina. Comprar compra ou melhora.
- **Cercados** (botão novo no HUD, tecla G, e no controle o ombro direito): à esquerda os cercados e a lotação; à direita o que ele
  faz, limpar, guardar ou pôr, e os Digimon: um toque muda a casa para o cercado escolhido.
- **Ficha**: linha "Casa" com o cercado, quantos moram e o que incomoda (lotado, apertado, sozinho, doente ao lado).

```
┌ Cercados · Espaço 4 de 10 ───────────────────────────┐
│ Sala de Espera  2/8 │ Playground (cabem 4)            │
│ Empty Lot       0/2 │ Agrada: Fera. Treina: Ataque... │
│ ▸Playground     1/4 │ Quem mora aqui:                 │
│ Mini Infirmary  0/2 │ [✓ Koromon] [Pagumon · Sala]    │
│ Gym   (guardado)    │ [Guardar]                       │
└──────────────────────────────────────────────────────┘
```

- **Campo**: 5 × 4 células de 4 × 3 m, as 20 do original. A Sala de Espera são as quatro do celeiro; os outros cercados
  ocupam as seguintes em ordem, com chão da cor do tipo, cerca baixa e placa. Cada Digimon anda no seu. A câmera recua até mostrar
  todas as células.

## A cargo de quem constrói

Cores do chão, tamanho da placa, textos exatos.

## Comida e sujeira no chão

Cada porção servida e cada sujeira aparece no cercado em que está, para se ver de longe quem precisa de cuidado: a carne é comida boa,
a carne esverdeada já estragou e o montinho é sujeira. São formas feitas por código (`remake/game/scripts/farm_mess.gd`), sem arte da
ROM.

- Cada cercado tem os seus lugares, 15 por célula. Cada coisa guarda o seu enquanto está no chão: o que fica não muda de lugar quando
  algo some, a comida estraga onde está, e nada encosta em outra coisa. O que passar dos lugares não é desenhado.
- A sujeira de um cercado sem ninguém também aparece.
- Quem come vai até a comida sem sair do cercado, mais depressa do que passeia, e fica ao lado dela até acabar. O passo
  até a comida acompanha o relógio (1×, 2×, 4× e ao pular o tempo), para ele chegar antes da primeira mordida. O passeio não
  acelera: a 4× a fazenda pareceria em pânico.
- Um clique na sujeira ou na carne estragada limpa aquele cercado inteiro, como o Limpar da ficha, e também um cercado sem ninguém, que
  a ficha não alcança. O cursor vira uma mão sobre o que se pode clicar. Entre a sujeira e um Digimon, vale o que está na frente. Com o
  controle, vale o Limpar da ficha ou o do menu dos cercados, que limpa o cercado escolhido, também sem ninguém; a lista diz quais
  têm sujeira.

## Despedir-se

Com a fazenda cheia, só a venda (que depende de uma carta) e a fusão abriam lugar. O original tem o "Release" na tela do fim da
caça, com os Digimon da fazenda (docs/notes/caca.md); aqui ele fica na ficha, a qualquer hora.

- O botão **Despedir-se** é o primeiro da ficha, longe do Fechar, onde a ficha abre. Ele pergunta antes, e a pergunta começa em
  "Continuar juntos": apertar o mesmo botão duas vezes não perde ninguém.
- O Digimon deixa a fazenda para sempre, sem dinheiro. As cartas que o queriam e a sua sujeira vão junto, a parceria da caça e a
  última luta guardada seguem com quem fica, e o save é gravado na hora.
- O único Digimon da fazenda não sai, como na venda, e ninguém sai durante uma luta, um torneio ou uma caça.
- No jogo recompilado o botão não aparece: a ficha só lê.

## O entorno

Fora da cerca há 44 árvores, arbustos e pedras (`remake/game/scripts/farm_woods.gd`), as mesmas peças do campo da caça, atrás e dos
lados; nenhuma fica na frente da câmera. Estão sempre no mesmo lugar, mudam de cor com a estação e ficam brancas com a neve, como o
telhado do celeiro. São só cenário.
