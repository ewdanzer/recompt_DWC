# Plano: a luta e os títulos no remake (frente b1)

> **Para quem executa:** use superpowers:executing-plans (ou superpowers:subagent-driven-development), tarefa a
> tarefa. Os passos usam caixas (`- [ ]`).

**Meta:** o remake ganha a luta automática com os números do original, a cena HD-2D com 1×, 2×, 4× e Pular, as
recompensas na ficha, os títulos do calendário, a luta livre, o rank, a volta do HP e do TP com a enfermaria e o save
v3, tudo conferido contra o original.

**Arquitetura:**
- **Pesquisa primeiro (M0).** Sondas no original acham o que o desenho marca "a descobrir":
  - o oráculo de golpes no melonDS de referência (`ydie-capture` com o stub GDB);
  - o resto com o `tools/player.py` no port.
  Os fatos vão para `docs/rom-facts.md`. As tabelas de golpes e de títulos são um portão: sem elas, a execução para.
- **`remake-extract` (formato 4)** escreve na camada `base`:
  - `battle.json`: níveis, crítico, campos, estados, golpes e SP;
  - `titles.json`: títulos, luta livre e rank;
  - o campo `battle` das espécies e as animações de luta.
- **O núcleo** ganha:
  - `damage()` puro;
  - a `Battle` em ticks de 1/60 s, com o movimento e o alvo do remake, calibrados;
  - os títulos e as recompensas;
  - a enfermaria;
  - o save v3.
- **A extensão** ganha a classe `BattleCore`. A Godot ganha o menu de lutas, a cena, o resultado e Descansar.

**Tecnologia:** C++20, CMake, godot-cpp 10.0.1, Godot 4.8. Nas sondas, Python 3 (só biblioteca padrão), o
`gdb-multiarch` (com o Python embutido dele) e o `ydie-capture`.

**Desenho:** [docs/desenho-remake-batalha.md](desenho-remake-batalha.md), aprovado em 2026-12-23. Ele é a
autoridade: em conflito, vale o desenho, salvo as decisões listadas abaixo, que o refinam.

## Restrições globais

- Valem as dos planos anteriores do remake:
  - os testes C++ são executáveis com `CHECK`, registrados como `remake_*`;
  - sem a ROM, o `dwc-native`, o `ydie-capture`, o `gdb-multiarch` ou o save da fatia, os testes saem com 77;
  - os que precisam de tela têm o rótulo `display`; os que levam minutos, `long`.
- **Determinismo:** em `remake/core/` não pode haver `time(`, `clock(`, `std::chrono::system_clock`,
  `std::random_device`, `rand(` nem `srand(` (`remake_core_determinism`). A luta sorteia só com o próprio gerador,
  semeado pelo da fazenda.
- `remake/core/` não inclui Godot nem `remake/oracle/` e não lê arquivos: recebe texto.
- **Nenhuma tabela da ROM no repositório.** Golpes, títulos, times, níveis, campos e chances só existem na camada
  `base`, no cache. Nos testes do repositório entram só os exemplos que o desenho e `rom-facts.md` citam:
  - "Ace of Spring": primavera, dia 3, inscrição 100 e prêmio 5 300;
  - os SP 11 e 19 do WarGreymon;
  - 62 títulos, 29 SP e 27 linhas de níveis;
  - as curas de 300 a 2 100 lidas no código.

  Fora disso, os fixtures usam números inventados. Antes de cada commit: `python3 -I tools/check_no_game_data.py
  --staged`.
- **Nada muda o resultado do cuidado e da evolução.** Ao fim de cada tarefa que toca `care.cpp`, `farm.cpp`,
  `training.cpp`, `evolution.cpp`, `save.cpp` ou o `new_game.json`, passam:
  - `remake_core_oracle`, `remake_care_day`, `remake_care_facts`;
  - `remake_growth_oracle` e `remake_growth_facts` (longos);
  - `remake_care_acceptance` e `remake_growth_acceptance`.

  A exceção é a mudança que a tarefa 5 medir no original; ela vem com um `Ruling:` e os testes ajustados ao medido.
- **Cada regra no código cita a origem**, numa linha de comentário: o endereço lido, o experimento que a verifica ou
  "invented: docs/desenho-remake-batalha.md".
- **Portão da pesquisa:** se a tarefa 2 não achar a tabela de golpes ou a tarefa 3 não achar a de títulos com os
  times, a execução para e volta ao usuário com o que achou ("A pesquisa vem antes do código", no desenho). Um fato
  "a descobrir" que não saia usa a reserva do desenho, com `Ruling:` e a nota em `rom-facts.md`.
- **Sondas:** `python3 -I`, saídas em `build/battle/`, nunca rodadas de dentro de `extract/`. Os testes Godot nunca
  usam o `user://save` nem o `user://packs` de quem joga.
- No máximo três processos de jogo (`dwc-native` ou `ydie-capture`) ao mesmo tempo.
- Commits: um por marco, só quando o usuário pedir; mensagem em inglês com a linha `Co-Authored-By`.

## Decisões do plano (refinam o desenho)

1. **O oráculo golpe a golpe roda no melonDS de referência, não no port.** O `ydie-capture` ganha o stub GDB, e o
   `gdb-multiarch` para na função do dano. O port não tem ponto de parada, e um gancho `before` quebraria o build web
   (`emit_wasm.cpp` só aceita `replace`). O `tools/player.py` no port continua para as recompensas e a estatística.
2. **Os efeitos de estado dos golpes entram no b1.** A função do dano sorteia um estado (`+0x5C` do golpe, num
   terceiro sorteio) depois de um golpe que acerta; sem isso, a sequência de sorteios não fecha. Se um estado não
   for entendido, ele fica sem efeito e o registro da luta diz o nome.
3. **O "sem dano" segue o código lido:** o HP perde `x` mesmo quando `x ≤ 0`; com `x` negativo, o golpe cura `|x|`,
   até o máximo. O oráculo confirma ou derruba isso na tarefa 1.
4. **O crítico lê o byte `+0x3B` da espécie do alvo**, que é o que o código lê; o desenho não dizia de quem. A
   animação de defesa compara os valores da tabela de níveis (defesa ≥ ataque + 3), não os níveis.
5. **A migração v2 → v3 dá a todos os SP e a natureza do Digimon do jogo novo.** As migrações só veem o JSON, sem a
   tabela de espécies. Um Digimon que já mudou de espécie recebe os da espécie na próxima evolução. O desenho pedia
   a regra de evolução já na migração; o custo é um Koromon migrado lutar com os SP do Botamon até evoluir.
6. **Natureza:** o byte e a regra de nascimento saem da tarefa 2. Se não saírem, ela é guardada desde o jogo novo e
   o ovo que nasce sorteia uma das quatro (do remake). Só o b2 a usa.
7. **As medalhas não têm lista própria:** são os títulos vencidos, sem repetição.
8. **A luta é uma classe da extensão (`BattleCore`)**, criada pela `FarmCore`; a fazenda fica parada durante a luta.
9. **`stress` também na camada:** o efeito `fatigue` das instalações e a chave `fatigue` dos modificadores viram
   `stress`. A camada já muda de formato no b1.
10. **A semente da luta é espiada do gerador da fazenda ao montar a luta e só consumida no fim.** Fechar o jogo no
    meio da luta e voltar dá a mesma luta.
11. **Regra que é código fica no núcleo, com a origem:** o tempo esgotado, os minutos da fazenda e os pesos das
    estratégias. Só as tabelas vão para a camada.

## Fatos usados

Estão em `docs/rom-facts.md` ("Sorteio", "Títulos e campeonato", "Ficha do Digimon", "Evolução", "Treino") ou foram
lidos para o desenho (`build/battle/decomp2.txt` e `decomp3.txt`, saídas do `tools/ghidra/decomp.sh`). A tarefa 1
leva os da luta para uma seção nova, "Luta (`ov019`)".

- **Sorteio:** `arm9:0x0204265C(canal)` devolve 0..102. A luta usa o canal 216 (`0xD8`). A semente vem do relógio
  (hora + minuto + segundo); `--rtc` a escolhe.
- **Lutador** (struct do `ov019`):
  - `+0x10`: a ficha; `+0x14`: o registro da espécie;
  - `+0x158` e `+0x160`: estados de reforço;
  - `+0x168`: estado (0x17: só apanha em certas reações);
  - `+0x84`: reação; `+0x22`: contador (+1 por golpe físico, +10 por especial);
  - `+0x150`: um sinal do atacante.
- **Golpe** (`acao + 0x20`): `+0x14` tipo de animação (5 é um caso especial), `+0x18`, `+0x46`, `+0x4A` poder (u16),
  `+0x50` classe (0 físico, 1 especial, 2 suporte, 3 nada), `+0x58` elemento (0 nenhum, 1..5), `+0x5C` estado ou
  efeito de suporte, `+0x64` som.
- **Estado da luta** (`*literal ov019:0x0211D140`): `+0xCE0` tipo de luta, `+0xCE8` rodada, `+0x1F14C` campo,
  `+0x4846C` ajuste geral (%), `+0xD4`.
