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

- `ov010:0x02119950` decide quem entra no campeonato: **outono, dia 5, das 7:00 às 15:10**, com pelo menos um Digimon
  de estágio 2 ou mais que não esteja ferido, doente nem à beira da morte. Nos três primeiros anos são as eliminatórias (3 lutas de 3 contra 3,
  50 000 bits); no quarto, o campeonato (5 lutas, 300 000 bits).
- A classificação fica em `*(estado + 4) + 0x4D8`: 0 no começo; 1 com quatro títulos de um mesmo conjunto (libera as
  eliminatórias); 2 ao vencê-las (libera o campeonato); 3 ao ser campeão. Quem escreve é `ov008:0x02114B48`.
- Vencer o campeonato leva ao `ov002` ("Congratulations!"), ao `ov011` (créditos) e ao resultado, com o rank ChampTamer:
  200 G, todas as lojas e todos os portões de caça. Na base, chega um desafio do "President".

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
| `+0x1B4` | contagem até adoecer; escrever 0 faz adoecer |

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
| byte `+0x1C` | 6 / 8 / 10 | **saciedade máxima**: o Digimon come até ela. O jogo lê o registro na hora (com 4 escrito, uma porção a partir de 2 para em 4) | `care_probe.py --check --only species_max_satiety` |
| byte `+0x1E` | 12 / 12 / 14 | copiado para a ficha `+0x10` ao nascer; uso não visto | `arm9:0x020618E8` |
| u16 `+0x20`, `+0x22` | 360–420 / 600–660 / 960–1020 | **faixa da vida**: ao nascer, a ficha `+0x180` recebe `+0x20` mais um sorteio abaixo de `+0x22 − +0x20` (374 no Botamon da fatia). **Não é a fome**: com `+0x20` em 200, a primeira queda depois de uma refeição continua 720 minutos depois | `--only species_life` |
| u16 `+0x24`, `+0x26` | 30, 60 / 30, 60 / 60, 120 | sem efeito observado num dia jogado e na noite, com 2 escrito em cada | `care_probe.py --explore species_x24` (e `species_x26`) |
| u32 `+0x28` | 1440 / 5760 / 11520 | **prazo da evolução**: com 30 escrito, o Botamon da fatia vira Koromon (21, estágio 2) na noite. Com qual contador da ficha ele se compara não foi visto | `--only species_evolve` |
| `+0x30` em diante | — | índices das tabelas de atributos usadas ao nascer (HP, TP, ataque…: `arm9:0x020618E8`) | — |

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
| `+0x194` | relógio da fome: nunca volta a 0 com o dia nem com a refeição; a noite soma 540 de uma vez (`day`) |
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
- Não visto: o que acontece em saciedade 0 (um dia inteiro em 0 não mudou nada visível).

Alimentar (`feed`, `leftover`):

- O gesto é tocar na comida da barra (65, 183), esperar e tocar num ponto vazio do chão (108, 108 no começo da
  fatia). Tocar no Digimon só o seleciona (`+0x1C` = 1).
- O estoque (`estado + 0x10CC`, comida, proteína, curativo e remédio em 16 bits) perde 1 na hora.
- O Digimon anda até a comida (no teste, 10 minutos) e come uma mordida a cada 4 minutos. A cada 4 mordidas (a
  quarta leva 6 minutos), a saciedade sobe 1: 18 minutos por ponto.
- Uma porção vale 4 pontos, e a saciedade para em 6. O que sobra fica no chão, e o Digimon come o resto quando a
  saciedade estiver abaixo de 6 (com 5, foi comer depois de 12 minutos).
- Não achado: quando a sobra estraga.

Sujeira (`day`, `clean`):

- Tabela em `*(estado + 0x9C)`: 41 entradas de 24 bytes, cada uma com tipo (`0x23` para a sujeira; vazia `0x3F` ou
  `0xFFFFFFFF`), x e y em `fx32`, uma palavra, a marca de ativa e a espécie de quem fez.
- Uma sujeira sai quando `+0x198` passa de 180, alguns minutos depois, quando o Digimon decide (visto com `+0x198`
  entre 184 e 197). Com a noite somando 540, sempre sai uma no começo do dia.
- Limpar: a ferramenta de limpeza (118, 183), depois um toque na sujeira, nas coordenadas da tabela. A entrada deixa
  de estar ativa.
- Não achado: o que a sujeira faz com a doença (`+0x1B4` não mudou em 3 dias com até 8 sujeiras).

Idade e vida:

- Nenhum campo da ficha sobe 1 na virada do dia: o jogo não guarda a idade ali.
- `+0x180` não é a vida: vale 374 no save, 37 por volta das 20:46, 370 às 22:00 e 397 no dia seguinte.
- No começo do terceiro dia, o Botamon vira Koromon (espécie 21, estágio 2), com ou sem refeição. A digivolução zera
  os contadores e muda `+0x180`.
- Não achados: a idade, o tempo de vida e o significado de `+0x184`, `+0x18C` (sobe enquanto falta comida), `+0x1A4`
  e `+0x1A8`.

Também não é sujeira: `estado + 0x1B96` (16 bits) conta minutos reais de jogo, +1 a cada 3 600 quadros
(`arm9:0x0207A71C`), até 59 999.
