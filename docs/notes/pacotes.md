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
| `remake/game/scripts/farm_director.gd` | Desenha o Digimon pela escolha do `ArtPacks`; avisa na linha da fazenda quando um pacote tem problema |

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
- O `pack.json` não aceita campos fora da lista; `music` e `fusions` entraram ainda no formato 1, antes de haver versão
  publicada; depois dela, um campo novo virá com o formato 2.
- Relevo e brilho: ver a seção no fim.
- Os pacotes são lidos uma vez, quando a fazenda abre; a arte de cada espécie, quando ela
  aparece.

## Para quem faz pacotes

- `--check-pack` confere a pasta de um pacote (`ArtPacks.check`).
- `--make-art` monta a folha e o `anim.json` a partir de imagens soltas (`remake/game/scripts/pack_maker.gd`, `test_pack_maker`). Fica no
  próprio jogo, em vez de `remake/packs/tools/`: quem faz pacotes não precisa instalar mais nada.

As regras dos dois estão em `remake/packs/README.md`.

## Fica para depois

- Pacotes no navegador: a versão web do remake ainda não existe.

## Para conferir com os olhos

Copie a arte da ROM do seu cache para um pacote de teste, mude a escala e confira que o Botamon fica do mesmo
tamanho e no mesmo lugar:

1. Em `~/.local/share/godot/app_userdata/DWC Remake/packs/teste/`, um `pack.json` com `"species": ["botamon"]`.
2. Em `species/botamon/`, o `sheet.png` do cache (`rom_cache/sprites/m007_botamon/`) como `albedo.png` e o
   `anim.json` com `"scale_hd": 1`.
3. Abrir `build/godot/godot --path remake/game`: o Botamon aparece com os pixels originais, sem a ampliação.
4. Apagar a pasta `teste` depois: ela tem arte da ROM.

## Relevo e brilho

`normal.png` e `emissive.png` (regras em `remake/packs/README.md`) são lidos por `ArtPacks.load_maps`. Só a arte que os traz usa o
shader `remake/game/shaders/digimon_relief.gdshader`; as outras seguem com o material do próprio sprite. O shader repete esse
material (giro para a câmera, corte pelo alfa, cor do `modulate`, sombra) e vira o relevo quando o sprite é espelhado, o que ele
descobre pela direção do UV na tela. Os sprites de uma mesma espécie dividem as texturas do pacote (`ArtPacks.Textures`), que são
soltas quando ninguém mais as mostra; as da ROM ainda são uma por sprite.

`ctest --preset dev -R remake_relief` desenha e compara: relevo neutro igual ao sprite sem mapa, luz do lado certo também com o
sprite virado, brilho no escuro. Nenhum pacote de verdade com relevo foi testado, só arte feita por código.

## Ver e remover um pacote

- **Arte:** abaixo da lista, até seis retratos do pacote em foco, ligado ou não (a primeira célula de cada espécie que abre).
  `ArtPacks.pictures` roda numa thread, um pacote por vez, e desiste quando o foco muda: uma imagem grande leva um segundo.
- **Remover:** a ação `pack_remove` (Delete e X, trocáveis nos controles) ou o ✕ da linha, duas vezes. A pasta vai para a **lixeira do sistema**
  (`OS.move_to_trash`), nunca é apagada de vez. Se a lixeira recusa, o pacote fica e o painel diz. Cancelar, ou sair da linha,
  desfaz a pergunta. Por ser mais nova que o arquivo de opções de quem já joga, a ação cede: se o botão dela já é de outra, vai
  para um livre (`Settings.LATER`), em vez de os controles todos voltarem ao padrão. Um pacote posto de volta volta ligado.
- Os testes trocam `ArtPacks.trash`; a lixeira real foi conferida à mão no Linux, com um `XDG_DATA_HOME` temporário.
