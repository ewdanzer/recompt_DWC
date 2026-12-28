# Desenho — As cartas e os desafios

Frente "cartas e desafios" da fila pós-fatia (`docs/plano-remake-hd2d.md`). Fica sobre a batalha, o campeonato, a caça e
a loja. Escolhida em 2026-12-26, com a autonomia que você me deu. As regras do original estão em `docs/rom-facts.md`,
"Cartas (`ov018`)".

## Por que

A fazenda hoje só muda quando o jogador age. No original, as cartas trazem o mundo até ela: um veterano dá dicas, rivais
desafiam, colecionadores querem comprar um Digimon, e o President aparece quando você vence o campeonato. É a última
luta do jogo, e hoje o remake termina sem ela.

## O que entra

1. **A caixa de cartas**: até 4, cada uma com prazo (360 minutos do jogo). A quinta se perde.
2. **A carta do dia**: a da estação no primeiro dia dela; nos outros, 1 em 25 é uma conversa e o resto são as dicas em
   ordem.
3. **O aviso de dia de título ou evento**, das 7:00 às 15:00.
4. **As cartas da primeira vez**: fome, estresse, ferimento, beira da morte, evolução, ovo e capacidade.
5. **As ofertas de compra** de um Digimon, nos horários e com os preços do original.
6. **Os desafios** dos cinco rivais, das 13:00 às 18:00, com os times e prêmios do original.
7. **O President**, logo depois do campeonato e de novo no começo de cada estação.

## O que fica de fora

- **Aniversário**: o núcleo não lê o relógio do sistema, e o jogo não sabe a data de nascimento do jogador.
- **Doença, fuga, ingresso livre e o controle de um Digimon**: o remake não tem nenhum deles.
- **"Achou proteína, remédio ou curativo"**: não têm uso no remake. As outras conversas continuam.
- **Dicas falsas aqui** (corda, caneta, troca de gaiola, comida estragada e outras): a lista fica em
  `remake/data/remake/letters.json`, só com os números dos registros. O contador as pula.
- Os registros que ninguém manda. (Os Digimon de presente vieram depois: abaixo, "Presente por vencer um time famoso".)
- **Trocar o campo** antes de um desafio: vale o sorteado.

## Abordagens

- **A (escolhida): regras de cartas num módulo próprio do núcleo** (`mail`), que envolve o passo da fazenda minuto a
  minuto e reage aos acontecimentos. `Farm::step` não muda, então as conferências contra o original continuam valendo.
- B: as cartas dentro de `Farm::step`. Junta tudo, mas mexe no trecho conferido com o port e obriga cada teste a
  carregar a camada nova.
- C: as cartas em GDScript. Rápido, mas sairia do save e dos testes do núcleo.

## Dados

- Camada nova `letters.json`, extraída da ROM do jogador: remetentes, registros (texto, remetente, prazo, forçada,
  anexo), o preço base das espécies e o estágio exigido por rank.
- `titles.json` ganha `challenges`: as lutas 101 a 151, com nome, descrição, prêmio e time.
- `LAYER_FORMAT` e `kBaseLayerExtractor` passam a 8.
- Nenhum texto do jogo entra no repositório. As cartas aparecem em inglês, como os nomes dos portões e dos títulos. As da
  primeira vez citam curativo e remédio, que o remake não tem: para elas há textos nossos, em português e inglês
  (`LETTER_82` em diante, em `ui.csv`).

## Regras do remake

- **Sorteio**: o gerador da fazenda (`Farm::rng`), só quando a carta depende de sorte.
- **Fora da base** (luta, caça) os prazos não correm e não há sorteio de hora cheia. Na volta chegam a carta do dia, as
  da primeira vez, a oferta depois do título e a do President. (Inventado.)
- **Fila vazia** para ofertas e desafios: sem contar a carta forçada já lida, para o President em espera não parar tudo.
- **A marca da primeira vez** é gravada ao ler, como no original.
- **Fome** é saciedade abaixo de 3 e **estresse** é 90 ou mais, como no original (docs/rom-facts.md, "Saúde e estresse"; os
  limites desta frente eram inventados, 0 e 50). A carta 84, da doença, veio com o cuidado completo.
- **Oferta**: nunca por um ovo, nem quando só há um Digimon, e vender o último é recusado. Sem isso o jogador poderia ficar
  sem nada. A carta some se o Digimon virar ovo. Depois de um título, o Digimon pedido é sorteado entre os que lutaram.
- **Desafio**: a carta fica até a luta terminar; ganhar ou perder a tira. Voltar da escolha do time não gasta a carta.
- **President**: a carta chega quando a classificação é a de campeão e ela ainda não foi lida. Um save antigo de campeão
  também a recebe. A revanche vem às 12:00 do primeiro dia de cada estação.

## Na tela

- **Botão "Cartas (n)"** na fazenda, ao lado da loja (tecla C, ombro esquerdo no controle). Uma linha avisa quando chega
  uma carta e de quem.
- **A caixa**: à esquerda, as cartas com remetente, "nova" e o prazo; à direita, o texto, o que ela traz e os botões. Mostrar
  o texto é ler. O relógio espera enquanto ela está aberta.
- **Botões**: "Certo" tira uma carta comum; "Receber" pega o dinheiro; "Vender por n bits" e "Recusar"; "Escolher o time" e
  "Recusar". A na lista leva ao botão, então nada se vende com um toque só.
- **Fechar** a caixa tira as comuns já lidas. As que pedem resposta ficam até o prazo.
- **Aceitar o desafio** abre a página de time do menu de lutas, com os rivais e o prêmio.
- **A carta do President** abre a caixa sozinha, quando nenhum outro menu está aberto.

## Save

Versão 6: `farm.mail` com as cartas, as marcas da primeira vez, o contador das dicas e os dias da última carta e do último
aviso. A migração da 5 põe a caixa do jogo novo.

## Pronto quando

- O teste da camada confere 200 registros, 12 remetentes, 51 lutas e o preço de cada espécie contra a ROM.
- Os testes do núcleo cobrem cada remetente, o prazo, a fila cheia, a venda e o President.
- O aceite em Godot, com a ROM: uma carta chega, o jogo fecha e abre com ela, um desafio é aceito, lutado e pago.
- As imagens da caixa são conferidas a olho.

## Presente por vencer um time famoso

No original, oito times de três, enfrentados por senha, rendem uma carta com um Digimon. No remake a senha é o código de time, então
eles valem na **Luta com amigo**.

- Os oito times e os presentes são os do original (`remake/data/remake/letters.json`, `gifts`). A ordem dos três não importa aqui: quem
  cola um código não a escolhe.
- Vencer manda a carta (109 a 116), que se abre sozinha e espera a resposta. **Receber** põe o Digimon na fazenda, com a ficha de quem
  chega da caça; **Recusar** a joga fora, e o time pode ser vencido de novo.
- Não vem carta se um Digimon daquela espécie já mora na fazenda (regra do original) nem com a caixa cheia.
- Sem lugar na fazenda, a carta espera (inventado: o original não a manda). Despedir-se de alguém abre o lugar.
- **Como se descobre:** a página da luta com amigo diz quando o time colado é famoso e quem ele traz; e o Database, na página de uma
  espécie já vista que vem assim, diz quais três vencer.
- O registro 113 traria um ovo; aqui o Digimon já chega nascido, com um texto nosso.
- Um código inventado, com um time fraco, também serve. É um jogo de um jogador só, sem placar, e conferir a força recusaria times
  honestos; fica assim.