- **Dano** (`ov019:0x0211C468` [A]; r0 = lutador alvo, r1 = ação com o golpe em `+0x20` e o atacante em `+0xE4`).
  Inteiros com sinal, divisões truncando para zero:
  1. HP do alvo (ficha `+0x58`) abaixo de 1: nada. Classe 3: nada.
  2. Alvo no estado 0x17 com reação fora de {0, 1, 2, 9, 10, 11, 12}: nada. Alvo com `+0x17C` − 0x12 < 4: nada.
  3. Linha `L` da tabela de níveis (ponteiro no literal `0x0211D134`; 16 bytes por linha; u16 em `+0`, `+4` e
     `+8`):
     - ataque `A = L[min(nível de ataque + r, 26)].+0`, com `r = 1` se o atacante tem `+0x160 == 1` ou
       `+0x158 == 1`;
     - elemento 0: `D = L[min(defesa + (alvo +0x160 == 2), 26)].+8`;
     - elemento `e` de 1 a 5: `D = L[min(AP + (alvo +0x160 == {5, 6, 8, 9, 7}[e−1]), 26)].+4`, com o nível de AP do
       alvo em `+0x9C + 4·(e−1)`.
  4. `x = ((A·5)/2 − D) · poder`; `x = x / 100`; `x = x · ajuste`; `x = x / 100`.
  5. Campo `f` e tabela `T` (ponteiro no literal `0x0211D148`):
     - se `T[f + 11·tipo do atacante] > 0`, `x = (x·120)/100`;
     - se `T[f + 11·tipo do alvo] < 0`, de novo.
  6. Se `x < 1`, não há dano nem sorteio. Há animação de defesa se `D ≥ A + 3` e o atacante tem `+0x150 == 0`.
  7. Senão:
     - crítico: `c = min(byte +0x3B da espécie do alvo + (alvo +0x160 == 4), 3)`; o sorteio 1 abaixo de
       `C[c]` (4 int32, ponteiro no literal `0x0211D14C`) dá `x = (x·15)/10`;
     - variação: com o sorteio 2, `x += x·(sorteio2 mod 100)/1000`.
  8. HP −= `x` (decisão 3). Abaixo de 1: HP 0, caiu.
  9. Depois, ainda no canal 216:
     - um sorteio de reação (`& 1`), se o alvo está de pé e o tipo `+0x14` é 0, 1, 5, 7, 8 ou 9;
     - o sorteio do estado, se o alvo está de pé, houve dano e `+0x5C ≠ 0`: a diferença de níveis, limitada a ±4,
       indexa uma de duas tabelas de 9 chances (literais `0x0211D174` para o estado 13 e `0x0211D178` para os outros;
       passo de 8 bytes).
  10. Suporte (classe 2), pelo `+0x5C`:
      - de 0xE a 0x13: o HP do alvo sobe 300, 900, 2 100, 200, 600 e 1 400;
      - 0x14: `ov019:func_0211bfec`;
      - de 0x15 a 0x1D: reforço 1..9 (`ov019:func_0211c2a8`).
  11. No fim, o HP fica limitado ao máximo (`+0x60`).
- **Recompensas** (`ov019:0x02115C90`): as do desenho, seção "Recompensas"; a fama vem da tabela de saltos
  `ov019:0x02116180` [A].
- **Ficha:**
  - `+0x20` fama; `+0x24` e `+0x28` batalhas e vitórias no estágio; `+0x48` estresse; `+0x4C` (byte) e `+0x4E`;
  - `+0x58`..`+0x74`: HP, TP, HP máx., TP máx., ataque, defesa, sabedoria, velocidade;
  - `+0x78`..`+0x88`: AP calor, frio, trevas, luz, trovão;
  - `+0x8C`..`+0xAC`: os 9 níveis de luta, recalculados ao entrar num título (vista: 999 → 24; AP 13 → 1, 11 → 0);
  - `+0x134` e `+0x138`: SP. O SP n é o texto 1276 + n.
- **Registro da espécie:** `+0x0C` estágio, `+0x10` atributo (0 livre, 1 vacina, 2 vírus, 3 dado), `+0x3B` nível de
  crítico, `+0x44` tipo, `+0x50`..`+0x64` três pares.
- **Texto** (`ui/txt/txt_list_txt.dat`): títulos 675..736, descrições a partir de 737, times da luta livre
  1248..1271, SP 1276..1305, naturezas a partir de 456.
- **Rank:** u16 em `*(*0x02103468 + 4) + 0xAF4`. O primeiro título não o muda (vista). Estágio máximo por rank: 3, 3,
  4, 4, 5, 5, 6, 6.
- **"Ace of Spring"** (`tests/check_title.py`):
  - primavera, dia 3; inscrição 100, cobrada ao entrar; prêmio 5 300, pago na volta à base;
  - fama +3, batalhas +1, vitórias +1;
  - a luta levou 49 minutos da fazenda, cerca de 1 600 quadros.
- **No projeto:**
  - `kSaveVersion = 2`; `kBaseLayerExtractor = 3` (`remake/rom/species_table.hpp`); `LAYER_FORMAT = 3`
    (`remake/game/scripts/rom_cache.gd`), que extrai de novo quando falta um dos `LAYER_FILES`;
  - a volta do HP é `care.cpp`: +1 a cada `kHpEvery` ticks e +`kNightHp` na noite; o TP não volta;
  - as sondas de cuidado e crescimento são `care_probe.py` (classe `Base`) e `growth_probe.py`;
  - os oráculos C++ seguem `remake/core/tests/care_day_oracle.cpp` (`OracleSession`);
  - o `ydie-capture` é compilado sem o stub GDB (`tools/capture/CMakeLists.txt`), por causa do layout das classes;
  - a rota até a primeira luta (WarGreymon contra Team Tutorials) é `boot_to_hub.txt`, `hub_to_hunt.txt` e
    `hunt_to_battle.txt`, 38 400 quadros.

## Onde pode falhar sem que as tarefas peçam (Review Focus)

1. **Um save v2 real abre como v3** e o cuidado segue igual, minuto a minuto. O save tem um Rookie perto do prazo,
   cansaço 37, comida no chão e Digimon em instalações. O `stress` tem o valor do `fatigue`, e o `farm.v2.json` fica
   guardado. Teste na tarefa 9.
2. **Lutas que não acabam por dano:**
   - os dois lados só com golpes sem dano e sem TP: a luta acaba aos 120 s, pela regra do tempo;
   - um lado inteiro com HP 1;
   - os últimos de cada lado caem no mesmo tick: perde o lado que ficou sem ninguém primeiro, na ordem dos eventos;
   - um lutador com TP máximo 0 nunca tenta o especial.

   Testes na tarefa 11.
3. **Times que não podem entrar:** vazio, índice repetido, ovo, na enfermaria, ferido, acima do formato, fora da
   condição de estágio, dinheiro abaixo da inscrição, título fora do dia ou do horário. Cada um volta com a sua
   recusa, e a fazenda não muda. Teste na tarefa 12.
4. **A luta atravessa a hora:**
   - um título vencido às 21:40 roda a noite dentro do `finish`, com os eventos em ordem;
   - o prazo do Digimon cai durante a luta: evolui ou volta a ovo depois do resultado;
   - fechar a janela no meio da luta deixa o `farm.json` como estava.

   Testes nas tarefas 12 e 16.
5. **Os tetos:**
   - rank 7 com mais títulos continua 7;
   - fama 99 + 3 vai a 100; estresse 95 + 10 vai a 100;
   - um Digimon caído volta com HP 1, nunca 0;
   - descansar com o HP e o TP cheios é recusado, e acordar quem não está na enfermaria também.

   Testes nas tarefas 12 e 13.

---

### Marco M0 — Pesquisa (o portão)

#### Task 1: O oráculo de golpes no original

**Arquivos:**
- mudar:
  - `tools/capture/CMakeLists.txt`: `ENABLE_GDBSTUB ON` e `target_compile_definitions(ydie-capture PRIVATE
    GDBSTUB_ENABLED)`, para o layout das classes ser o mesmo do núcleo do melonDS;
  - `tools/capture/capture.cpp`: a opção `--gdb-port N` (ARM9 em N, ARM7 em N+1; o ARM9 espera o `gdb` na partida);
- criar:
  - `remake/tools/battle_gdb.py`: roda dentro do `gdb-multiarch` e escreve um JSON por linha;
  - `remake/tools/battle_probe.py`, com o modo `hits`. Opções: `--capture`, `--rom`, `--input` (repetível),
    `--save`, `--writes FILE.json` (escritas na memória no início da luta), `--rtc`, `--out`. Sai com 77 sem as
    ferramentas;
- mudar `docs/rom-facts.md`: a seção "Luta (`ov019`)".

**Produz:** `build/battle/hits*.jsonl`. Uma linha por chamada do dano que passa do passo 1:
```json
{"attacker": {"levels": [9], "buff": 0, "buff2": 0, "type": 0, "species": 0},
 "target": {"levels": [9], "buff": 0, "type": 0, "crit_level": 0, "hp_before": 0, "max_hp": 0, "species": 0},
 "move": {"bytes": "<hex do struct>", "kind": 0, "class": 0, "element": 0, "power": 0, "status": 0},
 "field": 0, "adjust": 100, "draws": [0, 0], "hp_after": 0, "returned": 0}
```

- [ ] Compilar o `ydie-capture` com o stub. Rodar `build/capture/ydie-capture --rom rom/YDIE.nds --frames 120
  --gdb-port 3333` e, ao lado, `gdb-multiarch -batch -x tools/gdb/dump_slot.gdb`. Esperado: o despejo aparece em
  `build/gdb/` e o `ydie-capture` termina os 120 quadros.
