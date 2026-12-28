# Database — desenho

O Database do original é um menu da base; o plano (docs/plano-remake-hd2d.md, seção 5) o cita junto com o guia. No remake ele é
um álbum: o que já viveu na sua fazenda, e quanto falta.

## Regra

- **Conta** toda espécie que uma fazenda pode ter: as do Baby I em diante com um caminho até elas (evolução ou fusão), e qualquer
  outra já vista. Ficam de fora os Digitama, que são todos "o ovo", e os Oremon, bonecos sem golpes nem caminhos. São 216 com a ROM
  e as receitas do repositório, e todas são alcançáveis.
- **Vista** quer dizer o mesmo que no guia: nasceu, evoluiu, veio de uma fusão ou foi capturada nesta fazenda. Ver um selvagem na
  caça não basta.
- Cada espécie vista diz o atributo, a família e quantos dos seus caminhos já foram percorridos. Das outras só aparecem a silhueta
  e "???": o Database não conta nada que o guia esconda.
- Há prêmios pelas espécies vistas (abaixo, "Prêmios").

## Na tela

No guia de evolução, botão **Database**, ao lado de Fusões. Uma página por estágio, trocada na linha de cima com esquerda e direita;
embaixo, a grade com imagem e nome; no pé, os dados da escolhida. Escolher uma vista abre os caminhos dela no guia, e Voltar
retorna de lá à espécie de onde o guia partiu. A fazenda espera com a tela aberta.

## Onde vive

Embaixo dos dados de uma espécie vista, os portões da caça em que ela aparece, na ordem da tela de portões, com a hora e as estações
só quando não é em todas. São as listas da ROM, que a caça sorteia; as chances não são ditas. Os portões fechados também aparecem: a
tela da caça já mostra o nome deles e o que os abre. Das espécies não vistas nada se diz.

## Achar uma espécie

Uma linha acima dos estágios, com dois campos:

- **Mostrar**: todas, só as vistas, ou as que têm caminhos por percorrer (vistas, com algum caminho que esta fazenda ainda não
  seguiu). Confirmar troca. Os estágios sem nenhuma saem da volta das páginas.
- **Busca** por um pedaço do nome, em todos os estágios de uma vez, com o Mostrar por cima. Só acha as vistas: uma busca que
  mostrasse "???" contaria o que o Database esconde. No controle, Confirmar começa a escrever (o teclado é o do sistema, como o do
  Steam Deck). Cancelar com algo escrito limpa a busca; de novo, fecha.

O título continua contando a fazenda toda, e os dois campos voltam ao começo quando o Database abre de novo.

## Prêmios

O original não dá nada pelo Database; isto é do remake.

| Espécies vistas | Bits |
|---:|---:|
| 10 | 2 000 |
| 25 | 5 000 |
| 50 | 15 000 |
| 100 | 50 000 |
| 150 | 100 000 |
| todas | 300 000 |

- Um de cada vez, na ordem, e cada um uma só vez por fazenda. O último vale o mesmo que ganhar o campeonato.
- É preciso ir buscar: o botão do prêmio fica ao lado de Voltar e diz o próximo. Com um à espera, o botão do Database no guia diz
  "Database (prêmio)". Depois do último, o botão some.
- Uma fazenda antiga que já viu muitas recebe todos os que alcançou, um por vez.
- Se o jogo tiver menos espécies do que um degrau pede (um pacote de dados menor), o degrau é pulado; o de todas fica. Quem o recebe
  assim não volta aos pulados.
- O save guarda quantos já foram dados (`guide.prizes`, versão 14). Uma espécie nova que entre depois não devolve o prêmio de todas.

Só bits, e não itens: um item escolhido por nós furaria a ordem em que a loja os libera por rank e título.

## Caminhos considerados

| Caminho | Contra | Decisão |
|---|---|---|
| Botão na fazenda | O oitavo botão da fileira | Não |
| Lista única das 216 | Longa demais para o controle | Não |
| Páginas por estágio, dentro do guia | Dois passos a partir da ficha | **Escolhido** |

## Fora

As descrições do original; prêmios por caminhos percorridos.
