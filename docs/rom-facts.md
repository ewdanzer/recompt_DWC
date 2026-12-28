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

**O bloco é a região `itcm_asm`** (`config/ydie/regions.txt`). No M5 ela era `interpret`; desde o M7 é `whole`, e roda recompilada.
- Extensão: `itcm:0x01FF8320`–`0x01FFEBBC`, até o fim do `.text` da ITCM. Antes dele há código comum do SDK (`OS_IrqHandler`, `0x01FF8068`, `0x01FF81E4`–`0x01FF82B8`), que segue as convenções.
- Só três entradas são chamadas de fora, todas do `main` e todas no AAPCS (`stmdb sp!, {r4-r11, ip, lr}`):
  - `itcm:0x01FF8320` [A], chamada de `arm9:0x020941E0`: decodifica um quadro;
  - `itcm:0x01FFDD00` [A], chamada de `arm9:0x0209426C`: converte o quadro para as cores do DS;
  - `itcm:0x01FFEA28` [A], chamada de `arm9:0x02094304`: nunca chamada na rota (a função é desconhecida).
- Por dentro, o código não segue convenção nenhuma. Exemplo: `itcm:0x01FF852C` empilha `{r11, ip, lr}` e chama por tabela com `mov lr, pc; mov pc, r8`, e quem desempilha é `itcm:0x01FF8560`. Traduzido função por função, esse código saltava para 0 no frame 582.
- Ele guarda dados abaixo do ponteiro de pilha (`sub r7, sp, #64` em `itcm:0x01FFD770`), o que só é seguro porque as interrupções usam outra pilha.

**Os vídeos de abertura.** `movie/main.vx` e `movie/sub.vx` são os únicos `.vx` do jogo, um por tela. O cabeçalho (`VXDS`) dá 525 quadros de 256×192 a 15 quadros/s (`983040 / 65536`) em cada um.
- Os dois tocam juntos nos frames ~600–2700. O decodificador alterna entre eles: 1050 chamadas de `0x01FF8320` e 1050 de `0x01FFDD00`, e a imagem muda a cada 4 frames.
- O trabalho é de 860 893 130 instruções. Interpretado, era 31% de todas as instruções do ARM9 na rota de 12 000 frames.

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
- **Save:** EEPROM de 8 KiB (64 kbit), tipo 2 na base de ROMs do melonDS. Sem save válido, o título oferece só "New Game"; com um, "New Game" e "Continue".
  - Começa com a assinatura `DIGICHMP` e 4 bytes. A partir de `0x0C` vem um **anel de registros**, cada um com 2 bytes de marca e soma (o bit 0 marca o mais recente), 2 de tamanho e os dados compactados (`NBLC`, cerca de 700 bytes no início do jogo).
  - Cada salvamento apaga a marca do registro anterior e escreve um novo logo depois dele; sem espaço, volta a `0x0C` (no 12º, no início do jogo). Se o mais recente estiver incompleto ou estragado, o jogo carrega o anterior.
  - O jogo salva sozinho depois do nome do domador e no "Save & Quit" do Access Menu, que termina em "Turn the power OFF and end the game.".
- **Anti-flashcart:** nada observado até a fazenda. Não dá para concluir mais que isso: o melonDS emula o cartão de verdade, e o runtime usa o mesmo código de cartão, então uma verificação desse tipo passaria nos dois.
- **Velocidade:** o capturador roda de 190 a 500 frames/s (só núcleo, interpretador), ou seja, 3–8× o tempo real.

## Recompilação (M4)

- `ntr-recomp` com `config/ydie/` (10 283 funções do dsd): **10 287 funções** (4 descobertas), **397 465 instruções**, 361 tabelas de salto, **0 instruções indefinidas, 0 funções com aviso**. Leva ~0,4 s; o `libydie_game.so` (64 shards em C, `-O1`, freestanding) compila em ~25 s e tem 85 MB com informação de depuração.
- **Tabelas de salto Thumb com índice rebaseado.** O mwcc compila `switch` cujo menor caso é `lo > 0` como `cmp rV, #n; bgt default; mov rI, rV; sub rI, #lo; bmi default` seguido do idiom de sempre (`add rI,rI,rI; add rI,pc; ldrh; lsl/asr #16; add pc,rI`). O reconhecedor do núcleo só procurava o limite em `rI`, lia o resto da cadeia de comparações como entradas e gerava 11 "instruções indefinidas" em `ov009:0x02123578` [T]. Corrigido em `engine/ntr` (UPSTREAM.md, item 6).
- **ov020** tem 0x20 bytes e nenhum código (só um `.ctor` vazio): não tem funções nem *probe words*. Os outros 21 overlays têm 4 *probe words* cada, e o recompilador não acusou nenhum par indistinguível.
- **Hooks** (`config/ydie/hooks.txt`): `OS_SaveContext`, `OS_LoadContext` e `OS_InitContext` vão para as fibers do runtime; `OS_IrqHandler` vai para `ydie_os_irq_handler` (`src/game/ydie_hooks.cpp`), porque o original salta para o tratador com o LR apontando para `OS_IrqHandler_ThreadSwitch`, um retorno que o código recompilado não segue. A tabela de IRQ (`0x027E0000`) é o literal em `itcm:0x01FF8060`.
- **Sem DS Protect**: o dsd não marcou nenhuma função `dsprot`.
- **Verificação da ROM** (`src/game/known_rom.cpp`, `ydie-romcheck`): aceita o dump conhecido (SHA-1 completo) ou uma cópia com cabeçalho de código, ARM9, ARM7 e os 22 overlays idênticos (dump *trimmed*, ou só dados do NitroFS alterados); recusa outro código de jogo, outra revisão, qualquer byte de código diferente e dumps cortados.

## Entrada e caça (M6)

Achado com despejos da RAM (`--ram-dump`), registro de escritas (`--watch-write`) e decompilação do `ov000`. Os
endereços de heap (`0x023…`) valem para a rota `boot_to_hub.txt` + `hub_to_hunt.txt` + `hunt_to_battle.txt` e podem
mudar em outra rota.

- **Toque, já lido pelo jogo** (BSS do `main`):
  - `arm9:0x02112190`: u16 x, u16 y e u16 "tocando" do frame atual;
  - `arm9:0x02112188`: o mesmo, do frame anterior;
  - `arm9:0x021121B8`: cinco amostras do toque do frame, a cada 8 bytes: u16 x·16, u16 y·16, u16 válida e u16 de flags (3 = sem toque).
- **Coordenadas do mapa** = tela + câmera. A câmera (px) está em `ov000:0x021324F8` (x) e `ov000:0x02132488` (y).
- **Overlays da rota:** `ov018` base/fazenda, `ov000` caça, `ov010` menu de lutas, `ov019` batalha, `ov008` resultado.

### Máquina de estados genérica (`main`)

Corda, puxão, Digimon e caça usam a mesma classe:

- `+0x04`: tabela de estados, 4 métodos por estado (update, enter, exit, post), cada um um par (função, ajuste);
- `+0x08`: estado atual; `+0x09`: próximo; `+0x0A`: anterior; `+0x0C`: número de estados;
- `+0x18`: mensagem pendente (−1 = nenhuma), com prioridade em `+0x0F`.

| Função | Papel |
|---|---|
| `arm9:0x02043300` | chama um método do estado |
| `arm9:0x0204337C` | troca de estado (exit do antigo, enter do novo) |
| `arm9:0x020433CC` | roda o update; retorno ≥ 0 é o próximo estado |
| `arm9:0x02043524` | posta uma mensagem com prioridade |
| `arm9:0x02043588` | testa a mensagem pendente |

### Sorteio (`main`)

- `arm9:0x0204265C(canal)`: devolve 0–102. Soma a base do canal a um item de uma tabela fixa de 103 números, módulo
  103, e avança o índice do canal. São 217 canais. A batalha da rota usou só o canal 216.
- `arm9:0x020426C8(semente)`: preenche os canais. No boot (`arm9:0x02000C98`), a semente é **hora + minuto + segundo**
  do relógio do DS, ou 1 se a soma for 0. Só há, portanto, 141 sementes.
- Para comparar port e melonDS, o relógio tem de dar a mesma semente: passe o mesmo `--rtc` aos dois. Os padrões são
  diferentes: 12:00:00 no `ydie-capture`; no `dwc-native`, a hora local (ou 00:00:00 com `--headless` ou `--input`).
- Há dois outros chamadores: `arm9:0x020699B4`, com uma semente de 8 bits lida de dados compactados, e
  `ov009:0x021847D8`, sempre com 20. Nenhum dos dois foi estudado.
- O estado dos canais fica em `*0x020426BC`: o número de canais (217), o ponteiro das posições (`+4`, em `0x0210CAE4`) e o
  das bases (`+8`, em `0x0210C780`). A posição de um canal (0 a 102) é o índice na tabela fixa.
- Com o relógio em 00:00:01, 00:00:02 e 00:00:03, a luta livre da fatia saiu igual (mesmo vencedor, contador parado em
  2090): a semente do boot não chega à luta. Escrever a posição do canal 216 na abertura da luta muda a luta
  (`remake/tools/battle_stats.py`).
- `rand()` (`arm9:0x0201F404`) é outro gerador, chamado só na montagem de textos (`arm9:0x0207D848`), como os nomes.

### Relógio e aniversário

- O NitroSDK guarda em `0x027FFDE8` a data e a hora lidas no boot, em BCD: ano, mês, dia, dia da semana (0 = domingo),
  hora, minuto, segundo.
- Ao abrir a base, `ov018:0x02114950` compara a data de hoje com o **aniversário do dono do DS** (firmware, lido por
  `arm9:0x02009040`). Se mês e dia batem e `+0xFA8` do objeto global (`*0x02103468`) é 0, marca `+0xB2C` do objeto da
  base. `ov018:0x021165F4` consome a marca uma vez e chama `ov018:0x0212DF0C` (não estudada).
- O firmware gerado pelo melonDS diz 1º de janeiro. Com o relógio em 1º de janeiro a marca fica em 1; em outra data, em
  0. É a única diferença na RAM no frame 11 000 da rota, fora o próprio relógio.
- O relógio no alto da tela ("Day 1", "07:00") é o tempo do jogo e não depende do DS.

### Corda: a regra do laço

Gerenciador em `0x0232EE60`, tabela `ov000:0x021314F0`: 0 início, 1 parado, 2 desenhando, 3 conferindo a captura.

- **Pontos** (`ov000:0x0211B9CC`): anel de 20, a cada `0xD8` bytes, posição fx32 em `+0x54`/`+0x58`. Um ponto entra
  quando a caneta anda mais de 5 px; um salto de mais de 20 px é subdividido. **Cada ponto vive ~19 frames.**
- **O laço é avaliado quando a caneta sobe** (`ov000:0x0211BDC8`), com os pontos ainda vivos:
  1. pelo menos 6 pontos;
  2. os pontos mais à esquerda (L), no topo (T), à direita (R) e na base (B) aparecem no anel em ordem cíclica, num sentido ou no outro;
  3. dLT = distância(L, T) > 25 px;
  4. |dLT − dRB| < 15 px ou |dLT − 2·dRB| < 15 px.
- **Captura** (`ov000:0x0211C30C`): centro = (Lx + dLT/2, Ty + dRB/2). Todo Digimon cujo retângulo cruza a caixa de
  ±48 px em volta do centro é laçado (mensagem `0x23`).
- **Na prática:** um círculo de raio 22 com 14 pontos, um por frame. Traços de 45 frames ou mais falham, porque os
  primeiros pontos já sumiram quando a caneta sobe.
- **A demonstração do tutorial não serve de gabarito:** o traço dela tem dLT ≈ 19,6 px e não passaria no teste. Ela
  injeta os pontos direto no objeto e força o resultado.

### Puxão, HP e a mão

- Controlador em `0x023300E0`, tabela `ov000:0x021315E0`. Começa quando a caneta desce **sobre** o Digimon laçado (mensagem `0x69`).
- Física (`ov000:0x0211C994`), pela distância entre a caneta e o Digimon:

| Distância | Efeito |
|---|---|
| < 40 px | folga; a resistência da corda (`+0x30`) sobe |
| 40–80 px | HP cai; resistência −1 por frame |
| ≥ 80 px | dano dobrado |
| > 160 px | a corda arrebenta |

- A máquina do Digimon (tabela `ov000:0x021310F0`) guarda HP em `+0x4E8`, HP máximo em `+0x4EC` e "laçado" em `+0x4FC`.
  Com HP 0, o ícone da mão e um toque no Digimon o capturam.
- Depois de laçado, o retângulo de toque do Digimon para de acompanhá-lo. É do jogo: acontece igual no melonDS.

### Tutorial da caça

A primeira tentativa com o Koromon sempre falha: ao ser laçado, o tutorial desliga os toques (gerenciador da caça
`ov000:0x02132424`, `+0xA4` = 1) e o faz fugir para a caverna. Ele só é capturado depois de comida, tiro e corda.

### Menus de rede (M7)

- Base → Access Menu → Battle → cubo → "Multi Battle". O cubo só gira com a caneta e tem inércia; segurar a caneta parada no fim do arrasto o para.
- "Nintendo Wi-Fi Connection" leva a Battle, Friend Manager e Nintendo WFC setup; "DS Wireless Communications", a Challenge e Accept Challenge.
- `0x021DA660`: número do erro mostrado na mensagem. 52000: o ponto de acesso não deu endereço. 52100: há endereço, mas o teste de conexão (`conntest.nintendowifi.net`) falhou.
- Sair do Nintendo WFC setup volta ao menu; o console não reinicia.

## O jogo depois do tutorial

Achado jogando pelo port com `tools/player.py` e decompilando o que aparecia.

### Cenas e overlays (`main`)

`arm9:0x0205E864(objeto, cena)` troca de cena; a cena atual fica em `0x0210CEB0`. A tabela `0x020BDB94` dá o overlay de cada
uma, e o `ov020` (vazio) não está nela:

