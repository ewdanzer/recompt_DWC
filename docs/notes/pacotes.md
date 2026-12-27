# Carregador de pacotes de arte no remake

Item 3 da fila pós-fatia de `docs/plano-remake-hd2d.md`. O formato, para quem faz pacotes, está em
`remake/packs/README.md`.

## Onde está cada parte

| Parte | O que faz |
|---|---|
| `remake/core/pack.{hpp,cpp}` | Lê o `pack.json` e o `anim.json` com o JSON estrito e os esquemas `pack` e `anim`; confere se as células cabem na imagem; lê o tamanho do PNG pelo cabeçalho |
| `remake/gdext/pack_reader.{hpp,cpp}` | `PackReader`: as mesmas leituras para o GDScript, a partir dos bytes do arquivo, devolvendo inteiros |
| `remake/game/scripts/art_packs.gd` | `ArtPacks`: varre `user://packs/`, escolhe a arte (pacote → ampliação local → original) e guarda os problemas |
| `remake/game/scripts/digimon_sprite.gd` | `show_art` monta os quadros de qualquer fonte; `source` diz de onde vieram |
| `remake/game/scripts/farm_director.gd` | Desenha o Digimon pela escolha do `ArtPacks`; avisa na linha da fazenda quando um pacote é ignorado |

- O `anim.json` do cache da ROM passa pelas mesmas verificações que o de um pacote. Os 224 conjuntos de sprites da
  ROM passam: origens entre −21 e 77, durações entre 1 e 125, pelo menos uma animação com quadros em todos. A maior
  folha ampliada tem 2848 × 2592 pixels, abaixo do limite de 8192.
- Uma espécie da camada `remake` pode vir sem `sprite_base`: a arte dela vem só de pacotes, senão é silhueta.
- Uma espécie desconhecida do save (item 2) também pode ganhar arte de um pacote com o seu ID.
- O executor de testes da Godot aponta `ArtPacks.packs_dir` para uma pasta que não existe: nenhum teste lê os pacotes
  do jogador.

## Testes

- `ctest --preset dev -R remake_core_pack`:
  - campos e ordem do `pack.json`;
  - JSON quebrado, campo faltando, campo a mais, formato mais novo, ID com `..`, ID repetido, lista vazia;
  - texto vazio, longo ou com caractere de controle, arquivo acima de 1 MiB;
  - `anim.json` válido e quebrado: quadro para célula inexistente, listas vazias, escala fora de 1–16, campo a mais;
  - células que cabem ou saem da imagem, lado acima de 8192, cabeçalho PNG válido e quebrado.
- `ctest --preset dev -R remake_core_species`: espécie nova sem `sprite_base` carrega; sem `name`, não.
- `test_packs_panel.gd` (no `remake_godot`): a ordem, os desligados, um `.zip` instalado, os que não servem (dois pacotes, `pack.json`
  quebrado, ID com `..`, arquivo grande demais) e a tela com o controle.
- `test_art_packs.gd` (no `remake_godot`), com pacotes e cache desenhados pelo próprio teste:
  - o leitor devolve inteiros e recusa células fora da imagem;
  - pastas em ordem alfabética; `.ocultas`, arquivos soltos, pasta sem `pack.json` e JSON quebrado;
  - o pacote vence o cache, o primeiro pacote vence o segundo, arte quebrada passa para o próximo pacote e depois
    para o cache;
  - cache: ampliada, depois original, depois erro;
  - espécie sem sprite da ROM desenhada por pacote; arquivo que não é PNG; PNG que declara 9000 pixels, recusado
    antes de decodificar;
  - o sprite na escala do pacote; a fazenda desenhando uma espécie só de pacote e avisando de um pacote quebrado.

## Decisões

- O jogo lê pacotes só de pastas; o menu (docs/desenho-remake-menu-pacotes.md) instala um `.zip` numa pasta e guarda a ordem e os
  desligados em `packs/.packs.json`.
- O `pack.json` não aceita campos fora da lista; um campo novo virá com o formato 2.
- `normal.png` e `emissive.png` ficam reservados: o `AnimatedSprite3D` não usa mapa de normais, e relevo e brilho
  precisam de shader próprio.
- Os pacotes são lidos uma vez, quando a fazenda desenha o primeiro Digimon; a arte de cada espécie, quando ela
  aparece.

## Fica para depois

- Ferramentas para criar pacotes em `remake/packs/tools/`, como um verificador de pacote fora do jogo.
- Relevo e brilho dos pacotes.
- Remover um pacote pelo jogo, e ver a arte antes de ligar.
- Pacotes no navegador: a versão web do remake ainda não existe.

## Para conferir com os olhos

Copie a arte da ROM do seu cache para um pacote de teste, mude a escala e confira que o Botamon fica do mesmo
tamanho e no mesmo lugar:

1. Em `~/.local/share/godot/app_userdata/DWC Remake/packs/teste/`, um `pack.json` com `"species": ["botamon"]`.
2. Em `species/botamon/`, o `sheet.png` do cache (`rom_cache/sprites/m007_botamon/`) como `albedo.png` e o
   `anim.json` com `"scale_hd": 1`.
3. Abrir `build/godot/godot --path remake/game`: o Botamon aparece com os pixels originais, sem a ampliação.
4. Apagar a pasta `teste` depois: ela tem arte da ROM.
