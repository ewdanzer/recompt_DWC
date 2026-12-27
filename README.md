# rea_digimon

Port nativo para Linux de *Digimon World Championship* (Nintendo DS, USA, `YDIE`) por recompilação estática: o código ARM9 do jogo é traduzido para C e compilado para x86-64. O resto do hardware do DS vem do melonDS.

**Estado:** o jogo roda numa janela, com o código ARM9 recompilado a partir da sua ROM. O caminho testado (marco M6) vai do boot ao fim da primeira batalha: título, novo jogo, tutorial da fazenda, caça, captura e luta, com replays idênticos frame a frame. Nesse caminho, todo o código ARM9 roda recompilado, inclusive o decodificador do vídeo de abertura. O marco M7 conferiu contra o melonDS o vídeo, o som, o relógio, o save e os menus de rede sem internet ([docs/notes/m7.md](docs/notes/m7.md)). Depois disso, o jogo foi percorrido até os créditos: títulos, campeonato, os 12 mapas de caça e quatro anos de calendário, em parte com atalhos na memória ([docs/notes/jogo-completo.md](docs/notes/jogo-completo.md)). Lutas entre consoles e o Wi-Fi não foram testados. Veja os marcos em [docs/plano-base.md](docs/plano-base.md).

Também roda **no navegador**, sem instalar nada: [veja abaixo](#no-navegador).

- Decisão de arquitetura e marcos: [docs/plano-base.md](docs/plano-base.md)
- Pesquisa técnica (projetos, bibliotecas, ferramentas, MCPs): [docs/RESEARCH.md](docs/RESEARCH.md)
- Regras para o Claude Code: [CLAUDE.md](CLAUDE.md)

## Compilar (Linux)

Requisitos: clang, lld, cmake ≥ 3.28, ninja, python3.12-venv e os pacotes `-dev` de X11/Wayland/áudio para o SDL3.

```
git submodule update --init --recursive
bash tools/setup_dev_venv.sh        # unicorn, para o teste diferencial do recompilador
cmake --preset dev && cmake --build --preset dev && ctest --preset dev
```

Com a sua ROM em `rom/YDIE.nds` (ou `-DYDIE_ROM=…` no configure), o build também recompila o jogo para `build/dev/libydie_game.so`. Outras ROMs são recusadas com uma mensagem: `./build/dev/src/game/ydie-romcheck <rom.nds>` mostra o motivo.

## Jogar

```
./build/dev/dwc-native rom/YDIE.nds
```

| DS | Teclado |
|---|---|
| Direcional | setas |
| A / B / X / Y | X / Z / S / A |
| L / R | Q / W |
| Start / Select | Enter / Shift direito ou Backspace |
| Tela de toque | mouse na tela de baixo |
| Sair | Esc |

O save fica ao lado da ROM (`rom/YDIE.sav`), no mesmo formato do melonDS; `--save FILE` muda o lugar. Para gravar, use "Save & Quit" no Access Menu do jogo. Se o save não puder ser lido ou gravado, o port avisa e não começa. Se o arquivo não for um save deste jogo, ele é guardado como `.bak`. `--scale N` muda o tamanho da janela, e `--help` lista o resto. O relógio do DS começa na hora do computador; `--rtc 2024-05-05T10:20:30` escolhe outra. O jogo tira dele os sorteios. O DS fica sem internet: os servidores do jogo fecharam em 2014, e o "Nintendo Wi-Fi Connection" mostra o erro 52000. O padrão é a velocidade do DS. `--fast-cart` encurta os carregamentos e `--cpu-speed 2|4` acelera o ARM9, mas os dois afastam o jogo da referência do melonDS.

## No navegador

O site não tem servidor nem dados do jogo: só a página e o motor. Quem joga escolhe a própria ROM (`.nds`, ou `.zip` com ela dentro), e o código do jogo é traduzido para WebAssembly ali mesmo, em menos de um segundo num PC. A ROM e o save ficam guardados no navegador; o menu exporta e importa o save (`.sav`, o mesmo formato do port nativo). Funciona com teclado, controle, mouse e toque, no computador e no celular.

A imagem e a memória são iguais às do port nativo, frame a frame, nos 38 400 frames até o fim da primeira batalha. Num PC, cada frame leva cerca de 3 ms no Chrome e no Firefox, dos 16,7 ms disponíveis. O Safari (16.4 ou mais novo) deve funcionar, mas não foi testado.

Para montar o site (não precisa da ROM), com o [Emscripten](https://emscripten.org) 7.0.5 no ambiente (`source emsdk_env.sh`):

```
cmake --preset web && cmake --build --preset web && ctest --preset web
python3 -m http.server -d build/web/site        # http://localhost:8000
```

O [fluxo do GitHub Actions](.github/workflows/web.yml) faz o mesmo e publica no GitHub Pages, depois de conferir que nada do jogo vai junto. Para ligar: *Settings → Pages → Source: GitHub Actions*. Detalhes em [docs/plano-web.md](docs/plano-web.md).

## O remake em HD-2D

Um jogo novo, feito na Godot, com os Digimon, os números e a música tirados da sua ROM no primeiro uso: fazenda, caça com luta e scan, campeonatos, loja, cartas, fusão e Database. As regras são um núcleo próprio em C++ ([remake/core](remake/core)); não é a recompilação acima. O que já existe e o que falta está em [docs/plano-remake-hd2d.md](docs/plano-remake-hd2d.md).

Para montar o pacote para Linux, com o build acima já feito:

```
bash tools/setup_godot.sh templates
bash tools/package_remake.sh
```

O jogo sai em `build/remake-release/DWC-Remake-linux-x86_64/`, com um LEIA-ME; ele pede a sua ROM ao começar. Detalhes em [docs/notes/pacote-linux.md](docs/notes/pacote-linux.md). Para trocar desenhos e músicas: [remake/packs/README.md](remake/packs/README.md).

## Sua ROM

Este repositório não contém nenhum dado do jogo. Você precisa da sua própria cópia, colocada em `rom/YDIE.nds`:

| Campo | Valor |
|---|---|
| Jogo | Digimon World Championship (USA) |
| Código | `YDIE`, revisão 0 |
| SHA-1 | `6fe9ab535b0b4fdf1ed93998f808b0a04c6c0931` (64 MiB) |

Não compartilhe `rom/`, `extract/`, `build/` nem `golden/`: eles contêm o jogo ou material derivado dele.

## Licença

GPL-3.0-or-later ([LICENSE](LICENSE)). O núcleo em `engine/ntr/` vem do [FFCCEOT-Recomp](https://github.com/JonathanDC64/FFCCEOT-Recomp) ([UPSTREAM.md](engine/ntr/UPSTREAM.md)) e o melonDS é um submódulo, ambos GPL-3. *Digimon* é marca da Bandai Namco e Toei Animation; este projeto não é afiliado a elas nem à Nintendo.