- [ ] No disassembly do `ov019`, achar os pontos abaixo. Ele sai do `dsd dis` ou do `llvm-objdump-18
  --triple=armv5te` sobre a imagem do overlay em `extract/`; o endereço é o deslocamento + 0x02112D80, e a saída fica
  em `build/battle/`:
  - a entrada da função do dano e as suas saídas;
  - os endereços de retorno das chamadas a `arm9:0x0204265C` com 216 dentro dela.

  O `battle_gdb.py` põe pontos de parada nesses lugares, cada um condicionado à palavra de sonda do `ov019` no
  slot. O valor esperado da palavra é lido em tempo de execução do `extract/` local, nunca escrito no repositório.
  Na entrada, a sonda lê os lutadores e o golpe; nos retornos, `r0`; na saída, o HP do alvo.
- [ ] O `battle_probe.py hits` confere cada linha com a leitura dos "Fatos usados", reimplementada em Python dentro
  da sonda (é a conferência da leitura, não um segundo núcleo).
  - Rodar com a rota (`--input` dos três roteiros) e `--rtc 2000-01-01T00:00:00`.
  - Esperado: pelo menos 20 golpes e nenhuma diferença, com especial, crítico e golpe sem dano se algum vier.
  - Uma diferença corrige a leitura: em `rom-facts.md` e nos "Fatos usados" deste plano, com `Ruling:`. Nunca
    corrige a sonda para bater.
- [ ] Escrever a seção "Luta (`ov019`)" em `rom-facts.md`: a função do dano (agora verificada), o struct do
  lutador, os campos do estado e a ordem dos sorteios (crítico, variação, reação e estado).

#### Task 2: Golpes, suporte, estados e natureza (pesquisa; portão)

**Arquivos:** mudar `docs/rom-facts.md` (seção "Golpes (`ov019`)") e `remake/tools/battle_probe.py` (o modo
`moves`: despeja os structs de golpe que a luta usou e onde os bytes estão na ROM).

**Produz** (para as tarefas 6, 7 e 10), em `rom-facts.md`:
- a tabela de golpes: endereço, tamanho do registro e campos (poder, classe, elemento, custo de TP, alcance e área,
  estado);
- de onde vêm o golpe normal e o especial de cada espécie;
- os 29 SP: qual struct é cada um, o efeito, o custo de TP e a duração do reforço;
- os estados de 1 a 14 (`ov019:func_0211c080`): o que fazem e por quanto tempo;
- a ordem dos elementos 1..5, conferida com os nomes no texto;
- os SP e a natureza do Botamon da fatia; o byte da natureza na ficha;
- de onde vêm os SP de quem nasce ou evolui.

- [ ] **Golpes:** seguir o ponteiro `acao + 0x20` para trás (quem o escreve: `tools/ghidra/decomp.sh` nos chamadores
  do dano) até a tabela. Procurar os bytes despejados pelo `moves` nas imagens do ARM9 e dos overlays e na NitroFS.
  Esperado: a tabela com o especial do WarGreymon da rota.
- [ ] **SP e reforços:** ler o ramo de suporte do dano, `ov019:func_0211c2a8` (reforços 1..9) e
  `ov019:func_0211bfec` (0x14). Achar a duração e o que "provocar" e "refresh" mudam no lutador.
- [ ] **Estados:** ler `ov019:func_0211c080` e quem consome o estado a cada quadro.
- [ ] **Natureza e SP de quem nasce:**
  - comparar fichas: o texto 456 + n aparece na ficha do jogo;
  - vigiar `+0x134` (`--watch-write`) num nascimento e numa evolução, com a `Base` do `growth_probe.py`.
- [ ] **Portão:** sem a tabela de golpes, parar e voltar ao usuário. Cada outro item que não sair recebe a reserva
  do desenho (SP sem efeito; SP da ficha até a evolução, que sorteia um dos pares; decisão 6) e uma linha `Ruling:`.

#### Task 3: Títulos, luta livre e rank (pesquisa; portão)

**Arquivos:**
- mudar `docs/rom-facts.md` (seção "Títulos e campeonato") e `remake/tools/battle_probe.py` (o modo `menu`: do
  save da fatia até a luta livre ou até um título, com a data e a ficha escritas antes);
- criar `tests/scenarios/base_to_free_battle.txt`, gravado pelo `tools/player.py`. Ele é só um roteiro de toques,
  sem dados do jogo.

**Produz** (para as tarefas 6, 7, 12 e 15), em `rom-facts.md`:
- a tabela de títulos: endereço, registro e campos (dia, horário, formato, condições, time, campo, inscrição,
  prêmio, tipo de luta);
- os times da luta livre, a rotação diária e um limite por dia, se houver;
- os valores de `+0xCE0` para título e luta livre;
- os limiares do rank;
- se o original aceita um time menor que o formato.

- [ ] **Títulos:** no `ov010`, seguir a montagem da lista do dia a partir do índice do nome (675 + n) até a tabela.
  - Esperado: 62 registros.
  - O do "Ace of Spring": primavera, dia 3, inscrição 100, prêmio 5 300.
  - O time adversário: espécies, atributos, estratégias e SP. Se os times forem gerados, registrar o gerador e os
    parâmetros que `titles.json` vai guardar.
- [ ] **Luta livre:** entrar pelo `menu` em quatro dias diferentes (data escrita em `0x02112518`), ler o time
  adversário na luta e achar a tabela e a regra de rotação.
- [ ] **Tipo de luta:** ler `+0xCE0` no começo de um título e de uma luta livre. Hipótese: 1 e 2.
- [ ] **Rank:** com o `player.py`, vencer títulos em sequência, com a força escrita na ficha e a data escrita para o
  dia de cada um, vigiando a palavra do rank (`--watch-write`); depois, ler o código que escreve.
- [ ] **Time menor:** entrar num "3 vs. 3" com um Digimon só; anotar se o jogo aceita.
- [ ] **Portão:** sem a tabela de títulos e os times, parar e voltar ao usuário. Sem os limiares, usar um título a
  mais por rank; sem a rotação, `dia do ano mod times`; cada uma com `Ruling:`.

#### Task 4: As regras da luta que faltam (pesquisa)

**Arquivos:** mudar `docs/rom-facts.md` (seções "Luta (`ov019`)" e "Sprites dos Digimon") e
`remake/tools/battle_probe.py` (os modos `levels`, `timeup`, `clock` e `anims`).

**Produz** (para as tarefas 7, 10, 11, 12 e 15), cada item com o fato ou a reserva:
- **Os 9 níveis a partir dos atributos:**
  - vigiar `+0x8C` ao entrar num título e ler quem escreve;
  - esperado: com ataque 999, nível 24; AP 13 dá 1 e 11 dá 0;
  - hipótese: a maior linha `n` da tabela de atributos (`arm9:0x020CA60C`) com valor ≤ atributo;
  - sem reserva: o desenho marca "vista", e a regra sai do código.
- **O ajuste geral** (`+0x4846C`): o valor normal e quem o muda. Reserva: 100.
- **O campo de cada luta:** `+0x1F14C` num título e numa luta livre, e o tamanho da tabela de campos.
- **Quem vence no tempo:** o modo `timeup` faz uma luta com HP 30 000 escrito nos dois lados. Reserva: a maior
  fração de HP somado; empate é derrota do jogador.
- **O contador da luta:** o endereço do 120 e quanto ele desce por segundo de luta, para a duração da tarefa 15.
- **O relógio da fazenda durante a luta:** o modo `clock` compara duas lutas de durações diferentes. Reserva: 49
  minutos por luta.
- **Ferimento depois da luta.** Reserva: a luta não fere.
- **Os pesos das estratégias:**
  - ler, no tempo de uma sessão de trabalho, como o lutador escolhe entre normal, especial e SP;
  - reserva: os pesos do remake da tarefa 11, calibrados na 15.
- **As animações de luta:** o modo `anims` lê o índice de animação do lutador em cada momento (parado, andar, golpe,
  especial, apanhar, cair, vencer). Esperado: o mesmo índice em todas as espécies vistas; se não, por conjunto.

- [ ] Rodar cada modo e escrever o resultado em `rom-facts.md`, com o comando que o reproduz.

#### Task 5: HP e TP entre lutas (pesquisa)

**Arquivos:** mudar `remake/tools/growth_probe.py` (experimentos novos) e `docs/rom-facts.md` ("Cuidado na base").

**Produz** (para a tarefa 13):
- a volta natural do HP: fixa ou proporcional ao máximo;
- a volta do TP;
- a regra da enfermaria: como se põe um Digimon nela no port, o quanto cura por hora e na manhã, e quando ele sai.

- [ ] **`hp_regen_high`:**
  - escrever HP máx. 3 000, HP 100 e estágio 3 na ficha do Botamon da fatia;
  - medir o HP depois de 48 minutos e depois da noite;
  - esperado: o fato (o `hp_regen` atual, de +1 a cada 8 minutos, é o caso de 320 de HP).
- [ ] **`tp_regen`:** o mesmo com TP máx. 200 e TP 0.
- [ ] **`infirmary`:**
  - pôr o Digimon na Mini Infirmary (instalação 15) pelo jogo (o caminho de toques ou a escrita de jaula sai da
    própria sonda), com HP 100 e TP 0;
  - medir a cada hora e na manhã seguinte.
- [ ] Rodar `python3 -I remake/tools/growth_probe.py --check --only hp_regen_high` e cada um dos outros.
  - Esperado: PASSA com o valor medido.
  - Se a enfermaria não sair: a reserva do desenho (enche tudo às 07:00 seguintes), com `Ruling:`.
  - `remake_growth_facts` passa a rodar os três.

