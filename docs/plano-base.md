# Plano base — port nativo Linux de *Digimon World Championship* (NDS)

> Decidido em 2026-12-19 com o fluxo brainstorming → writing-plans. A pesquisa que fundamenta este plano está em [RESEARCH.md](RESEARCH.md).

## Objetivo

Rodar *Digimon World Championship* (USA) nativamente no Linux por **recompilação estática**: o código ARM9 do jogo é traduzido para C e compilado para x86-64. Nada do jogo é distribuído; tudo é gerado a partir da ROM do usuário.

## Fatos da ROM (lidos do cabeçalho)

| Campo | Valor |
|---|---|
| Título / código / maker | `DIGIMONCHAMP` / `YDIE` / `AF` (Bandai Namco). Desenvolvido pela Epics, 2008 |
| SHA-1 (64 MiB) | `6fe9ab535b0b4fdf1ed93998f808b0a04c6c0931` |
| ARM9 | entry `0x02000800`, carregado em `0x02000000`, `0x101418` bytes, **não comprimido** (compressed_static_end = 0) |
| ARM7 | entry/RAM `0x02380000`, `0x28D7C` bytes (SDK + Wi-Fi) |
| SDK | NitroSDK **4.2** (RELSTEP 30001), DWC 3.0 (Nintendo WFC), WiFi 2.1, Actimagine **VX** (vídeo), Ubiquitous CPS/SSL |
| Overlays ARM9 | **22**, todos no **mesmo slot `0x02112D80`**, nenhum comprimido. Sem overlays ARM7 |
| NitroFS | 6.413 arquivos: NCGR/NCLR/NCER/NANR/NSCR (2D), 33 NSBMD + NSBCA/NSBTA/NSBMA/NSBVA (3D NitroSystem), 1 `sound_data.sdat` (6,5 MB), 2 vídeos `.vx`, 7 fontes NFTR, formatos próprios (DATR, NBSR, NXSR, OPMD, BSAR, `.col`, `.esc`) |

Consequências: um único slot de overlay é o caso mais simples de resolver em tempo de execução. O jogo usa threads do NitroSDK, 3D NitroSystem, som SDAT pelo ARM7 e vídeo VX. Não existe nenhum projeto público de RE ou recomp deste jogo.

---

## Comparação das 4 opções

"Primeira tela" quer dizer: janela SDL no Linux mostrando a primeira tela do jogo (logos/título), com o ARM9 do jogo rodando como código nativo, pelo menos em parte. Os prazos são **estimativas** de trabalho focado com o Claude Code, não medições.

| Critério | **A** Próprio + melonDS | **B** Fork Phantom Tracks | **C** ndsrecomp | **D** Runtime 100% próprio |
|---|---|---|---|---|
| 1. Tempo até 1ª tela | 6–12 semanas se o recompilador for escrito do zero; **1–3 semanas reaproveitando o núcleo ntr (A′)** | 1–2 semanas | 1–4 semanas, com variância alta | 3–6+ meses |
| 2. Manutenção / dívida | A: superfície de bugs enorme no início. A′: núcleo pequeno e fixo, sob nosso controle | **Alta**: 820 arquivos com Android, launcher "suite" e UI/testes de Zelda (câmera, veículos, minimapa). Upstream muda rápido (o repo do ST foi arquivado ao fundir) | **Alta**: pré-alfa, "sem API estável", docs internas, "não é turnkey a partir de um clone limpo", dependência do Dynarmic | **Muito alta**: todo o 2D, 3D, som e ARM7 seriam nossos |
| Overlays do DWC | A′: *probe words* por overlay + interpretador melonDS como rede de segurança. Slot único = caso fácil | Igual ao A′ (mesmo núcleo) | Guardas de bytes + JIT: correto, mas no port de Super Xros Wars os overlays acabaram interpretados | Tudo a projetar do zero |
| 3. Complexidade | A: decoder ARMv5TE/Thumb, CFG, emissor C, ciclos, IRQ, fibers, fallback. **A′: entender e adaptar cerca de 230 KB de C++**, escrever o frontend e a config do jogo | Baixa no começo, mas é preciso podar e contornar o que é de Zelda | Média: framework grande e com docs internas | Muito alta |
| 4. Licença | GPL-3.0 (melonDS) | GPL-3.0 | Recompilador **PolyForm Noncommercial** + runner MIT ligado ao melonDS (na prática GPL). Mistura que o próprio autor reconhece como tensa | Livre (MIT/zlib) só se for *clean-room*, sem copiar o melonDS |