| Cena | Overlay | O que é | Cena | Overlay | O que é |
|---|---|---|---|---|---|
| 0 | 0 | caça | 11 | 10 | menu de lutas (cubo, times) |
| 1 | 21 | vídeo de abertura | 12, 13 | 9 | rede e lutas entre consoles |
| 2 | 19 | batalha | 14 | 8 | resultado da luta |
| 3 | 18 | base/fazenda | 15 | 1 | calendário (virada do dia) |
| 4 | 17 | loja | 16 | 7 | lista de Digimon |
| 5 | 16 | Database | 17 | 5 | Help |
| 6 | 15 | Cage Edit | 18 | 6 | agenda de títulos (Schedule) |
| 7 | 14 | Digimon depois da caça | 19 | 4 | Tamer Info |
| 8 | 13 | título | 20 | 3 | logos |
| 9 | 12 | globo da caça | 21 | 2 | vencedor do campeonato |
| 10 | 11 | créditos | | | |

### Data do jogo

- `0x02112518`: minutos desde o começo do ano. Um dia tem 1440, uma estação 8 dias e um ano 4 estações
  (constantes em `0x020C9050`). O dia jogado vai das 7:00 às 22:00, ~100 frames a cada 10 minutos.
- Estado global em `*0x02103468`: `+0x08` é o ano, de 0 a 3, e volta a 0; `+0x1574`, o dinheiro; `+0x1B98`, os dias
  desde o tutorial, até 63.

### Títulos e campeonato

**Tipo de luta.** O estado global (`*0x02103468`) guarda a luta que vai começar. `+0xCE0` é o tipo: 0 eliminatórias
(`+0xCE8` = 0) ou campeonato (`+0xCE8` = 1); 1 título (`+0xCE8` = índice do título); 2 luta livre (`+0xCE8` = −1);
3 a 5 não vistos (devem ser as lutas por rede e por senha). `+0xCDC` é o prêmio, `+0xCF0` as rodadas (1 num título e
na luta livre), `+0xCEC` a rodada atual e `+0xCF4 + 4·rodada` se ela foi vencida. Lido no começo da luta do tutorial
(tipo 1, título 61, prêmio 2 500) e de uma luta livre (tipo 2, `remake/tools/battle_probe.py menu`).

**Títulos.** Tabela em `arm9:0x020CD608`, 62 registros de `0x28` bytes. Os índices 0 a 60 são os títulos do ano; o 61 é
a luta do tutorial (inscrição 0, prêmio 2 500). O remake nunca o oferece (`kYearTitles`, docs/notes/batalha.md).

| Campo | Conteúdo |
|---|---|
| `+0x00`, `+0x04`, `+0x08` | nome (texto 675 + n), descrição (737 + n), n |
| `+0x0C` | condição (−1: nenhuma; tabela abaixo) |
| `+0x10` | grupo, de 0 a 4: o título só entra na lista com `rank >> 1 ≥ grupo` (11, 14, 14, 14 e 8 títulos por grupo) |
| `+0x14`, `+0x18` | estação e dia, a contar de 0 |
| `+0x1C` | a arena, de 0 a 7 (cenário e música; ver "Som") |
| `+0x20`, `+0x24` | prêmio e inscrição |

Exemplo: o Ace of Spring (8) é na primavera, dia 3, grupo 0, com inscrição de 100 e prêmio de 5 300.

- `arm9:0x02088998` monta a lista do dia (estação, dia e grupo); `arm9:0x02088A1C` monta a da estação, em ordem.
- Inscrição (`ov010:0x02119E14`): das 7:00 até antes das 15:10 (910 minutos, literal `ov010:0x0211A448`), com a
  inscrição até o dinheiro (`*(estado + 4) + 0x4D4`) e um Digimon que possa lutar (abaixo). Grava `+0xCE8` = título,
  `+0xCEC` = 0, `+0xCF0` = 1 e `+0xCDC` = prêmio; cancelar põe `+0xCE8` = −1.
- Time adversário (`ov010:0x02117FD8`): em `arm9:0x020EEE64`, `0x14` bytes por título, três índices de modelo (int32)
  e os textos 803 + n e 955 + n. Um modelo de espécie 228 é um lugar vazio. O time vai para o time 1 do estado global
  (`+0x160 + 0x4C`; `+0x1C + 4·lugar` é a ficha, `+0x44` os lugares ocupados, `arm9:0x02091C88`). O modelo vira ficha
  como em "Luta (`ov019`)" (`arm9:0x020620E8`).
- Condição: tabela em `arm9:0x020CCED8`, `0x28` bytes por condição; o texto da regra é 1107 + n. `+0x00` diz quantos
  Digimon vão do seu lado (1 ou 3; sem condição, 3). Os outros campos são exigências, conferidas por `arm9:0x020919AC`:
  `+0x04` máscara contra a palavra `+0x18` da espécie; `+0x08` estágio (7: qualquer); `+0x0C`, o valor da espécie
  `+0x10` (0: qualquer); o byte `+0x14`, mínimo do byte `+0x44` da ficha (geração); o byte `+0x15`, mínimo da ficha
  `+0x10`; `+0x18`, a natureza (−1: qualquer); `+0x1C`, o valor da espécie `+0x14` (0: qualquer); `+0x24`, o byte
  `+0x68` da espécie (0 ou 3: qualquer). O que são os campos da espécie não foi conferido; `+0x10` da condição (−1 ou
  2 a 8) não é lido ali.
- O número de adversários não segue o formato: é igual em 53 dos 62 títulos; 5 põem um Digimon seu contra três e 4
  põem três contra um ou dois.
- Um time menor que o formato entra: a luta livre "3 VS 3" começou com um Digimon só contra três
  (`battle_probe.py menu --team 3`).

**Quem pode lutar** (`ov010:0x0211798C`): pelo menos um Digimon de estágio 2 ou mais, sem `+0x13C`, `+0x140` e
`+0x144` (ferido, doente, à beira da morte) e, num título, que passe na condição. O Botamon (estágio 1) é recusado.

**Modelos** (`arm9:0x020E5564`, `0x44` bytes; `arm9:0x020620E8` faz a ficha):
- byte `+0x00` espécie (228: lugar vazio); `+0x08` o nome (9 bytes copiados para a ficha `+0x2C`);
- níveis da tabela `arm9:0x020CA60C`: `+0x14` TP, `+0x18` ataque, `+0x1C` defesa, `+0x20` sabedoria, `+0x24`
  velocidade e `+0x28` a `+0x38` os cinco AP na ordem da ficha. O HP vem do nível de HP da espécie (`+0x30`), não do
  modelo; `+0x10` parece um nível de HP, mas essa função não o lê;
- bytes `+0x3D` e `+0x3E`: os SP da ficha (31: nenhum); `+0x3C` (0 a 8), `+0x40` e `+0x42` (0, 1, 2 ou 4) não foram
  identificados;
- a natureza: o chamador a passa, ou passa −1 e ela é sorteada no canal 0xB5, com a palavra `+0x10` da espécie
  puxando para 4, 5 ou 6;
- na luta livre (`ov010:0x02117B04`), cada adversário recebe a natureza sorteada e `time + 0x2C + 4·lugar =
  rng(0) mod 4`, que deve ser a estratégia (não conferido).

**Luta livre.** Usa os modelos 456 a 575: o nome é o texto 1152 + (modelo − 456), o prêmio o u16 `+0x0C` e a
dificuldade o byte `+0x43` (1 a 10 estrelas). As listas das faixas guardam o modelo em int32.

- A lista do dia é sorteada na virada do dia (`arm9:0x0206820C`, chamada por `arm9:0x0205FADC` e, num jogo novo, por
  `arm9:0x02066D00`) e fica no estado global: `+0x134` quantas lutas de um, `+0x135…` os modelos (byte + 456);
  `+0x13F` quantas de três, `+0x140…` três bytes por time.
- Regra: cada lista leva as faixas 0, 2, 4, 6 e 8 e mais `rng(0) mod 5` faixas sorteadas (`rng(0) mod 10`), em ordem.
  Em cada faixa sai um modelo (`rng(0)` sobre os candidatos), entre os da estação (`arm9:0x0207B3C0`) e os gerais da
  faixa, sem repetir na lista (`arm9:0x020683E4`; os times de três, `arm9:0x02068494`). A faixa é a dificuldade − 1.
  Faixas em `arm9:0x020C8F08`, `0x14` bytes por faixa: quatro listas de estação e a geral, cada uma com a contagem
  (byte) e um ponteiro.
- Visto em três dias seguidos: 7, 8 e 9 lutas de um; 8, 8 e 7 de três.
- Sem limite por dia: o menu diz que a luta pode ser feita a qualquer hora, e nada no código lido conta as lutas
  livres. O `ov010` não lê o rank: a lista inteira aparece, e ela rola.
- Prêmio: a soma dos `+0x0C` do time (`arm9:0x02088630`).

**Rank.** É o u16 em `*(estado + 4) + 0xAF4`, de 0 a 9. Tabela em `arm9:0x020E3230`, `0x24` bytes por rank:

- `+0x00` e `+0x04`: quantos títulos vencidos do grupo `+0x04` − 1 levam ao rank seguinte (99 nos ranks 7 a 9). Do
  rank 0 ao 1, por exemplo, são 2 títulos do grupo 0.
- `+0x0C`: capacidade da fazenda, de 64 no rank 0 a 200 no 8. Conta-se o byte `+0x1D` da espécie de cada Digimon
  (`ov019:0x02115B38`).
- `+0x08`, `+0x10`, `+0x14`, `+0x18` e `+0x1C` crescem com o rank e são lidos pela loja, pela Cage Edit, pela caça e
  pela fazenda; para quê, não foi conferido.
- Subida (`ov008:0x02114B48`, na tela de resultado, depois de um título vencido em todas as rodadas): marca o título
  como vencido (`*(estado + 4) + 0xCC + 8·título`), conta os vencidos de cada grupo e, com rank menor que 7, sobe 1
  quando a conta do grupo da linha chega ao mínimo. `ov008:0x02115D98` grava o rank novo.
- Chegar ao rank 4 põe a classificação em 1. Vencer o campeonato leva ao rank 8; no rank 8, com os 61 títulos
  vencidos, ele vai a 9.
- Os nomes dos ranks não estão nos textos (devem ser imagens).

**Campeonato.**

- `ov010:0x02119950` decide quem entra no campeonato: **outono, dia 5, das 7:00 às 15:10**, com pelo menos um Digimon
  de estágio 2 ou mais que não esteja ferido, doente nem à beira da morte. Nos três primeiros anos são as
  eliminatórias (3 lutas de 3 contra 3, 50 000 bits); no quarto, o campeonato (5 lutas, 300 000 bits).
- A classificação fica em `*(estado + 4) + 0x4D8`: 0 no começo; 1 ao chegar ao rank 4 (libera as eliminatórias); 2 ao
  vencê-las (libera o campeonato); 3 ao ser campeão. Quem escreve é `ov008:0x02114B48`.
- Vencer o campeonato leva ao `ov002` ("Congratulations!"), ao `ov011` (créditos) e ao resultado, com o rank ChampTamer:
  200 G, todas as lojas e todos os portões de caça. Na base, chega um desafio do "President".
- Os eventos são registros de `0x10` bytes, `arm9:0x020AA210` (eliminatórias) e `arm9:0x020AA200` (campeonato): o
  byte das rodadas, o prêmio, um campo de valor 118 (não identificado) e a lista das rodadas (8 bytes cada: quantos
  times e o ponteiro). Os times são os registros 71 a 98 de `arm9:0x020EEE64`, na ordem dos eventos (6, 6 e 4; 4, 3,
  2, 2 e 1), copiados para a BSS pelo `__sinit_0209a058`. O adversário de cada rodada é sorteado
  (`ov010:0x02118518`), e a luta é no campo 10 (`ov010:0x02118B00`).
- Medido no port (`remake/tools/battle_probe.py event`): a rodada vencida leva à tela entre as rodadas, no `ov010`,
  com `+0xCEC` = 1 e `+0xCF4` = 1; a fama sobe 3; o HP e o TP sobem `3 × (máximo / 10)`, até o máximo (890 → 2 390
  com máximo 5 000; TP 2 → 5 com máximo 11). Uma rodada perdida volta à base (`ov018`) com HP 1.

### Corrotina da medalha (`ov008`)

`ov008:0x0211681C` (`TitleMedalScene`), estado 8 da tela de resultado, entrega a medalha de um título. É a única função do
jogo que usa o par `setjmp` (`arm9:0x0202B3FC`) e `longjmp` (`arm9:0x0202B408`): roda um passo por chamada, guarda os
registradores, devolve −1 e, na chamada seguinte, continua do ponto em que parou. O recompilador trata o caso
(`engine/ntr/UPSTREAM.md`, item 15).

### Ficha do Digimon

Lista em `*0x0211247C`: `+0x00` é a vtable (`0x020BF3C0`), `+0x04` a quantidade, `+0x08` aponta para uma palavra 1
logo antes da primeira ficha e `+0x0C` aponta para a primeira ficha. Isso foi conferido com um só Digimon (o save da
fatia do remake). Com mais de um, o arranjo das fichas (vetor de ponteiros ou fichas seguidas) ainda não foi conferido.
Cada ficha tem `0x1D4` bytes, em palavras de 32 bits:

| Deslocamento | Conteúdo |
|---|---|
| `+0x00` | espécie; os dados dela ficam em `0x020C1978 + 0x84·espécie` (tabela abaixo) |
| `+0x08` | saciedade: de 0 a 6 no Botamon; as regras estão em "Cuidado na base" |
| `+0x58`–`+0x74` | HP, TP, HP e TP máximos, ataque, defesa, sabedoria, velocidade |
| `+0x140`, `+0x144` | doente; à beira da morte. Impedem de lutar |
| `+0x13C` | também impede; por eliminação, ferido (não observado) |
| `+0x188` | contagem que leva a "à beira da morte" |
| `+0x1B4` | tempo com companheiros de cercado ("Saúde e estresse"); escrever 0 faz adoecer (sonda antiga, não explicada) |

O save guarda esses números com menos bits: HP até 8191 e atributos até 511.

Tabela de espécies em `arm9:0x020C1978`, `0x84` bytes por espécie, parte da imagem estática do ARM9 (`arm9.bin`,
deslocamento `0xC1978`):