### Marco M1 — Dados

#### Task 6: Esquemas da luta e `stress` na camada

**Arquivos:**
- criar `remake/data/schema/battle.schema.json` e `titles.schema.json`;
- mudar:
  - `species.schema.json` (`battle`), `facilities.schema.json` (`stress` e `infirmary`) e `rules.schema.json`;
  - `remake/core/growth_data.{hpp,cpp}` (`EffectKind::Stress`, a chave `stress`) e
    `remake/core/tests/growth_fixture.hpp`;
  - `remake/rom/growth_tables.cpp` (a saída com `stress`);
  - `remake/rom/species_table.hpp` (`kBaseLayerExtractor = 4`) e `remake/game/scripts/rom_cache.gd`
    (`LAYER_FORMAT = 4`);
  - `remake/game/ui/growth_text.gd` e `remake/game/tests/growth_layers.gd`;
  - `remake/core/tests/test_schema.cpp`.

**Produz** (o mínimo do desenho; um campo que as tarefas 2 a 4 acharem a mais entra com um caso no `test_schema` e
um `Ruling:`):
- **`battle.json`:** `{"layer", "format": 1, "levels", "crit", "fields", "status_chance", "moves", "support"}`.
  - `levels`: 27 itens `{attack, ap, defense}`.
  - `crit`: 4 inteiros 0..103.
  - `fields`: `{"count": 1..32, "by_type": [[-1..1]]}`.
  - `status_chance`: `{"normal": [9], "alt": [9]}`, cada um 0..103.
  - `moves`: `[{id, index, name, class ("physical"|"special"|"support"), element
    ("none"|"heat"|"cold"|"darkness"|"light"|"thunder"), power, tp_cost, range, area: {kind
    ("single"|"radius"|"all"), radius}, status, kind, effect?}]`.
  - `effect`: `{kind ("heal"|"revive"|"buff"|"provoke"|"refresh"), amount, buff, all, ticks}`.
  - `support`: 30 itens (o 0 é "nenhum") `{index, name, move}`, sendo `move` o `id` de um golpe de suporte ou
    `null`.
- **`titles.json`:** `{"layer", "format": 1, "titles", "free_battle", "ranks"}`.
  - `titles`: `[{id, index, name, season (0..3), day (1..8), start_minute, end_minute, team_size (1..3), opponents
    (1..3), min_stage, max_stage, field, fee, prize, kind, team}]`.
  - `free_battle`: `{kind, prize, rotation ("table"|"day_mod"), teams: [{id, index, name, field, team}], by_day?}`.
  - `ranks`: `{"titles_needed": [8 inteiros]}`.
  - Membro de time: `{species, hp, tp, attack, defense, wisdom, speed, ap: {heat, cold, darkness, light, thunder},
    strategy ("normal"|"special"|"support"), sp: [a, b]}`.
- **Espécie:** `battle` opcional, `{type (0..31), attribute ("free"|"vaccine"|"virus"|"data"), crit_level (0..3),
  normal, special, sp_pairs: [[a, b] ×3]}`.
- **Instalação:** `infirmary` opcional, `{hp_per_hour, tp_per_hour, fills_at_morning}` (os campos que a tarefa 5
  medir). O efeito `fatigue` passa a ser `stress`.
- **Regras:** a chave `fatigue` dos modificadores passa a ser `stress`.

- [ ] Casos novos em `test_schema.cpp`:
  - um `battle.json` mínimo valida;
  - `levels` com 26 itens falha em `levels` com "minItems 27";
  - um golpe com `element: "wind"` falha em `moves[0].element`;
  - um título com `day: 9` falha com "maximum 8";
  - uma espécie com `battle.attribute: "neutral"` falha;
  - uma instalação com o efeito `fatigue` falha (agora é `stress`).
- [ ] Rodar `ctest --preset dev -R remake_core_schema`. Esperado: FALHA.
- [ ] Escrever os esquemas e o nome novo (`EffectKind::Stress`; o fixture, o extrator e o GDScript juntos). Rodar
  `ctest --preset dev -R "remake_core_schema|remake_core_growth_data|remake_core_training|remake_growth_layer|remake_godot"`.
  Esperado: PASSA.

#### Task 7: Extrator, formato 4

**Arquivos:**
- criar:
  - `remake/rom/battle_tables.hpp` e `.cpp`;
  - `remake/rom/tests/test_battle_layer.cpp`;
- mudar:
  - `remake/rom/species_table.{hpp,cpp}` (o `battle` da espécie);
  - `remake/rom/growth_tables.cpp` (`infirmary` nas instalações que a tarefa 5 achou);
  - `remake/rom/extract_main.cpp` (os dois arquivos novos e o `battle` do `anim.json`);
  - `remake/CMakeLists.txt` (o teste `remake_battle_layer`, que precisa da ROM);
  - `rom_cache.gd` (`LAYER_FILES` com `battle.json` e `titles.json`).

**Consome:** `ntr::Rom`, `read_game_text` e `base_ids`; os endereços das tarefas 1 a 4.

**Produz:**
```cpp
namespace remake::rom {
struct LevelRow { uint32_t attack, ap, defense; };
struct MoveEntry { uint32_t index, kind, cls, element, power, tp_cost, status; int32_t range;
                   uint32_t area_kind; int32_t area_radius; std::string name; /* + effect, task 2 */ };
struct SpeciesBattle { uint32_t type, attribute, crit_level, normal, special;
                       std::array<std::array<uint32_t, 2>, 3> sp_pairs; };
struct BattleTables { std::vector<LevelRow> levels; std::array<int32_t, 4> crit; uint32_t field_count;
                      std::vector<std::vector<int32_t>> field_by_type; std::array<uint32_t, 9> status, status_alt;
                      std::vector<MoveEntry> moves; std::vector<int32_t> support_move;  // 30, -1 = none
                      std::vector<std::string> support_names; };
BattleTables read_battle_tables(const ntr::Rom&);
struct TitleTables { /* titles, free battle, ranks: the fields of titles.schema.json */ };
TitleTables read_titles(const ntr::Rom&);
std::string battle_layer_json(const BattleTables&);
std::string titles_layer_json(const TitleTables&, const std::vector<SpeciesEntry>&);
struct BattleAnims { uint32_t idle, walk, attack, special, hurt, down, win; };  // task 4
}
```
- `SpeciesEntry` ganha `std::optional<SpeciesBattle> battle`, e `base_layer_json` o escreve com os `id` dos golpes
  (`move_<index>`).

- [ ] Escrever `test_battle_layer.cpp`, que lê a ROM e verifica:
  - 27 linhas de níveis e 4 chances de crítico;
  - 29 SP com nome além do "nenhum" (`support_names[11]` e `[19]` são os textos 1287 e 1295);
  - 62 títulos; o "Ace of Spring" com `season = 0`, `day = 3`, `fee = 100` e `prize = 5300`;
  - o WarGreymon com `battle` e o especial da rota (o índice achado na tarefa 2);
  - os golpes de suporte de cura com os aumentos 300, 900, 2 100, 200, 600 e 1 400;
  - as duas saídas JSON e o `species.json` passam nos esquemas da tarefa 6.
- [ ] Rodar `ctest --preset dev -R remake_battle_layer`. Esperado: FALHA (não compila).
- [ ] Implementar e rodar. Esperado: PASSA.
- [ ] Ligar `battle.json`, `titles.json` e o `battle` do `anim.json` ao `remake-extract`. Rodar `ctest --preset dev
  -R "remake_extract|remake_species_layer|remake_growth_layer"`. Esperado: PASSA, com o teste de extração conferindo
  os arquivos novos.

### Marco M2 — Núcleo

#### Task 8: As tabelas da luta no núcleo

**Arquivos:**
- criar:
  - `remake/core/battle_data.hpp` e `.cpp`;
  - `remake/core/tests/battle_fixture.hpp` (camadas inventadas: 2 golpes por espécie do `species_fixture`, 3 SP,
    tabelas pequenas, 3 títulos, 2 times livres, limiares `[0, 2, 3, 4, 5, 6, 7, 8]`);
  - `remake/core/tests/test_battle_data.cpp`;
- mudar:
  - `remake/core/species.{hpp,cpp}` (o `battle` opcional);
  - `remake/core/growth_data.{hpp,cpp}` (o `infirmary` da instalação);
  - `remake/CMakeLists.txt` (o teste `remake_core_battle_data`).

