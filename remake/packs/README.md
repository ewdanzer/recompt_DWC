# Pacotes de arte

Um pacote troca a arte de um Digimon, dá arte a um Digimon que a ROM não tem, troca as músicas ou traz fusões novas. O jogo acha a arte pelo ID da
espécie (`botamon`, `koromon`, `oremon_224`…; regra dos IDs em `docs/notes/especies-save.md`). Nenhum pacote entra
no git.

## Instalar

No título, *Opções → Pacotes de arte*: **Instalar .zip** (ou arraste o `.zip` para a janela), ligar e desligar com Confirmar, e
mudar a ordem com esquerda e direita. Vale o de cima. O `.zip` tem o `pack.json` na raiz ou dentro de uma única pasta; dele só
saem o `pack.json`, os arquivos que ele lista e o relevo e o brilho dessas espécies. Abaixo da lista aparecem
retratos do pacote em foco. Delete, ou X no controle (trocáveis em *Controles*), duas vezes, manda o pacote para a lixeira do sistema.

## Onde ficam

Cada pacote é uma pasta dentro de `packs/`, na pasta de dados do jogo:

| Sistema | Pasta |
|---|---|
| Linux | `~/.local/share/godot/app_userdata/DWC Remake/packs/` |
| Windows | `%APPDATA%\Godot\app_userdata\DWC Remake\packs\` |

- As pastas são lidas quando a fazenda abre.
- A ordem e os desligados ficam em `packs/.packs.json`. Sem esse arquivo, vale a ordem alfabética das pastas.
- Pastas cujo nome começa com `.` e arquivos soltos em `packs/` são ignorados.

## Estrutura

```
meu_pacote/
  pack.json
  species/<id>/albedo.png     a folha com as células da espécie
  species/<id>/anim.json      onde estão as células e como elas se animam
  species/<id>/normal.png     opcional: o relevo, para a luz modelar o sprite
  species/<id>/emissive.png   opcional: o que brilha no escuro
  music/<ID>.ogg              uma música, no lugar da original