### Análise crítica

- **A e B não são opções independentes.** O engine do Phantom Tracks é um derivado do `ntr-recomp`/`ntr-runtime` do **FFCCEOT-Recomp** (os créditos dizem: "Recompiler and runtime from FFCCEOT-Recomp"). Escrever A do zero significa reescrever o que esse núcleo já resolve: decodificação ARMv5TE completa, emissão C com liveness de flags, contagem de ciclos sincronizada com o `ARM9Timestamp` do melonDS, IRQ via BIOS HLE, threads do NitroSDK em *fibers*, tabelas de página para RAM/TCM, overlays por *probe words* e fallback no interpretador ARMv5 do melonDS. Esse núcleo já roda três jogos (FFCC, PH, ST) e tem build Linux (AppImage).
- **B entrega a primeira tela mais rápido, mas cobra juros.** O núcleo vem acompanhado de frontend, launcher, Android e testes feitos para Zelda. Se mantivermos o fork sincronizado, os merges ficam caros. Se congelarmos, perdemos as correções do mesmo jeito.
- **C é tentador por já existir um port de Digimon nele, mas o paralelo é fraco.** Super Xros Wars é de outro desenvolvedor (2011), não tem release Linux, roda os overlays no interpretador por causa de um loader que reescreve código, e o framework é pré-alfa com licença não comercial. O JIT esconde as lacunas de cobertura: o jogo "funciona", mas não fica claro o quanto é de fato nativo.
- **D só se justifica no longo prazo**, e por subsistema (por exemplo, um renderizador próprio em SDL_GPU para widescreen e interpolação, como prevê o plano do FFCC). Como base inicial, adia a primeira tela em meses.

## Recomendação

**A′ = opção A executada a partir do núcleo ntr-recomp/ntr-runtime, copiado do FFCCEOT-Recomp num commit fixo.** O repositório, a camada do jogo e o frontend são nossos. O núcleo fica *vendorizado* em `engine/ntr/` com `UPSTREAM.md` (commit de origem e lista de mudanças locais). O melonDS entra como submódulo no mesmo commit que o FFCC fixa (`906e9ebb27da`). O dsd faz a análise.

Por quê:
1. **Tempo**: o caminho é o mesmo de B (núcleo comprovado e build Linux), sem a bagagem de Zelda.
2. **Dívida**: dependemos de cerca de 230 KB legíveis, não de um monorepo multi-jogo. Correções do Phantom Tracks e do FFCC (mesma linhagem, GPL-3) podem ser aplicadas por cherry-pick.
3. **Overlays e particularidades**: o slot único `0x02112D80` é o caso ideal para *probe words*. Se o loader do DWC reescrever código, como acontece em Super Xros Wars, o interpretador mantém a execução correta. O marco M2 testa isso antes de investirmos no resto. O ARM7 (som SDAT, toque, RTC, Wi-Fi) roda exato no interpretador do melonDS com FreeBIOS, sem dump de BIOS e sem HLE de som.
4. **Licença**: GPL-3.0-or-later limpa e compatível com todas as fontes que pretendemos reutilizar.

### Portões de decisão (evitam afundar custo)