**Produz:**
```cpp
namespace remake::core {
enum class Attribute : uint8_t { Free, Vaccine, Virus, Data };        // species.hpp
struct SpeciesBattle { uint32_t type = 0, crit_level = 0; Attribute attribute = Attribute::Free;
                       std::string normal, special; std::array<std::array<uint32_t, 2>, 3> sp_pairs{}; };
// Species gains: std::optional<SpeciesBattle> battle;
struct Infirmary { uint32_t hp_per_hour = 0, tp_per_hour = 0; bool fills_at_morning = false; };
// FacilityKind gains: std::optional<Infirmary> infirmary;

enum class Strategy : uint8_t { Normal, Special, Support };          // battle_data.hpp
enum class Element : uint8_t { None, Heat, Cold, Darkness, Light, Thunder };  // move +0x58 (order: task 2)
enum class MoveClass : uint8_t { Physical, Special, Support };       // move +0x50
struct Area { enum Kind : uint8_t { Single, Radius, All } kind = Single; int32_t radius = 0; };  // fx32
struct SupportEffect { enum Kind : uint8_t { None, Heal, Revive, Buff, Provoke, Refresh } kind = None;
                       int32_t amount = 0; uint32_t buff = 0, ticks = 0; bool all = false; };
struct Move { std::string id, name; uint32_t index = 0, kind = 0, power = 0, tp_cost = 0, status = 0;
              MoveClass cls = MoveClass::Physical; Element element = Element::None; int32_t range = 0;
              Area area; SupportEffect effect; };
struct LevelRow { uint32_t attack = 0, ap = 0, defense = 0; };
struct BattleTables { std::array<LevelRow, 27> levels{}; std::array<uint32_t, 4> crit{}; uint32_t fields = 0;
                      std::vector<std::vector<int32_t>> field_by_type;
                      std::array<uint32_t, 9> status_chance{}, status_chance_alt{}; };
struct TeamMember { std::string species; uint32_t hp = 0, tp = 0, attack = 0, defense = 0, wisdom = 0, speed = 0;
                    std::array<int32_t, 5> ap{}; std::array<uint32_t, 2> sp{}; Strategy strategy = Strategy::Normal; };
struct Title { std::string id, name; uint32_t index = 0, season = 0, day = 1, start_minute = 0, end_minute = 1440,
               team_size = 3, opponents = 3, min_stage = 0, max_stage = 7, field = 0, fee = 0, prize = 0, kind = 0;
               std::vector<TeamMember> team; };
struct FreeTeam { std::string id, name; uint32_t index = 0, field = 0; std::vector<TeamMember> team; };

class BattleData {
public:
    // Both texts ("" = an empty layer: loaded() is false, nothing can be fought) over `species`. Checked: every move
    // and species id resolves, 27 level rows, `fields` columns in every by_type row, 30 support entries, 8 rank
    // thresholds that never go down, unique ids. nullopt and `error` with the layer and the path
    // ("titles: titles[4].team[0].species: unknown species ghostmon").
    static std::optional<BattleData> load(std::string_view battle, std::string_view titles,
                                          const SpeciesTable& species, std::string& error);
    bool loaded() const;
    const BattleTables& tables() const;
    const Move* move(std::string_view id) const;
    const Move* support(uint32_t sp) const;          // nullptr for 0 and for an SP without a move
    const std::vector<Title>& titles() const;
    const Title* title(std::string_view id) const;
    const FreeTeam* free_team(uint32_t day_of_year, uint32_t year) const;  // the rotation of task 3
    uint32_t free_prize() const;
    uint32_t free_kind() const;                     // +0xCE0 of a free battle (a title's is Title::kind)
    uint32_t rank_for(uint32_t titles_won) const;   // the highest r with titles_needed[r] <= titles_won
    const SpeciesTable& species() const;
};
}
```

- [ ] Em `test_battle_data.cpp`:
  - o fixture carrega, e `move("fixmon_special")->power` é o do fixture;
  - `rank_for` dá 0, 0, 1, 2 para 0, 1, 2 e 3 títulos;
  - `free_team` gira pelos dias como manda o fixture;
  - os erros com caminho: golpe desconhecido numa espécie; 26 linhas de níveis; um limiar que desce; um `id` de
    título repetido;
  - as camadas vazias dão `loaded() == false`;
  - um `facilities.json` com `infirmary` chega ao `FacilityKind`.
- [ ] Rodar `ctest --preset dev -R remake_core_battle_data`. Esperado: FALHA.
- [ ] Implementar e rodar. Esperado: PASSA, junto com `remake_core_species` e `remake_core_growth_data`.

#### Task 9: Save v3

**Arquivos:**
- mudar:
  - `remake/core/digimon.hpp` e `farm.hpp`;
  - `remake/core/farm_json.cpp`, `save.{hpp,cpp}`, `training.cpp` e `evolution.cpp`;
  - `remake/data/schema/farm.schema.json`;
  - `remake/data/remake/new_game.json` (os SP e a natureza do Botamon da fatia, tarefa 2);
  - `remake/gdext/farm_core.cpp` (a chave `stress` no retrato);
  - `remake/game/ui/status_menu.gd` e os testes Godot que leem `fatigue`;
  - `remake/core/tests/test_save.cpp`, `test_farm_json.cpp` e `test_evolution.cpp`;
  - `remake/game/tests/test_save_files.gd`.

**Produz:**
```cpp
// Digimon: `fatigue` becomes `stress` (+0x48, at most 100), and gains
std::array<uint32_t, 2> sp{};   // +0x134, +0x138: SP n is text 1276 + n
uint32_t nature = 0;            // the byte of task 2; text 456 + nature
bool resting = false;           // in the infirmary (task 13)
// Farm gains
struct TitleWin { std::string id; uint32_t year = 0; bool operator==(const TitleWin&) const = default; };
std::vector<TitleWin> titles_won;  // in the order they were won; medals are the distinct ids
// and, only if task 3 found a daily limit on free battles: uint32_t free_day = 0, free_today = 0;
inline constexpr int64_t kSaveVersion = 3;
```
- **v2 → v3:**
  - `fatigue` vira `stress`;
  - `sp` e `nature` vêm do primeiro Digimon do `new_game.json` compilado (decisão 5);
  - `resting` começa `false`; `titles_won` começa `[]`.

  A cópia `farm.v2.json` é a da cadeia de sempre (`FarmCore::start`).
- **SP e natureza no ciclo** (`evolution.cpp`):
  - quem evolui recebe os SP pela regra da tarefa 2 ou, na reserva, um dos três pares da espécie nova, sorteado com
    o gerador da fazenda depois dos sorteios que a evolução já faz;
  - o ovo que nasce recebe a natureza da tarefa 2 ou a da decisão 6;
  - uma espécie sem `battle` mantém os SP.

- [ ] Em `test_save.cpp`, `test_farm_json.cpp` e `test_evolution.cpp`:
  - a ida e volta da v3 com todos os campos novos;
  - **Review Focus 1:** o save v2 da tarefa 5 do plano das espécies, mais um Rookie com `fatigue` 37, perto do prazo,
    em instalações, com comida no chão, abre como v3 com `stress` 37. Os outros campos ficam iguais, e 600 minutos
    de `step` dão os mesmos eventos que antes da migração (os do mesmo farm lido como v2 pela cadeia antiga);
  - uma v3 com `sp: [0, 30]` falha no esquema;
  - uma v4 é `TooNew`;
  - a evolução com o `battle_fixture` dá SP de um dos pares da espécie nova, e a mesma semente dá o mesmo par;
  - em `test_save_files.gd`, um `farm.json` v2 abre com `outcome` "migrated", e o `farm.v2.json` fica na pasta.
- [ ] Rodar `ctest --preset dev -R "remake_core_save|remake_core_farm_json|remake_core_evolution"`. Esperado: FALHA.
- [ ] Implementar. Rodar `ctest --preset dev -R "remake_core|remake_godot"` e a lista das restrições globais.
  Esperado: PASSA.

#### Task 10: Dano, níveis e estados

**Arquivos:**
- criar `remake/core/damage.hpp`, `damage.cpp` e `remake/core/tests/test_damage.cpp`;
- mudar `remake/CMakeLists.txt` (`remake_core_damage`).

**Consome:** `BattleTables`, `Move` (tarefa 8); `Rules::stat_table` (frente a).

**Produz:**
```cpp
namespace remake::core {
struct FighterState {
    std::array<uint32_t, 9> levels{};  // attack defense wisdom speed, AP heat cold darkness light thunder
    uint32_t buff = 0, buff2 = 0;      // fighter +0x160, +0x158
    uint32_t type = 0, crit_level = 0; // species +0x44, +0x3B
    int32_t hp = 0, max_hp = 0;
};
struct DamageResult { int32_t amount = 0; bool no_damage = false, guard = false, critical = false; };
// ov019:0x0211C468, steps 3 to 7 of "Fatos usados"; the draws are 0..102. With no_damage, `amount` is x (< 1) and
// the draws are not used: the caller skips them, as the original.
DamageResult damage(const BattleTables&, const FighterState& attacker, const FighterState& target, const Move&,
                    uint32_t field, int32_t adjust, uint32_t crit_draw, uint32_t variation_draw);
// Step 9: whether the move's status lands, given its draw.
bool status_lands(const BattleTables&, const FighterState& attacker, const FighterState& target, const Move&,
                  uint32_t draw);
// The 9 levels from the values, by the rule of task 4.
std::array<uint32_t, 9> battle_levels(const Rules&, uint32_t attack, uint32_t defense, uint32_t wisdom,
                                      uint32_t speed, const std::array<int32_t, 5>& ap);
}
```

- [ ] Em `test_damage.cpp`, com tabelas inventadas (linha `n`: ataque `10 + 10n`, AP `5n`, defesa `8n`; crítico
  `{10, 20, 30, 40}`), um caso por passo. Os números esperados são calculados à mão no próprio teste, em comentário:
  - base: ataque nível 4 (A = 50), defesa nível 5 (D = 40), poder 120, ajuste 100, sem campo → `(125 − 40)·120/100 =
    102`, e `102·100/100 = 102`;
  - o arredondamento: com `x` negativo antes de `/100`, o resultado trunca para zero (−0,5 vira 0) e cai em
    `no_damage`;
  - ajuste 150 → 153;
  - campo a favor do atacante → 122; contra o alvo também → 146;
  - elemento `cold` usa o AP do alvo (`levels[5]`) na coluna `ap`; o reforço 6 no alvo soma 1 ao nível;
  - nível 26 + reforço fica 26;
  - `no_damage` com `amount` = x; `guard` quando `D ≥ A + 3` e não quando `D = A + 2`;
  - crítico: sorteio 39 com `crit_level` 3 é crítico (×15/10); 40 não é; o reforço 4 no alvo soma 1 ao nível;
  - variação: sorteio 99 soma `x·99/1000`; 100 soma 0; 102 soma `x·2/1000`;
  - `status_lands` nos dois lados do limite da tabela;
  - `battle_levels` com a regra da tarefa 4 e a tabela do `growth_fixture`.
