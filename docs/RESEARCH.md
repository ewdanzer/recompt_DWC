# Pesquisa técnica — recompilação estática de NDS para Linux

> Todos os repositórios abaixo foram verificados pela API do GitHub em **2026-12-19** (existência, estrelas, último push, licença). Repositórios pequenos ou sem atividade aparecem marcados. A decisão tomada a partir desta pesquisa está em [plano-base.md](plano-base.md).

## 1. Projetos de referência

### Recompilação estática de NDS

| Repositório | ★ / último push / licença | O que aproveitar |
|---|---|---|
| [JonathanDC64/FFCCEOT-Recomp](https://github.com/JonathanDC64/FFCCEOT-Recomp) | 41 / 2026-12-16 / GPL-3.0 | **Base do núcleo** (`recompiler/`, `runtime/`, `common/`, `tools/import_dsd.py`, `tests/difftest`). `docs/ARCHITECTURE.md` é o melhor documento de design de recomp NDS público |
| [dguillot-gh/phantom-tracks](https://github.com/dguillot-gh/phantom-tracks) | 196 / 2026-12-20 / GPL-3.0 | Engine multi-jogo (PH + ST) derivado do ntr. Correções do núcleo para cherry-pick, padrão `games/<id>/` e guarda "no game data" na CI |
| [RetroPortingToolKit/ndsrecomp](https://github.com/RetroPortingToolKit/ndsrecomp) (ex-mstan) | 80 / 2026-12-19 / PolyForm NC + MIT/GPL | AOT + JIT Dynarmic + interpretador, FreeBIOS. Ideias, não código: oráculo melonDS separado, firmware gerado, "promoção" de cobertura a partir de execuções reais |
| [RetroPortingToolKit/arm-recomp-core](https://github.com/RetroPortingToolKit/arm-recomp-core) | 4 / 2026-12-04 / MIT | Decoder/IR ARM/Thumb alternativo (o FFCC o lista como avaliação em aberto) |
| [RetroPortingToolKit/recomp-ui](https://github.com/RetroPortingToolKit/recomp-ui) | 52 / 2026-12-19 / MIT | Launcher e UI compartilhados de projetos recomp (referência de UX) |
| [aoxzh/digimon-super-xros-wars-recomp](https://github.com/aoxzh/digimon-super-xros-wars-recomp) | 4 / 2026-12-05 / MIT + NC | Mesmo publisher, outro estúdio. Lição sobre loader que reescreve overlay. Ver `docs/HOW_IT_WORKS.md` |
| [power-pudu/egg-of-time](https://github.com/power-pudu/egg-of-time) | 171 / 2026-12-18 / NOASSERTION | Runtime 100% próprio (opção D) feito com Claude Code: HLE do driver de som e extração com dsd. Ver `DESIGN.md` |
| Outros ports: [DS-Kart-Recompiled](https://github.com/AlonsoTlol/DS-Kart-Recompiled) (94★), [rushrecomp](https://github.com/Tekkra-Pi/rushrecomp) (7★), [DQ9-Remastered](https://github.com/dq9-remastered/DQ9-Remastered) (22★), [bis-recomp](https://github.com/DenisTRW/bis-recomp) (0★) | — | Só referência |
| [N64Recomp/N64Recomp](https://github.com/N64Recomp/N64Recomp) | 8,5k / MIT | Arquitetura de referência de recomp estática (outra plataforma) |

### Decompilação e análise

| Repositório | ★ / último push / licença | O que aproveitar |
|---|---|---|
| [AetiasHax/ds-decomp](https://github.com/AetiasHax/ds-decomp) (`dsd`) | 120 / v0.12.1 (2026-09-07) / MIT | `rom extract`, `init`, `sig apply`, `dis`, `delink`. Tem binário Linux |
| [AetiasHax/ds-rom](https://github.com/AetiasHax/ds-rom) | 28 / 2026-12-06 / MIT | Biblioteca/CLI de extração e build de ROM |
| [zeldaret/ph](https://github.com/zeldaret/ph), [zeldaret/st](https://github.com/zeldaret/st) | 126 / 98, CC0 | Exemplos reais de projetos com dsd |
| [pret/pokediamond](https://github.com/pret/pokediamond), [pokeplatinum](https://github.com/pret/pokeplatinum), [pokeheartgold](https://github.com/pret/pokeheartgold), [pmd-sky](https://github.com/pret/pmd-sky) | 563–784, ativos | Semântica de funções NitroSDK/NitroSystem (OS_, FS_, GX_, SND_, NNS_) já decompiladas |

### Hardware

| Repositório | ★ / último push / licença | O que aproveitar |
|---|---|---|
| [melonDS-emu/melonDS](https://github.com/melonDS-emu/melonDS) | 5,3k / 1.1 (2025-11-18) / GPL-3.0 | **Backend de hardware**: ARM7, GPU 2D/3D, SPU, DMA, timers, cartão, Wi-Fi, FreeBIOS, stub GDB |
| [Hydr8gon/NooDS](https://github.com/Hydr8gon/NooDS) | 1,2k / 2026-08 / GPL-3.0 | Código de hardware simples de ler |
| [TASEmulators/desmume](https://github.com/TASEmulators/desmume) | 3,7k / 2026-11 / GPL-2.0 | Só como segunda opinião de comportamento. Não copiar código (GPL-2) |
| GBATEK (problemkaputt.de/gbatek.htm) | — | Documentação de referência do hardware |

## 2. Bibliotecas Linux

- **Janela, duas telas, input e toque: SDL3** ([libsdl-org/SDL](https://github.com/libsdl-org/SDL), release-3.4.22 de 2026-12-01, zlib). Supera o SDL2, que está em manutenção via sdl2-compat: tem API de GPU, caneta/toque, várias janelas, `SDL_AudioStream` e banco de gamepads. O Ubuntu 24.04 não empacota o SDL3, então ele entra via CMake FetchContent fixado nessa tag.
- **Renderização**:
  - Fase 1: renderizador **software** do melonDS (exato, é a referência dos testes).
  - Fase 2: renderizador **OpenGL 3.3/4.3** do melonDS (upscale até 16×, como no FFCC).
  - Fase 3, opcional: backend próprio em SDL_GPU (Vulkan), só se quisermos widescreen ou interpolação. Vulkan direto não compensa.
- **Áudio (SDAT/SSEQ)**: sem HLE no início. O próprio driver de som do jogo roda no ARM7 (interpretador do melonDS), o SPU do melonDS mixa e o `SDL_AudioStream` toca a 48 kHz.
  - Análise: [vgmtrans](https://github.com/vgmtrans/vgmtrans) (zlib; SDAT → MIDI/SF2/DLS) e [ndspy](https://github.com/RoadrunnerWMC/ndspy) (Python, GPL-3).
  - HLE futuro: [kode54/SSEQPlayer](https://github.com/kode54/SSEQPlayer) (WTFPL, sem atividade desde 2023 mas estável, derivado do FeOS Sound System) e o driver do Egg of Time.
- **NitroFS e compressão**: nesta arquitetura o próprio jogo lê o NitroFS pelo cartão emulado, e LZ77/Huffman/RLE da BIOS já são HLE no ntr-runtime e no melonDS. Fora do jogo: dsd/ds-rom para extrair, ndspy para NARC/LZ10/LZ11/SDAT em scripts, e [NitroPaint](https://github.com/Garhoogin/NitroPaint) (BSD-2, Win32, roda no Wine) para ver NCGR/NCER/NSBTX.
- **Vídeo VX**: o decoder Actimagine VX faz parte do ARM9 e é recompilado junto. Para análise fora do jogo existe um decoder submetido ao FFmpeg em 2021 (não confirmei se foi integrado) e conversão via NihAV.
- **Dev**: [Capstone](https://github.com/capstone-engine/capstone) (bindings Python; 6.0.0-Alpha11 é a release mais recente, a 5.x é a estável), [Unicorn](https://github.com/unicorn-engine/unicorn) 2.1.4 (oráculo dos difftests; GPL-2, só nos testes, nunca no binário distribuído) e [Dear ImGui](https://github.com/ocornut/imgui) para painéis de debug.

## 3. Ferramentas de engenharia reversa

- **dsd v0.12.1** (essencial). O `ndstool` ([devkitPro/ndstool](https://github.com/devkitPro/ndstool), último push 2024-11) fica como secundário.
- **Ghidra + [dsd-ghidra](https://github.com/AetiasHax/dsd-ghidra) v0.7.0**, que exige **Ghidra 11.2.1** e dsd 0.12.0 (o par precisa bater). Para sessões avulsas no Ghidra 12, há o loader [pedro-javierf/NTRGhidra](https://github.com/pedro-javierf/NTRGhidra) (235★, ativo). O fork master801 tem 2★ e deve ser evitado.
- **[radare2](https://github.com/radareorg/radare2) / [rizin](https://github.com/rizinorg/rizin)**: ambos trazem o loader `bin_ninds` (verificado). Servem para disassembly rápido e scripts via r2pipe.
- **Stub GDB do melonDS**: ativado por padrão no build (`ENABLE_GDBSTUB=ON`), com ARM9 na porta **3333** e ARM7 na **3334** (configuráveis). Conectar com:

  ```bash
  gdb-multiarch -ex 'set architecture armv5te' -ex 'target remote :3333'
  ```

- objdiff e mwcc **não** são necessários (só servem para decomp *matching*). [armips](https://github.com/Kingcom/armips) é opcional, para patches em assembly.

## 4. MCPs e skills para o Claude Code

- **[pyghidra-mcp](https://github.com/clearbluejar/pyghidra-mcp)** (477★, Apache-2.0): headless, vários binários num projeto, bom para a CLI. **Recomendado.** Usa um projeto Ghidra próprio; a compatibilidade de versão com o Ghidra 11.2.1 do dsd-ghidra é verificada no M1.
- **[ReVa](https://github.com/cyberkaida/reverse-engineering-assistant)** (1k★, Apache-2.0): traz skills para Claude Code e roda com GUI ou headless. É a alternativa.
- **[GhidraMCP](https://github.com/LaurieWired/GhidraMCP)** (12k★, Apache-2.0): popular, plugin de GUI + bridge.
- **[radare2-mcp](https://github.com/radareorg/radare2-mcp)** (402★, MIT, oficial): leve e funciona com o loader NDS do r2. O [rizin-mcp](https://github.com/kd992102/rizin-mcp) tem 9★ e foi descartado.
- **GDB**: não há MCP maduro. Usar `gdb-multiarch -batch -x tools/gdb/<script>.gdb` pelo Bash.
- **Skills**: as do superpowers já instaladas (systematic-debugging, test-driven-development, verification-before-completion, writing-plans).
- **Regra prática**: a fonte da verdade são os arquivos de texto do dsd, versionados. O Ghidra é visualizador e decompilador. As regras de análise ARM9/THUMB estão no [CLAUDE.md](../CLAUDE.md).

## Fontes

- [Recompendium — catálogo de projetos NDS](https://recompendium.com/en/consola/nds/)
- [FFCCEOT-Recomp — docs/ARCHITECTURE.md](https://github.com/JonathanDC64/FFCCEOT-Recomp/blob/HEAD/docs/ARCHITECTURE.md)
- [ndsrecomp — README e LICENSE](https://github.com/RetroPortingToolKit/ndsrecomp)
- [Digimon Super Xros Wars Recomp — HOW_IT_WORKS](https://github.com/aoxzh/digimon-super-xros-wars-recomp/blob/HEAD/docs/HOW_IT_WORKS.md)
- [melonDS — CMakeLists.txt (ENABLE_GDBSTUB) e Config.cpp (portas 3333/3334)](https://github.com/melonDS-emu/melonDS)
- [FFmpeg-devel — patch do decoder Actimagine VX (2021)](https://ffmpeg.org/pipermail/ffmpeg-devel/2021-March/277989.html)
