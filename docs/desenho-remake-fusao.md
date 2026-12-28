# Evolução por fusão — desenho

Proposta P3 de docs/plano-remake-hd2d.md, seção 5, no espírito do DNA de *Cyber Sleuth*. É invenção do remake.

## Para quê

Hoje cada Digimon segue sozinho. A fusão dá um motivo para criar dois com cuidado: juntos eles viram um só, melhor que os dois.
A ROM não tem as fusões clássicas (nem Omnimon nem Paildramon), e espécie sem imagem só apareceria com um pacote de arte. As
receitas levam, então, a formas que o jogo já tem. Uma delas, o Cockatrimon, nenhuma evolução alcança.

## Regra

- Uma **receita** diz duas espécies do mesmo estágio e a forma do estágio seguinte. São 15, em `remake/data/remake/fusions.json`.
  As duplas são invenção minha, pelo tema.
- **Quem pode:** os dois com vínculo 50 ou mais, sem ferimento nem doença, fora da enfermaria. O rank precisa permitir o estágio,
  e a forma nova precisa caber na fazenda, já sem os dois.
- Quem joga escolhe **quem fica**. Ele muda de forma no seu cercado, com a sua natureza e o seu plano de treino; o outro sai.
- **O que o novo leva:** em cada atributo, o melhor lugar entre os dois na faixa da espécie de cada um; as maiores afinidades,
  a maior geração, a maior personalidade (que cai pela metade, como em toda evolução) e a média dos vínculos. Se quem fica não
  tinha um golpe herdado, leva um golpe do outro. HP e TP cheios.
- Não pede os requisitos do guia nem conta como caminho percorrido: os números do guia continuam escondidos.
- **Não tem volta:** a tela pede para confirmar.
- Nenhum sorteio novo além do da evolução. O save não muda.

## Na tela

Guia de evolução, botão **Fusões**: à esquerda as receitas (a forma é "???" até ser vista), à direita quem fica, quem se junta e o
porquê quando não dá. Esquerda e direita trocam entre os seus Digimon da espécie. A fazenda
espera com a tela aberta, para sair exatamente a fusão mostrada.

## Receitas em pacotes

O campo `fusions` do `pack.json` (remake/packs/README.md, "Fusões") traz receitas a mais, com espécies que o jogo já tem. Entram depois das
do jogo; na mesma dupla vale a primeira. A que o jogo não pode usar (espécie
desconhecida, estágios que não seguem, forma sem dados de luta) fica de fora com aviso, sem derrubar o pacote; uma dupla repetida no
próprio `pack.json` é erro de quem o fez e o recusa inteiro. O save não guarda de onde veio uma
fusão. Uma forma que só um pacote alcança conta no total do Database enquanto ele está ligado, ou se já foi vista.

## Caminhos considerados

| Caminho | Contra | Decisão |
|---|---|---|
| Espécies novas (Omnimon, Paildramon) | Sem imagem na ROM: seriam silhuetas | Não; um pacote pode trazer receitas e arte depois |
| Qualquer dupla do mesmo estágio | Pula os requisitos de toda evolução, e o mistério some | Não |
| Lista curta de receitas | Poucas duplas | **Escolhido**: vira um objetivo |

## Fora

Desfazer a fusão; fundir na caça ou na luta. A luz na fazenda, a mesma da evolução, veio depois.