- [ ] Rodar `ctest --preset dev -R remake_core_damage`. Esperado: FALHA.
- [ ] Implementar e rodar. Esperado: PASSA.

#### Task 11: A luta

**Arquivos:**
- criar `remake/core/battle.hpp`, `battle.cpp` e `remake/core/tests/test_battle.cpp`;
- mudar `remake/CMakeLists.txt` (`remake_core_battle`).

**Consome:** `damage`, `status_lands`, `battle_levels` (tarefa 10); `BattleData` (tarefa 8); `Rng` (frente a).

**Produz:**
```cpp
namespace remake::core {
inline constexpr uint32_t kTicksPerSecond = 60, kBattleSeconds = 120;  // the 120 of the counter (seen)
struct Combatant { std::string species; int32_t digimon = -1;  // index in Farm::digimon; -1 for an opponent
                   uint32_t hp = 0, tp = 0, max_hp = 0, max_tp = 0, attack = 0, defense = 0, wisdom = 0, speed = 0;
                   std::array<int32_t, 5> ap{};  // heat cold darkness light thunder: the record's order (+0x78..)
                   std::array<uint32_t, 2> sp{}; Strategy strategy = Strategy::Normal; };
// start() takes the 9 levels from the values (battle_levels); they are never stored.
struct BattleSetup { std::array<std::vector<Combatant>, 2> sides;  // 0: the player
                     uint32_t field = 0, kind = 0; int32_t adjust = 100, round = -1; uint64_t seed = 0; };
enum class Anim : uint8_t { Idle, Walk, Attack, Special, Hurt, Down, Win };
struct FighterView { uint32_t side = 0, slot = 0; std::string species; int32_t x = 0, y = 0;  // fx32
                     int32_t hp = 0, tp = 0, max_hp = 0, max_tp = 0; Anim anim = Anim::Idle; bool down = false;
                     uint32_t status = 0, buff = 0; Strategy strategy = Strategy::Normal; };
enum class BattleEventKind : uint8_t { Hit, NoDamage, Support, Status, Fell, TimeUp, End };
struct BattleEvent { BattleEventKind kind; uint32_t tick = 0; int32_t actor = -1, target = -1;  // fighter index
                     std::string move{}; int32_t amount = 0; bool critical = false;
                     bool operator==(const BattleEvent&) const = default; };
struct FighterEnd { int32_t digimon = -1; int32_t hp = 0, tp = 0; bool fell = false; };
struct BattleResult { bool player_won = false, time_up = false; uint32_t ticks = 0;
                      std::vector<FighterEnd> player; };
class Battle {
public:
    // Refused (nullopt, `error`): a side with no fighter or more than 3, a species without `battle`, a move the
    // data lacks.
    static std::optional<Battle> start(const BattleSetup&, const BattleData&, const Rules&, std::string& error);
    std::vector<BattleEvent> tick();          // 1/60 s; nothing once over()
    std::vector<BattleEvent> run_to_end();    // the same events as ticking one by one
    bool over() const;
    uint32_t ticks() const;
    uint32_t seconds_left() const;            // 120 down to 0
    std::vector<FighterView> view() const;    // side 0 first, in setup order
    BattleResult result() const;              // once over()
    void set_strategy(uint32_t fighter, Strategy);  // for b2: takes effect at the fighter's next choice
};
}
```
- **Regras do remake** (comentário `invented: docs/desenho-remake-batalha.md`), com os números num `struct Pace` só em
  `battle.cpp`, calibrados na tarefa 15:
  - arena de 16 × 10 unidades em `fx32`; o lado 0 começa em x = 2 e o lado 1 em x = 14, nas linhas y = 3, 5 e 7;
  - alvo: o adversário de pé mais próximo (empate: o de menor índice). Um adversário com "provocar" ativo é o alvo
    de todos;
  - anda `Pace::walk` por tick até a distância ficar no alcance do golpe escolhido;
  - escolhe o golpe quando a espera acaba. Candidatos: o normal sempre; o especial se há TP para ele; cada SP com
    TP e efeito útil (cura com um aliado abaixo de metade do HP, ressurreição com um aliado caído, reforço que não
    está ativo, provocar sem provocar);
  - o sorteio usa os pesos da estratégia: os da tarefa 4 ou, na reserva, Normal 6/3/1, Especial 2/7/1 e Suporte
    3/2/5 (normal, especial, SP);
  - a espera entre golpes é `max(Pace::min_wait, Pace::wait − nível de velocidade · Pace::per_speed)` ticks;
  - a área: um golpe `radius` pega os adversários a até `radius` do alvo; `all` pega todos.
- **Sorteios**, todos do gerador da luta (`Rng` sobre o estado semeado por `seed`), sempre na mesma ordem: escolha
  do golpe; crítico e variação com `below(103)`, só se houve dano; estado com `below(103)`, se o golpe tem estado.
- **Fim:**
  - um lado sem ninguém de pé, verificado depois de cada evento: perde o primeiro a ficar vazio;
  - ou o tick 7 200, com a regra da tarefa 4 ou a reserva.
  - `result()` traz o HP e o TP com que cada Digimon do jogador terminou; quem caiu sai com HP 0 e `fell`.

- [ ] Em `test_battle.cpp`, com o `battle_fixture`:
  - a mesma semente dá a mesma lista de eventos; outra semente dá outra;
  - `run_to_end()` é igual a `tick()` até `over()`;
  - um 1 contra 1 desigual (ataque 4 níveis acima) vence em pelo menos 190 de 200 sementes;
  - o especial gasta TP e não sai sem TP; a cura de suporte não passa do máximo;
  - um golpe `all` acerta os três;
  - "provocar" puxa os alvos;
  - **Review Focus 2:**
    - os dois lados sem dano possível e sem TP: acaba no tick 7 200 com `time_up` e o vencedor da regra;
    - lado com HP 1: cai no primeiro golpe;
    - queda simultânea, montada com um golpe de área que derruba o último adversário e um contra-ataque no mesmo
      tick: vence quem derrubou primeiro na ordem dos eventos;
    - TP máximo 0: nenhum evento de especial;
  - `set_strategy` no meio muda as escolhas seguintes, e não as já feitas;
  - `start` recusa um lado vazio, quatro lutadores e uma espécie sem `battle`.
- [ ] Rodar `ctest --preset dev -R remake_core_battle`. Esperado: FALHA.
- [ ] Implementar. Rodar `ctest --preset dev -R "remake_core_battle|remake_core_determinism"`. Esperado: PASSA.

#### Task 12: Recompensas, títulos, luta livre e rank

**Arquivos:**
- criar `remake/core/titles.hpp`, `titles.cpp` e `remake/core/tests/test_titles.cpp`;
- mudar:
  - `remake/core/farm.hpp` (eventos e recusas novas);
  - `remake/CMakeLists.txt` (`remake_core_titles`).

**Consome:** `Battle`, `BattleResult` e `BattleSetup` (tarefa 11); `Farm::step`; o ferimento e os minutos da
tarefa 4.

**Produz:**
```cpp
namespace remake::core {
// farm.hpp: EventKind gains Fought (outcome 1 won, 0 lost; one per Digimon of the player), TitleWon, RankUp
// (outcome = the new rank), Rested, Woke; Event gains `std::string id{}` (TitleWon: the title).
enum class EntryRefusal { None, NoSuchOffer, NotToday, Closed, NoTeam, TooMany, Repeated, NoSuchDigimon, IsEgg,
                          Unwell, Resting, Stage, NoBattleData, NoMoney, NoData };
struct Offer { std::string id;  // a title id, or "free"
               bool title = false; std::string name; uint32_t fee = 0, prize = 0, team_size = 3, opponents = 3,
               min_stage = 0, max_stage = 7, field = 0; bool won_this_year = false; };
std::vector<Offer> offers(const Farm&, const BattleData&);   // today's titles (table order), then "free"
// Checked in this order: data not loaded (NoData), offer, today, the time window, empty, over team_size, repeated
// index, then per Digimon (no such, egg, injured/sick/near death, resting, stage condition, species without battle
// data), then money.
EntryRefusal can_enter(const Farm&, const BattleData&, std::string_view offer, const std::vector<uint32_t>& team);
// The battle as it would start now: the team's values and SP, the opponents from the table, the seed peeked from a
// copy of farm.rng (decision 10). nullopt and `why` when can_enter refuses.
std::optional<BattleSetup> prepare(const Farm&, const BattleData&, std::string_view offer,
                                   const std::vector<uint32_t>& team, const std::vector<Strategy>&,
                                   EntryRefusal& why);
// The end of a battle, at once: farm.rng consumed, fee charged, rewards (apply_result), the injury of task 4 if
// there is one, prize and title on a win, rank (rank_for), then the farm's minutes for the battle (task 4) through
// Farm::step with `growth`. Events in that order.
CommandResult finish(Farm&, const BattleData&, const GrowthData&, std::string_view offer, const BattleSetup&,
                     const BattleResult&);
// The rewards of ov019:0x02115C90 for each Digimon of the player in the result.
void apply_result(Farm&, uint32_t kind, int32_t round, const BattleResult&, std::vector<Event>&);
}
```

