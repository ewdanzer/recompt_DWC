# Fatos da ROM — `YDIE` (Digimon World Championship, USA)

> Levantados no M1 com `dsd` v0.12.1 (`rom extract`, `init`, `sig apply`, `dis`). Só endereços, tamanhos e nomes: nenhum byte do jogo. Notação `módulo:endereço`; `[A]` ARM, `[T]` Thumb.

## Identidade

| Campo | Valor |
|---|---|
| Título / código / maker | `DIGIMONCHAMP` / `YDIE` / `AF` (Bandai Namco; desenvolvido pela Epics, 2008) |
| SHA-1 (64 MiB) | `6fe9ab535b0b4fdf1ed93998f808b0a04c6c0931` |
| SDK | NitroSDK 4.2 (`0x04027531`), DWC 3.0, WiFi 2.1, Actimagine VX, Ubiquitous CPS/SSL |
| Linguagem | C++ (Metrowerks): seções `.ctor` e `.exceptix`, funções `__sinit_*` |

Hashes de ARM9, ARM7 e dos 22 overlays: [config/ydie/rom.toml](../config/ydie/rom.toml).

## Layout do ARM9

O ARM9 do cabeçalho (`0x101418` bytes) é o programa estático + autoloads + lista de autoload:

| Parte | Endereço | Tamanho |
|---|---|---|
| Estático (`arm9.bin` do dsd) | `0x02000000` | `0xF9800` |
| ITCM (autoload) | `0x01FF8000` | `0x6BC0` |
| DTCM (autoload) | `0x027E0000` | `0x1040` |

Seções do estático (de `config/ydie/dsd/arm9/delinks.txt`):

| Seção | Início | Fim |
|---|---|---|
| `.text` | `0x02000000` | `0x02098D48` |
| `.init` | `0x02098D48` | `0x0209A4F0` |
| `.rodata` | `0x0209A4F0` | `0x020AA330` |
| `.ctor` | `0x020AA330` | `0x020AA358` |
| `.data` | `0x020AA360` | `0x020F9800` |
| `.bss` | `0x020F9800` | `0x02112D80` |

O slot dos overlays (`0x02112D80`) começa exatamente no fim do `.bss` estático.

## Funções encontradas pelo dsd

| Módulo | Funções | ARM / Thumb |
|---|---|---|
| main (`arm9`) | 4.248 | 4.225 / 23 |
| ITCM | 264 (o `dsd init` achou 272; 8 viraram labels, ver abaixo) | todas ARM |
| DTCM | 0 | — |
| ov009 | 3.080 | 2.922 / 158 |
| ov000 | 702 | ARM |
| ov018 | 515 | ARM |
| ov019 | 326 | ARM |
| ov012 | 273 | ARM |
| ov010 | 199 | ARM |
| demais 14 overlays | 15–98 cada | ARM |
| ov020 | 0 (32 bytes, só dados) | — |

Total: cerca de 10.290 funções no ARM9 + overlays. O ov009 (~512 KB) é de longe o maior overlay e deve conter a maior parte da lógica de jogo.

## Símbolos do SDK identificados