| Deslocamento | Conteúdo |
|---|---|
| `+0x00` | ponteiro para o nome em maiúsculas (`"BOTAMON"`) |
| `+0x04` | ponteiro para o nome-base dos sprites (`"m007_botamon"`): `digimon/<base>_main.{nclr,ncbr,ncer,nanr}` e `digimon/<base>_sub.{nclr,ncgr,ncer,nanr}` no NitroFS |
| `+0x0C` | estágio: 0 Digitama, 1 Baby I, 2 Baby II, 3 Rookie, 4 Champion, 5 Ultimate, 6 Mega |

Exemplos: 0 é `DIGITAMA_0` (`e000_digitama`), 13 `PUNIMON` (`m006_punimon`), 14 `BOTAMON` (`m007_botamon`, estágio 1),
15 `POYOMON` e 27 `PYOKOMON` (`m108_pyokomon`, estágio 2).

A tabela tem **228 entradas**:

- 0 a 223 são as espécies, uma por conjunto de sprites. São 224 conjuntos em `digimon/`: 8 Digitama (`e000`–`e007`) e
  216 Digimon.
- 224 a 227 se chamam todas `OREMON` e têm estágio 6. Usam os sprites de `m201_agumon`, `m509_shinegraymon`,
  `m330_geograymon` e `m331_seadramon`. Para que servem não foi visto.
- Na entrada 228, os ponteiros de nome e de sprite já apontam para bytes que não são texto: a tabela acaba ali.

#### Registro da espécie

O resto do registro, conferido escrevendo nele com o jogo rodando (`remake/tools/care_probe.py`, a partir do save da
fatia) e lendo `arm9:0x020618E8`, que cria a ficha de um Digimon a partir do registro. Valores vistos em Punimon,
Botamon e Poyomon (estágio 1), Koromon e Pyokomon (estágio 2) e Gabumon (estágio 3):

| Campo | Estágio 1 / 2 / 3 | O que é | Como se vê |
|---|---|---|---|
| u32 `+0x10` | — | **atributo**: 0 nenhum, 1 vacina, 2 vírus, 3 dados, 4 livre (o nome é o texto 468 + n). Puxa a natureza ("Natureza") | inferido: bate com 17 Rookies conhecidos |
| u32 `+0x18` | — | **famílias**, em bits: o bit k é o texto 444 + k (Beast, Machine, I.Plant, Bird, Dragon, Aquatic, Holy, Dark) | inferido: bate com 25 espécies conhecidas |
| byte `+0x1C` | 6 / 8 / 10 | **saciedade máxima**: o Digimon come até ela. O jogo lê o registro na hora (com 4 escrito, uma porção a partir de 2 para em 4) | `care_probe.py --check --only species_max_satiety` |
| byte `+0x1E` | 12 / 12 / 14 | copiado para a ficha `+0x10` ao nascer; uso não visto | `arm9:0x020618E8` |
| u16 `+0x20`, `+0x22` | 360–420 / 600–660 / 960–1020 | **faixa da vida**: ao nascer, a ficha `+0x180` recebe `+0x20` mais um sorteio abaixo de `+0x22 − +0x20` (374 no Botamon da fatia). **Não é a fome**: com `+0x20` em 200, a primeira queda depois de uma refeição continua 720 minutos depois | `--only species_life` |
| u16 `+0x24`, `+0x26` | 30, 60 / 30, 60 / 60, 120 | sem efeito observado num dia jogado e na noite, com 2 escrito em cada | `care_probe.py --explore species_x24` (e `species_x26`) |
| u32 `+0x28` | 1440 / 5760 / 11520 | **prazo da evolução**: com 30 escrito, o Botamon da fatia vira Koromon (21, estágio 2) na noite. Ele se compara com o relógio do estágio, a ficha `+0x194` ("Evolução") | `--only species_evolve` |
| `+0x30` em diante | — | níveis dos atributos na tabela `arm9:0x020CA60C` ("Evolução": faixas; os AP começam 3 linhas abaixo) | — |

O intervalo da fome depois de uma refeição (360 unidades do relógio de fome, 720 minutos: os 240 de `+0x17C` mais os
120 da fase `+0x178`) não está no registro, e a ficha não guarda cópia dele: no núcleo, continua constante.

### Sprites dos Digimon

Lidos por `remake/rom/nitro_sprite.cpp` e conferidos contra a tela da base (`remake_nitro_sprite_oracle`):

- `digimon/<base>_main` usa caracteres **NCBR**: na seção RAHC, o byte `+0x0C` vale 1, e os pixels de cada objeto
  vêm linha a linha (mapa de bits), não em blocos 8×8. `_sub` usa NCGR em blocos, com o mesmo byte valendo 0.
- As células (NCER) têm tabela de transferência para a VRAM: cada célula tem os próprios caracteres (deslocamento e
  tamanho). Os objetos contam os blocos a partir dali (no Botamon, todos começam no bloco 0). Mapeamento 1D com
  blocos de 64 bytes (`+0x08` = 1).
- Botamon (`m007_botamon`): `main` tem 65 células de 16×16 em 4 bpp e 40 animações; `sub` tem 18 células e 13
  animações. Na base, a célula 3 de `main` aparece na tela de baixo, em (52, 265) das duas telas empilhadas.
- No NANR deste jogo, o tamanho do arquivo no cabeçalho não confere: leia pelas posições da seção.

**Na luta**, o sprite do lutador mostra uma animação de `digimon/<base>_main` conforme o estado `+0x17C` do lutador
(trocado por `ov019:0x0211A2E4`). A animação é a mesma nas duas espécies vistas, e os 216 `_main` dos Digimon têm 40
animações cada. Estado e animação:
- 1, parado → 0; 2 e 3, andar → 2 e 3; 7, ir ao alvo → 3;
- 9, golpe normal (ação `+0x168` = 14) → 8; 8, especial (ação 15) → 7;
- 15, apanhar → 5 com a reação `+0x84` = 1 e 6 com a reação 2. Com a reação 5, cai: 37 e depois 15;
- 18 e 21, caído → 15; o vencedor, depois do fim (estado 3, ação 0) → 30.

Os nomes de 1, 2 e 3 são leitura; os de 8, 9, 15 e da queda saem do HP do alvo no mesmo instante. Visto com `python3 -I
remake/tools/battle_probe.py anims --out build/battle/anims.json`: Toyagumon contra Tunomon, na luta livre 1 contra 1.
O sprite de cada lutador é achado ligando os bancos de animação na RAM ao NANR da sua espécie (tabela de espécies,
`+0x04`).

**O chão:** a âncora das células é o ponto do chão. Parados, 190 dos 224 conjuntos têm os pés desenhados de 1 a 3 texels abaixo dela, 15 de 4 a 6,
e os que pairam ficam na altura dela ou acima (Hououmon, 8 texels). Nas poses da luta nada desce mais de 9 texels, fora o golpe especial de `m503_warglaymon`
e `m518_blackwargreymon` (17); a animação 38, de efeito, desce até 32. Por isso o remake alinha pela âncora, e não pelo maior quadro.

### Loja (`ov017`)

A tabela é `arm9:0x020E1670`: 118 registros de `0x38` bytes (grupo, tipo, número, ícone, destravamento, quantidade
inicial, compra mínima, máximo, nome, descrição, preço, preço da melhoria). Os campos, as regras de venda
(`ov008:0x02114968`), a compra (`arm9:0x0208BD80`) e as contagens (`arm9:0x02066AF8`) estão em
`docs/desenho-remake-loja.md`, "O que o original faz".

Ícones: `+0x0C` aponta o nome de um desenho em `ui/` (com `_main`, NCLR/NCBR/NCER/NANR): `itemcage` no grupo 0, `itemiconL` no 1,
`setting_obj_plug` no 2 e `cage_shop_icon` no 3. A sequência é o tipo − 1 (a única, nos grupos 0 e 3) e o quadro é o número.

No campo da caça: `common/e002_hunt_<conjunto>` (NCLR/NCBR/NCER/NANR). Sequências: `bom_*`, `smallmine` e `hugemine`: 0 aceso, 1 branco,
2 fumaça, 3 explosão, 4 explosão pequena; `bullet_*`: 0 faísca, 2 fumaça; `niku_*`: 0 inteira, 1 a 3 mordidas; `decoy` e `decoy2`: 0 anda;
`digicach` e `digiprison`: 1 fecha, 2 as grades de luz. Lido nos desenhos, não no código que os toca.

### Cartas (`ov018`)

Lido no código (decompilação e desmontagem); nada aqui foi sondado no port.

- **Textos**: `ui/txt/mail_text_txt.dat`, 281 entradas. 1 a 12: os remetentes. `[4]` vira o valor em bits, `[5]` o nome
  do Digimon. `\n` são dois caracteres.
- **Registros**: `arm9:0x020F1B94`, `0x18` bytes: `+0` remetente (0: nenhum), `+4` texto, `+8` forçada (abre sozinha
  quando o prazo acaba), `+0xC` minutos de vida (360; 0 nas forçadas), `+0x10` anexo (−1: nenhum). São 200.
- **Anexos**: `arm9:0x020F2E6C`, `0x1C` bytes, 86: `+0` tipo, `+0xC` texto da legenda, `+0x10` e `+0x14` valores. Tipos:
  0 quer comprar um Digimon; 1 luta (título, prêmio); 2 Digimon; 3 item (registro, quantidade); 4 dinheiro; 5 comida.
- **Fila**: `estado + 0xFAC` conta e `+0xFB0` guarda até **4** cartas; a quinta se perde (`arm9:0x0208B73C`).
  `arm9:0x0208B964` desconta os minutos: ao acabar, a fechada some e a forçada se abre. `ov018:0x0212DD34` manda o
  registro n; `ov018:0x0212DE18` só o manda se o mesmo texto não estiver na fila.
- **Todo dia** (`ov018:0x021165B0`): no aniversário do dono do DS, 197 + sorteio mod 3; no primeiro dia da estação,
  66 + estação + 4 × ano (`ov018:0x0212DDE8`, até 81); nos outros, 1 em 25 dá uma conversa, 175 + sorteio mod 21
  (`ov018:0x0212DE60`; a partir de 185, um Digimon sorteado achou algo); senão, a dica seguinte, 3 a 65 em ordem
  (`ov018:0x0212DDA8`, contador no tamer `+0xAF8`).
- **Dia de título** (`ov018:0x02125450`): registro 2, uma vez, das 7:00 até antes das 15:00, quando um título do dia
  está aberto e não vencido, ou no quinto dia do outono com o evento aberto. Vive até as 15:00.
- **Primeira vez** (`ov018:0x0212DB38` e outros): 82 fome, 83 estresse, 84 doença, 85 ferimento, 86 à beira da morte,
  87 evoluiu, 88 perdido, 89 virou ovo, 92 capacidade. Cada uma tem uma marca (`estado + 0xE4` em diante), gravada ao
  **abrir** a carta (`arm9:0x0208CAA4`). 90 e 91: o ingresso livre e o controle de um Digimon.
- **Ofertas** (`ov018:0x0212D580`): às 10:00, 15:00 e 20:00, com a fila vazia. r = sorteio mod 100. r < 5: o primeiro
  Digimon do estágio sorteio mod 7, registros 94 a 98, preço base + base/10 × (0 a 3) − 2 × base/10. r < 10: o primeiro
  com nenhuma luta, mais de 2 erros de cuidado e saciedade 0, registro 100, preço base. Depois de um título ou evento
  vencido com 5 Digimon ou mais, `ov019:0x02115C90` pode marcar um lutador (`estado + 0xD4`, pelos rivais que ele tinha
  como alvo); em casa, 1 em 2 dá os registros 101 a 105, com 3 × base e fator 0 a 4. O preço base é a palavra
  `+0x80` do registro da espécie. Aceitar tira o Digimon (`arm9:0x0208BA54`).
- **Desafios** (`ov018:0x0212D96C`): em cada hora cheia das 13 às 18, com a fila vazia, um de 5 desafiantes; sorteio mod
  100 múltiplo de 20 (5 %); exige um Digimon no estágio `+0x1C` da linha do rank (`arm9:0x020E3230`, `0x24` bytes, 10
  linhas). Registro 123 + 10 × desafiante + rank; a luta é o registro 101 + 10 × desafiante + rank da tabela de times
  (`arm9:0x020EEE64`), com nome em 803 e descrição em 955.
- **President**: a primeira vitória no campeonato manda o registro 173 (forçado) na volta à base: a luta 151. Depois,
  o 174 vem às 12:00 do primeiro dia de cada estação. O jogo lê uma marca que o pararia (`estado + 0x128`), mas só o
  carregador de save a grava.
- **A luta de uma carta** (`arm9:0x0208BB74`): tipo 2 (fama 1, sem título), uma rodada, prêmio do anexo. O campo é
  sorteado entre 7 dos 11 (não 6, 8, 9 e 10) e pode ser trocado; o da 151 é sempre o 6 (`ov010:0x0211A94C`).
- Os registros 109 a 116 (Digimon de presente) só saem do tipo de luta 4 (por senha). `ov019:0x02115C90` [A], no fim: numa vitória
  com o byte `estado + 0x1F4` em 0, compara os três rivais (`estado + 0x1AC`), na ordem, com oito times escritos no código e grava o
  registro em `estado + 0x1020`. Antes, `ov019:0x02115B38` [A] recusa quando a espécie do presente já mora na fazenda ou não cabe na
  capacidade do rank. A espécie é o `+0x10` do anexo; no 113 ele é 0 (ovo) e o `+0x14` diz quem nasce. Dos 106 a 108 e 117 a 122 não achei quem mande.

### Estado da fazenda para o remake

O que a fatia vertical do remake lê (`remake/oracle/farm_snapshot.cpp`, `read_farm`): cena (`0x0210CEB0`), minutos do
ano (`0x02112518`), ano, dinheiro e dias (estado global), e a primeira ficha com nome e sprite da tabela de espécies.
O relógio anda 32 minutos do jogo a cada 400 quadros: 12,5 quadros por minuto, e um dia jogado (7:00 às 22:00) leva
cerca de 11 250 quadros.

