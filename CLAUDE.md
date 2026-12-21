# Digimon World Championship — port nativo Linux (recompilação estática NDS)

Responda em português. Identificadores, commits e comentários de código em inglês.

## O que é
ARM9 + 22 overlays de `YDIE` (NitroSDK 4.2) → C via ntr-recomp → `libydie_game.so`,
executada pelo ntr-runtime. O melonDS (submódulo GPL-3) fornece o resto do hardware:
ARM7 no interpretador com FreeBIOS, GPU 2D/3D, SPU, DMA, timers, cartão e Wi-Fi.
Plano e marcos: docs/plano-base.md. Pesquisa: docs/RESEARCH.md. Fatos da ROM: docs/rom-facts.md.

## Regras inegociáveis
- NUNCA versionar dados do jogo: bytes da ROM, código gerado, assets, saves, dumps.
  `rom/ extract/ build/ golden/` são ignorados; `config/` só tem endereços e nomes.
  Rode `python3 -I tools/check_no_game_data.py` antes de cada commit.
- Scripts que leem dados derivados da ROM: `python3 -I`, nunca rodados de dentro de `extract/`.
- Mudança em `engine/ntr/` só com entrada em `engine/ntr/UPSTREAM.md` (o quê e por quê).
- Fonte da verdade de símbolos: `config/ydie/dsd/` (texto). O Ghidra é só visualizador: a sincronização
  vai do dsd para o Ghidra (`tools/ghidra/sync.sh`), nunca o contrário; renomeie nos `symbols.txt`.
- Não declarar algo "funcionando" sem a verificação do marco (comando + saída esperada).

## Notação de endereços
- Sempre `módulo:endereço` → `arm9:0x02000800`, `ov07:0x02113A40`, `arm7:0x02380000`.
  Os 22 overlays compartilham o slot `0x02112D80`: um endereço sem módulo é ambíguo.
- Diga o modo: `[A]` ARM ou `[T]` Thumb. Em tabelas e ponteiros, bit0 = 1 significa Thumb.

## ARMv5TE (ARM946E-S) — armadilhas ao ler ou traduzir
- Interworking: `BX`/`BLX reg`, `LDR pc,…`, `LDM …{pc}` e `POP {pc}` trocam de modo pelo bit0
  (no v5, LDM/POP com PC também trocam). `BLX imm` sempre vai para Thumb.
- Thumb `BL` são duas meias-palavras (prefixo + sufixo); não as separe.
- Execução condicional em toda instrução ARM. Flags: C de shifts (`LSL #0`, `LSR #32`, `ASR #32`,
  `RRX`); `MULS` não define C/V de forma útil; QADD/QSUB saturam e setam Q.
- `LDR` desalinhado no ARM9 rotaciona a palavra; `LDRD`/`STRD` exigem registrador par.
- ARMv5TE: CLZ, SMULxy/SMLAxy/SMULWy, QADD/QDADD, LDRD/STRD, PLD (no-op), BLX.
- CP15 (`MCR/MRC p15`): mapeamento de ITCM/DTCM, cache como no-op. `SWI` → BIOS HLE.
- Jump tables: `ADD pc, pc, rN, LSL #2` e `LDR pc, [pc, rN, LSL #2]`. Literal pools ficam
  após o fim da função: não os decodifique como código.

## Convenções do NitroSDK / jogo
- AAPCS: r0–r3 argumentos, r0 (r0:r1 para 64 bits) retorno, r4–r11 callee-saved, pilha
  alinhada a 8, r12 scratch. Pilhas de thread e IRQ ficam na DTCM.