| Símbolo | Endereço | Como foi identificado |
|---|---|---|
| `FS_LoadOverlayInfo` | `arm9:0x0200DAF4` [A] | `dsd sig apply` |
| `FS_StopOverlay` | `arm9:0x0200DEF4` [A] | `dsd sig apply` |
| `FS_UnloadOverlay` | `arm9:0x0200DF04` [A] | `dsd sig apply` |
| `FS_LoadOverlay` | `arm9:0x02043118` [A] | decompilação: corpo idêntico ao `FS_LoadOverlay` do NitroSDK (ver abaixo) |
| `FS_InitFile` / `FS_WaitAsync` / `FS_CloseFile` | `arm9:0x0200D0E4` / `0x0200D448` / `0x0200D40C` [A] | papel na sequência do `FS_LoadOverlay` |
| `FS_LoadOverlayImageAsync` | `arm9:0x0200DBF0` [A] | estrutura: abre o arquivo do overlay e lê para `ram_address` |
| `FS_StartOverlay` | `arm9:0x0200DD10` [A] | estrutura: confere digest (só em boot de download play, `[0x027FFC40] == 2`), descomprime se marcado, invalida cache e chama a tabela `sinit` |
| `MI_UncompressBackward` | `arm9:0x02000970` [A] | chamada pelo crt0 e por `FS_StartOverlay` para overlays comprimidos |
| `OS_InitContext` | `arm9:0x020076D8` [A] | decompilação (M4): `pc+4`, pilha SVC com reserva de 0x40 alinhada a 8, CPSR `0x1F`/`0x3F` pelo bit0; logo antes de `OS_SaveContext`, como no FFCC |
| `OS_SaveContext` | `arm9:0x0200775C` [A] | padrão exato do NitroSDK (`mrs cpsr`, `stmia r1, {r0-lr}`, `add r0, pc, #8`) |
| `OS_LoadContext` | `arm9:0x020077A8` [A] | padrão exato (`msr spsr_fsxc`, `ldmia r0, {r0-lr}^`, `subs pc, lr, #4`) |
| `CP_SaveContext` / `CPi_RestoreContext` | `arm9:0x0200ED44` / `arm9:0x0200ED84` [A] | chamadas no início de `OS_SaveContext` / `OS_LoadContext` |
| `OS_IrqHandler` | `itcm:0x01FF8000` [A] | padrão exato (IME em `0x04000208`, `IE & IF`, `clz`, tabela em `0x027E0000`) |
| `OS_IrqHandler_ThreadSwitch` | `itcm:0x01FF8068` [A] | retorno do `OS_IrqHandler`; acorda a fila de IRQ e troca de thread |
| `OS_IRQTable` | `dtcm:0x027E0000` | lida pelo `OS_IrqHandler` |
| `OSi_IrqThreadQueue` | `dtcm:0x027E1040` | usada pelo `OS_IrqHandler_ThreadSwitch` |
| `OSi_ThreadInfo` | `arm9:0x020F98E4` (bss) | `isNeedRescheduling` +0, thread atual +4, lista +8, callback de troca +0xC |

O dsd v0.12.1 só traz duas assinaturas (`FS_LoadOverlay`, `FS_UnloadOverlay`), e a de `FS_LoadOverlay` **não casa** com o SDK 4.2. Os outros nomes foram aplicados à mão em `config/ydie/dsd/arm9/{symbols.txt,itcm/symbols.txt,dtcm/symbols.txt}`.

**`SND_*` não foram identificadas.** Não bloqueia o M4: nesta arquitetura o som roda no ARM7 (interpretador do melonDS), e as funções `SND_*` do ARM9 são recompiladas como qualquer outra, sem hook.

## Carga de overlays

A carga é o `FS_LoadOverlay(target, id)` padrão do NitroSDK. Ele fica longe do resto do código `FS_` (`0x0200Dxxx`), e a assinatura do dsd não casa com a versão do SDK 4.2:

```
FS_LoadOverlay  arm9:0x02043118 [A]   (target, overlay id) -> BOOL
  ├─ FS_LoadOverlayInfo        0x0200DAF4
  ├─ FS_InitFile               0x0200D0E4
  ├─ FS_LoadOverlayImageAsync  0x0200DBF0
  ├─ FS_WaitAsync              0x0200D448
  ├─ FS_CloseFile              0x0200D40C
  └─ FS_StartOverlay           0x0200DD10
```

`arm9:0x0204307C` e `arm9:0x02043210` também chamam `FS_LoadOverlayInfo` (consulta de informações; a confirmar).

Nenhum overlay é comprimido nem tem digest, e o código vem direto do arquivo do NitroFS. Isso é bom para as *probe words* do ntr-runtime. O M2 confirma se os bytes em RAM batem com os arquivos.

## Código escrito à mão na ITCM

