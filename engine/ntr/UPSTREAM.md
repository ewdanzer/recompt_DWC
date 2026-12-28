# engine/ntr — origem e mudanças locais

Núcleo de recompilação estática NDS (ntr-recomp, ntr-runtime, common), vendorizado do
**[JonathanDC64/FFCCEOT-Recomp](https://github.com/JonathanDC64/FFCCEOT-Recomp)**, GPL-3.0-or-later.

| | |
|---|---|
| Commit de origem | `34c9cab078a5e88ea5f6763152eb68643cac5941` (2026-12-16, "Merge PR #28 … version 0.3.2-alpha") |
| melonDS que os patches esperam | `906e9ebb27da8c6a715cd7abab4abfe8a8d29427` (o mesmo pin do FFCC; submódulo em `third_party/melonDS`) |
| Vendorizado em | 2026-12-20 (M3) |

Regra do projeto: **toda mudança em `engine/ntr/` ganha uma entrada aqui** (o quê e por quê).

## O que veio, e para onde

| FFCC `34c9cab` | aqui | Estado |
|---|---|---|
| `recompiler/` | `recompiler/` | idêntico |
| `runtime/` | `runtime/` | idêntico |
| `common/` | `common/` | sem `aes.*` e `wii_disc.*`; `CMakeLists.txt` e `known_roms.cpp` mudados (abaixo) |
| `tests/test_common.cpp`, `test_gx.cpp`, `test_input.cpp` | `tests/` | `test_common.cpp` mudado (abaixo) |
| `tests/difftest/{difftest.py,stub.c}` | `tests/difftest/` | `stub.c` corrigido (abaixo) |
| `tools/import_dsd.py`, `tools/rominfo/main.cpp` | `tools/` | idênticos |
| `third_party/CMakeLists.txt` | `melonds/CMakeLists.txt` | só a parte do melonDS (abaixo) |
| `third_party/{ffcc_stable_uv.inc,ffcc_smooth_tex.glsl,compat/dirent.h}` | `melonds/` | idênticos |

`engine/ntr/CMakeLists.txt` e `tests/CMakeLists.txt` são nossos: substituem os trechos dos CMakeLists do FFCC
(raiz, `tools/`, `tests/`) que constroem o núcleo.

## O que ficou de fora (específico de FFCC)

- `game/`: a camada do jogo FFCC (hooks, config `cfie`/`cfip`, frontend, UI RmlUi + FreeType, fontes, recursos).
- `common/{aes,wii_disc}.{cpp,hpp}`: leitura do disco da versão Wii, usada só pelo FFCC.
- Os testes do jogo, da UI e do disco Wii; `tools/scenario.py`, `tools/port_region.py`; empacotamento (AppImage,
  instaladores), os presets CMake e os documentos do FFCC.
- A parte SDL3/FreeType/RmlUi de `third_party/CMakeLists.txt`: o SDL3 vem do `CMakeLists.txt` da raiz
  (FetchContent, `release-3.4.22`; o FFCC usa `release-3.4.18`).

## Mudanças locais

1. **`common/CMakeLists.txt`**: sem `aes.cpp` e `wii_disc.cpp`, que não foram trazidos.
2. **`common/src/known_roms.cpp`**: a tabela `kKnownRoms` lista o dump YDIE (SHA-1 `6fe9ab53…0c931`, CRC32
   `ab98d34d`) em vez dos dois do FFCC. As funções `crc32`/`crc32_hex` ficaram iguais.
3. **`tests/test_common.cpp`**: `test_known_roms` confere a entrada YDIE (código, suporte, CRC32).
4. **`melonds/CMakeLists.txt`** (era `third_party/CMakeLists.txt`):
   - só a parte do melonDS: `melonds_core`, `melonds_net` (libslirp) e `melonds_teakra`;
   - `MELONDS_DIR` aponta para `third_party/melonDS` da raiz (variável de cache);
   - `MELONDS_VERSION_SUFFIX` vale `-ydie`;
   - a seção SDL3/FreeType/RmlUi foi removida.
   - **Os patches `ffcc_patch` ficaram sem mudança**, inclusive os nomes `Ffcc*` (`FfccGxCommandHook`,
     `FfccWideExtra`, `FfccHudEdges`, `FfccStableUV`, `FfccSmoothTex`, `FfccFastCart`…). O runtime referencia esses
     símbolos (`runtime/src/gx_hook.hpp`, `runtime.cpp`), e todos são no-op enquanto valem 0. Renomeá-los mudaria
     o `runtime/` sem ganho.
   - Se o texto de um patch não for encontrado, o configure falha (`ffcc_patch` → `FATAL_ERROR`). Por isso o pin do
     melonDS só muda junto com uma atualização do núcleo.
5. **`tests/difftest/stub.c`**: corrige um segfault em toda instrução que acessa memória.
   - Causa: desde `0875cdd` ("The recompiled game is a loadable module (#42)"), o `funcs.h` gerado define
     `NTR_GAME_MODULE`, e o código gerado passa a chamar os serviços (`read32_slow`…) pela tabela `ntr_host`.
   - O stub é de antes dessa mudança (último commit `5fda856`): ele nunca chamava `ntr_game_load`, então
     `ntr_host` ficava zerada e todo load ou store chamava o endereço 0. As categorias sem memória passavam,
     o que escondia o problema; o difftest não é um ctest no FFCC.
   - Correção: `dt_set_code` monta um `NtrHostApi` com `NTR_RUNTIME_SERVICES` (como `ntr_fill_host_api` no
     runtime), chama `ntr_game_load` e guarda o `NtrGameInfo`. `dt_run` procura a função na tabela devolvida e
     conta erro se o módulo recusou a tabela.
   - Candidato a PR upstream.
6. **`recompiler/src/decode.cpp` (`thumb_jump_table`)**: limite das tabelas Thumb com índice rebaseado (M4).
   - Um `switch` cujo menor caso é `lo > 0` sai do mwcc como `cmp rV, #n; bgt default; mov rI, rV; sub rI, #lo;
     bmi default` antes do idiom da tabela. O limite só era procurado como `cmp rI, #n`: sem ele, a leitura sem
     limite tomava o resto da cadeia de comparações como entradas, com alvos a ±10 KB.
   - No YDIE, isso deu 11 "instruções indefinidas" em `ov009:0x02123578`.
   - Agora, quando as três instruções antes do `add rI, rI, rI` são `adds rI, rV, #0; sub rI, #lo; bmi`, o limite
     é procurado também como `cmp rV, #n`, e a tabela tem `n − lo + 1` entradas.
   - Teste novo: `tests/test_recomp_tables.cpp` (`recomp_tables`), com código montado à mão; falhava antes (7
     entradas e 1 instrução indefinida). Candidato a PR upstream.
7. **`tools/import_dsd.py`**: opção `--title` para o cabeçalho do `functions.txt`, que tinha o título do FFCC fixo.
   O padrão continua o do FFCC.
8. **Regiões `interpret` no próprio lugar** (`recompiler/include/recomp/recomp.hpp`, `src/program.cpp`,
   `src/analysis.cpp`, `src/emit.cpp`) (M5).
   - No FFCC, a única região `interpret` é copiada de um overlay para a ITCM: as funções dela não existem em nenhum
     outro módulo, então toda chamada passa pelo runtime, que interpreta.
   - No YDIE, o assembly escrito à mão já está na ITCM carregada no boot (`regions.txt`: `itcm_asm`, origem =
     destino). As funções da ITCM nesses endereços continuavam recompiladas, e as chamadas diretas do `main` iam
     para elas: só os saltos calculados caíam no interpretador. O código recompilado desempilhava um endereço que
     outra rotina tinha empilhado e saltava para 0 no frame 582.
   - Agora `Program::in_place(região)` reconhece a região cujos bytes o módulo pai já tem nos mesmos endereços, e
     `Program::interpreted(módulo, endereço)` também cobre o código do pai debaixo dela. A análise não cria essas
     funções; o emissor manda as chamadas para `ntr_call`. Na escolha das *probe words*, o pai deixa de contar
     como módulo a distinguir (é o mesmo código), o que tirava o aviso "cannot be told apart".
   - Regiões copiadas para outro endereço, como a do FFCC, não mudam.
   - Teste novo: `tests/test_recomp_regions.cpp` (`recomp_regions`); falhava antes (funções recompiladas, chamada
     ligada estaticamente, aviso do emissor). Candidato a PR upstream.
9. **`runtime/include/ntr/runtime.hpp` (`Frame`), `runtime/src/runtime.cpp`**: contadores por frame dos ciclos do
   ARM9 (`cycles`), dos ciclos parados em `halt` (`halted_cycles`) e dos ciclos no interpretador (`interp_cycles`)
   (M5). Com eles o frontend calcula a fração do trabalho do ARM9 feita pelo interpretador; antes só havia o número
   de instruções interpretadas, sem o total para comparar.
10. **`runtime/include/ntr/runtime.hpp` (`RuntimeOptions::watch_write`), `runtime/src/runtime.cpp`,
    `runtime/src/runtime_internal.hpp`**: registra no log cada escrita do ARM9 numa palavra da RAM (M6): frame,
    thread, valor, registradores e o topo da pilha. Serve para achar qual função muda uma variável, sem GDB.
    - A página de 4 KB da palavra sai da tabela de escrita rápida, e as escritas nela passam por `bus_write*`.
      Com a opção desligada (0), as tabelas ficam iguais e o código gerado não muda.
    - Os registradores do log são os da última chamada (o código gerado só os sincroniza aí). Quem escreveu se
      descobre pelos endereços de retorno na pilha.
11. **Blocos `whole`: código escrito à mão recompilado** (`recompiler/include/recomp/recomp.hpp`,
    `src/program.cpp`, `src/analysis.cpp`, `src/emit.cpp`, `src/main.cpp`) (M7).
    - O decodificador de vídeo da ITCM empilha o endereço de retorno numa rotina e desempilha em outra, e chama e
      salta por tabelas de endereços absolutos. Traduzindo cada rotina como uma função C que retorna, esse código não
      funciona: o retorno do C e o retorno do jogo não casam. Por isso ele era `interpret` (item 8).
    - Com a opção `whole` em `regions.txt`, cada rotina do bloco vira uma função C que devolve o próximo endereço do
      jogo em `R(15)`, e um laço (`fn_…_whole`) chama a parte seguinte até o bloco voltar a quem o chamou. Chamada,
      retorno e salto calculado viram a mesma coisa. Desvios dentro de uma rotina continuam `goto`.
    - Os destinos possíveis vêm da análise: entradas conhecidas, endereços de retorno (`bl`, `mov lr, pc`,
      `add lr, pc, #n`), palavras do bloco que são endereços do bloco (as tabelas) e `adr` perto de um salto. Um
      destino que faltar cai no interpretador até o fim da chamada, e o log o mostra.
    - As entradas são chamadas de fora como qualquer função. O bloco não é um módulo nem uma região para o runtime.
      A opção exige origem = destino e não combina com `interpret`.
    - **Por que não uma função C só:** foi a primeira versão. Com ~6300 instruções e 764 destinos num `switch`, o
      clang 18.1.3 com `-O1` gerou código que lia um espaço da pilha (`rsp+0x30`) que nenhuma instrução da função
      escrevia, e o jogo caía. Com uma função por rotina (262 partes), não acontece.
    - Testes: categoria `whole` do difftest (`tests/difftest/whole.s`, um bloco escrito para o teste, contra o
      Unicorn do começo ao fim da chamada; 20 de 30 casos falhavam antes) e `recomp_regions`. O `stub.c` passou a
      executar chamadas a funções que existem e a chamar `ntr_poll` em toda oportunidade, estragando `R(15)`, como
      faria outra thread do jogo. O modo `--raw` do recompilador ganhou `--raw-whole <endereço> <tamanho>`.
    - `cost=N` (centésimos de ciclo por instrução; 100 se não for dado) diz quanto o código do bloco conta no relógio
      do ARM9. O decodificador lê muito a memória principal, e contando um ciclo por instrução ele acabava cada imagem
      cedo demais: o vídeo do DWC ficava 78 ms à frente da música. Só vale para blocos `whole`. O difftest não vê ciclos
      (o Unicorn não os conta); o teste é o `recomp_regions`, e o efeito, o `dwc_native_audio`.
    - Regiões `interpret` não mudam. Candidato a PR upstream (o FFCC interpreta o decodificador dele).
12. **`runtime/include/ntr/runtime.hpp` (`ClockTime`, `RuntimeOptions::clock`), `runtime/src/runtime.cpp`**: data e hora
    do relógio do DS ao ligar (M7). O núcleo nunca acertava o RTC do melonDS, que partia sempre de 2000-01-01
    00:00:00, e o DWC tira do relógio a semente dos sorteios. O padrão continua sendo essa data. Depois de ligar, o
    relógio conta o tempo emulado, não o do computador. Teste: `dwc_native_clock` (`tests/check_clock.py`).

13. **`runtime/include/ntr/runtime.hpp` (`RuntimeOptions::internet`), `runtime/src/melon_platform.cpp`**: rede do DS
    desligada (M7). Com `internet = false`, o ponto de acesso emulado continua no ar, mas os pacotes são descartados,
    como no `ydie-capture`. O padrão do núcleo não muda (NAT ligado); o `dwc-native` desliga. Com o NAT, a consulta de
    nomes do melonDS (`Net_Slirp`, `getaddrinfo`) para a emulação até o servidor responder: 10 s por tentativa quando
    ele não responde. Teste: `dwc_native_offline` (`tests/check_offline.py`).

14. **`runtime/include/ntr/runtime.hpp` (`Runtime::main_ram`), `runtime/src/runtime.cpp`, `runtime_internal.hpp`**: a
    RAM principal do console, para ler e escrever em `Host::on_frame`. Serve à opção `--control` do `dwc-native`, com
    que um programa de fora joga olhando a memória. Sem ela, nada muda. Teste: `dwc_native_control`.
15. **Corrotinas feitas com `setjmp`/`longjmp`** (`recompiler/include/recomp/recomp.hpp`, `src/analysis.cpp`,
    `src/emit.cpp`, `src/main.cpp`).
    - No YDIE, a cena que entrega a medalha de um título (`ov008:0x0211681C`) é um estado que roda um passo por
      chamada: guarda os registradores com `main:0x0202B3FC` (`setjmp`), devolve −1 e, na chamada seguinte, volta ao
      meio da função com `main:0x0202B408` (`longjmp`). Como função C comum, o retorno do `longjmp` virava um salto
      para um endereço que não é entrada de função nenhuma, e a cena recomeçava a cada frame: o jogo congelava em
      preto depois de qualquer título ganho.
    - `context_routine` reconhece o par pelo código: rotina ARM curta que começa com `stm`/`ldm` de uma lista com
      `sp` e `lr` por outro registrador e termina em `bx lr`. Numa função que chama os dois, a chamada ao `longjmp`
      passa a emitir as instruções dele no lugar e um `switch` com os retornos das chamadas ao `setjmp` (`goto`). Só vale
      se o `sp` restaurado for o da função: ela acabou de refazer o próprio quadro no mesmo lugar da pilha. Se não
      for, o salto vai para o runtime, como antes.
    - `OS_SaveContext`/`OS_LoadContext` não são afetados (gravam `r0`–`r14` com outra forma e são *hooks*).
    - O recompilador lista as corrotinas (`coroutine fn_…: goes on at N places`). O YDIE tem uma.
    - Teste: categoria `resume` do difftest (`tests/difftest/resume.s`, escrita para o teste); antes, 0 de 30 casos. O
      `stub.c` passou a desistir depois de 1000 saltos sem destino, para o caso falhar em vez de rodar para sempre.
      No jogo: `dwc_native_title`. Candidato a PR upstream.
16. **`runtime/src/runtime.cpp` (`lookup`)**: com uma só função conhecida num endereço, ela era devolvida sem conferir
    se o overlay dela estava carregado. Todos os 22 overlays do YDIE dividem um slot, então um salto para o meio de uma
    função do ov008 rodava a função do ov000 que começa no mesmo endereço, em silêncio. Agora só o módulo fixo
    dispensa a conferência; para os overlays, sem residente, o runtime interpreta o que está na memória. Teste:
    `runtime_overlays` (`tests/test_runtime_overlays.cpp`, com uma ROM inventada). Candidato a PR upstream.
17. **Versão para o navegador** (`docs/plano-web.md`). No build com Emscripten; o nativo não muda.
    - `recompiler/include/recomp/wasm.hpp`, `src/emit_wasm.cpp` (novos), `src/main.cpp` (`--wasm FILE`): o recompilador
      também emite WebAssembly, direto, sem compilador C. Cada função é `fn(ponto) -> próximo endereço` e não deixa nada
      na pilha do hospedeiro entre dois pontos de sincronização, porque o navegador não oferece *fibers*. Os ciclos e as
      consultas ao agendador ficam nos mesmos lugares do emissor de C. Só aceita *hooks* `replace`.
      `emit.cpp`: a escolha das *probe words* dos overlays virou `overlay_probes`, usada pelos dois emissores.
    - `runtime/src/flat.cpp`, `include/ntr/flat.hpp` (novos): com `NTR_FLAT`, o despachante, as threads do jogo e os
      serviços que o código gerado importa. Escreve na memória do jogo os mesmos *tokens* de thread do nativo.
      `runtime.cpp`/`runtime_internal.hpp`: partes só do nativo sob `#ifndef NTR_FLAT`; `Runtime::run_frame()` roda até o
      fim do frame e volta (só com `NTR_FLAT`); `RuntimeOptions::late_input` lê os botões no início dele; `fatal()` lança
      exceção em vez de abortar, para a página mostrar o motivo; `halt()` pode atravessar o fim do frame.
    - `melonds/CMakeLists.txt`, `runtime/CMakeLists.txt`, `melon_platform.cpp`: sem OpenGL, slirp, sockets nem threads
      no Emscripten (`NTR_NO_NETWORK`: nenhum outro console ao alcance).
    - `RecompNDS` nasce em memória zerada, nos dois builds. O construtor da `GPU` do melonDS lê `VRAMCaptureBlockFlags`
      antes de zerá-lo; em memória já usada, isso chamava um renderizador que ainda não existe. Candidato a PR no melonDS.
    - Testes: `difftest_wasm` (as mesmas categorias, com `tests/difftest/wasm_host.mjs`, e com a troca de thread simulada em
      metade das execuções); categoria nova `program` nos dois emissores (60 funções ARM/Thumb aleatórias com laços,
      chamadas e *jump tables*); `web_as_native` (`ctest --preset web`): 38 400 frames iguais aos do nativo.

18. **`melonds/CMakeLists.txt` (patch de `GPU3D_Soft.cpp`)**: a thread que desenha o 3D por software. O modo sem fio do jogo
    escreve no `VCOUNT`, e o melonDS recomeça o quadro 3D no meio. A thread só marcava que estava ocupada depois de acordar;
    se o recomeço caía antes disso, o quadro era desenhado duas vezes, sobrava um `RenderDone`, e daí em diante
    `FinishRendering` nunca mais esperava: o jogo escrevia nos polígonos que a thread ainda usava, até uma queda
    (vista uma vez, no `dwc_native_offline`). Agora quem pede o quadro é que marca, e a espera vale também com o quadro
    abortado. As imagens não mudam. Teste: `render_thread` (`tests/test_render_thread.cpp`), que atrasa a thread de
    propósito. Candidato a PR no melonDS.

## Verificação (portão G1)

```
cmake --preset dev && cmake --build --preset dev && ctest --preset dev
```

Resultado em 2026-12-20, sem ROM: 6 de 6 testes passam (`sdl_backends`, `runtime_link`, `common`, `gx`,
`input`, `difftest`; desde o M4 também `recomp_tables`). No difftest, as 14 categorias ARM/Thumb dão 300/300 cada contra o Unicorn 2.1.4. Para que o
difftest seja registrado, é preciso o `.venv` (`tools/setup_dev_venv.sh`) e o `clang` no PATH.

## Como atualizar

1. `git -C ~/.local/src/FFCCEOT-Recomp fetch && git -C ~/.local/src/FFCCEOT-Recomp log 34c9cab..origin/main -- recompiler runtime common tests/difftest third_party`
2. Aplicar os diffs por diretório:
   `git -C ~/.local/src/FFCCEOT-Recomp diff 34c9cab..<novo> -- recompiler runtime | git apply --directory=engine/ntr`.
   Para `third_party/CMakeLists.txt`, aplicar à mão em `melonds/CMakeLists.txt`.
3. Se o FFCC mudou o pin do melonDS, mudar o submódulo junto (os patches são textuais).
4. Rodar a verificação acima e atualizar o commit de origem e a lista de mudanças locais nesta página.

Correções do [Phantom Tracks](https://github.com/dguillot-gh/phantom-tracks) (mesma linhagem, GPL-3) podem
entrar por cherry-pick, com uma entrada na lista de mudanças locais.