- Ponto fixo: `fx32` = 20.12, `fx16` = 4.12, `fx64`. `FX_Mul(a,b) = (s64)a*b >> 12`.
- Threads: `OS_SaveContext`/`OS_LoadContext` são tratados por fibers no runtime; não "simplifique".
- Overlays: `FS_LoadOverlay` / `FS_StartOverlay` chamam as funções `sinit`. A residência
  é detectada por *probe words*; código reescrito em tempo de execução vai para `regions.txt` como `interpret`.
  Assembly escrito à mão que quebra as convenções de chamada, mas não se reescreve, vai como `whole` (recompilado).
- Corrotina do jogo: `ov008:0x0211681C` usa `setjmp`/`longjmp` próprios (`arm9:0x0202B3FC`/`0x0202B408`); o recompilador a reconhece e a lista (UPSTREAM.md, item 15).
- Bibliotecas presentes: NitroSDK 4.2, NitroSystem (G2d/G3d/Snd), DWC 3.0, WiFi 2.1,
  Actimagine VX, Ubiquitous CPS/SSL. Antes de analisar uma função, confira se ela já tem nome via `dsd sig apply`.

## Tradução ARM → C (ao escrever hooks ou revisar o emissor)
- Use `uint32_t`/`int32_t`; shifts ≥ 32 sempre explícitos; overflow assinado nunca implícito.
- Antes de mudar o recompilador: escreva um difftest (Unicorn) que falhe e depois corrija.
- Hooks: `replace` / `before` / `instead` em `config/ydie/hooks.txt`; código em `src/game/`.

## Comandos
- Ambiente: `bash tools/check_env.sh`
- Extrair: `dsd rom extract --rom rom/YDIE.nds --output-path extract/`
- Analisar: `dsd init --rom-config extract/config.yaml --output-path config/ydie/dsd --build-path build/dsd`
- Primeira vez: `git submodule update --init --recursive` (melonDS) e `bash tools/setup_dev_venv.sh` (unicorn, para o difftest)
- Build/teste: `cmake --preset dev && cmake --build --preset dev && ctest --preset dev`
- Jogo recompilado: o build gera `build/dev/libydie_game.so` quando há `rom/YDIE.nds` (ou `-DYDIE_ROM=…`); relatório do recompilador em `build/dev/recomp_report.txt`, código gerado em `build/dev/generated/` (nunca versionar)
- Conferir uma ROM: `./build/dev/src/game/ydie-romcheck <rom.nds>`
- Difftest do recompilador à parte: `.venv/bin/python -I engine/ntr/tests/difftest/difftest.py --recomp build/dev/engine/ntr/recompiler/ntr-recomp [--only cat] [--count N]`
- Rodar: `./build/dev/dwc-native rom/YDIE.nds [--headless] [--exit-after-frames N] [--screenshot-at N f.png] [--frame-hash f.txt] [--audio-out f.wav] [--input roteiro.txt] [--trace-calls] [--perf]`
  (`--headless`: sem janela, som nem ritmo; só usa save com `--save FILE`. Ao sair, o log dá a fração interpretada do ARM9. Padrão: velocidade do DS, como o golden.)
- Contra o golden: `ctest --preset dev -R dwc_native_golden`; a rota completa usa `--input tests/scenarios/boot_to_hub.txt --exit-after-frames 12000`
- Rota do M6 (até o fim da primeira batalha, 38 400 frames): `--input tests/scenarios/boot_to_hub.txt --input tests/scenarios/hub_to_hunt.txt --input tests/scenarios/hunt_to_battle.txt`.
  Determinismo, cobertura e overlays da rota: `ctest --preset dev -R dwc_native_replay` (~90 s). Roteiro: `<frame> <hold> KEY...`, `TOUCH x y`, `DRAG x0 y0 x1 y1`
- Explorar a rota: `python3 -I tools/scenario.py --input … --from A --to B --every N --out build/…png` (folha de contato);
  RAM frame a frame no melonDS: `build/capture/ydie-capture … --ram-dump A-B:build/…` (despejos ficam em `build/`)