O save da fatia sai de `remake/tools/make_slice_save.sh` (`new_game_and_save.txt` até o quadro 9400). Continuado até a
base por `tests/scenarios/continue_to_base.txt`, com o relógio de teste, a RAM depois do quadro 1951 tem:

- cena 3, minuto 530 do ano, ano 0, dinheiro 10000, dias 0;
- espécie 14 (`BOTAMON`, estágio 1), saciedade 4;
- HP 320/320, TP 11/11, ataque 10, defesa 11, sabedoria 11, velocidade 11;
- nem ferido nem doente.

### Cuidado na base

Pesquisado em 2026-12-22 com o save da fatia na base (minuto 518, quadro 1801 de `continue_to_base.txt`) e o
relógio de teste. Cada linha marcada com um nome é conferida por `python3 -I remake/tools/care_probe.py --check`
(`--only <nome>`; teste `remake_care_facts`). A sonda roda numa cópia do save: **o jogo salva sozinho a cada virada do
dia**, e `tools/player.py` usa o arquivo que recebe.

Contadores da ficha (palavras de 32 bits), todos +1 a cada 2 minutos jogados, nos minutos ímpares (`counters`):

| Campo | O que é |
|---|---|
| `+0x194` | relógio do estágio: nunca volta a 0 com o dia nem com a refeição; a noite soma 540 de uma vez (`day`), e a volta de uma luta, as unidades dela ("Os minutos da luta"). É ele que a evolução compara com o prazo ("Evolução") |
| `+0x17C` | tempo desde a última refeição: para em 240 e fica em 0 enquanto o Digimon come |
| `+0x178` | fase da fome: só conta com `+0x17C` em 240 (até lá guarda o valor); ao chegar a 120, a saciedade cai 1 e ela volta a 0 (`phase`) |
| `+0x198` | tempo desde a última sujeira: volta a 0 quando sai uma; a noite também soma 540 |
| `+0x19C` | mordidas da refeição em curso, de 0 a 3 |
| `+0x0C` | volta a 0 às 22:00, mas sobe de outro jeito depois de comer; não serve de relógio |

Relógio e dia (`day`):

- Às 22:00 (minuto 1320 do dia) a cena passa a 15 (calendário), que espera **um toque** na tela de baixo.
- Os minutos já estão nas 7:00 do dia seguinte (+540) quando a base volta. Os dias (`+0x1B98`) sobem cerca de 2 minutos
  depois.

Fome (`day`, `feed`):

- A saciedade cai 1 **720 minutos depois do fim da última refeição** (também do começo do save e da digivolução) e,
  dali em diante, **a cada 240 minutos** dentro do mesmo dia. Exemplos: sem comer, 4→3 no minuto 1214 e, no dia
  seguinte, 3→2 às 7:16 e 2→1 às 11:16; com uma refeição terminada no minuto 600, 6→5 no minuto 1320. Ela não passa
  de 0.
- Quem marca a queda é `+0x178` (`phase`): `+0x17C` sobe até 240 (480 minutos) e, a partir daí, `+0x178` conta até
  120 (mais 240 minutos). Escrever `+0x178` muda a próxima queda (60 → 120 minutos depois; com `+0x17C` em 200 e
  `+0x178` em 110, 100 minutos depois). A primeira mordida de uma refeição põe os dois em 0. `+0x194` e `+0x0C` não
  entram na conta.
- A noite (`night`): `+0x17C` vai a 240, `+0x178` soma 540 (módulo 120) e a saciedade perde as quedas que esses 540
  trariam, menos 2. Com `+0x178` abaixo de 60 às 22:00 são 2 pontos; de 60 em diante, 3. Ela não fica abaixo de 3:
  se já estava abaixo, sobe a 3 (de 0 a 5 → 3 e 6 → 4 com `+0x178` em 0; 6 → 3 com 64). Sonda com `+0x178` escrito
  às 21:40: 59 às 22:00 custa 2 e 64 custa 3.
- Não visto: o que acontece em saciedade 0 (um dia inteiro em 0 não mudou nada visível). Visto depois de uma luta:
  com a saciedade em 0 e `+0x178` em −113, os 8 tiques seguintes na base não mudaram `+0x178` ("Os minutos da luta").

Alimentar (`feed`, `leftover`):

- O gesto é tocar na comida da barra (65, 183), esperar e tocar num ponto vazio do chão (108, 108 no começo da
  fatia). Tocar no Digimon só o seleciona (`+0x1C` = 1).
- O estoque (`estado + 0x10CC`, comida, proteína, remédio e curativo em 16 bits) perde 1 na hora.
- O Digimon anda até a comida (no teste, 10 minutos) e come uma mordida a cada 4 minutos. A cada 4 mordidas (a
  quarta leva 6 minutos), a saciedade sobe 1: 18 minutos por ponto.
- Uma porção vale 4 pontos, e a saciedade para em 6. O que sobra fica no chão, e o Digimon come o resto quando a
  saciedade estiver abaixo de 6 (com 5, foi comer depois de 12 minutos).
- Quando a sobra estraga: 2 dias ("Saúde e estresse").

Sujeira (`day`, `clean`):

- Tabela em `*(estado + 0x9C)`: 41 entradas de 24 bytes, cada uma com tipo (`0x23` para a sujeira; vazia `0x3F` ou
  `0xFFFFFFFF`), x e y em `fx32`, uma palavra, a marca de ativa e a espécie de quem fez.
- Uma sujeira sai quando `+0x198` passa da entrada do estágio numa tabela, alguns minutos depois, quando o Digimon
  decide. Quem decide é `ov018:0x0211F080` [A], que escolhe a próxima ação do Digimon: com a marca `objeto + 0x42c` e
  `+0x198` acima de `*(0x0212FEF4 + 4·estágio)` (o estágio é o `+0x0C` da espécie, em `objeto + 0x118`), tenta a
  sujeira. A tabela é preenchida no começo: 60 × (0, 3, 6, 10, 12, 14, 14), ou seja 180 para o estágio 1, 360, 600,
  720, 840 e 840. Visto com `+0x198` entre 184 e 197 no Botamon (estágio 1) e perto de 610 num Rookie escrito na
  fatia (`toyagumon`, estágio 3), que também não sujou na manhã em que o contador chegou a 565. Com a noite somando 540,
  um Digimon do estágio 1 sempre suja no começo do dia.
- A sujeira só sai se o ladrilho sob o Digimon for chão (`ov018:0x0211DFCC`: o valor do mapa em x/8, y/8 maior que
  1). Uma tentativa que falha apaga a marca `+0x42c`, que volta a 1 quando o Digimon entra de novo no estado parado
  (`ov018:0x021295E4`, `ov018:0x0211F79C`). Na Mini Infirmary, o Digimon quase não pisa no chão: no `remake_recovery_oracle`
  a sujeira saiu com `+0x198` = 330 e não saiu na manhã seguinte.
- Limpar: a ferramenta de limpeza (118, 183), depois um toque na sujeira, nas coordenadas da tabela. A entrada deixa
  de estar ativa.
- O que a sujeira faz com a doença: "Saúde e estresse". `+0x1B4` conta o tempo com companheiros de cercado.

Idade e vida:

- Nenhum campo da ficha sobe 1 na virada do dia: o jogo não guarda a idade ali.
- `+0x180` não é a vida: vale 374 no save, 37 por volta das 20:46, 370 às 22:00 e 397 no dia seguinte.
- No começo do terceiro dia, o Botamon vira Koromon (espécie 21, estágio 2), com ou sem refeição. A digivolução zera
  os contadores e muda `+0x180`.
- Não achados: o tempo de vida (a volta a ovo depende do prazo, em "Evolução") e o significado de `+0x184` e
  `+0x1A4`.

Também não é sujeira: `estado + 0x1B96` (16 bits) conta minutos reais de jogo, +1 a cada 3 600 quadros
(`arm9:0x0207A71C`), até 59 999.

**HP e TP entre lutas.** Conferido por `python3 -I remake/tools/growth_probe.py --check --only <nome>` (teste
`remake_growth_facts`); os tiques são os de `+0x1A4`, +1 a cada 2 minutos.
- O HP volta `máximo / 100` (truncado) a cada 11 tiques, 22 minutos (`ov018:0x0211CBD8`: o acumulador `objeto +
  0x460` soma 1 por tique e passa de `*arm9:0x020C905C / 6` = 10). Na noite, `máximo / 30` (`ov018:0x021245A0`).
  Com máximo 3 000 e HP 100: 160 depois de 48 minutos e +100 na noite (`hp_regen_high`). Com os 320 do Botamon da
  fatia: +3 por passo, o 106 de `hp_regen`, e +10 na noite.
- O acumulador só soma enquanto o HP está abaixo do máximo, e a mesma função aplica antes os efeitos com tempo do
  cercado ("Enfermaria"): quando o tique `+0x1A4` da ficha muda, cada efeito age se `tique mod período == 0`. O
  acumulador é do objeto do Digimon na base: começa em 0 quando a base monta o objeto (ao carregar, de manhã, na volta
  de uma luta). Conferido com o núcleo do remake hora a hora e na noite, fora e dentro da Mini Infirmary
  (`remake_recovery_oracle`).
- O TP não volta de dia; a noite o enche: máximo 200 e TP 0 ficam em 0 por 48 minutos e amanhecem em 200
  (`tp_regen`).
- Nem o dia nem a noite curam o ferimento (`+0x13C`) ou mudam a chance dele (`+0x48`): em duas noites, na Waiting Room e na
  Mini Infirmary, os dois ficaram como estavam. Só a digivolução, que refaz a ficha, os zerou.

**Enfermaria** (`infirmary`). O cercado onde o Digimon vive é o tipo de cercado em `+0x14` da ficha (35 é a Waiting
Room). A base o lê quando monta o objeto do Digimon (`ov018:0x02118CB8`: o primeiro cercado da fazenda com esse
tipo; sem nenhum, o padrão) e registra os efeitos com tempo do cercado:
- Na lista de efeitos de um cercado (`arm9:0x020C9888`, "Treino"), o tipo 6 ocupa quatro palavras, `(6, período,
  efeito, quantidade)`. Ele não age ao pousar (`ov018:0x0211C0EC` devolve 4) e fica no objeto (`+0x234` quantos e
  `+0x238`, 12 bytes cada; `ov018:0x0211DC18`). Antes de guardar a quantidade, entram os ajustes da estação e o
  multiplicador do nível do cercado, como nos outros efeitos.
- Cada vez que o tique muda, um efeito com tempo age se `tique mod período == 0`. Os efeitos são os do treino
  (`ov018:0x0211C45C`): 0 saciedade, 1 HP (de 1 ao máximo), 2 `+0x1C`, 3 `ov018:0x0211DF98`, 4 batalhas.
- A Mini Infirmary (tipo 15) não treina (resultado de peso 100 sem pares) e tem dois efeitos com tempo: HP +8 a cada
  2 tiques (120 por hora) e `+0x1C` −1 a cada 6.
- Com `+0x14` escrito como 15, o Digimon amanhece nela. Com máximo 3 000, HP 100 e TP 0, 48 minutos dão 256 (12 × 8 +
  2 × 30) e o TP fica em 0. No dia seguinte ele continua lá: o jogo não o tira.
- A noite (`arm9:0x020843CC`, a mesma função que a base roda ao abrir depois de uma luta, com as unidades dela: "Os
  minutos da luta") soma 540 aos tiques `+0x194` e `+0x1A4` e, só nos cercados dos tipos 15, 18 e 28 (Mini
  Infirmary, Hot Springs e Infirmary), chama `ov018:0x0211EA08` com 540 / 2 = 270: cada efeito com tempo age 270 / período
  vezes (135 para o HP +8 da Mini Infirmary). Os tipos 24 e 25, que também têm efeito com tempo de HP, não ganham nada à
  noite. Depois vem o `máximo / 30` (`ov018:0x021245A0`). No `remake_recovery_oracle`: de 404 a 1 484 e a 1 584. A
  medida antiga, de 318 a 1 514, contava dois passos do dia seguinte.
- Os tiques do dia correm a cada 2 minutos contados a partir dos quadros da volta da base: numa manhã eles podem cair
  nos minutos pares (07:04, 07:06...), noutra nos ímpares. O núcleo do remake tica nos ímpares; o oráculo lê os dois
  lados logo depois de um tique do original.
- No jogo, o jogador põe o Digimon no cercado arrastando-o (o pouso faz a ação do cercado, "Treino"). A sonda escreve
  `+0x14` e passa a noite.

### Saúde e estresse (`ov018`)

Pesquisado em 2026-12-26, lendo `ov018:0x0211C560` [A] (o tique do Digimon na base; um tique são 2 minutos jogados),
`ov018:0x0211F080` [A] (a escolha da próxima ação) e `arm9:0x020843CC` [A] (a passada da noite e da volta de uma luta), e
escrevendo na ficha com o jogo rodando. O que a sonda viu está em `care_probe.py --only health`.

| Campo | O que é |
|---|---|
| `+0x1C` | **estresse**, 0 a 100; em 90 o aviso (`objeto + 0x404`, carta 83), em 100 o Digimon **adoece** |
| `+0x20` | **vínculo**, 0 a 100 (`ov018:0x0211DF98` soma com limites): curar +2, carinho +1, adoecer −5, ficar à beira da morte −1, vitórias |
| `+0x48` | **cansaço**, 0 a 100: a chance de voltar ferido de uma luta. Sobe com treino, derrota e proteína; o curativo zera |
| byte `+0x4C` | proteínas inteiras comidas, até 5; a luta gasta todas |
| u16 `+0x4E` | mordidas de proteína (16 por porção) |
| `+0x13C`, `+0x140`, `+0x144` | ferido, doente, à beira da morte |
| `+0x188` | tiques doente ou ferido (fora da beira da morte) |
| `+0x18C` | tiques com saciedade abaixo de 3; zera quando ela volta a 3 comendo, não com a noite |
| `+0x190` | tiques à beira da morte |
| `+0x1A0` | tiques de carinho |
| `+0x1A8` | tiques incomodado com a sujeira |