A ITCM (`0x01FF8000`–`0x01FFEBC0`) contém, além do tratador de IRQ, um bloco grande de assembly escrito à mão (provavelmente o decodificador Actimagine VX):
- usa tabelas de salto com endereços absolutos (`sub r7, pc, #0x70; ldr r6, [r7, r6, lsl #2]; mov pc, r6`, por exemplo em `itcm:0x01FF9ACC`);
- tem oito entradas de tabela que só desviam para o meio de outra rotina (`b .L_01FFD4A0`): `itcm:0x01FF9A20`, `0x01FF9A68`, `0x01FF9E54`, `0x01FF9E9C`, `0x01FFAE40`, `0x01FFAE78`, `0x01FFB2F8`, `0x01FFB330`.

Essas oito entradas foram trocadas de `function` para `label` em `itcm/symbols.txt`: o dsd embutido no dsd-ghidra 0.7.0 (dsd 0.12.0) decodificava a tabela seguinte como código e abortava a sincronização.

**No M5, o bloco virou a região `itcm_asm`, com `interpret`** (`config/ydie/regions.txt`), como o FFCC faz com o decodificador de vídeo dele.
- Extensão: `itcm:0x01FF8320`–`0x01FFEBBC`, até o fim do `.text` da ITCM. Antes dele há código comum do SDK (`OS_IrqHandler`, `0x01FF8068`, `0x01FF81E4`–`0x01FF82B8`), que continua recompilado.
- Só três entradas são chamadas de fora, todas do `main` e todas no AAPCS (`stmdb sp!, {r4-r11, ip, lr}`):
  - `itcm:0x01FF8320` [A], chamada de `arm9:0x020941E0`;
  - `itcm:0x01FFDD00` [A], chamada de `arm9:0x0209426C`;
  - `itcm:0x01FFEA28` [A], chamada de `arm9:0x02094304`.
- Por dentro, o código não segue convenção nenhuma. Exemplo: `itcm:0x01FF852C` empilha `{r11, ip, lr}` e chama por tabela com `mov lr, pc; mov pc, r8`, e quem desempilha é `itcm:0x01FF8560`. Recompilado, esse código saltava para 0 no frame 582.
- Na rota do golden, ele só roda durante o vídeo de abertura (frames ~580–2700). `0x01FF8320` e `0x01FFDD00` são chamadas 1050 vezes cada, uma vez a cada dois frames (vídeo a 30 fps). Isso confirma que é o decodificador de vídeo (provavelmente o Actimagine VX). `0x01FFEA28` não foi chamada nessa rota.
- Custo: 860 milhões de instruções interpretadas na rota de 12 000 frames, ou 31% de todas as instruções do ARM9. Ainda assim, o vídeo roda a ~240 frames/s sem janela.

## Verificação da extração

- `arm7.bin` = `0x28D7C` bytes; os 22 overlays têm `base_address` `0x02112D80` e SHA-1 idênticos ao `rom.toml`.
- `dsd rom build` a partir de `extract/` gera uma ROM do mesmo tamanho que difere da original em **4 bytes**, todos no cabeçalho: o CRC da área segura (`0x6C`) e, por consequência, o CRC do cabeçalho (`0x15E`). Calcular o primeiro exige o BIOS do ARM7 (KEY1), que não usamos. Todo o resto é idêntico.
- O critério do plano "`dsd check modules` passa" não se aplica nesta fase: esse comando compara módulos **linkados** com a ROM e só faz sentido num projeto de decomp. A verificação equivalente aqui é o round trip acima.

## Execução no melonDS (M2)

Medido com `tools/capture` (núcleo do melonDS `1.1-75-g906e9eb`, o mesmo commit fixado pelo FFCC; FreeBIOS + boot direto, firmware gerada, RTC fixo em 2010-01-01 12:00, interpretador, sem JIT) seguindo `tests/scenarios/boot_to_hub.txt`.