- **G1 (fim do M3)**: o núcleo compila e passa os testes no Linux sem ROM em ≤ 3 dias de trabalho. Se não passar, troca para **B**, usando `engine/` do Phantom Tracks, que já tem build Linux.
- **G2 (fim do M5)**: primeira tela em ≤ 3 semanas no total. Se não chegar, reavaliar usando o ndsrecomp como **oráculo diferencial**, não como base.

---

## Plano de ação

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:subagent-driven-development ou superpowers:executing-plans. Passos em checkbox (`- [ ]`).

**Goal:** chegar à primeira tela do DWC no Linux com o ARM9 nativo e uma base estável para ampliar a cobertura.

**Architecture:** ARM9 + 22 overlays → C (ntr-recomp) → `libydie_game.so`, carregada pelo ntr-runtime. O melonDS fornece o resto do hardware e o fallback de interpretador. Frontend próprio em SDL3.

**Tech Stack:** C++20, CMake ≥ 3.24, Ninja, clang ≥ 17, Python 3.12, SDL3 3.4.22, melonDS `906e9ebb27da`, dsd v0.12.1.

**Spec:** este documento (seções Comparação e Recomendação) + [RESEARCH.md](RESEARCH.md).

### Global Constraints

- Linux x86-64 é a plataforma primária.
- ROM suportada: `YDIE` rev 0, SHA-1 `6fe9ab535b0b4fdf1ed93998f808b0a04c6c0931`. Dumps *trimmed* (`0x298A828` bytes) também são aceitos se ARM9, ARM7 e os 22 overlays tiverem hash idêntico.
- Nada do jogo entra no git: `rom/`, `extract/`, `build/` e `golden/` ficam ignorados, e `config/` só guarda endereços e nomes. Um script de guarda roda antes de cada commit.
- Licença GPL-3.0-or-later. Mudanças no núcleo ficam registradas em `engine/ntr/UPSTREAM.md`.
- Scripts que leem dados derivados da ROM rodam com `python3 -I` e ficam fora de `extract/`.

### Review Focus

1. ROM diferente (outra revisão, patch de tradução, *trimmed*) → recusa com mensagem clara, ou aceitação pelas regras acima. Teste no M4.
2. Overlay reescrito em tempo de execução → *probe* não bate → interpretador, sem crash. Teste no M2/M6.
3. Save ausente ou corrompido → cria um novo, sem crash. Teste no M7.
4. Menu Wi-Fi/DWC aberto offline → o jogo mostra erro e não trava. Teste no M7.
5. Determinismo com troca de threads (fibers) → replay do mesmo input gera o mesmo hash por frame. Teste no M6.

### M0 — Ambiente (½–1 dia)

**Files:** `tools/check_env.sh`, `config/ydie/rom.toml`, `rom/YDIE.nds` (ignorado)

- [x] Instalar `clang cmake ninja-build gdb-multiarch git` e as dependências de build do melonDS listadas no README dele (Qt6, SDL2, libarchive, libenet, libzstd etc., só para o melonDS de referência), o binário `dsd-linux-x86_64` v0.12.1, Ghidra 11.2.1 + JDK 21 e dsd-ghidra 0.7.0.
- [x] Extrair o `.nds` do zip para `rom/YDIE.nds`.
- [x] `tools/check_env.sh` imprime as versões e o SHA-1 da ROM.
- **Verificar:** `bash tools/check_env.sh` mostra todas as ferramentas e `sha1=6fe9ab53…0c931`.

### M1 — Extração e análise com dsd (1–2 dias)

**Files:** `config/ydie/dsd/**`, `docs/rom-facts.md`