- [ ] Em `test_titles.cpp`, com o `battle_fixture`:
  - **recompensas** (os números do desenho):
    - vitória num título do tipo 1: batalhas +1, vitórias +1, fama +3;
    - derrota: estresse +10;
    - caído: HP 1 e estresse +10, que somam com os da derrota;
    - `+0x4C` e `+0x4E` voltam a 0, se o núcleo os tiver (tarefa 2);
  - **Review Focus 5:** fama 99 + 3 → 100; estresse 95 + 10 → 100; rank 7 com mais títulos continua 7;
  - **títulos:**
    - `offers` no dia de um título e fora dele (a luta livre sempre aparece);
    - a inscrição sai só em `finish`; o prêmio e o `TitleWin` só na vitória;
    - o rank sobe nos limiares do fixture, com `RankUp`;
  - **Review Focus 3:** cada recusa de `can_enter`, na ordem dada, deixando a fazenda igual (`Farm ==` antes e
    depois);
  - **luta livre:** o time do dia segue a rotação, e o prêmio é pago na vitória;
  - **Review Focus 4:** `finish` às 21:40 roda a noite (eventos `DayStarted` depois de `Fought`); um Rookie com o
    prazo dentro dos minutos da luta evolui depois do resultado, no rank do fim da luta;
  - **determinismo:** `prepare` não muda a fazenda; `prepare` duas vezes dá a mesma semente; depois de `finish`, a
    próxima é outra.
- [ ] Rodar `ctest --preset dev -R remake_core_titles`. Esperado: FALHA.
- [ ] Implementar e rodar. Esperado: PASSA.

#### Task 13: HP e TP entre lutas e a enfermaria

**Arquivos:**
- mudar:
  - `remake/core/care.cpp` e `farm.{hpp,cpp}`;
  - `remake/core/training.cpp` (recusa `Resting`);
- criar `remake/core/tests/test_recovery.cpp`;
- mudar `remake/CMakeLists.txt` (`remake_core_recovery`).

**Consome:** os fatos da tarefa 5; `FacilityKind::infirmary` (tarefa 8); `Digimon::resting` (tarefa 9).

**Produz:**
```cpp
// Refusal gains Resting, NoInfirmary, NotResting, Full.
// Puts it in the farm's first facility whose kind has `infirmary`. Refused, in this order: no such Digimon, an egg,
// no infirmary on the farm, already resting, HP and TP full.
CommandResult rest(uint32_t digimon, const GrowthData&);   // Farm member; event Rested
CommandResult wake(uint32_t digimon);                       // refused: no such Digimon, not resting; event Woke
```
- A volta natural do HP e do TP em `tick_minute` e `pass_night` segue a tarefa 5. Quem descansa recebe a regra da
  enfermaria e acorda sozinho (`Woke`) quando enche, ou às 07:00 na reserva. O cuidado (fome, sujeira) segue igual
  na enfermaria.

- [ ] Em `test_recovery.cpp`:
  - a volta natural com os números medidos;
  - a enfermaria por hora e na manhã;
  - `Woke` ao encher;
  - **Review Focus 5:** descansar com tudo cheio dá `Full`; acordar quem não descansa dá `NotResting`;
  - quem descansa não treina (`Resting`) e não entra em luta (`can_enter`);
  - um ovo não descansa;
  - uma fazenda sem enfermaria recusa.
- [ ] Rodar `ctest --preset dev -R remake_core_recovery`. Esperado: FALHA.
- [ ] Implementar. Rodar `remake_core_recovery`, `remake_core_care` e a lista das restrições globais.
  - Esperado: PASSA.
  - Se a volta natural do HP mudou (proporcional ao máximo), o caso do Botamon de 320 continua dando +1 a cada 8
    minutos; os oráculos de cuidado não mudam.

#### Task 14: O núcleo contra o original — golpes, recompensas e HP/TP

**Arquivos:**
- criar:
  - `remake/core/tests/battle_oracle.cpp`, com os subcomandos `hits <jsonl>... --base DIR` e `rewards <json>
    --base DIR`;
  - `remake/core/tests/recovery_oracle.cpp`, no padrão do `care_day_oracle.cpp`;
- mudar:
  - `remake/tools/battle_probe.py` (o modo `rewards` e o conjunto de lutas do `hits`);
  - `remake/CMakeLists.txt`: os testes `remake_battle_hits` e `remake_battle_rewards` (`long`, fixtures do save da
    fatia e da camada `base`, `SKIP_RETURN_CODE 77`) e `remake_recovery_oracle`.

**Consome:** `damage`, `status_lands`, `apply_result`, `finish`, a recuperação; a camada `base` do teste de extração.

- [ ] **`hits`:** o `battle_probe.py hits` roda 6 lutas, com as escritas de `--writes` escolhidas para cobrir os
  casos:
  - níveis variados;
  - defesa no topo (sem dano);
  - campo a favor e contra (o campo escrito);
  - ajuste 150;
  - reforços escritos no lutador.

  Ele usa a luta livre da tarefa 3 a partir do save da fatia ou, se ela não existir, a luta da rota.
  `battle_oracle hits` monta os `FighterState` com os níveis e reforços da linha e o `Move` com os campos da linha;
  pega as tabelas do `battle.json` da camada; passa os sorteios.
  - Esperado:
    - pelo menos 300 golpes, com especial, crítico, sem dano e campo dos dois lados;
    - o dano do núcleo igual a `hp_before − hp_after` em todos;
    - o `Move` da camada com o mesmo índice tem os mesmos campos que o struct da luta;
    - nos golpes com estado, `status_lands` igual ao que o original fez.
- [ ] **`rewards`:** o `battle_probe.py rewards`, a partir do save da fatia com um Rookie escrito, faz:
  - uma luta livre;
  - o "Ace of Spring", com a data escrita.

  Ele grava a ficha e o estado antes e depois, o vencedor, o tipo e a rodada. `battle_oracle rewards` aplica
  `finish` a uma fazenda com os valores de antes e um `BattleResult` com o vencedor, o HP e o TP finais do original.
  - Esperado: batalhas, vitórias, fama, estresse, HP, TP, dinheiro e título iguais.
  - Os minutos da fazenda são conferidos na tarefa 4 e entram aqui como fato.
- [ ] **`recovery_oracle`:** HP e TP baixos escritos nos dois lados, 6 horas e uma noite; depois o mesmo com o
  Digimon na enfermaria. Esperado: HP e TP iguais nos pontos medidos.
- [ ] Rodar `ctest --preset dev -R "remake_battle_hits|remake_battle_rewards|remake_recovery_oracle"`.
  - Esperado: PASSA.
  - Uma diferença é investigada (superpowers:systematic-debugging); o desvio vai para `rom-facts.md` e para o
    núcleo, nunca para a tolerância.

#### Task 15: A estatística e a calibração

**Arquivos:**
- criar:
  - `remake/tools/battle_stats.py` (o lado do port);
  - `remake/core/tests/battle_stats.cpp` (o lado do núcleo e a comparação);
- mudar:
  - `remake/core/battle.cpp` (os números do `Pace` e, se a tarefa 4 achou, os pesos);
  - `remake/CMakeLists.txt` (`remake_battle_stats`: `long`, `TIMEOUT 3600`, `RUN_SERIAL`).

**Consome:** `Battle` (tarefa 11); o `menu` da tarefa 3; o contador da tarefa 4.

- [ ] **`battle_stats.py`:** 6 confrontos, escritos na ficha antes do menu e no adversário na luta, com números
  inventados que o próprio arquivo define:
  1. espelho 1 contra 1;
  2. 1 contra 1 com o ataque 6 níveis acima;
  3. 1 contra 3 de força total parecida;
  4. 3 contra 3, Especial contra Normal;
  5. 1 contra 1 com o campo a favor de um lado;
  6. defesa alta dos dois lados (luta longa).

  Para cada um, 20 sementes no port: `--rtc 2000-01-01T00:00:SS`, com SS de 1 a 20, dá as sementes 1 a 20. Ele
  grava, por luta, o vencedor e as unidades que o contador desceu, mais os times usados, em
  `build/battle/stats_port.json`.
- [ ] **`battle_stats.cpp`:** lê o JSON, roda 200 sementes de cada confronto no núcleo e imprime a tabela
  (vitórias e mediana da duração, port contra núcleo). Sai com 1 fora das tolerâncias do desenho:
  - vitórias a até 15 pontos;
  - mediana a até 25 %;
  - o lado forte do 2 e do 5 vence 90 % ou mais nos dois.
- [ ] Calibrar o `Pace` (e os pesos de reserva) até passar. Cada rodada de ajuste fica no ledger (o número e o
  efeito).
- [ ] **Se não passar:**
  - ler no `ov019` a escolha de alvo e a espera entre golpes, por uma sessão de trabalho, e aproximar o remake;
  - se ainda não passar: as tolerâncias do teste viram a diferença medida mais 5 pontos ou 10 %, escritas no
    `battle_stats.cpp` com comentário, e um `Ruling:` com a tabela vai para as notas do b1.