- **Estresse sobe**: com sujeira ou comida estragada no cercado, a cada 61 tiques soma quantas há (`+ n − 1`, e a ação 0x12
  soma 1); uma mordida de comida estragada soma 50; o efeito 2 do treino; um remédio que falha, 1; o cercado acima da
  capacidade, a cada 181 tiques. Na volta de uma luta (não na noite), soma de uma vez a sujeira do cercado.
  **Desce**: encher a barriga −10; carinho (a mão parada nele) −1 a cada 6 tiques, com vínculo +1; Mini Infirmary −1 a cada
  6; o remédio zera. Reações da natureza mexem 1 para cima ou para baixo.
- **Adoecer** (estresse 100): doente, vínculo −5, erros de cuidado +2 (até 7). O estresse não desce sozinho com isso.
- **Contágio**: com `n` doentes no mesmo cercado, a cada 241 tiques um sorteio de `20·n` % põe o estresse em 100.
- **Beira da morte**: 1 200 tiques sem tratar a doença ou o ferimento, 1 200 com fome, ou HP até um décimo do máximo. Sai
  quando as três condições deixam de valer. Nela não conta `+0x188`; conta `+0x190`, e acima de 1 440 (com 720 o objeto muda
  de aspecto) `ov018:0x0211E034` decide: ovo em Ultimate, Mega ou com mais de 9 batalhas, senão o Digimon se perde. Visto:
  o Botamon da fatia sumiu com `+0x190` em 1 440. A noite soma 540 a `+0x188` ou a `+0x190`.
- **Curativo e remédio** (`ov018:0x0211DE98`): a chance de dar certo depende do estágio, de Baby I a Mega: curativo 100,
  100, 90, 80, 60 e 50 %; remédio 50, 50, 60, 80, 90 e 100 % (tabelas `ov018:0x0212DFF8` e `ov018:0x0212DFC0`, usadas com
  `estado + 0xA8` em 6, o jogo normal). O item se gasta mesmo quando falha. Curativo: ferido, cansaço e `+0x188` em 0.
  Remédio: doente, estresse e `+0x188` em 0. Os dois: vínculo +2. Visto: dois remédios falharam (estresse +1 cada) e o
  terceiro curou.
- **Proteína**: alimenta como a comida; uma porção inteira (16 mordidas) soma 1 ao cansaço e 1 a `+0x4C` (até 5). Na luta
  (`ov019:0x0211BE98`), o lutador entra com o reforço 1 por 60 quadros a cada uma. A base zera `+0x4C` ao abrir de
  manhã (`ov018:0x021161FC`).
- **Comida estragada**: cada porção dura 1 440 unidades (`ov018:0x02113B0C`; a noite tira 270): 2 dias. Limpar a tira.
- Cada 4 mordidas dão também HP + máximo / 100 (`ov018:0x0211FECC`).
- O estoque `estado + 0x10CC` é, nesta ordem, comida, proteína, **remédio** e **curativo**. Na barra de baixo da base:
  comida (65), proteína (91), limpeza (118), curativo (144) e remédio (171), com y = 183.

### Cercados e fazenda (`ov015`, `ov017`, `ov018`)

Pesquisado em 2026-12-27, lendo o código e escrevendo na ficha e nos cercados com o jogo rodando
(`care_probe.py --only cages`).

**Os tipos.** `arm9:0x020C92C0`, `0x28` bytes por tipo, de 0 a 36: `+0x00` o tamanho, `+0x08` e `+0x0C` as ações de quem
está à toa, `+0x14` as famílias que gostam dele e `+0x18` as que não gostam (só uma animação), `+0x20` o texto do nome e
`+0x24` o da descrição. O nome **não** é sempre o texto 494 + tipo: a partir do 27 a ordem muda (27 Mini Playground, 28
Infirmary, 29 Mini Flower Garden, 30 Mini Gym, 31 Mini Volcano, 32 Mini Mountain, 33 Mini Beach, 34 Cave, 35 Waiting
Room, 36 Lid). O 35 é onde todo Digimon começa; o 36 só tapa um buraco do terreno.

**O cercado** (16 de 100 bytes em `*(estado + 0x84)`): `+0x04` tipo (−1 vazio), byte `+0x08` tamanho, byte `+0x09`
**lotação**, `+0x30` a lista de Digimon, `+0x40` a comida, `+0x50` a sujeira, byte `+0x60` a célula, byte `+0x61` o nível.
`arm9:0x0204F4C0` [A] faz a lotação: 2 por célula do formato, o byte de `arm9:0x0209FEA4` + tamanho (1 bit por célula).

**O terreno** (`ov015`): 2 × 10 células, as 4 primeiras sempre da Waiting Room. O rank dá quantas valem (`arm9:0x020E3230`,
`0x24` bytes por rank, `+0x10`): 14, 14, 16, 16, 18, 18 e 20 do rank 6 em diante. Cada cercado comprado entra uma vez. Quem
vive num tipo que não está no terreno vai para a Waiting Room.

**Comprar e melhorar** (`ov017`): registros do grupo 3 da loja (`número` = tipo). Quantos em `+0x34 + 2·tipo` do tamer e o
nível em `+0x7E + 2·tipo`. `+0x2C` do registro é o preço e `+0x30` a base da melhoria (P): o nível 1 custa P e o 2, 2P −
P/2. Dá para melhorar enquanto o nível é menor que o `+0x14` do rank menos 1 (`arm9:0x0208AC78`): nível 1 a partir do rank
6, nível 2 a partir do 8.

**A cada tique** (`ov018:0x0211C560`), com `n` Digimon no cercado e `c` de lotação:
- **lotação**: com `n > c`, `+0x1AC` conta; passou de 180, volta a 0 e o estresse sobe `n − c`. Sem isso, o contador desce.
- **aperto**: estágio 5 ou 6 num cercado de lotação menor que 3: `+0x1BC` passa de 180, estresse +1. Fora dele, desce.
- **solidão**: natureza 7 (medrosa) sem companhia: `+0x1B0` passa de 180, estresse +1. Com companhia, desce.
- **companhia**: com `n ≥ 2`, `+0x1B4` conta e, a cada 60, o jogo recontra os doentes do cercado (`objeto + 0x414`). Passou
  de 720, volta a 0 e o vínculo sobe, para cada companheiro, a soma até ele: 3 da mesma espécie, 2 das mesmas famílias, 0
  de natureza oposta (0–1, 2–3, 4–5, 6–7) ou família oposta (os bits 1–0x10, 2–4, 8–0x20 e 0x40–0x80 da
  máscara), 1 o resto.
- **contágio**: são, com `m` doentes no cercado, `+0x1B8` conta; passou de 240, volta a 0 e um sorteio de 0 a 99 abaixo de
  20·m põe o estresse em 100. Sem doentes, desce.

**Na noite e na volta de uma luta** (`arm9:0x020843CC`, `u` unidades): o contágio soma `u` e, passando de 240, a chance é
20·(m + 4·quociente − 1) %: uma noite ao lado de um doente contagia sempre. A companhia soma `u` e dá o vínculo vezes
12·quociente.

**À toa** (`ov018:0x0211F080` sorteia uma de quatro reações; tabelas em `ov018:0x0212FF10`): num cercado de que a família
gosta, estresse −1 (5 em 390 tiques); natureza 1 +1 (cerca de 7), natureza 3 −1 (11), natureza 7 +1 (18, com a solidão).
Natureza 0 num cercado neutro: nada.

**Zoo e Ranch** (24 e 25): alimentam e limpam sozinhos (as descrições dizem; à noite o contador de sujeira volta a 0). Hot
Springs, Zoo e Ranch têm efeitos com tempo, como as enfermarias.

### Evolução (`ov018`)

Pesquisado em 2026-12-23 com o save da fatia, lendo o código e conferindo no jogo o que vai marcado com um nome
(`python3 -I remake/tools/growth_probe.py --check --only <nome>`). As tabelas inteiras ficam fora do git: o extrator
do remake as lê da ROM.

**Tabela** em `arm9:0x020E0620`: 179 entradas de 12 bytes, uma por espécie de 8 a 186 (índice = espécie − 8), com
a quantidade de candidatos, um ponteiro para eles e um ponteiro para a lista dos antecessores (quantidade e espécies,
que `arm9:0x02062404` usa para sortear a linhagem de um Digimon que nasce num estágio alto). A imagem estática só
tem zeros ali: `__sinit_02098f88` copia cada entrada de dados fixos do ARM9 na partida. 178 espécies têm de 1 a 5
candidatos (477 ao todo). Não têm padrão 38 das 51 espécies Ultimate (a 160 não tem candidato nenhum) e as 37 Mega
(187 a 223, fora da tabela).

Cada candidato tem 60 bytes, em ordem de prioridade:

| Campo | Conteúdo |
|---|---|
| `+0x00` | espécie de destino |
| `+0x04` (u16) | 0: por requisitos; 1: **padrão**, só vale no prazo |
| `+0x06`–`+0x1A` (u16) | mínimos dos 11 contadores da ficha, nesta ordem: Vaccine, Data, Virus, Dragon, Beast, Aquatic, Bird, InsectPlant, Holy, Dark, Machine |
| `+0x1C`–`+0x30` (u16) | mínimos de atributo em porcentagem (de uma tabela por espécie em `arm9:0x020CA60C`); nenhum candidato usa |
| `+0x32` | mínimo de batalhas no estágio (ficha `+0x24`) |
| `+0x34` | mínimo de vitórias em % (ficha `+0x28` ÷ `+0x24`, arredondado) |
| `+0x36` | mínimo da geração (byte da ficha `+0x44`) |
| `+0x38` | erros de cuidado (byte da ficha `+0x45`): teto nos candidatos por requisitos (nenhum usa), piso nos padrões |

Zero num campo quer dizer "sem requisito". Requisitos por estágio de origem: Baby I só usa contadores; batalhas
aparecem a partir de Baby II, vitórias % a partir de Champion e geração em Rookie e Ultimate. Os padrões com piso de
erros de cuidado (3 ou 4) levam a espécies "malcriadas" (Numemon, Scumon, Bakemon, Geremon, Raremon…) e vêm antes do
padrão normal.

**Decisão**: `ov018:0x0211A288` [A] (objeto do Digimon, modo) percorre os candidatos e para no primeiro que cumpre
todos os requisitos; o destino vai para `objeto + 0x1E8`.

- Modo 1, no prazo: quando o relógio do estágio (ficha `+0x194`) passa do prazo da espécie (registro `+0x28`,
  copiado para `objeto + 0x428`). Os padrões contam. Prazo por estágio, na unidade do relógio (um tique a cada 2 minutos
  jogados, mais 540 na noite): Baby I 1 440, Baby II 5 760, Rookie
  11 520, Champion 17 280, Ultimate 24 480. Escrever 1 500 em `+0x194` de manhã faz o Botamon virar Koromon na hora
  (`stage_clock`).
- Modo 0, antecipado: uma vez a cada entrada na base (marca `objeto + 0x45A`). Só os candidatos por requisitos.
  Com Holy em 20 e uma noite, o Botamon vira Tokomon na manhã seguinte, longe do prazo (`evolve_early`).
- Nenhum dos dois roda depois das 21:30 (`ov018:0x0211E698`) e o modo 1 exige outras condições da base
  (`ov018:0x0211F080`).
- Ramos do Botamon (`evolve_branch`): Holy 20 → Tokomon (24); Dark 20 → Pagumon (26); os dois → Tokomon, o primeiro
  da lista; Holy 19 → Koromon, o padrão.
- O rank do tamer (`estado + 4`, `+0xAF4`) limita o estágio (`arm9:0x020E324C`, de 0x24 em 0x24 bytes: 3, 3, 4, 4,
  5, 5, 6, 6) e a capacidade da fazenda (`arm9:0x020E323C`: 64 a 192), somada pelo byte `+0x1D` do registro de cada
  Digimon (12 a 32). Fazenda cheia: mensagem e nada muda.
- Destino barrado pelo rank (o estágio atual já é o máximo): com a prorrogação usada (`+0x54`), volta 3 (ovo); no
  modo 0, marca `+0x54` e prorroga; no modo 1, prorroga só com `+0x20` em 50 ou mais, senão volta 0. A prorrogação põe
  o prazo em `ov018:0x0212FEDC[estágio atual]`, que `__sinit_ov018_0212f7d4` preenche na partida com o prazo (u16
  `+0x28`) da espécie 0 e da primeira espécie dos estágios 2 a 6 (20, 34, 72, 136 e 187): 60, 5 760, 11 520, 17 280,
  24 480, 30 240 e 0 no estágio 6 (`extension_table`). Ao criar o objeto, o prazo é esse quando `+0x54` está marcado. O rank é um u16 (0 na fatia). A capacidade soma o byte `+0x1D` das espécies
  dos outros Digimon da fazenda mais o do destino; cheia, volta 0 no modo 1 e 2 no modo 0.
- No modo 1, antes de aceitar, o jogo pode trocar o destino pela linhagem guardada na ficha (`+0x14C`–`+0x15C` e
  `+0x164`–`+0x174`, uma por estágio, `0xE4` = nenhuma), com sorteio de 1 em 2 ou 1 em 3. Só foi lido.
- Sem candidato no prazo: se a linhagem do estágio existe, vira ela; senão, com `+0x54` em 0 e `+0x20` acima de 49,
  o prazo é prorrogado uma vez (`+0x54` = 1). Se nada disso vale, `ov018:0x0211E034` decide a volta a ovo (estado
  21): ela acontece em Ultimate e Mega, com mais de 9 batalhas no estágio ou quando o limite do rank já foi usado. O
  ovo é a espécie 1 a 7 pela geração (0 → 1 … 6 ou mais → 7), e a geração sobe 1 (até 100). Com o limite do rank
  escrito como 1, o Botamon da fatia some na manhã seguinte com o aviso "… is lost…" e a fazenda fica vazia
  (`egg_rank`); para onde vai o ovo não foi visto. Fora desses casos,
  `objeto + 0x1E8` recebe −1 (efeito não visto).
- A evolução (estado 12) cria a ficha nova (`arm9:0x020618E8`) e leva parte da antiga (`arm9:0x02062584`): batalhas,
  vitórias, `+0x1C` e os erros de cuidado voltam a 0 (`ov018:0x0211EA90`).