- Achar quem muda uma variável no port: `dwc-native … --ram-dump N build/….bin` (RAM principal após o frame N; repetível)
  e `--watch-write 0xADDR` (log de cada escrita do ARM9 na palavra, com a pilha)
- Referência no melonDS (golden frames, hashes, dumps do slot): `tools/golden.sh`
  (executor headless `build/capture/ydie-capture`; opções no topo de `tools/capture/capture.cpp`)
- Som: `ctest --preset dev -R audio` (música e passo do vídeo contra `golden/audio.wav`; fila da placa com relógio simulado).
  `--audio-out f.wav` grava o som no `dwc-native` e no `ydie-capture`; as gravações ficam em `build/` ou `golden/`
- Jogar por programa, olhando a memória: `tools/player.py` (classe `Game`; usa `dwc-native … --control`, comandos no topo de `src/app/control.hpp`).
  Grava os eventos como roteiro, para repetir com `--input` no port e no `ydie-capture`. Testes: `ctest --preset dev -R "dwc_native_control|dwc_native_title"`
  (o segundo vence o primeiro título, ~2 min). O que foi percorrido do jogo: docs/notes/jogo-completo.md
- Save: `ctest --preset dev -R save` (arquivo no disco; salvar, reiniciar, carregar e saves estragados, com os roteiros
  `new_game_and_save.txt` e `continue_and_save.txt`). No melonDS: `ydie-capture --save in.sav --save-out out.sav`
- Rede: o DS do port não tem internet (`RuntimeOptions::internet = false`); `ctest --preset dev -R offline` percorre os menus de rede
- Navegador (`web/`, docs/plano-web.md): `source build/emsdk/emsdk_env.sh`, `cmake --preset web && cmake --build --preset web`; o site sai em `build/web/site`.
  `ctest --preset web`: partes da página, 38 400 frames contra o `dwc-native` (~3 min) e a guarda no que será publicado (`tools/check_no_game_data.py --site`).
  Em navegadores: `python3 -I web/tests/browser.py build/web/site rom/YDIE.nds --save SAVE.sav --work build/… [--browser chromium|firefox] [--part computer|phone|private]`
  (Playwright; o Firefox dele não otimiza WebAssembly, então a velocidade se mede com `web/tests/speed.py` no navegador instalado). Sem página, no Node: `web/tests/run.mjs`.
  O site nunca leva código gerado: a tradução da ROM acontece no navegador de quem joga
- Relógio do DS: hora local ao jogar; 2000-01-01T00:00:00 com `--headless` ou `--input`; `--rtc AAAA-MM-DDTHH:MM:SS` fixa outro.
  Para comparar o port com o melonDS, passe o mesmo `--rtc` ao `ydie-capture` (o padrão dele é 2010-01-01T12:00:00): a semente do sorteio vem do relógio (docs/rom-facts.md, "Sorteio")
- Overlays vs RAM: `python3 -I tools/ovl_check.py extract/ golden/dumps/`
- GDB (melonDS, ARM9:3333 / ARM7:3334): `gdb-multiarch -batch -x tools/gdb/<script>.gdb`

Os comandos acima passam a existir conforme os marcos (M0–M5) são concluídos.

## Ferramentas de análise
- Decompilação: `tools/ghidra/decomp.sh <módulo:endereço>...` (Ghidra 11.2.1 headless, só leitura, ~3 s).
  Depois de editar `symbols.txt`: `dsd dis` (valida) e `tools/ghidra/sync.sh`. Sem MCP do Ghidra por enquanto
  (pyghidra-mcp exige Ghidra ≥ 11.3; ver docs/notes/ghidra.md). Alternativa leve: radare2 (loader `bin_ninds`).
- Ao pedir o decompile de uma função, informe `módulo:endereço` e o modo; prefira ler os
  símbolos em `config/ydie/dsd/` antes de abrir o Ghidra.
- Referência de hardware: GBATEK; comportamento: melonDS (o código-fonte é a referência de regra).