- [ ] Rodar `ctest --preset dev -R remake_battle_stats`. Esperado: PASSA.

### Marco M3 — Godot

#### Task 16: A ponte

**Arquivos:**
- criar `remake/gdext/battle_core.hpp`, `.cpp` e `remake/game/tests/test_battle_core.gd`;
- mudar:
  - `remake/gdext/farm_core.{hpp,cpp}` e `register_types.cpp` (`GDREGISTER_CLASS(remake::BattleCore)`);
  - `remake/game/scripts/farm.gd` (passa `battle.json` e `titles.json` da `RomCache` à `FarmCore`);
  - `remake/game/tests/test_farm_core.gd`.

**Produz:**
- **`BattleCore`** (Node):
  - `set_speed(int)`: 1, 2 ou 4;
  - `advance(delta)`: `delta · 60 · speed` ticks, com a fração guardada;
  - `skip()`: até o fim;
  - `snapshot() -> Dictionary`: `{"ticks", "seconds_left", "over", "fighters": [{"side", "slot", "species",
    "sprite_base", "name", "x", "y", "hp", "tp", "max_hp", "max_tp", "anim", "down", "status", "buff",
    "strategy"}]}`, com `x` e `y` em unidades da arena (float);
  - os sinais `battle_event(Dictionary)` (`{"kind", "tick", "actor", "target", "move", "move_name", "amount",
    "critical"}`) e `battle_over(Dictionary)` (o resultado).
- **`FarmCore`** ganha:
  - `set_battle_json(battle, titles)`: como `set_growth_json`; sem eles, `offers()` vem vazio e `last_error` diz por
    quê;
  - `offers() -> Array`: as ofertas de `titles.hpp`, com `"refusal"` para o time apto do momento;
  - `can_enter(offer, team: PackedInt32Array) -> String`: "" ou a recusa em minúsculas (`"no_money"`);
  - `begin_battle(offer, team, strategies: PackedStringArray) -> BattleCore`: `null` e `last_error` na recusa;
    pausa a fazenda;
  - `finish_battle(battle) -> Dictionary`: `{"won", "time_up", "fighters": [{"digimon", "battles", "wins",
    "renown", "stress", "hp", "tp", "fell"}], "fee", "prize", "title", "rank", "rank_up", "events"}`. Aplica
    `finish`, emite os eventos, salva e despausa;
  - `abandon_battle(battle)`: despausa sem mudar nada;
  - `rest(i) -> String` e `wake(i) -> String`;
  - o retrato ganha, por Digimon, `"stress"`, `"sp"`, `"sp_names"`, `"nature"` e `"resting"`, e na fazenda
    `"rank"` e `"titles_won"`.

- [ ] Em `test_battle_core.gd` e `test_farm_core.gd`, com `remake/game/tests/battle_layers.gd` (escreve as camadas
  inventadas do fixture numa pasta de teste):
  - `offers()` no dia de um título;
  - `begin_battle` com time inválido devolve `null` e a recusa;
  - uma luta em `skip()` e a mesma em `advance` a 4× dão o mesmo `battle_over`;
  - `finish_battle` muda a ficha e salva na pasta de teste;
  - **Review Focus 4:** `abandon_battle` deixa o `farm.json` igual, byte a byte, e a próxima `begin_battle` dá a
    mesma luta;
  - `rest` e `wake` com os eventos.
- [ ] Rodar `ctest --preset dev -R remake_godot`. Esperado: FALHA, depois PASSA.

#### Task 17: O menu de lutas e montar o time

**Arquivos:**
- criar `remake/game/ui/match_menu.tscn`, `match_menu.gd` (+ `.gd.uid`) e `remake/game/tests/test_match_menu.gd`;
- mudar:
  - `remake/game/ui/hud.tscn` (o botão **Lutar**, `%FightButton`, ao lado da ficha) e `farm.gd`;
  - `remake/game/i18n/ui.csv` (pt e en).

**Consome:** `offers`, `can_enter` e `begin_battle` (tarefa 16).

- **Primeira tela:** a lista do dia, com nome, formato, condições, inscrição e prêmio; os títulos vencidos no ano
  ficam marcados; um título fechado mostra a recusa em texto ("só Rookie", "hoje não", "Digimon ferido", "bits
  insuficientes").
- **Segunda tela:** até `team_size` Digimon aptos, cada um com a estratégia (Normal, Especial, Suporte); o time
  adversário com os sprites; o campo. **Lutar** chama `begin_battle` e abre a cena da tarefa 18.
- Controle, teclado e mouse. O foco segue a mesma ordem da ficha.

- [ ] Em `test_match_menu.gd`:
  - a lista do dia do fixture;
  - um título fechado com o texto da recusa;
  - montar um time de 1 num "3 vs. 3";
  - trocar a estratégia;
  - o botão Lutar desabilitado com o time inválido;
  - a navegação por controle (a tecla A escolhe, B volta).
- [ ] Rodar `ctest --preset dev -R remake_godot`. Esperado: FALHA, depois PASSA.

#### Task 18: A cena da luta, o resultado e Descansar

**Arquivos:**
- criar:
  - `remake/game/scenes/battle.tscn` e `remake/game/scripts/battle_scene.gd`;
  - `remake/game/ui/battle_result.tscn` e `battle_result.gd`;
  - `remake/game/tests/test_battle_scene.gd`;
- mudar:
  - `remake/tests/shots.py` (o modo `battle`);
  - `remake/game/scripts/digimon_sprite.gd` (tocar a animação de luta pelo nome, com o `battle` do `anim.json`;
    sem ele, a de andar);
  - `remake/game/ui/status_menu.{tscn,gd}` (**Descansar** e **Acordar**);
  - `ui.csv`;
  - `remake/CMakeLists.txt` (`remake_battle_shots`, `display`).

**Consome:** `BattleCore` (tarefa 16); `rest` e `wake`.

- **Cena:**
  - arena 3D com os sprites HD em pé, como na fazenda, e a câmera do mesmo jeito;
  - barras de HP e TP sobre cada lutador; números de dano que sobem (crítico maior);
  - partículas por elemento;
  - o registro das últimas 5 linhas;
  - o relógio;
  - 1×, 2× e 4× (tecla R ou o ombro do controle) e **Pular**.
- **Resultado:** vitória ou derrota; por Digimon, o que mudou (batalhas, vitórias, fama, estresse); a inscrição, o
  prêmio, o título e o rank novo. "Continuar" volta à fazenda.

- [ ] Em `test_battle_scene.gd`:
  - a cena abre com os 2 a 6 lutadores do fixture;
  - em 4× até o fim, a tela de resultado mostra o mesmo que `skip()` daria;
  - o registro recebe os eventos;
  - Pular no meio dá o mesmo resultado;
  - **Descansar** e **Acordar** na ficha, com o botão mudando.
- [ ] Rodar `ctest --preset dev -R remake_godot`. Esperado: FALHA, depois PASSA.
- [ ] **`remake_battle_shots`:** imagens em 1080p em `build/battle/shots/`:
  - o menu;
  - a montagem;
  - a luta em três momentos;
  - o resultado.

  Rodar `ctest --preset dev -R remake_battle_shots`. Esperado: PASSA. Depois, olhar as imagens (o texto cabe, nada
  sai da tela).

#### Task 19: Aceite com janela e notas

**Arquivos:**
- criar:
  - `remake/game/tests/battle_acceptance.gd` e `remake/tests/battle_acceptance.py`;
  - `remake/core/tests/battle_report.cpp` (executável, não é teste);
  - `docs/notes/batalha.md`;
- mudar:
  - `remake/CMakeLists.txt` (`remake_battle_acceptance`, `display`, `RUN_SERIAL`);
  - `docs/plano-remake-hd2d.md` (o item b1 feito, com o link para as notas);
  - `docs/rom-facts.md` (o que faltar).

- [ ] **`battle_acceptance.gd`** (camadas do `battle_layers.gd`; save preparado na pasta de teste, com um Rookie
  forte do fixture, rank 0, na véspera do primeiro título):
  - Continuar;
  - Lutar, o título, o time de 1, a luta em 4× até o fim, o resultado;
  - Descansar até encher;
  - passar ao dia do próximo título e repetir até o rank 2;
  - passar o prazo: o Rookie evolui para o Champion do fixture, em vez de voltar a ovo;
  - fechar, abrir e Continuar: rank, títulos e ficha iguais.
- [ ] Rodar `ctest --preset dev -R remake_battle_acceptance`. Esperado: PASSA.
- [ ] **`battle_report`:** com a camada `base` real, um Rookie da linha do Botamon, nos atributos da espécie,
  treina 6 sessões por dia na instalação da fatia que mais sobe ataque e defesa (pela prévia). Cada dia ele tenta o
  primeiro título aberto a Rookie, com 200 sementes. O relatório diz o primeiro dia com 50 % de vitórias ou mais.
  Sem cobrar número: o resultado vai para as notas.
- [ ] **`docs/notes/batalha.md`:**
  - o que entrou;
  - as regras por origem (verificada, lida, vista, do remake);
  - a tabela da estatística (port contra núcleo) e, se houve, o quanto o remake se afasta;
  - o relatório do `battle_report`;
  - os `Ruling:` do ledger;
  - o que fica para o b2 e o b3.
- [ ] Rodar a suíte inteira: `ctest --preset dev`. Esperado: PASSA, e os longos passam com `-L long`. Depois,
  `python3 -I tools/check_no_game_data.py --staged` antes do commit pedido.