| Frames | Tela | Overlay no slot (carregado no frame) |
|---|---|---|
| 120–540 | logos: Bandai Namco + "Licensed by Nintendo", depois Epics + Actimagine | ov003 (26) |
| 600–2700 | abertura (provavelmente o vídeo `.vx`) | ov021 (578) |
| ~2750 | título com LOGIN; sem input, volta aos logos no frame ~6440 | ov013 (2689) |
| 3000–7500 | LOGIN → New Game → história → mensagem → nome do domador | ov013 |
| 7597– | segunda mensagem → nome do DigiEgg → fazenda e tutorial | ov018 (7597) |

- **Overlays vs ROM:** os 4 overlays vistos (ov003, ov013, ov018, ov021) têm `.text`, `.rodata`, `.init` e `.ctor` **idênticos** aos arquivos da ROM. A única diferença é em `.data` do ov018 (21 bytes, variáveis do jogo). **Nada indica código reescrito em tempo de execução**; as *probe words* do ntr-runtime devem funcionar nesses overlays. Os outros 18 (inclusive o ov009, o maior) ainda não foram exercitados: ficam para a rota do M6.
- O mesmo resultado sai pelo stub GDB do melonDS com janela (`tools/gdb/dump_slot.gdb` na tela de título → ov013 idêntico).
- **Determinismo:** duas execuções do roteiro dão os mesmos hashes nos 12.000 frames.
- **Save:** EEPROM de 8 KiB (64 kbit), tipo 2 na base de ROMs do melonDS. Sem save, o título oferece só "New Game".
- **Anti-flashcart:** nada observado até a fazenda. Não dá para concluir mais que isso: o melonDS emula o cartão de verdade, e o runtime usa o mesmo código de cartão, então uma verificação desse tipo passaria nos dois.
- **Velocidade:** o capturador roda de 190 a 500 frames/s (só núcleo, interpretador), ou seja, 3–8× o tempo real.

## Recompilação (M4)

- `ntr-recomp` com `config/ydie/` (10 283 funções do dsd): **10 287 funções** (4 descobertas), **397 465 instruções**, 361 tabelas de salto, **0 instruções indefinidas, 0 funções com aviso**. Leva ~0,4 s; o `libydie_game.so` (64 shards em C, `-O1`, freestanding) compila em ~25 s e tem 85 MB com informação de depuração.
- **Tabelas de salto Thumb com índice rebaseado.** O mwcc compila `switch` cujo menor caso é `lo > 0` como `cmp rV, #n; bgt default; mov rI, rV; sub rI, #lo; bmi default` seguido do idiom de sempre (`add rI,rI,rI; add rI,pc; ldrh; lsl/asr #16; add pc,rI`). O reconhecedor do núcleo só procurava o limite em `rI`, lia o resto da cadeia de comparações como entradas e gerava 11 "instruções indefinidas" em `ov009:0x02123578` [T]. Corrigido em `engine/ntr` (UPSTREAM.md, item 6).
- **ov020** tem 0x20 bytes e nenhum código (só um `.ctor` vazio): não tem funções nem *probe words*. Os outros 21 overlays têm 4 *probe words* cada, e o recompilador não acusou nenhum par indistinguível.
- **Hooks** (`config/ydie/hooks.txt`): `OS_SaveContext`, `OS_LoadContext` e `OS_InitContext` vão para as fibers do runtime; `OS_IrqHandler` vai para `ydie_os_irq_handler` (`src/game/ydie_hooks.cpp`), porque o original salta para o tratador com o LR apontando para `OS_IrqHandler_ThreadSwitch`, um retorno que o código recompilado não segue. A tabela de IRQ (`0x027E0000`) é o literal em `itcm:0x01FF8060`.
- **Sem DS Protect**: o dsd não marcou nenhuma função `dsprot`.
- **Verificação da ROM** (`src/game/known_rom.cpp`, `ydie-romcheck`): aceita o dump conhecido (SHA-1 completo) ou uma cópia com cabeçalho de código, ARM9, ARM7 e os 22 overlays idênticos (dump *trimmed*, ou só dados do NitroFS alterados); recusa outro código de jogo, outra revisão, qualquer byte de código diferente e dumps cortados.