- [x] `dsd rom extract --rom rom/YDIE.nds --output-path extract/`
- [x] `dsd init --rom-config extract/config.yaml --output-path config/ydie/dsd --build-path build/dsd`, depois `dsd sig apply` (sintaxe exata conforme `dsd --help`).
- [x] Importar no Ghidra 11.2.1 com dsd-ghidra. Testar o pyghidra-mcp nesse projeto ou num projeto Ghidra separado e registrar a decisão em `docs/notes/ghidra.md`.
- **Verificar:** existem `arm9.bin` + `itcm.bin` + `dtcm.bin` (somando `0x101418` bytes), `arm7.bin` (`0x28D7C`) e 22 overlays com `ram=0x02112D80`. `dsd rom build` a partir de `extract/` reproduz a ROM, exceto os CRCs do cabeçalho (`0x6C`, `0x15E`). (`dsd check modules` compara módulos linkados e só se aplica a projetos de decomp.) `sig apply` identifica `OS_IrqHandler`, `OS_SaveContext`/`OS_LoadContext`, `FS_LoadOverlay` e as funções `SND_*` (se faltar alguma, anotar em rom-facts.md: é risco para o M4).
- **Resultado (2026-12-20):** tudo confere; detalhes em [rom-facts.md](rom-facts.md). `FS_LoadOverlay` foi achado por decompilação (a assinatura do dsd não casa), `SND_*` não foi identificado (não bloqueia: o som roda no ARM7). O pyghidra-mcp exige Ghidra ≥ 11.3; foi trocado por `tools/ghidra/decomp.sh` ([notes/ghidra.md](notes/ghidra.md)).

### M2 — Baseline no melonDS e risco de overlays (1–2 dias)

**Files:** `tools/ovl_check.py`, `tools/gdb/dump_slot.gdb`, `golden/` (ignorado)