```

O Digimon é desenhado virado para a esquerda, como nas folhas do original; o jogo o espelha quando ele vai para a direita.

## Relevo e brilho

Os dois são opcionais, cada um por si, e não entram no `pack.json`: basta o arquivo estar na pasta da espécie. Têm o mesmo
tamanho em pixels do `albedo.png` e as células nos mesmos lugares.

- **`normal.png`**: um mapa de normais na convenção do Godot (OpenGL, Y para cima): vermelho para a direita da folha, verde para
  cima, azul para a frente. Onde não há relevo, a cor é `(128, 128, 255)`. Quando o Digimon se vira, o jogo vira o relevo junto.
- **`emissive.png`**: a luz própria de cada ponto, somada à do lugar. Preto não brilha, nem o que é transparente.

Valem na fazenda, na luta e na caça; os retratos dos menus mostram só o `albedo.png`.

## `pack.json`

```json
{
  "format": 1,
  "name": "Luz Suave",
  "version": "1.0",
  "author": "Alguém",
  "license": "CC-BY-4.0",
  "species": ["botamon", "koromon"],
  "music": ["SEQ_U_06"],
  "fusions": [{"a": "koromon", "b": "tokomon", "to": "agumon"}]
}
```

| Campo | Regra |
|---|---|
| `format` | `1`. Um formato mais novo é recusado com o aviso de que o jogo é mais velho que o pacote |
| `name`, `version`, `author`, `license` | texto obrigatório, de 1 a 200 bytes, sem caracteres de controle |
| `species` | os IDs que o pacote cobre, cada um uma vez, de até 64 bytes. Um ID que o jogo não conhece é aceito, mas só aparece se uma espécie com esse ID existir |
| `music` | as músicas que o pacote troca, cada uma uma vez (ver "Música") |
| `fusions` | receitas de fusão a mais, cada dupla uma vez (ver "Fusões") |

Dos três últimos, basta um. Não há outros campos. Esquema: `remake/data/schema/pack.schema.json`.

## `anim.json`

É o mesmo formato que o `remake-extract` grava para os sprites da ROM (esquema: `remake/data/schema/anim.schema.json`):

```json
{
  "scale_hd": 4,
  "cells": [{"x": 0, "y": 0, "w": 16, "h": 16, "origin_x": 8, "origin_y": 12}],
  "animations": [{"frames": [{"cell": 0, "duration": 8}]}]
}
```

- **Texel**: as células são medidas em texels do sprite original, e um texel ocupa 1/32 m no mundo.
- **`scale_hd`**: quantos pixels do `albedo.png` cabem em um texel, de 1 a 16. Uma arte desenhada 8× maior que o
  original usa `8` e fica do mesmo tamanho na fazenda.
- **`x`, `y`, `w`, `h`**: o retângulo da célula, em texels; no `albedo.png` ele fica multiplicado por `scale_hd`.
- **`origin_x`, `origin_y`**: o ponto da célula que pisa no chão, contado do canto superior esquerdo. Pode cair fora
  da célula.
- **`animations`**: cada animação lista quadros. Cada quadro tem uma célula e uma duração em quadros de 1/60 s.
  A fazenda toca a primeira animação.

## Montar a folha

O jogo monta o `albedo.png` e o `anim.json` de uma espécie a partir de imagens soltas, uma por quadro:

```bash
./dwc-remake.x86_64 --headless -- --make-art desenhos/koromon meu_pacote/species/koromon --scale 4
```

- **Lado:** desenhe o Digimon virado para a esquerda, como as folhas do original; o jogo o espelha quando ele vai para a direita.
- **Nome de cada imagem:** `<pose>_<número>.png`. As poses são `idle`, `walk`, `attack`, `special`, `hurt`, `down` e `win`; só a `idle` é
  obrigatória. Uma pose que falta usa a `idle`, e a `special` usa a `attack` quando ela existe. A fazenda toca a `walk`, ou a `idle` sem ela.
- **Tempo:** cada quadro fica 8/60 s. Para outro, ponha `@` e os sessenta avos depois do número: `idle_2@20.png`.
- **Tamanho:** todas as imagens têm o mesmo tamanho em pixels, com o fundo transparente. O pé fica no meio da largura, na linha mais
  baixa dos quadros `idle` com um ponto ao menos meio opaco (uma sombra leve não conta); assim, um quadro desenhado mais alto fica no ar. A sobra transparente é cortada.
- **`--scale`:** o `scale_hd`, de 1 a 16; sem ele, 4.
- **Relevo e brilho:** `idle_1.normal.png` e `idle_1.emissive.png`, do mesmo tamanho, para os quadros que os têm.
- A arte que já está na pasta de destino só é trocada com `--replace`. Um relevo ou brilho que estava lá e que nenhum quadro traz fica,
  com um aviso. Se alguma imagem está errada, o jogo diz quais e não grava nada.

Falta pôr a espécie no `pack.json` e conferir com `--check-pack`.

## Música

Cada ID de `music` tem um arquivo `music/<ID>.ogg` (Ogg Vorbis, até 64 MiB), que toca no lugar da música da ROM e repete
inteiro. Vale o primeiro pacote, na ordem da lista, cujo arquivo abre; se nenhum abre, toca a da ROM.

| ID | Onde |
|---|---|
| `SEQ_N_01` | título |
| `SEQ_U_06` | fazenda |
| `SEQ_U_21` | loja |
| `SEQ_N_05` | lutas do dia e fim da caça |
| `SEQ_N_03` | escolha do portão |
| `SEQ_N_06` `SEQ_N_07` `SEQ_N_08` `SEQ_U_08` `SEQ_U_10` `SEQ_U_11` `SEQ_U_12` `SEQ_U_13` | caça, conforme o portão |
| `SEQ_N_04` `SEQ_N_09` `SEQ_N_10` `SEQ_N_11` `SEQ_N_12` `SEQ_U_15` `SEQ_U_16` | luta, conforme a arena; a `SEQ_N_10` também na luta da caça |
| `SEQ_N_15` / `SEQ_N_14` | luta ganha / perdida |
| `SEQ_N_16` / `SEQ_N_13` | campeão / créditos |

## Fusões

Cada receita de `fusions` diz duas espécies do mesmo estágio, `a` e `b`, e a forma do estágio seguinte, `to`. Elas entram na tela de
Fusões depois das do jogo e seguem as mesmas regras (vínculo, saúde, rank e espaço).

- Uma dupla só tem uma forma: valem primeiro as receitas do jogo, depois as dos pacotes ligados, na ordem da lista.
- Um pacote não cria espécies: as três precisam existir no jogo, e a forma precisa ter dados de luta (`oremon_224` a `oremon_227` não têm).
- Uma receita com uma espécie que o jogo não tem, com uma forma que não luta, com ovos ou com estágios que não seguem fica de
  fora, com aviso na fazenda. O resto do pacote vale.
- Já um `pack.json` com uma dupla repetida, uma espécie com ela mesma ou mais de 1000 receitas é recusado inteiro.
- Ligar ou desligar o pacote vale na próxima fazenda. Sem ele, as receitas saem; quem já se fundiu continua como está.

## Que arte aparece

Para cada Digimon, nesta ordem:

1. O primeiro pacote ligado, na ordem da lista, que tem a espécie e cujos arquivos passam nas verificações.
2. A ampliação local do sprite da ROM (xBRZ 4×, feita no primeiro uso).
3. O sprite original da ROM, sem ampliação, quando falta a ampliada.
4. Uma silhueta escura.

## O que é recusado

Um pacote vem de terceiros. O jogo lê dele só PNG, JSON e Ogg, e nada num pacote roda como código. Recusa:

- JSON fora da regra estrita do remake: sem comentários, frações, chaves repetidas, texto depois do objeto ou UTF-8
  inválido;
- `pack.json` ou `anim.json` com mais de 1 MiB, `albedo.png` com mais de 64 MiB ou com mais de 8192 pixels de lado.
  O tamanho é lido do cabeçalho do PNG, antes de decodificar a imagem;
- uma música que falta, passa de 64 MiB ou não é Ogg Vorbis;
- um `albedo.png` que não é PNG ou que não decodifica;
- uma célula que sai da imagem, um quadro que aponta para uma célula que não existe, uma animação sem quadros;
- um `normal.png` ou `emissive.png` que não é PNG, passa de 64 MiB, não tem o tamanho do `albedo.png` ou, somado aos outros da
  espécie, passa de 8192 × 8192 pixels (três de 4096 × 4096 cabem): só ele fica de fora, e a
  arte aparece sem ele.

Um pacote recusado, ou a arte recusada de uma espécie, aparece na linha de avisos da fazenda ("Problema num
pacote de arte: …") e no registro. O jogo passa para a fonte seguinte da lista acima.

## Conferir um pacote

Para quem faz pacotes: o jogo confere a pasta de um pacote no terminal, com as mesmas regras com que o lê, e diz tudo de uma vez.

```bash
./dwc-remake.x86_64 --headless -- --check-pack meu_pacote
```

- `ERROR`: o que o jogo recusaria.
- `note`: o que ele não leria (uma pasta fora do `pack.json`, um arquivo com outro nome) e os IDs que não são de nenhuma espécie
  do jogo. Os IDs e as fusões só são conferidos depois que o jogo leu a ROM uma vez.

O código de saída é 0 quando não há erros. A pasta pode estar em qualquer lugar; um `.zip` precisa ser aberto antes.

## Digimon que a ROM não tem

A espécie entra na camada `remake` (`remake/data/remake/species.json`) sem `sprite_base`, e a arte vem de um pacote
com o mesmo ID:

```json
{"id": "novomon", "name": "NOVOMON", "stage": 3, "care": {"max_satiety": 10}}
```

Sem pacote, ela aparece como silhueta.