Campos da ficha que a evolução usa (os outros estão em "Ficha do Digimon"):

| Campo | O que é |
|---|---|
| `+0x1C` | estresse, 0 a 100 ("Saúde e estresse"); o treino mexe nele (efeito 2) |
| `+0x20` | vínculo, 0 a 100 ("Saúde e estresse"); sobe com vitórias (+3, +10, +3 ou +1, pelo tipo de luta: `ov019:0x02115C90`) |
| `+0x24`, `+0x28` | batalhas e vitórias no estágio; a luta soma 1 a cada participante e 1 ao vencedor |
| byte `+0x44` | geração: quantas vezes voltou a ovo |
| byte `+0x45` | erros de cuidado no estágio; adoecer soma 2 (`ov018:0x0211C560`). Outras causas não achadas |
| `+0x48` | cansaço, 0 a 100 ("Saúde e estresse"); perder uma luta soma 10, treinar com fome soma 3, o treino mexe (efeito 5) |
| `+0x108`–`+0x130` | os 11 contadores: Virus, Vaccine, Data, Dragon, Beast, Aquatic, Bird, Machine, Holy, InsectPlant, Dark (a ordem dos textos 19 a 29 de `ui/txt/txt_list_txt.dat`) |
| `+0x194` | relógio do estágio: +1 a cada 2 minutos jogados (nos ímpares), +540 na noite e as unidades de uma luta na volta dela ("Os minutos da luta"); volta a 0 na evolução |

### Treino (`ov018`)

O treino acontece quando o jogador **solta o Digimon numa jaula**: o estado 7 da máquina do Digimon (queda,
`ov018:0x0212076C`) pousa, faz a ação da jaula (estado 9) e, se o HP passa de uma fração do máximo e ele não está
ferido, doente nem à beira da morte, entra no estado 11 (`ov018:0x02121C14`), uma sessão por queda. A fração é 1/10:
o HP atual precisa passar do máximo ÷ 10 (`ov018:0x02120E80`). Isso foi lido no
código; arrastar o Digimon de uma jaula a outra pela sonda ainda não deu certo.

- A jaula (`objeto + 0x120`) tem um tipo (`+0x04`, de 0 a 36; os nomes em "Cercados e fazenda") e um nível de melhoria (byte `+0x61`). A fazenda da fatia tem
  Waiting Room (35, a do Botamon), Empty Lot (0), Playground (1), Mini Infirmary (15) e Lid (36). A tabela `arm9:0x020C9888` dá, por tipo, 4 ponteiros:
  três resultados com peso e uma lista de efeitos. A jaula do Botamon da fatia é do tipo 35, sem treino.
- `arm9:0x0204F410` sorteia o resultado: canal do sorteio = tipo + 3, valor módulo 100, contra os pesos acumulados
  (quase sempre 70, 20 e 10; acima da soma, o treino falha, texto 5). Cada resultado é uma lista de pares (categoria,
  quantidade), em geral um ganho e uma perda na categoria oposta: Gym dá ataque +7 e defesa −7 (70 %), ataque +10 e
  defesa −9 (20 %) ou Data +6 e Vaccine −6 (10 %); Volcano dá Dragon +6 e Beast −6, Heat AP +10 e Cold AP −10, ou
  Dragon +10 e Beast −10. Tipos como Hot Springs, Zoo, Ranch e Lid não treinam.
- `ov018:0x0211B77C` [A] aplica cada par. As 22 categorias: 0 a 10 os contadores (ficha `+0x108`…), 11 a 15 os AP de
  calor, frio, trovão, luz e trevas (`+0x78`, `+0x7C`, `+0x88`, `+0x84`, `+0x80`) e 16 a 21 HP máximo, TP máximo,
  ataque, defesa, sabedoria e velocidade (`+0x60`…`+0x74`). AP e atributos param nos limites da ficha (pares a
  partir de `+0xB0`); o HP vai de 10 em 10.
- Antes de aplicar, a quantidade muda: com `arm9:0x0207B3C0` em 1 (provavelmente o verão) soma 2 (10 no HP); o nível
  1 da jaula multiplica por 2 e o 2 por 3; e soma uma variação de −j a j − 1 do sorteio (canal categoria + 150), com
  j = 4 nos contadores, 20 no HP e 2 no resto.
- A lista de efeitos usa `ov018:0x0211C0EC`, pares (tipo, quantidade), com os ajustes das mesmas tabelas a partir da
  posição 22 (22 + tipo): o nível multiplica o custo de HP por 2 ou 3, a variação do HP é de 50 e o inverno soma 1 ao
  efeito 5. Os tipos: 0 saciedade, 1 HP atual
  (não abaixo de 1), 2 a ficha `+0x1C`, 3 `ov018:0x0211DF98`, 4 batalhas, 5 a ficha `+0x48`. O Empty Lot custa 1 de
  saciedade e 120 de HP e soma 1 em `+0x48`; o Volcano, 240 de HP.
- O HP atual sobe `máximo / 100` a cada 22 minutos jogados (3 no Botamon da fatia), até o máximo, e `máximo / 30` na
  noite ("Cuidado na base", HP e TP entre lutas); `+0x48` fica onde está de dia e de noite, e `+0x1C` cai 1 a cada 48
  minutos (`hp_regen`).
- O treino soma o modificador da estação também nas perdas (−7 vira −5) e troca 0 por −1; a variação só entra se não
  zerar a quantidade. As afinidades não têm limite no ganho e podem ficar negativas.

### Luta (`ov019`)

Lido em `ov019:0x0211C468` [A] e verificado golpe a golpe no melonDS de referência:
`python3 -I remake/tools/battle_probe.py hits` (o `ydie-capture` com `--gdb-port` e o `gdb-multiarch` com
`remake/tools/battle_gdb.py`). Na luta da rota, com `--rtc 2000-01-01T00:00:00`: 80 chamadas, 78 com dano, nenhuma
diferença da leitura abaixo; não houve crítico nem golpe sem dano.

**HP no começo.** Toda luta começa com o HP cheio, e o TP fica como estava. Na base, o HP 100 de 320 foi escrito na
ficha antes da luta, e na luta ele virou 320. O TP 2 continuou 2. Isso foi visto numa luta livre e na rodada 0 das
eliminatórias (`remake/tools/battle_probe.py event`). Se o máximo sobe no mesmo quadro em que o HP enche, o HP vai ao
máximo novo; se sobe 200 quadros depois, o HP fica onde estava. Depois da luta, a ficha guarda o HP com que ela acabou.

**Quem chama.** O dano é chamado de `ov019:0x02124468`, `0x0212551C` e `0x02125538`, com r0 = lutador alvo, r1 = a
ação (o golpe em `+0x20`, o atacante em `+0xE4`) e r2 = a posição. Devolve 0 (nada), 1 (sem dano) ou 2.

**Lutador** (struct do `ov019`):
- `+0x10`: a ficha; `+0x14`: o registro da espécie;
- `+0x158` e `+0x160`: os reforços (o SP de suporte de `+0x5C` = 0x15 + n − 1 põe o reforço n);
- `+0x168`: estado; com 0x17, só apanha nas reações 0, 1, 2, 9, 10, 11 e 12;
- `+0x84`: a reação; `+0x17C` de 0x12 a 0x15 também impede o dano;
- `+0x22`: contador, +1 por golpe físico e +10 por especial; `+0x150`: um sinal do atacante.

**Golpe** (struct apontado por `acao + 0x20`; na rota, todos na imagem estática do ARM9, de `0x020D19DC` a
`0x020DF4D4`; os de suporte a 0x68 bytes um do outro):
- `+0x14`: tipo (5: o golpe não tira HP e põe o alvo no estado 0x17);
- `+0x4A` (u16): poder. Na rota: 100 nos golpes normais; 80, 300 e 420 nos especiais; 15 nos de suporte;
- `+0x50`: classe, 0 físico, 1 especial, 2 suporte, 3 nada;
- `+0x58`: elemento, 0 nenhum ou 1..5. Um especial pode não ter elemento;
- `+0x5C`: o estado que o golpe tenta pôr, ou o efeito de suporte;
- `+0x46` (byte) e `+0x64`: animação e som.

**Estado da luta** (`*(*literal 0x0211D140)`, ponteiro em `0x02139AC0`):
- `+0x1F14C`: o campo, 9 na luta do tutorial (a da rota) e 2 na luta livre da fatia;
- `+0x4846C`: o ajuste geral, 100. Só é escrito na abertura da luta (`ov019:0x02114CB0`, o valor fixo 100); nenhum
  outro `str` do `ov019` escreve ali;
- `+0x5E50`: os lutadores, 3 ponteiros por lado (lado 0 em `+0x5E50`, lado 1 em `+0x5E5C`; 0 na vaga vazia). Achado
  procurando na RAM as palavras iguais aos endereços das fichas (o `+0x10` do lutador). Um Digimon sozinho contra três
  fica na vaga do meio (1); contra um, na vaga 0. Os ponteiros aparecem alguns quadros depois do overlay e antes de o
  contador andar: escritas na ficha, no lutador e no campo feitas aí valem para a luta inteira.

O tipo de luta fica no estado global (`*0x02103468 + 0xCE0`, "Títulos e campeonato"). Os `+0xCE0` e `+0xCE8` do estado
da luta valem 0 na rota e não são o tipo.

**Tabelas** (ponteiros nos literais da função):
- níveis em `0x0211D134` (27 linhas de 16 bytes; u16 em `+0` ataque, `+4` AP e `+8` defesa). É a tabela dos níveis
  (`arm9:0x020CA60C`, abaixo) a partir de `+4`; as colunas de `+2` a `+12` são iguais em todas as linhas;
- crítico em `0x0211D14C`: 4 int32, a chance em 103 por nível de crítico do alvo, crescente (a primeira é 2);
- campos em `0x0211D148` (`ov019:0x02137BBC`): bytes com sinal, `T[campo + 11·tipo]`. São 11 campos (0 a 10) para cada
  um dos 8 tipos de espécie (o byte `+0x44` da espécie, de 0 a 7). Os campos 0, 8, 9 e 10 são neutros; cada campo de
  1 a 7 favorece o tipo de mesmo número e desfavorece um a três outros. No campo 2: tipo 2 +1, tipos 1, 3 e 4 −1;
- chances de estado em `0x0211D178` e, para o estado 13, `0x0211D174` (9 entradas, passo de 8 bytes).

**A conta**, em inteiros com sinal; as divisões truncam para zero:
1. HP do alvo abaixo de 1, classe 3, alvo intocável (acima): nada.
2. Classe 2 (suporte), pelo `+0x5C`: de 0xE a 0x13, o HP do alvo sobe 300, 900, 2 100, 200, 600 e 1 400; 0x14 chama
   `ov019:0x0211BFEC`; de 0x15 a 0x1D, `ov019:0x0211C2A8(alvo, 1..9)`.
3. Ataque `A = níveis[min(ataque + r, 26)].+0`, com `r = 1` se o atacante tem `+0x160` ou `+0x158` igual a 1.
   Elemento 0: `D = níveis[min(defesa + (alvo +0x160 == 2), 26)].+8`. Elemento `e`: `D = níveis[min(AP + (alvo +0x160
   == {5, 6, 8, 9, 7}[e−1]), 26)].+4`, com o nível de AP em `+0x9C + 4·(e−1)` da ficha do alvo.
4. `x = ((A·5)/2 − D)·poder/100`, depois `x = x·ajuste/100`.
5. `T[campo + 11·tipo do atacante] > 0`: `x = x·120/100`; `T[campo + 11·tipo do alvo] < 0`: de novo.
6. `x < 1`: sem dano e sem sorteio; animação de defesa se `D ≥ A + 3` e o atacante tem `+0x150 == 0`.
7. Senão, dois sorteios do canal 216: crítico se o primeiro é menor que `crítico[min(byte +0x3B da espécie do alvo +
   (alvo +0x160 == 4), 3)]`, com `x = x·15/10`; depois `x += x·(segundo mod 100)/1000`.
8. Tipo 5: para aqui. Senão, o HP perde `x`, sem limite em 0: com `x ≤ 0`, ganha. Visto nas lutas sem dano do modo
   `timeup` (ataque de nível 0, 10, contra defesa de nível 24, 310): cada golpe normal deu 285 de HP ao alvo, ou 342
   (× 1,2) quando o campo pesou. Abaixo de 1, o HP vai a 0. No fim, o HP fica limitado ao máximo (`+0x60`).
9. Mais sorteios do canal 216, nesta ordem, depois do HP: a reação (`& 1`), quando o alvo está de pé e o tipo é 0, 1,
   5, 7, 8 ou 9; e o estado, quando o alvo está de pé, houve dano e `+0x5C ≠ 0`. Na rota, cada golpe com dano sorteou
   2, 3 ou 4 vezes.
10. A chance do estado (`ov019:0x0211CDB0` [A], lida no código; em `0x0211CE48` o sorteio é comparado com `r4`, a
   entrada da tabela, e o estado entra se for menor): `dif` = nível de ataque − nível do alvo, os dois
   sem o limite de 26 e com os reforços do passo 3, limitada a ±4. O nível do alvo depende do estado `s`: 1, 4, 7 e 8
   usam o mesmo nível de `D` (defesa ou AP do elemento); 2, 9 e 10 o `+0xA8` (AP de luz); 3 o `+0xAC` (trovão); 5 e
   13 o `+0xA4` (trevas); 6, 11 e 12 comparam com 999 (o literal `0x0211D170`), ou seja, `dif` = −4. O estado entra
   se o sorteio é menor que `tabela[dif + 4]`, com a tabela de `0x0211D174` para o 13 e a de `0x0211D178` para os
   outros.

Conferido em seis lutas da rota com valores escritos (níveis, defesa no topo, campo a favor e contra, ajuste 150,
reforços; `python3 -I remake/tools/battle_probe.py hits --suite`): o `damage()` do núcleo do remake dá o HP do
original nas 421 chamadas e o `status_lands()`, o resultado dos 7 estados sorteados (`remake_battle_hits`).

