# Herança no renascimento — desenho

Proposta P2 de docs/plano-remake-hd2d.md, seção 5 ("Morte que apaga tudo"). Tudo aqui é invenção do remake: no original o ovo só
guarda a geração e a natureza (docs/rom-facts.md, "Evolução").

## Para quê

Hoje, quando o prazo acaba ou o Digimon morre sem cuidado, sobra um ovo que começa do zero. O treino de dias some. Com a
herança, a volta a ovo continua custando a forma e o nível, mas a linhagem melhora.

## Regra

- **Atributos.** Para cada um dos 11 (HP, TP, ataque, defesa, sabedoria, velocidade e os cinco AP), conta onde o Digimon estava na
  faixa da espécie dele: 0 no mínimo, 1 no máximo. O ovo herda **um quarto** dessa posição. O bebê nasce nessa posição na faixa
  da espécie nova (arredondada ao mais próximo), em vez de no mínimo.
- A evolução já conserva a posição na faixa (`evolve`), então a vantagem acompanha a vida toda sem regra nova.
- **Não acumula sem limite**: a posição vai de 0 a 1, e a herança, de 0 a 25 %, em qualquer geração. O treino sempre pesa mais.
- **Golpe.** O ovo herda um golpe de apoio (SP): o primeiro que era do próprio Digimon e, se ele não tinha nenhum, o que ele mesmo
  herdou. Os SP são sorteados a cada evolução; o herdado entra no lugar do segundo (ou no vazio) sempre que o sorteio não o traz.
- Vale igual para o prazo vencido e para a morte por falta de cuidado: perder a forma já é o castigo.
- As faixas do bebê são curtas (11 a 15 pontos fora do HP): menos de uns 4 % não chega a mudar um ponto.
- Nenhum sorteio novo: a sequência do gerador é a mesma.
- Espécie desconhecida ou sem os dados da ROM: não há faixa, e os atributos não passam; o golpe passa.

## Caminhos considerados

| Caminho | Contra | Decisão |
|---|---|---|
| Somar um valor fixo por atributo | Exige equilibrar por estágio e cresce a cada geração | Não |
| O jogador escolhe o que herdar | Mais uma tela, e a volta a ovo acontece com o relógio correndo | Não agora |
| Posição na faixa, um quarto | Um bebê quase não mostra a diferença; ela aparece ao evoluir | **Escolhido** |

## Na tela

- Ficha do ovo: linha **Herança**, com a média e o golpe; a dica lista os atributos.
- Ficha do Digimon que herdou um golpe: a mesma linha, só com o golpe.
- O aviso da volta a ovo não muda: nem sempre há herança, e a ficha do ovo diz qual é.

## Save v9

Cada Digimon ganha `legacy` (11 números de 0 a 1000, em milésimos da faixa, na ordem HP, TP, ataque, defesa, sabedoria, velocidade,
fogo, gelo, trovão, luz, trevas; só no ovo) e `legacy_sp` (0 a 29, 0 nenhum). Um save v8 recebe zeros.

## Plano

1. Núcleo: `lose` calcula, `hatch` aplica, `evolve` mantém o golpe; testes em `test_evolution.cpp`.
2. Save v9: esquema, leitura, escrita, migração; testes em `test_save.cpp`.
3. `FarmCore.snapshot`: `legacy` e `legacy_move`; a linha na ficha; testes em `test_status_menu.gd`.
4. Suíte, imagem da ficha do ovo, notas, revisão, commit.

## Atenção

- Um ovo de antes do v9 choca como sempre.
- Um Digimon no máximo da faixa, ou acima dela, herda 25 %, nunca mais.
- Uma faixa de um valor só (mínimo igual ao máximo) não divide por zero.
- O ovo perdido de novo não existe: ovo não tem prazo; mesmo assim a herança de um ovo não se perde.
- O golpe herdado sobrevive a várias evoluções e a estágios sem golpes.