- [x] Compilar o melonDS 1.1 com o stub GDB. Rodar o jogo até o título e capturar *golden frames* (logos e título) em frames fixos.
- [x] Com o GDB, a cada carga de overlay, despejar `0x02112D80..+size` e comparar o SHA-1 com o `ovXX.bin` extraído (`ovl_check.py`).
- [x] Anotar o tipo de save e se há verificações anti-flashcart.
- **Verificar:** `python3 -I tools/ovl_check.py extract/ golden/dumps/` mostra OK para cada overlay visto. **Se houver divergência, o código do overlay é reescrito em tempo de execução:** registrar em rom-facts.md e planejar `regions.txt` com `interpret`.
- **Resultado (2026-12-20):** `ovl_check.py` dá OK nos 4 overlays vistos (ov003, ov013, ov018, ov021): código idêntico ao da ROM, só `.data` muda. Golden frames e hashes em `golden/` gerados por `tools/golden.sh`, deterministas. Save: EEPROM 8 KiB. Detalhes em [rom-facts.md](rom-facts.md#execução-no-melonds-m2).
- **Mudanças em relação ao plano:** (1) o melonDS usado é o commit fixado do M3 (`906e9eb`, 1.1 + 75 commits), não a tag 1.1, para que os golden frames valham para o M5; (2) as capturas e os dumps vêm de um executor headless sobre o núcleo do melonDS (`tools/capture`), frame-exato e determinista, em vez da janela + GDB; o GDB foi testado à parte (`tools/gdb/dump_slot.gdb`); (3) a rota foi além do título, até a fazenda, para cobrir mais overlays. Notas de uso: [notes/melonds.md](notes/melonds.md).

### M3 — Núcleo vendorizado (1–3 dias) → portão G1

**Files:** `engine/ntr/**`, `engine/ntr/UPSTREAM.md`, `third_party/melonDS`, `CMakeLists.txt`, `CMakePresets.json`, `LICENSE`, `tools/check_no_game_data.py`

- [x] Copiar do FFCCEOT-Recomp (commit fixo) `recompiler/`, `runtime/`, `common/`, `tests/difftest`, `tools/import_dsd.py` e as partes genéricas de `third_party/CMakeLists.txt` (patches do melonDS).
- [x] Adicionar o submódulo melonDS em `906e9ebb27da` e o SDL3 3.4.22 via FetchContent.
- [x] Separar o que for específico de FFCC (camada `game/`, UI RmlUi) e anotar no UPSTREAM.md.
- **Verificar:** `cmake --preset dev && cmake --build --preset dev && ctest --preset dev` passa **sem ROM** no Linux (difftests do recompilador contra Unicorn verdes).
- **Resultado (2026-12-20): portão G1 aprovado** no mesmo dia; a opção B não é necessária.
  - `ctest --preset dev`: 6 de 6 testes passam, sem ROM.
  - No difftest, as 14 categorias ARM/Thumb dão 300/300 cada contra o Unicorn 2.1.4.
  - O build limpo leva ~15 s (554 passos) e não gera avisos no nosso código.
  - Origem (FFCC `34c9cab`) e mudanças locais: [engine/ntr/UPSTREAM.md](../engine/ntr/UPSTREAM.md).
- **Mudanças em relação ao plano:**
  1. O `stub.c` do difftest do FFCC dava segfault em toda instrução de memória. Ele era anterior ao código gerado virar módulo (`NTR_GAME_MODULE`) e nunca preenchia a tabela `ntr_host`. Foi corrigido aqui (UPSTREAM.md, item 5).
  2. Entraram dois testes extras: `sdl_backends` (o SDL3 compilado tem vídeo X11/Wayland e áudio) e `runtime_link` (o runtime e o melonDS linkam num executável).
  3. O CMake mínimo é 3.28, como no FFCC. Os módulos C++20 ficam desligados (`CMAKE_CXX_SCAN_FOR_MODULES OFF`), porque não há `clang-scan-deps` na máquina.
  4. A guarda `tools/check_no_game_data.py` lê os 25 SHA-1 de `config/ydie/rom.toml` (ROM, ARM9, ARM7, overlays). Além disso, bloqueia as pastas de dados, os dumps do slot e capturas do tamanho da tela do DS.
  5. O difftest só é registrado no ctest se existir `.venv` com unicorn (`tools/setup_dev_venv.sh`).

### M4 — Configuração do jogo YDIE (2–3 dias)

**Files:** `config/ydie/{rom.toml,functions.txt,hooks.txt,regions.txt}`, `src/game/known_rom.cpp`

- [x] `python3 -I engine/ntr/tools/import_dsd.py config/ydie/dsd config/ydie/` gera o `functions.txt`.
- [x] Recompilar o ARM9 e os 22 overlays para `build/dev/generated/`. O ARM7 continua no interpretador.
- [x] Verificação da ROM: aceita o SHA-1 completo ou os hashes de ARM9/ARM7/overlays; recusa qualquer outra coisa com mensagem.
- **Verificar:** o recompilador relata 0 instruções não decodificadas. `libydie_game.so` carrega e `ntr_game_load` devolve 22 overlays. Teste `rom_verify` com uma ROM modificada em 1 byte no ARM9 → recusa.
- **Resultado (2026-12-20):**
  - O recompilador relata `undefined instructions reached: 0`, sem avisos, em 10 287 funções e 397 465 instruções.
  - `ctest --preset dev` passa 9 de 9 com a ROM:
    - `game_module`: o `libydie_game.so` carrega, acha todos os hooks e devolve 22 overlays no slot `0x02112D80`;
    - `rom_check`: o dump conhecido e o *trimmed* são aceitos; 1 byte mudado no ARM9, no ARM7 ou no ov009, outro código de jogo, outra revisão e um dump cortado são recusados, cada um com mensagem.
  - Sem ROM, os 7 testes do M3 continuam passando.
  - Detalhes em [rom-facts.md](rom-facts.md#recompilação-m4).
- **Mudanças em relação ao plano:**
  1. A primeira recompilação tinha 11 instruções indefinidas, todas numa tabela de salto Thumb de `ov009:0x02123578` cujo índice era rebaseado. A causa estava no reconhecedor do núcleo. Corrigi com um teste de unidade da análise (`recomp_tables`), visto falhando antes da correção, em vez de um difftest: o erro era de análise, não de semântica de instrução. Registro em `engine/ntr/UPSTREAM.md`, item 6.
  2. `OS_InitContext` (`arm9:0x020076D8` [A]) foi identificado por decompilação e nomeado no `symbols.txt`, porque o hook de contexto precisa dele.
  3. O `hooks.txt` já traz os hooks que o modelo de threads do runtime exige (contexto ×3 e `OS_IrqHandler`), em `src/game/ydie_hooks.cpp`.
  4. A verificação ficou em `src/game/known_rom.cpp` mais a ferramenta `ydie-romcheck`, que o build roda antes do `ntr-recomp`. Os hashes vêm do `rom.toml`, lido pelo CMake. O comando do `ntr-recomp` usa `--allow-unknown-rom`, porque o teste dele só conhece o SHA-1 do arquivo inteiro.
  5. Pelas regras do plano, uma ROM com só dados do NitroFS alterados é aceita (o código é o conhecido). O teste registra isso.
  6. Sem `-DYDIE_ROM`, o CMake usa `rom/YDIE.nds` se existir. Os testes que precisam da ROM só são registrados nesse caso.

### M5 — Frontend SDL3 mínimo e primeira tela (3–5 dias) → portão G2

**Files:** `src/app/{main.cpp,video.cpp,audio.cpp,input.cpp}`

- [x] Duas telas empilhadas (256×384 × escala), teclado → botões, mouse → toque, áudio 48 kHz, renderizador software.
- [x] Flags `--exit-after-frames N`, `--screenshot-at N <png>` e `--frame-hash`.
- **Verificar:** `./build/dev/dwc-native rom/YDIE.nds --exit-after-frames 600 --screenshot-at 600 out.png` gera uma imagem idêntica ao golden do M2 (mesmo hardware melonDS). O log mostra a fração nativo/interpretado.
- **Resultado (2026-12-20):**
  - O comando acima (com `--headless`) gera um `out.png` com o mesmo hash do golden no frame 600. Esse frame é uma tela toda branca (o fade entre os logos e o vídeo), então a prova forte é a rota abaixo.
  - Rota do golden (`--input tests/scenarios/boot_to_hub.txt`, 12 000 frames: boot → título → New Game → nome do ovo → fazenda e tutorial), sem erro:
    - frames 240, 420, 2900, 3120 e 6830: idênticos ao golden, pixel a pixel;
    - frames 9800 e 12 000: mesma tela, 48 e 392 pixels diferentes, só em fases de animação (a setinha do menu, o Digimon e o cursor);
    - frames 900 e 1800 (vídeo de abertura): a mesma imagem aparece no golden de 1 a 7 frames depois. O jogo recompilado anda um pouco adiantado, porque o código gerado cobra 1 ciclo por instrução, sem as esperas de memória do ARM9.
  - O log ao sair dá a fração: na rota de 12 000 frames, o ARM9 fica 75,3% do tempo parado; dos ciclos ativos, 43,6% são do interpretador; das instruções, 31,4% são interpretadas (~8,6 × 10⁸ de ~2,7 × 10⁹). Tudo isso vem do bloco escrito à mão da ITCM, que só roda durante o vídeo de abertura (frames ~580–2700).
  - Com janela: 59 frames/s com ritmo (o DS faz 59,83), e o frame 420 continua idêntico ao golden. Sem janela: ~400 frames/s, ou ~240 frames/s durante o vídeo interpretado.
  - Som: 200,6 s de amostras em 12 000 frames (o tempo exato do DS), com pico em escala cheia. Os logos são mudos.
  - `ctest --preset dev`: 12 de 12, incluindo:
    - `recomp_regions` (recompilador);
    - `app_input` (teclas, toque e roteiro, com 5 mutações vistas derrubando o teste);
    - `dwc_native_golden` (frames 240, 420 e 2900 contra o golden; só roda se `golden/hashes.txt` existir).
- **Portão G2: passou.** Primeira tela (logos, vídeo, título e tutorial jogável) com o ARM9 recompilado, 2 dias depois do plano, dentro das 3 semanas.
- **Mudanças em relação ao plano:**
  1. O frame 582 caía ao desempilhar o endereço 0 dentro do assembly escrito à mão da ITCM, que o M1 já tinha apontado (`itcm:0x01FF8320`–`0x01FFEBBC`). Esse bloco virou a região `itcm_asm` com `interpret` em `config/ydie/regions.txt`.
  2. O recompilador ignorava `interpret` numa região que roda no próprio lugar: as funções da ITCM continuavam recompiladas, e as chamadas diretas do `main` iam para elas. Corrigi no núcleo com teste antes (`recomp_regions`). Registro em `engine/ntr/UPSTREAM.md`, item 8.
  3. Para medir a fração nativo/interpretado, o `Frame` do runtime passou a contar os ciclos do ARM9, os parados em `halt` e os do interpretador (UPSTREAM, item 9). Antes só havia o número de instruções interpretadas, sem o total.
  4. O `dwc-native` usa por padrão a velocidade do DS (`--cpu-speed 1`, cartão no ritmo do cartão). Com os padrões do runtime (4× e cartão instantâneo), a rota funciona igual, mas os tempos de carga mudam e o frame 600 deixa de bater com o golden. `--cpu-speed 2|4` e `--fast-cart` ficam como opção.
  5. Flags além do plano:
     - `--headless`: sem janela, som, ritmo nem save;
     - `--input`: o mesmo formato de roteiro do `ydie-capture`;
     - `--save`/`--no-save`, `--scale`, `--perf`, `--game-module`.
     O `--frame-hash` recebe um arquivo: uma linha por frame com `frame hash_da_imagem hash_do_estado`. O hash da imagem é o mesmo FNV-1a do `golden/hashes.txt`.
  6. **Para o M6:** a meta de < 1% interpretado não cabe enquanto o decodificador de vídeo da ITCM for interpretado. Ou ele ganha tradução própria (hooks em C ou suporte a esse estilo de assembly no recompilador), ou a métrica do M6 passa a separar o vídeo de abertura.

### M6 — Cobertura e determinismo (1–3 semanas)

**Files:** `config/ydie/*.txt`, `tools/scenario.py`, `tests/replay/`

- [x] Rota roteirizada: título → novo jogo → primeira batalha. Coletar os *misses* com `--trace-calls`, adicionar vtables e jump tables, e marcar código copiado para ITCM (por exemplo, o decoder VX) como `interpret`.
  - [x] Rota: `tests/scenarios/boot_to_hub.txt` + `hub_to_hunt.txt` + `hunt_to_battle.txt`, 38 400 frames.
  - [x] *Misses*: nenhum fora do bloco da ITCM que já é `interpret`.
- **Verificar:** menos de 1% das instruções ARM9 interpretadas na rota, e dois replays do mesmo input com hashes por frame idênticos.
- **Resultado (2026-12-21):** rota e determinismo cumpridos. A meta de 1% só cumpre sem o vídeo de abertura.
  - **A rota.** Tutorial da fazenda, Access Menu, globo e mapa de caça, captura de dois Digimon, menu de lutas, montagem do time e a primeira batalha inteira ("Tutorial Match"), até a tela de resultado. O melonDS de referência segue a mesma rota com os mesmos roteiros.
  - **Determinismo.** Dois replays paralelos dão os mesmos hashes de imagem e de estado nos 38 400 frames. O teste `dwc_native_replay` (`tests/replay/check_replay.py`, ~90 s) roda isso a cada `ctest`. Como dois replays iguais não dizem até onde a rota foi, o teste também confere o overlay carregado em cinco frames: caça (`ov000`), base (`ov018`), menu de lutas (`ov010`), batalha (`ov019`) e resultado (`ov008`). Foi visto falhando com um START a mais no segundo replay, com entrada no interpretador fora da faixa permitida e sem o roteiro da batalha.
  - **Cobertura.** O interpretador só entra em `itcm:0x01FF8320` e `itcm:0x01FFDD00`: 2100 chamadas, todas do decodificador do vídeo de abertura. Fora do vídeo, **0 instruções interpretadas**. Nenhuma vtable ou jump table faltando. O `dwc_native_replay` falha se aparecer qualquer outra entrada.
  - **Os números da meta de 1%:**
    - com a abertura assistida inteira: 8,6 × 10⁸ instruções interpretadas, de ~8,3 × 10⁹ (10,34%);
    - com START no primeiro frame do vídeo (frame 585): 5,8 × 10⁶ instruções, 0,08% da rota;
    - sem o vídeo: 0%.
    Ficou em aberto a decisão do item 6 do M5: traduzir o decodificador ou separar o vídeo na métrica. **Resolvido no M7:** o decodificador roda recompilado, e a rota inteira tem 0 instruções interpretadas.
  - **A captura** exigia um laço rápido: cada ponto da corda vive ~19 frames, e as tentativas antigas levavam 45 ou mais. A regra está em [rom-facts.md](rom-facts.md#corda-a-regra-do-laço).
  - **Mesmo resultado que o melonDS, com a mesma semente.** Com as opções padrão, o time ganha no melonDS e perde no port. A causa é o sorteio: o jogo tira a semente de hora + minuto + segundo do relógio do DS, que é 12:00:00 no `ydie-capture` e 00:00:00 no port. Com `ydie-capture --rtc 2000-01-01T00:00:00`, o melonDS sorteia o mesmo time, mostra os mesmos danos nas telas comparadas e também perde, e os 217 canais do gerador terminam iguais. A diferença "TP DOWN 4!" / "3!" no treino tinha a mesma causa.
- **Mudanças em relação ao plano:**
  1. Roteiros: `DRAG x0 y0 x1 y1` (caneta em linha reta durante o hold) no `dwc-native` e no `ydie-capture`, com a mesma conta inteira, e `--input` repetível nos dois. Teste em `app_input`.
  2. Ferramentas de exploração: `tools/scenario.py` monta folhas de contato de um trecho da rota; `ydie-capture --ram-dump A-B:dir` e `dwc-native --ram-dump N arquivo` despejam a RAM principal; `dwc-native --watch-write ADDR` registra quem escreve numa variável (UPSTREAM.md, item 10).
  3. O `dwc-native` não acerta o RTC: o relógio emulado parte sempre de 00:00:00. Isso ajuda os replays, mas a semente do sorteio é sempre a mesma, então **toda partida usa a mesma sequência de sorteios**. Para jogar, o certo é usar a hora local, com `--rtc` fixo para testes. Fica para o M7. **Resolvido no M7.**

### M7 — Particularidades do DWC (1–2 semanas)

- [x] Salvar no jogo → reiniciar → carregar. Save ausente ou corrompido não derruba o programa (2026-12-21; detalhes em [notes/m7.md](notes/m7.md)).
- [x] Vídeo `.vx` toca pelo decoder recompilado (2026-12-21; detalhes em [notes/m7.md](notes/m7.md)).
- [x] Música SDAT toca (ARM7 + SPU do melonDS) (2026-12-21; detalhes em [notes/m7.md](notes/m7.md)).
- [x] Menu DWC offline mostra erro sem travar (2026-12-21; detalhes em [notes/m7.md](notes/m7.md)).
- [x] Relógio: hora local por padrão e `--rtc` fixo nos testes (2026-12-21; detalhes em [notes/m7.md](notes/m7.md)).
- **Verificar:** checklist em `docs/notes/m7.md`, com capturas e logs.

**Fora da base (depois):** OpenGL com upscale, layouts de tela, remapeamento de gamepad, widescreen por hooks e servidores de revival do WFC.

### Execução

Recomendação: executar M0–M2 diretamente na sessão (são exploratórios e dão resultado imediato) e usar subagent-driven a partir do M3, quando há código com interfaces entre tarefas.