**Níveis** (`arm9:0x020636A8` [A]). A função é chamada pelo passo da máquina de estados `arm9:0x0205EEAC`, pela tabela
`arm9:0x020BF0DC`, ao entrar no menu de lutas; na base, os níveis não mudam.
- Cada um dos nove níveis da ficha vem do seu atributo: `+0x8C` do ataque `+0x68`, `+0x90` da defesa `+0x6C`, `+0x94` da
  sabedoria `+0x70`, `+0x98` da velocidade `+0x74`, e de `+0x9C` a `+0xAC` os cinco AP de `+0x78` a `+0x88`.
- O nível é a maior linha `n` de 0 a 24 da tabela `arm9:0x020CA60C` (linhas de 0x10 bytes) cujo valor não passa do
  atributo. Abaixo da linha 0, o nível é 0.
- As colunas de `+2` a `+12` valem o mesmo em cada linha: 25 limiares crescentes, de 10 (linha 0) a 310 (linha 24).
  A tabela inteira vai para a camada `base` (`levels` do `battle.json`).
- Conferido com `python3 -I remake/tools/battle_probe.py levels --out build/battle/levels.json`. Ataque 999, defesa 14,
  sabedoria 150, velocidade 310 e AP 13, 11, 309, 9 e 66, escritos na base, dão no menu e no começo da luta os níveis
  24, 1, 15, 24, 0, 0, 23, 0 e 9.
- Os Digimon de modelo da rota têm níveis de AP fora dessa regra; os de ataque, defesa, sabedoria e velocidade seguem.

**Tempo** (estado da luta):
- `+0x5EC8` conta os quadros da luta (`ov019:0x021153C0`). Sobe 1 por quadro enquanto a luta corre, com o bit 0 de
  `+0x5ED8` ligado e `(+0x1F154 & 0xFF00) == 0x300`. Fica parado na abertura e anda mais devagar na queda final.
- Quando o contador passa de 7 200, a luta acaba por tempo (`ov019:0x021182F8`: `+0x5ED0` = 1).
- O relógio da tela mostra `120 − contador / 60`. Na luta livre da fatia, a cena abre no quadro 4 851 e o contador
  começa uns 515 quadros depois; contador e tela batem nos quadros 5 451 (119), 5 751 (114) e 6 771 (97).
- A fase do orçamento de TP ("Golpes") é `+0x5ECC = min(contador / 900, 7)`: uma fase a cada 15 s de luta.

**Fim por tempo**: vence o lado com a maior fração de HP; empate é derrota do jogador. Com mais de um lutador, a fração do HP
somado de cada lado (Σ HP / Σ máximo) é a reserva do desenho (só se viu 1 contra 1). Visto com o modo `timeup`, numa luta sem dano, com `--hp
jogador/máximo:adversário/máximo` (o lado do jogador é o time 0, `+0x160`):
- 20 000/30 000 contra 15 000/20 000: o jogador perde;
- 15 000/20 000 contra 20 000/30 000: o jogador vence;
- 30 000/30 000 contra 30 000/30 000: o jogador perde.

**Relógio da fazenda na luta** (`0x02112518`):
- Anda 1 minuto a cada 25 quadros (24 e 26 alternados), metade do ritmo da fazenda. Corre da abertura da luta até uns
  200 quadros depois do fim: o estado 1 da luta (`ov019:0x02117728` [A]) o liga (`arm9:0x0207B338`) e guarda o minuto
  do dia em `luta + 0x48468`; o fim do estado 5 (`ov019:0x02118340` [A]) o para (`arm9:0x0207B2F8`). Nos menus de luta
  ele também fica parado: `ov018:0x021175D8` [A] o para ao sair da base.
- Da tela de resultado até a base abrir, o relógio não anda. Os "19 minutos até a base" são os da base, que corre depois
  de abrir, até a leitura da sonda (a base vista e mais 200 quadros); o núcleo do remake os passa como minutos na base.
- `python3 -I remake/tools/battle_probe.py clock --out build/battle/clock.jsonl`: uma luta curta (o adversário com HP
  1; quadros 4 851 a 6 151) levou 37 minutos até o resultado; uma até o fim do tempo (8 100 quadros), 312. Nas duas,
  mais 19 até a leitura em casa. Uma luta inteira dá uns 330 minutos.

**Depois da luta** (`ov019:0x02115C90`), para cada Digimon do lado do jogador (`*0x02112D5C`: 1 o time 0, 2 o time 1,
0 os dois):
- `+0x14` = 35 (o tipo de cercado do Digimon, "Enfermaria": ele volta à Waiting Room); lutas `+0x24` + 1, até
  999; zera o byte `+0x4C` e o u16 `+0x4E`;
- HP ≤ 0: o HP vai a 1 e a chance de ferimento `+0x48` sobe 10;
- vitória (`+0x5ED4` = 4 é vitória do time 0): vitórias `+0x28` + 1, até 999, e a fama ("Títulos e campeonato");
- derrota: `+0x48` sobe 10. A chance para em 100 e fica na ficha;
- num título com rodadas pela frente, quando o time 0 vence a rodada: HP e TP sobem `3 × (máximo / 10)`, até o máximo.

Na volta à base (`arm9:0x0205F3F0`), cada Digimon tira um sorteio do canal 0x86 + o número que `arm9:0x0206180C` dá.
Fica ferido (`+0x13C` = 1) se `sorteio mod 100 < +0x48`; nesse caso, o byte `+0x45` sobe 1, até 7. No `clock`, a
chance foi de 0 a 10 com a derrota e o sorteio não feriu; nas três lutas do `timeup`, as duas derrotas feriram (o mesmo
sorteio, com a mesma semente) e a vitória, com chance 0, não.

**Os minutos da luta.** Lidos em `ov018:0x021175D8`, `ov019:0x02118340`, `arm9:0x02083064` e `arm9:0x020843CC`
(todos [A]) e medidos com `python3 -I remake/tools/battle_probe.py rewards` (uma luta livre perdida com o Digimon
caído, o "Ace of Spring" vencido e a luta livre com a fome correndo, a partir da fatia com um Rookie escrito) e `clock`;
`estado` é `*0x02103468`:
- Da saída da base até ela abrir de novo, nada escreve nos contadores da ficha (`+0x194`, `+0x198`, `+0x17C`,
  `+0x178`, `+0x1A4`; `--watch-write` no `+0x194`): o tique de 2 minutos é do objeto da base (`ov018`), que não existe
  com o `ov019` no slot. Pelo mesmo motivo a volta do HP não corre: o HP em casa é o do fim da luta (1 na queda, 196 na
  vitória).
- Ao sair da base para as lutas, `ov018:0x021175D8` para o relógio e guarda o minuto do dia em `estado + 0xC8`.
- No fim do estado 5 da luta, `ov019:0x02118340` guarda em `estado + 0xC4` as unidades da luta. Com `decorrido` =
  minuto do dia agora − minuto do dia no início da luta: `C4 = (decorrido + C8 + C4 > 1320 − C8) ? 1320 − C8 :
  C4 + decorrido` (comparação sem sinal; 1320 é 22:00, `*0x02112524`). O C8 entra duas vezes na soma: uma luta que
  começa depois das 11:00 sempre dá os minutos até as 22:00, e uma que começa às 9:10 dá os minutos até que passem de
  220, depois 770. Num título de várias rodadas o C4 se acumula entre elas (não medido).
- Quando a base abre, `arm9:0x02083064` (em `arm9:0x02082A7C`) chama `arm9:0x020843CC`, a função da noite, com essas
  unidades e o terceiro argumento 0, e zera `estado + 0xC4` e `+ 0xC8`. Se a base abre às 07:00 (a luta passou das
  22:00), a noite (540, com o argumento 1) vem logo depois. Os minutos da base voltam a correr dali.
- Com o argumento 0, a passada faz com `+0x194`, `+0x1A4` e `+0x198` o que a noite faz (somam as unidades; a sujeira
  sai se `+0x198` passar da entrada do estágio) e com a fome também, sem o piso de 3 da saciedade. Se `+0x17C` +
  unidades < 240, a fome não muda: o tempo desde a refeição fica parado. Senão `+0x17C` = 240, `x = +0x178 + unidades −
  240`, a saciedade perde `x / 120` numa divisão sem sinal (`arm9:0x0202ABF4`), até 0, e `+0x178` fica com o resto com
  sinal (`arm9:0x0202A9E8`). Com a fome já correndo e menos unidades que as que faltam para 240, `x` é negativo, o
  quociente passa de 35 milhões e a saciedade vai a 0. Ainda com o argumento 0: uma lista de objetos do cercado (pelo
  que fazem, a comida do chão) é comida enquanto houver espaço (cada uma zera `+0x17C` e `+0x178` e soma mordidas em
  `+0x19C`; a cada 4, saciedade +1 e HP + máximo / 100) e perde unidades / 2 de `+0x14`; outra lista soma a `+0x1C`. Com
  os dois argumentos: o contágio dos doentes do cercado (`+0x1B8`, `+0x140`), os companheiros de cercado (`+0x1B0`,
  `+0x1B4`, `+0x20`) e, nos cercados dos tipos 15, 18 e 28, os efeitos com tempo (unidades / 2) / período vezes. Um
  Digimon com `+0x194` em 0 fica de fora.
- Medido, da saída à base aberta (a ficha lida logo depois da passada, antes do primeiro tique da base):

| Luta | Saída | Decorrido | Unidades | `+0x194` | Saciedade | Outros |
|---|---|---|---|---|---|---|
| livre (`rewards`) | 550 | 113 | 113 | 28 → 141 | 4 → 4 | `+0x17C` fica em 28 |
| curta (`clock`) | 550 | 37 | 37 | 28 → 65 | 4 → 4 | `+0x17C` fica em 28 |
| "Ace of Spring" (`rewards`) | 632 | 279 | 688 | 28 → 716 | 4 → 1 | uma sujeira; `+0x178` 88 |
| até o fim do tempo (`clock`) | 615 | 312 | 705 | 78 → 783 | 4 → 1 | uma sujeira; `+0x178` 105 |
| livre, com `+0x17C` 240 e `+0x178` 10 escritos (`rewards`) | 550 | 113 | 113 | 28 → 141 | 4 → 0 | `+0x178` 14 → −113 |

- A inscrição sai ao começar (10 000 → 9 900 no resultado) e o prêmio chega em casa (15 200); o título fica marcado
  (`*(estado + 4) + 0xCC + 8·título`); fama +3 no título; estresse +20 na queda com derrota.

O núcleo do remake (`come_home` e `away_units` em `remake/core/titles.cpp`, `pass_away` em `care.cpp`) dá, nos três
casos do `rewards`, o mesmo minuto da saída, as mesmas unidades e, quando a base abre, o mesmo relógio, contador de
sujeira, saciedade e tempo até a próxima queda; e, em casa, as mesmas batalhas, vitórias, fama, estresse, HP, TP,
dinheiro, título e minutos (`remake_battle_rewards`). Ele guarda da fome só a próxima queda: um `+0x178` negativo vira
o mesmo tempo até ela. Não guarda a comida do chão comida na volta, o `+0x1C`, o contágio, os companheiros de
cercado nem a regra do `+0x194` em 0 (também na noite).

### Golpes (`ov019`)

Lidos em `ov019:0x0211B848` [A] (monta os golpes do lutador), `0x0211D494` (escolhe a ação), `0x0211C080`
(estados), `0x0211C2A8` (reforços), `0x02114DC4` (relógio por quadro) e `0x0211B60C` (reviver), e conferidos com a luta
da rota: `python3 -I remake/tools/battle_probe.py moves --out build/battle/hits_route.jsonl` dá os 12 golpes usados
na tabela, iguais aos bytes da ROM (menos a palavra `+0x1C`, que o jogo preenche).

**Tabela de golpes** em `arm9:0x020D13C4`, 596 registros de `0x68` bytes (ROM `0x00D53C4`):
- registro 0: vazio; registros 1 a 30: os SP (o SP n é o registro n e o texto 1276 + n; 0 é "nenhum");
- os demais: os golpes das espécies, de 1 a 4 por espécie, com a espécie em `+0x00`. As espécies 2 a 19 (ovos e
  bebês) não têm golpes; o WarGreymon da rota (espécie 189) tem três: um normal e dois especiais.

| Deslocamento | Conteúdo |
|---|---|
| `+0x00` | espécie (1 nos SP) |
| `+0x04` | ponteiro para o nome japonês (UTF-16); o nome em inglês vem do texto |
| `+0x0C` | vaga do especial: 1 ou 2 |
| `+0x14` | tipo (5: põe o alvo no estado 0x17 sem dano; ver "Luta") |
| `+0x1C` | ponteiro preenchido em tempo de execução |
| u16 `+0x44` | animação do golpe |
| u16 `+0x48` | custo de TP; o golpe só sai com custo **menor** que o TP disponível (abaixo) |
| u16 `+0x4A` | poder |
| `+0x50` | classe: 0 normal, 1 especial, 2 suporte, 3 nada |
| `+0x54` | alvo do SP: 0 o próprio, 1 um aliado, 2 todos os aliados; 1 nos golpes |
| `+0x58` | elemento: 0 nenhum, 1 fogo, 2 água, 3 luz, 4 trevas, 5 trovão (conferido nos golpes, abaixo) |
| `+0x5C` | o estado que o golpe tenta pôr; nos SP, o efeito (ver "Luta") |

Não identificados: `+0x08` (100, 250 ou 900), `+0x0A`, `+0x0B` (15 ou 30), `+0x10`, `+0x2C`–`+0x38`, `+0x4C` (120 ou
160), `+0x4E` (30), `+0x60` e `+0x64`. Alcance e área devem estar entre eles.

**Nomes e elementos** (`remake/rom/tests/test_battle_layer.cpp`, teste `remake_battle_layer`):
- O nome em inglês é o texto 432 + n de `ui/txt/db_txt_list_txt.dat`. A enciclopédia (`ov016:0x02116AF0`) conta n
  pelos registros de espécie acima de 7, menos o primeiro de cada espécie: o primeiro (o golpe normal) não tem nome.
  São 361 nomes (textos 432 a 792), e dois deles são de golpes da classe 0.
- O elemento segue os nomes: 1 nos golpes de fogo do Agumon, 2 no do Seadramon, 3 nos de luz do Angemon e da
  Angewomon, 4 nos de trevas da LadyDevimon, 5 nos de trovão do Elecmon, do Tentomon e do Kabuterimon.
