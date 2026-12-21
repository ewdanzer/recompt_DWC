# rea_digimon

Port nativo para Linux de *Digimon World Championship* (Nintendo DS, USA, `YDIE`) por recompilação estática: o código ARM9 do jogo é traduzido para C e compilado para x86-64. O resto do hardware do DS vem do melonDS.

**Estado:** o jogo roda numa janela, com o código ARM9 recompilado a partir da sua ROM. O caminho testado (marco M6) vai do boot ao fim da primeira batalha: título, novo jogo, tutorial da fazenda, caça, captura e luta, com replays idênticos frame a frame. Nesse caminho, só o decodificador do vídeo de abertura roda no interpretador. O resto do jogo ainda não foi percorrido. Veja os marcos em [docs/plano-base.md](docs/plano-base.md).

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

O save fica ao lado da ROM (`rom/YDIE.sav`); `--save FILE` muda o lugar. `--scale N` muda o tamanho da janela, e `--help` lista o resto. O padrão é a velocidade do DS. `--fast-cart` encurta os carregamentos e `--cpu-speed 2|4` acelera o ARM9, mas os dois afastam o jogo da referência do melonDS.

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