- O dano lê o AP do elemento `e` em `+0x78 + 4·(e − 1)` da ficha, na ordem dela: fogo, água, trevas, luz, trovão
  ("Treino"). Um golpe de luz é medido contra o AP de trevas do alvo, e um de trevas contra o de luz. Isso é a leitura
  do código; a conferência golpe a golpe com elemento fica para o núcleo.

**Golpes do lutador** (`0x0211B848`): até 8 registros com a espécie da ficha, mais os dois SP da ficha (`+0x134` e
`+0x138`, índices na tabela). Classe 0 vai para os normais (até 3), classe 1 para o especial da vaga `+0x0C` (até 3
cada). Os SP vão para categorias: 1 cura (SP 2–4), 2 cura em todos (5–7), 3 refresh (8), 4 refresh em todos (9),
5 reforço num aliado (SP pares de 10 a 26), 6 reforço em todos e provocar (ímpares de 11 a 27, e o 1), 7 reviver (28,
29), 8 o SP 30. Cada categoria guarda até dois SP.

**SP** (texto 1276 + n): 1 provocar; 2–4 cura α, β, γ (+300, +900 e +2 100 de HP no alvo); 5–7 cura em todos α, β, γ
(+200, +600 e +1 400); 8 refresh e 9 refresh em todos (tiram o estado); 10–27 reforços, um aliado no par e todos no
ímpar seguinte: 10 força (reforço 1), 12 proteção (2), 14 velocidade (3), 16 "sense" (4), 18 resistência a fogo (5), 20
água (6), 22 trovão (7), 24 luz (8), 26 trevas (9); 28 e 29 reviver α e β; 30 vazio (classe 3). O custo de TP vem do
registro (por exemplo 10 para um aliado e 30 para todos, nos reforços).
- **Reforço** (`0x0211C2A8`): `+0x160` do lutador recebe o número e `+0x164` 900 quadros, um de cada vez. Efeitos: 1 e 2
  somam 1 ao nível de ataque e de defesa; 3 multiplica a velocidade de andar por 1,25 e a espera por 0,8; 4 soma 1 ao
  nível de crítico **de quem apanha** (como lido no dano); 5–9 somam 1 ao nível de AP do elemento.
- **Reviver** (`0x0211B60C`): com um SP da categoria 7 de custo menor que o TP, desconta o TP e o HP volta a 30 % do
  máximo com o SP 29, 5 % com os outros.

**Estados** (`0x0211C080`): `+0x158` recebe o estado e `+0x15C` a duração, da tabela u16 em `ov019:0x02137A0C`: 600
quadros nos estados 1 a 11 e 900 de 12 a 14. Um estado novo soma 10 ao contador `+0x22`. Efeitos lidos:
- 1: +1 no nível de ataque (no dano). Também entra sozinho quando `+0x22` passa do limiar da natureza (abaixo);
- 2: o atacante o recebe quando o golpe não fez dano e `D ≥ A + 3`; troca a linha da escolha (abaixo) pela do medo;
- 6 e 13: a velocidade de andar cai pela metade;
- 7 e 13: −3 % do HP máximo a cada 180 quadros; 14: −5 % a cada 10 quadros. Quem chega a 0 cai;
- 8, 9, 10 e 12 terminam quando o lutador escolhe a próxima ação; 3 e 4 trocam a próxima ação por uma animação
  (ações 9 e 12); 1 e 5 fazem o lutador andar enquanto `+0x24` não zera;
- refresh (`0x0211BFEC`) zera `+0x158` e `+0x15C`. Um estado nunca entra em quem está com HP 0.

**Natureza**: `+0x18` da ficha, de 0 a 7, texto 452 + n (dócil, egoísta, apressado, preguiçoso, zeloso, frio, ousado,
covarde). Inferido, não visto na tela: os limiares do estado 1 por natureza (`ov019:0x021379B4`, 8 u16, 9999 = nunca:
quatro naturezas nunca entram nele sozinhas, as outras passam de 50 ou de 100; o covarde nunca) combinam com os nomes.
A tabela vai para a camada `base` (`nature_rage`). A natureza também escolhe o critério de alvo
(`ov019:0x02137A2C`). O Botamon da fatia tem natureza 3 e nenhum SP; os bebês não têm pares de SP.

De onde vem a natureza (lido no código, não visto na tela):
- `arm9:0x020618E8` monta a ficha de uma espécie (o argumento 3 é a espécie, o 4 a natureza). Com −1, ele sorteia
  `r` no canal 0xB5 (de 0 a 102) e põe `r mod 8`. A palavra `+0x10` da espécie puxa para três naturezas: com 1, `r` 0
  dá 6, `r` de 1 a 4 dá 5, e 5 ou 6 viram 0; com 2, dá 4, 6, e 4 ou 6 viram 0; com 3, dá 5, 4, e 4 ou 5 viram 0. Os ovos
  têm 0 em `+0x10`: a natureza do ovo é só `r mod 8`. `arm9:0x020620E8` (modelo para ficha) repete a regra.
- Os quatro chamadores do `ov018` (a fazenda) passam o `+0x18` da ficha antiga: a natureza fica na evolução e na volta a
  ovo. `arm9:0x02060F68` monta um ovo (espécie 0) com a natureza sorteada; `arm9:0x0205F3F0`, um YukimiBotamon
  (espécie 17), também sorteada; `arm9:0x0208BCCC` e `arm9:0x02092138` passam 0.

**SP de quem evolui**: a espécie tem três pares de SP em `+0x50`–`+0x64`; o time emprestado da rota tem os SP iguais
a um dos pares da espécie e os adversários da rota não têm SP. A origem não foi achada: a evolução de Koromon para
Rookie (com três sementes) deixa `+0x134` e `+0x138` em 0.

**Escolha da ação** (`0x0211D494`), quando a espera `+0x28` do lutador zera (golpe e SP só com a recarga `+0x24`
zerada; "Ritmo da luta", abaixo):
- TP disponível = `min(TP, TP máximo × pct[estratégia][fase] / 100)`, com 8 fases (`*(estado + 0x5ECC)`, uma a cada
  900 quadros de luta; "Luta", Tempo) e a tabela em `ov019:0x02137B34`;
- um sorteio do canal 216 contra a linha da estratégia (`+0x18` do lutador, de 0 a 2; tabela `ov019:0x02137AC8`, 6 u16
  em 103): abaixo de `[2]` é golpe (especial da vaga 1 abaixo de `[0]`, da vaga 2 abaixo de `[1]`, normal no resto; o
  especial sorteado só sai se o custo couber, senão tenta o próximo); abaixo de `[4]` é SP, nesta ordem: cura em todos
  (se alguém está ferido), cura no aliado mais ferido, refresh em todos, refresh no aliado com o pior estado, reforço
  próprio (se ainda não o tem) e reforço num aliado sem reforço; senão, andar até uma das três distâncias da
  linha em `ov019:0x021379C4` (a menor é 50);
- as linhas, na camada `base` (`strategies`): a estratégia 0 favorece os especiais (o primeiro limiar é 32), a 1 os
  normais e a 2 os SP. No medo (estado 2) há uma linha própria, que a camada não leva;
- a espera depois da ação: `+0x28 = 90 − 2 × nível` (o nível de índice 2, `+0x94` da ficha: o da sabedoria, pela regra
  dos níveis), × 0,8 com o reforço 3;
- a estratégia 3 é "pela natureza": `ov019:0x0211BED4` troca o 3 por `T[natureza]` (a natureza é o `+0x18` da ficha;
  `T` em `ov019:0x02137A4C`, uma palavra por natureza, de 0 a 2) e marca o bit 0 de `+0x9A` como 0; outra estratégia
  fica, com o bit 0 em 1. Os adversários da luta livre vêm com 3 ou com a do time; o Digimon do jogador, com a do time
  (`+0x2C + 4·vaga` do time, 1 na fatia).

**Ritmo da luta** (medido no port, em despejos do lutador quadro a quadro em lutas de 1 contra 1 e de 1 contra 3, com
os valores escritos pelo `remake/tools/battle_stats.py`; tarefa 15 do `docs/plano-remake-batalha.md`):
- duas contagens por lutador descem a cada quadro, em qualquer estado (laço do `ov019` perto do deslocamento 0x25E4):
  `+0x28`, a espera da decisão (acima), e `+0x24`, a recarga do golpe. A recarga é posta no início do golpe:
  `150 − 5/4 × nível da velocidade` (135 no nível 12, 125 no 20, 145 no 4), mais 40 num especial (175 no nível 12).
  Com `+0x24 ≥ 1`, a escolha só anda;
- o normal acerta 16 quadros depois do início, numa animação de 53. O especial acerta no primeiro quadro, numa
  animação de 11 a 17;
- quem leva o golpe fica no estado 23 (0x17) por 29 quadros depois de um normal, recuando uns 54 px, e por 13
  quadros depois de um especial, uns 20 px. O golpe que ele dava acaba, e ele decide logo que o estado termina;
- andar: a ficha da espécie tem em `+0x2C` um float, a escala do modelo. A maioria das espécies tem 0,8, 0,9, 1,0 ou
  1,1; o ToyAgumon tem 0,9 e os Baby II Tunomon, Mochimon e Pagumon têm 0,8. O lutador guarda o dobro em `+0x40`
  (0x1CCD e 0x199A) e se aproxima a `+0x40 × 15/16` px por quadro. Com a escala do ToyAgumon trocada na RAM para 0,8,
  0,9 e 1,0, ele andou 1,50, 1,70 e 1,875. O nível de velocidade não muda o passo (o mesmo em 4, 12 e 20). Os três
  Baby II adversários, de escala 0,8, andaram 1,55;
- a aproximação (estado 4, perto do deslocamento 0xAFC0) anda enquanto a distância é ≥ 0x30000 e golpeia abaixo de
  0x20000 com o alvo à frente. Um normal começou a 21 px do alvo, um especial a 59 px;
- os lados começam a 192 px um do outro (x 112 e 304). No 1 contra 3, a vaga 0 fica no meio e as vagas 1 e 2 ficam
  16 px à frente e 40 px para cada lado; quem luta sozinho fica na vaga 1, no meio;
- os dois lados golpeiam no mesmo quadro e o lado 0 é processado antes: o golpe do jogador acerta primeiro e corta o
  outro. O primeiro golpe veio aos 70 quadros, do jogador, em 17 de 20 lutas;
- uma caminhada dura passos inteiros de `+0x170` quadros (vistos 20, 27 e 28): durante a recarga, as escolhas vêm a
  cada 80 quadros ou mais (uma de 81 = 4 × 20 + 1);
- no 1 contra 3, 33 dos 140 golpes do jogador que acertaram pegaram 2 ou 3 adversários no mesmo quadro.

## Som

Arquivo `sound_data.sdat`, com nomes: 28 sequências, 10 arquivos de efeitos, 38 bancos, 38 arquivos de ondas e 37 *streams*.
O motor é o NNS_Snd; o ARM7 toca as sequências. Lido com scripts sobre o SDAT e decompilando quem chama.

**Funções (ARM9) [A].** `0x0203E038(música, volume)` toca uma música; a atual fica em `0x021083B4` (`0xFF`: nenhuma);
`0x0203E0D8(quadros)` a para. `0x0203DEB8(efeito, volume, pan)` toca um efeito: `arquivo << 8 | número`, e `0xFFnn` é o
*stream* nn (`0x0203E12C`). `0x0203DFA0(quadros)` para o efeito contínuo.

**Música por cena** (`arm9:0x020BE7F4`, 4 bytes por cena: música e *stream*, no byte baixo de cada; `0xFF`, nenhum), tocada por
`arm9:0x0207A5E0`. Números do SDAT:

| Cena | Música | Cena | Música |
|---|---|---|---|
| fazenda, Cage Edit, lista, Help, Schedule, Tamer Info | 19 (`U_06`) | título | 2 (`N_01`) |
| loja | 27 (`U_21`) | globo da caça | 3 (`N_03`); 5 (`N_05`) numa parte (`ov012:0x02116574`) |
| Database | 18 (`U_02`) | créditos | 13 (`N_13`) |
| menu de lutas, rede, Digimon depois da caça | 5 (`N_05`) | vencedor do campeonato | 16 (`N_16`) |

- **Caça:** pelo mapa, `arm9:0x020CB0F4 + 0x58·mapa` (lido por `ov000:0x0211E394`): mapa = 2·portão + noite, e 32 é o tutorial;
  o dia e a noite de um portão têm a mesma música.
- **Batalha:** pela arena, `ov019:0x02117728`: arenas 0 a 10 = 9, 25, 11, 25, 26, 11, 4, 26, 10, 10, 12. A arena fica em
  `+0xCE4` do estado global e vem do campo `+0x1C` do título (confere a suposição da tabela de títulos); as
  eliminatórias e o campeonato usam a 10.
- **Resultado:** 15 se todas as rodadas foram vencidas, 14 se não (`ov008:0x02114B48`).
- **Golpes:** o registro do golpe tem `+0x60`, o som de quem ataca (tabela de efeitos `ov019:0x02137AF8`), e `+0x64`, o do
  acerto (`ov019:0x02137A6C`); 0 é nenhum. Sem efeito toca `BATTLE_067_2`; quem cai toca o efeito `0x210`.

**Formatos.** As sequências só usam os comandos `80 81 93 94 95 C0 C1 C4 C5 C7 CA CB D5 E1 FC-FF` (nem sorteio nem
variáveis); os instrumentos são PCM, bateria e divisão por tecla (nem PSG nem ruído); as ondas, ADPCM, com cinco em PCM16. Cada
efeito é uma onda só, na nota da raiz e no volume máximo. Os *streams* são ADPCM sem laço.

**Tocador do ARM7** (tabelas em `arm7:0x023902AC`, decibéis; `0x02390288`, seno; `0x023904C0`, ataque): passo de
64·2728 ciclos (~192 Hz); o contador soma o tempo e anda um tique a cada 240. Decibéis em décimos: `400·log10(v/127)`, com
−32768 em 0 e −722 em 1.
