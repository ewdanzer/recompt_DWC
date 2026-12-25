# Plano: a caça, lutar e escanear (frente c1)

> **Revisão de 2026-12-25:** a captura deixou de ser a corda e passou a ser lutar e escanear, por escolha sua (o
> desenho, "Revisão de 2026-12-25: lutar e escanear"). As tarefas 1 a 13 foram feitas com a corda. As tarefas 15 a 18
> tiram a corda e põem a luta e o scan, e a tarefa 19 toma o lugar da 14. Onde as tarefas antigas falam de laço, corda,
> anel ou puxão, valem as novas.

> **Para quem executa:** use superpowers:executing-plans (ou superpowers:subagent-driven-development), tarefa a
> tarefa. Os passos usam caixas (`- [ ]`).

**Meta:** o remake ganha a caça do original:
- os 16 portões, com a taxa, as aberturas e a noite;
- um campo HD-2D por portão, com os Digimon selvagens das listas do original;
- a mira, o laço e o puxão com as faixas de tensão do original;
- o cartão de memória e o tempo da caça;
- a volta com os capturados, dentro da capacidade;
- a fazenda com vários Digimon.

**Arquitetura:**
- **O extrator** leva a tabela dos portões e as listas de quem vive em cada um para a camada `base` (`hunt.json`,
  formato 6).
- **O núcleo** guarda a sessão de caça (`remake/core/hunt.*`) e a corda (`remake/core/rope.*`):
  - o sorteio dos selvagens e as fichas;
  - o relógio da caça;
  - o cartão;
  - a corda, a 60 passos por segundo, com o analógico como entrada.

  O fim da caça passa os minutos e põe os capturados na fazenda.
- **A ponte** expõe `HuntCore`, criado por `FarmCore.begin_hunt`.
- **A Godot** cuida do resto:
  - a tela dos portões;
  - a cena da caça: campo, andar dos selvagens, tamer, mira, anel e corda;
  - a tela do fim;
  - a fazenda que mostra todos os Digimon.

**Tecnologia:** C++20, CMake, godot-cpp 10.0.1, Godot 4.8.

**Desenho:** [docs/desenho-remake-caca.md](desenho-remake-caca.md), de 2026-12-25. Ele é a autoridade: em conflito,
vale o desenho, salvo as decisões abaixo, que o refinam.

## Restrições globais

- Valem as dos planos anteriores do remake:
  - os testes C++ são executáveis com `CHECK`, registrados como `remake_*`;
  - os que precisam de tela têm o rótulo `display`; os que levam minutos, `long`.
- **Determinismo:** em `remake/core/` não pode haver `time(`, `clock(`, `std::chrono::system_clock`,
  `std::random_device`, `rand(` nem `srand(` (`remake_core_determinism`). `remake/core/` não inclui Godot e não lê
  arquivos.
- **Cada regra no código cita a origem** numa linha de comentário: o endereço do original (os do desenho, seção "O
  que o original faz"), a sonda da tarefa 7, ou "invented: docs/desenho-remake-caca.md".
- **Nenhuma tabela da ROM no repositório.** Os fixtures usam números e nomes inventados. Antes de cada commit:
  `python3 -I tools/check_no_game_data.py --staged`.
- **Textos** em `remake/game/i18n/ui.csv` (inglês e português), sempre por `tr`; os nomes e as descrições dos portões
  vêm da camada `base`.
- **Os testes Godot** nunca usam o `user://save` nem o `user://packs` de quem joga (pastas `user://test_save_<nome>`).
- **A luta não muda:** nenhuma tarefa mexe em `battle.cpp` nem em `events.cpp`. No fim do plano passam, sem mudança,
  `remake_core_titles`, `remake_core_events` e os longos `remake_battle_hits`, `remake_battle_stats` e
  `remake_battle_rewards`.
- **O save fica na versão 4** (`kSaveVersion`): nenhum campo novo no `farm.json`.
- **Commits:** um por marco, só quando o usuário pedir; mensagem em inglês com a linha `Co-Authored-By`.

## Decisões do plano (refinam o desenho)

- **Ids:**
  - portão `gate_<k>`, com k de 0 a 15 na ordem da tabela (o 17º registro, o tutorial, não entra);
  - espécie pelo id da camada `base`; título `title_<n>`, como na camada `titles`.
- **Os textos** contam como `GameText::at`: nome, identificador e descrição são os índices em `+0x00`, `+0x04` e
  `+0x08` do registro. O identificador ("ID:…") não é usado.
- **A estação** é `season(f.clock)` (0 primavera … 3 inverno). A lista de um portão é a de
  `(estação, 2·k + noite)`.
- **A noite** (desenho, "Escolhas do remake"):
  - a fração do dia é `(minuto − 420) / 900`, mais a longitude do portão, em milésimos de volta, módulo 1;
  - é noite quando essa soma cai em `[0,5; 1)`;
  - Dina Plains tem longitude 200, o que dá noite das 11:30 às 19:00 e bate com as três sondas;
  - as outras 15 longitudes ficam em `remake/data/remake/hunt.json`, espalhadas sem repetir.
- **O gerador:**
  - `begin_hunt` consome um `Rng{f.rng}.next()`, que é a semente da sessão;
  - tudo da caça usa o gerador da sessão: sorteio, fichas, puxões do Digimon;
  - a fazenda só muda de novo em `finish_hunt`.
- **A ficha selvagem** (`wild_record`):
  - para HP, TP, ataque, defesa, sabedoria e velocidade, com `n` = `stat_levels` da espécie e a coluna do atributo:
    `stat_table[n] + rng.below(banda)`, com `banda = (stat_table[min(n + 1, 24)] − stat_table[n]) / 2`;
  - o HP é `stat_table[n] + 10 · rng.below(banda / 10)`;
  - uma banda 0 não sorteia;
  - os 5 AP ficam em `range(espécie, AP).min`, como o nascimento: o desenho não leu a regra dos AP de
    `arm9:0x020618E8`;
  - `hp = max_hp`, `tp = max_tp`;
  - a natureza é `rng.below(8)`.
- **Quem chega à fazenda** recebe:
  - a ficha selvagem;
  - os parâmetros de cuidado da espécie;
  - `satiety = care.max_satiety` e `next_hunger = kHungerAfterMeal`;
  - todo o resto em zero (desenho, "O resto da ficha de quem chega").

  A tarefa 7 confere isso no original, e uma diferença vira `Ruling:` e muda a tarefa 8.
- **A corda.** Os números ficam no núcleo, como constantes com a citação, salvo os de calibragem, que vão para
  `hunt.json`:
  - **Tensão**, em milésimos:
    - `t = max(0, puxão) · 900 / 1000 + (arranco ? 400 : 0)`;
    - `puxão = −(analógico · direção do puxão do Digimon)`, em milésimos;
    - o analógico vem em milésimos, com módulo até 1000.
  - **Faixas** (as do original, `ov000:0x0211C994`):

    | Tensão | Faixa | Resistência por passo | HP |
    |---|---|---|---|
    | `t < 250` | folga | +10, até o máximo | — |
    | `250 ≤ t < 500` | puxar | −1 | taxa × 1 |
    | `500 ≤ t ≤ 1000` | forte | −1 | taxa × 2 |
    | `t > 1000` | arrebenta | vai a 0 | — |

    Com a resistência abaixo de 1, a corda arrebenta.
  - **HP:** um acumulador em milionésimos do HP máximo do alvo. A cada passo ele soma `hp_rate` (× 2 no forte), e o
    HP cai a parte inteira de `acc · max_hp / 1 000 000` acumulada.
  - **O puxão do Digimon** (inventado):
    - a direção, em 1/256 de volta, muda a cada 90 a 180 passos;
    - um arranco vem a cada 120 a 240 passos, avisado 30 passos antes, e dura 20 passos.
  - **Por estágio** (inventado, em `hunt.json`): `durability` e `hp_rate`. Os valores iniciais são durability 300 e
    hp_rate 1 400 em todos; a tarefa 12 os calibra para 8 a 15 s.
- **O laço:**
  - o anel vai de 1000 a 0 em 72 passos e recomeça;
  - laça se o anel, ao soltar, está em `[0, janela]`;
  - `janela = max(60, 300 − 2 · distância_dm − velocidade_cm_s / 2)`;
  - alcance de 80 dm.
- **O cartão:** 5 casas e 32 G. Cada capturado ocupa o `size` da espécie.
- **O relógio da caça:**
  - `HuntSession::tick(minutos)`;
  - na Godot, `HuntCore.advance(delta)` com os `minutes_per_second` da fazenda, no máximo 60 minutos por chamada,
    como `FarmCore`.
- **Recusas de entrada** (`HuntRefusal`), nessa ordem: `NoData`, `NoSuchGate`, `Closed`, `TooLate`, `NoMoney`, e na
  ponte `busy`.
  - `TooLate`: `1320 − minuto < 30`.
  - A taxa só é cobrada depois de todas.
- **O fim da caça** (`finish_hunt`), nessa ordem:
  1. Recusas antes de mudar a fazenda, com os códigos de `FinishRefusal`:
     - um índice de `keep` repetido ou fora do cartão: `BadKeep`;
     - `keep` acima da capacidade: `OverCapacity`.
  2. Os minutos da caça no relógio, com as unidades de `away_units(minuto_de_saída, minutos)`, sem a fazenda rodar.
  3. `back_at_base`.
  4. Os mantidos entram no fim da lista, cada um com `guide.see` e um evento `Caught`.

  Os minutos extras da volta são os que a tarefa 7 medir (0 até lá).
- **Na ponte:**
  - `begin_hunt` pausa a fazenda; `finish_hunt` a solta e grava;
  - `save()` durante a caça grava a fazenda como está, com a taxa paga e o relógio parado;
  - `begin_battle`, `begin_event` e `begin_hunt` recusam com `busy` quando há luta, evento ou caça em andamento.
- **A fazenda com vários Digimon:**
  - o `$Digimon` de hoje continua sendo o primeiro da lista;
  - os outros são `DigimonSprite` num nó `Pen`, cada um com o seu caminho;
  - a arte vem do pacote ou do cache, sem extração em segundo plano: a cena da caça já extraiu os capturados, e a
    silhueta fica no lugar se faltar;
  - a ficha mostra `status_menu.digimon_index`;
  - as ações novas `sheet_prev` e `sheet_next` (Q/E, LB/RB) passam ao anterior e ao próximo com a ficha aberta;
  - o clique num Digimon abre a ficha dele.
- **O extrator** passa a `kBaseLayerExtractor = 6` e `RomCache.LAYER_FORMAT = 6`, e `hunt.json` entra em
  `LAYER_FILES`. Sem `hunt.json` não há caça: os portões ficam vazios e a ponte responde `no_data`.

## Onde pode falhar sem que as tarefas peçam (Review Focus)

1. **O jogo fechado no meio da caça** (o `_notification` de `farm.gd` chama `save()`): o save é a fazenda com a taxa
   paga e o relógio de antes da caça, e carregá-lo de novo funciona, sem caça pendurada. Teste na tarefa 9.
2. **Chamadas fora de ordem na ponte**, cada uma recusada sem mudar nada:
   - `finish_hunt` duas vezes, ou com outro `HuntCore`;
   - `capture` sem laço ou com HP acima de 0;
   - `begin_hunt` durante uma luta ou um evento;
   - `begin_battle` durante a caça.

   Teste na tarefa 9.
3. **Uma caça que chega às 22:00:** uma noite só, depois dela os capturados, e o relógio às 07:00 do dia seguinte.
   Teste na tarefa 8.
4. **Ninguém cabe:** um único capturado maior que a capacidade livre. O "Voltar" fica desligado até soltar, e soltar
   todos é permitido. Teste na tarefa 13.
5. **Uma lista vazia** (`count` 0 ou nenhuma entrada, no inverno de algum portão, ou um fixture): o campo fica sem
   selvagens, sem quebrar nada, e a caça pode ser encerrada. Teste na tarefa 4.

---

### Task 1: Os portões e as listas na camada `base`

**Files:**
- Create: `remake/rom/hunt_tables.hpp`, `remake/rom/hunt_tables.cpp`
- Create: `remake/data/schema/hunt.schema.json`
- Modify: `remake/rom/extract_main.cpp` (escreve `data/hunt.json`), `remake/CMakeLists.txt` (fonte e teste)
- Modify: `remake/rom/species_table.hpp:44` (`kBaseLayerExtractor = 6`), `remake/game/scripts/rom_cache.gd`
  (`LAYER_FORMAT = 6`, `"hunt.json"` em `LAYER_FILES`)
- Test: `remake/rom/tests/test_hunt_layer.cpp` (registrado como `remake_hunt_layer`, com a ROM, como
  `remake_battle_layer`)

**Interfaces:**
- Produces:
  - `struct HuntEntry { std::string species; uint32_t weight = 0; };`
  - `struct HuntList { uint32_t count = 0; std::vector<HuntEntry> entries; };`
  - `struct GateEntry { uint32_t index = 0, fee = 0, icon = 0, unlock_kind = 0, unlock_value = 0; std::string name, description, terrain; std::array<std::array<HuntList, 4>, 2> lists; };`,
    com `lists[noite][estação]`;
  - `std::vector<GateEntry> read_gates(const ntr::Rom&, const std::vector<SpeciesEntry>&)`, que dá 16 entradas;
  - `std::string hunt_layer_json(const std::vector<GateEntry>&)`;
  - no JSON: `{"layer": "base", "format": 1, "extractor": 6, "gates": [{"id": "gate_0", "index", "name",
    "description", "terrain", "fee", "icon", "unlock": {"kind": "always"|"rank"|"title"|"password", "value",
    "title"?: "title_46"}, "lists": {"day": [4 × {"count", "entries": [{"species", "weight"}]}], "night": [...]}}]}`.

- [ ] **Step 1: o teste que falha.** Em `test_hunt_layer.cpp`, com a ROM do argumento (sem ela, `return 77`):

```cpp
    const auto gates = rom::read_gates(rom, species);
    CHECK(gates.size() == 16);
    CHECK(gates[0].fee == 0 && gates[0].unlock_kind == 0);                      // Dina Plains, always open
    CHECK(gates[15].fee == 4000 && gates[15].unlock_kind == 1 && gates[15].unlock_value == 8);  // Linka Ruins
    CHECK(gates[3].unlock_kind == 2 && gates[3].unlock_value == 46);            // Boot Jungle, title 46
    CHECK(gates[0].terrain == "Grass" && gates[15].terrain == "Ruins");
    CHECK(gates[0].lists[0][0].count == 12 && gates[0].lists[0][0].entries.size() == 8);  // Dina, day, spring
    CHECK(gates[0].lists[0][0].entries[0].weight == 4);
    for (const auto& g : gates)
        for (const auto& by_season : g.lists)
            for (const auto& l : by_season)
                for (const auto& e : l.entries) CHECK(e.weight >= 1 && e.weight <= 7 && !e.species.empty());
    CHECK(valid("hunt", rom::hunt_layer_json(gates)));
```

  Os números conferidos são os do desenho (lidos na tabela). O teste não grava nada no repositório.
- [ ] **Step 2:** `cmake --build --preset dev --target test_hunt_layer`. Esperado: erro de compilação
  (`read_gates` não existe).
- [ ] **Step 3: implementar `read_gates` e `hunt_layer_json`.**
  - Os portões: `arm9:0x020C9B68`, registros de `0x24` bytes (campos na tabela do desenho), com `Arm9Image`.
  - O terreno: a string C apontada por `+0x20`.
  - As listas: `arm9:0x020CCB04 + 4·(estação + 4·mapa)`, com `mapa = 2·k + noite`. Cada lista é `[count, n,
    n × (species | weight << 12)]`.
  - Os ids das espécies: pelo índice da tabela de espécies.
- [ ] **Step 4:** o esquema `hunt.schema.json`: `gates` com 16 itens, peso de 1 a 7, `kind` no enum, `title` só com
  `kind = "title"`.
- [ ] **Step 5:** `ctest --preset dev -R "remake_hunt_layer|remake_extract"`. Esperado: passa. O `test_extract.py`
  confere que `data/hunt.json` existe e diz `"extractor": 6`.

### Task 2: Os dados da caça no núcleo

**Files:**
- Create: `remake/core/hunt_data.hpp`, `remake/core/hunt_data.cpp`
- Create: `remake/data/remake/hunt.json` (longitudes e cordas, inventados), `remake/data/schema/hunt_rules.schema.json`
- Create: `remake/core/tests/hunt_fixture.hpp` (camada `base` inventada: 3 portões com espécies do
  `growth_species_layer`)
- Test: `remake/core/tests/test_hunt.cpp` (`remake_core_hunt`)

**Interfaces:**
- Consumes: `hunt.json` da tarefa 1; `SpeciesTable`.
- Produces:
  - `enum class Unlock : uint8_t { Always, Rank, Title, Password };`
  - `struct WildEntry { std::string species; uint32_t weight = 0; };`
  - `struct WildList { uint32_t count = 0; std::vector<WildEntry> entries; };`
  - `struct Gate { std::string id, name, description, terrain, title; uint32_t index = 0, fee = 0, icon = 0, value = 0, longitude = 0; Unlock unlock = Unlock::Always; std::array<std::array<WildList, 4>, 2> lists; };`
  - `struct RopeRule { uint32_t durability = 0, hp_rate = 0; };`
  - `class HuntData { public: static std::optional<HuntData> load(std::string_view base, std::string_view rules, const SpeciesTable&, std::string& error); static std::optional<HuntData> load(std::string_view base, const SpeciesTable&, std::string& error); const std::vector<Gate>& gates() const; const RopeRule& rope(uint32_t stage) const; };`
    - a segunda `load` usa o `remake/data/remake/hunt.json` compilado;
    - `rope` é indexada pelo estágio, de 1 a 6; fora disso, a do estágio mais próximo.

- [ ] **Step 1: os testes que falham**, em `test_hunt.cpp`:
  - `load_joins_layers`: com `hunt_base_layer()` do fixture, `gates().size() == 3`, `gates()[0].longitude == 200`,
    `rope(3).durability == 300`.
  - `load_refuses_unknown_species`: a mensagem de erro contém `"gates[1].lists.day[0].entries[0].species: unknown
    species"`.
  - `load_refuses_bad_layer`: um peso 9 recusado com o caminho do esquema.
- [ ] **Step 2:** `cmake --build --preset dev --target test_hunt && ctest --preset dev -R remake_core_hunt`.
  Esperado: falha de compilação.
- [ ] **Step 3: implementar.**
  - `hunt.json` do remake: `{"format": 1, "longitudes": [16 milésimos, o 1º 200], "ropes": [{"stage": 1..6,
    "durability": 300, "hp_rate": 1400}]}`.
  - Junta por índice: a longitude `k` vai para o portão `k`, e um portão sem longitude é recusado.
- [ ] **Step 4:** `ctest --preset dev -R "remake_core_(hunt|schema|determinism)"`. Esperado: passa.

### Task 3: Os portões abertos, a noite, o tempo e a entrada

**Files:**
- Create: `remake/core/hunt.hpp`, `remake/core/hunt.cpp`
- Test: `remake/core/tests/test_hunt.cpp`

**Interfaces:**
- Consumes: `HuntData` (tarefa 2); `Farm`; `season`, `minute_of_day` (`calendar.hpp`).
- Produces:
  - `struct GateView { std::string id; uint32_t index = 0, fee = 0; bool open = false, night = false; Unlock unlock = Unlock::Always; uint32_t value = 0; std::string title; };`
  - `std::vector<GateView> gates(const Farm&, const HuntData&)`;
  - `bool is_night(const Gate&, uint32_t minute_of_day)`;
  - `uint32_t hunt_minutes(uint32_t minute_of_day)`, que dá `min(480, 1320 − m)`, ou 0 fora das 07:00–22:00;
  - `enum class HuntRefusal { None, NoData, NoSuchGate, Closed, TooLate, NoMoney };`
  - `HuntRefusal can_hunt(const Farm&, const HuntData*, std::string_view gate)`;
  - `inline constexpr uint32_t kHuntMinMinutes = 30, kHuntMaxMinutes = 480;`

- [ ] **Step 1: os testes que falham:**
  - `gates_open_by_rank_and_title`: com rank 0, só os de `Always`. Com rank 2, os de rank ≤ 2. Com
    `titles_won = {{"title_46", 0}}`, o de título 46 abre.
  - `night_by_longitude`: com a longitude 200, `is_night` dá `false` às 540 (9:00), `true` às 900 (15:00), `false`
    às 1200 (20:00), `true` às 690 e `false` às 1140.
  - `hunt_minutes_rule`: 540 → 480; 900 → 420; 1200 → 120; 1300 → 20; 1320 → 0.
  - `can_hunt_refusals`, um caso por recusa e nessa ordem:
    - sem dados: `NoData`;
    - `gate_99`: `NoSuchGate`;
    - fechado: `Closed`;
    - às 1300: `TooLate`;
    - dinheiro abaixo da taxa: `NoMoney`;
    - às 540, com o dinheiro: `None`.
- [ ] **Step 2:** rodar `remake_core_hunt`. Esperado: falha de compilação.
- [ ] **Step 3: implementar.** As regras citam:
  - `ov008:0x02114A58` e o tipo de abertura;
  - `ov012:0x02117290` (a taxa);
  - a sonda do tempo (desenho, "O tempo");
  - o desenho, para a noite e para `TooLate`.
- [ ] **Step 4:** `ctest --preset dev -R remake_core_hunt`. Esperado: passa.

### Task 4: O sorteio dos selvagens e a ficha

**Files:**
- Modify: `remake/core/hunt.hpp`, `remake/core/hunt.cpp`
- Test: `remake/core/tests/test_hunt.cpp`

**Interfaces:**
- Consumes: `GrowthData::rules().stat_table`, `Species::stat_levels`, `GrowthData::range`; `Rng`.
- Produces:
  - `inline constexpr uint32_t kPetimonIndex = 19;` (o índice do original);
  - `std::vector<std::string> draw_wild(const WildList&, const SpeciesTable&, Rng&)`, que dá as espécies na ordem de
    criação, com os bandos;
  - `Digimon wild_record(const Species&, const GrowthData&, Rng&)`.

- [ ] **Step 1: os testes que falham:**
  - `weight_caps_copies`, contando as espécies sem as cópias de bando (cada bando é a cópia logo depois da espécie
    que o puxou):
    - uma lista `count 2` com A peso 1 e B peso 1 dá sempre A e B, em 200 sementes;
    - com `count 3`, as três vagas saem, e a terceira repete A ou B (só depois de 100 tentativas).
  - `herds_add_one`: em 200 sementes, sempre `draw_wild(l).size() >= l.count`. O excedente vem só de bandos, e cada
    bando é uma cópia logo depois da espécie que o puxou.
  - `petimon_rare`: uma lista só de Petimon (índice 19) em 1 000 sementes dá entre 5% e 15% de Petimon criados, e
    nunca um bando de Petimon.
  - `empty_list` (Review Focus 5): `count 0` ou nenhuma entrada dá a lista vazia.
  - `wild_record_in_band`: com o `growth_rules_layer` do fixture, cada atributo fica em
    `[stat_table[n], stat_table[n] + banda)`, o HP é múltiplo de 10 acima da base, `hp == max_hp`, os AP estão em
    `range.min` e a natureza está em 0..7.
  - `wild_draw_deterministic`: a mesma semente dá a mesma lista e as mesmas fichas.
- [ ] **Step 2:** rodar. Esperado: falha de compilação.
- [ ] **Step 3: implementar como `ov000:0x021216A4`** (o algoritmo, que a assinatura não determina):

```text
expanded = each entry repeated weight times
used = set(); created = []; tries = 0; slot = 0
while slot < count (count grows by one for each herd):
    i = rng.below(expanded.size()); tries += 1
    if i in used and tries < 100: continue
    used.add(i); species = expanded[i]
    if species is Petimon and rng.below(10) != 7: slot += 1; continue   # the slot is spent
    created.push(species); slot += 1
    if species is not Petimon and rng.below(3) == 0: created.push(species); count += 1; slot += 1
```

  Os comentários citam `ov000:0x021216A4` (canais `0xB4` e `0xB2`) e `arm9:0x020618E8` para a ficha.
- [ ] **Step 4:** `ctest --preset dev -R remake_core_hunt`. Esperado: passa.

### Task 5: A corda

**Files:**
- Create: `remake/core/rope.hpp`, `remake/core/rope.cpp`
- Test: `remake/core/tests/test_rope.cpp` (`remake_core_rope`)

**Interfaces:**
- Produces:
  - `enum class RopeBand : uint8_t { Slack, Pull, Strong, Snap };`
  - `uint32_t lasso_window(uint32_t distance_dm, uint32_t speed_cm_s)`;
  - `bool lasso_hits(uint32_t ring, uint32_t distance_dm, uint32_t speed_cm_s)`;
  - `inline constexpr uint32_t kLassoRangeDm = 80, kRingSteps = 72;`
  - `struct Rope { uint32_t durability = 0, max_durability = 0, hp_rate = 0, hp_acc = 0; uint32_t tug_angle = 0, tug_left = 0, jerk_in = 0, jerk_left = 0; };`
  - `struct RopeStep { uint32_t tension = 0; RopeBand band = RopeBand::Slack; uint32_t damage = 0; bool snapped = false, jerk_warning = false, jerking = false; };`
  - `Rope start_rope(const RopeRule&, Rng&)`;
  - `RopeStep step_rope(Rope&, int32_t stick_x, int32_t stick_y, uint32_t max_hp, Rng&)`. O dano em HP fica para
    quem chama aplicar.
  - `uint32_t tension(int32_t stick_x, int32_t stick_y, uint32_t tug_angle, bool jerking)`.

- [ ] **Step 1: os testes que falham:**
  - `bands_follow_original`, com a tensão forçada:
    - 100 recupera 10 até o máximo;
    - 300 gasta 1 e dá dano × 1;
    - 700 gasta 1 e dá dano × 2;
    - 1001 zera a resistência e dá `snapped`.
  - `durability_runs_out`: com durability 5, cinco passos em 300 arrebentam a corda.
  - `damage_accumulates`: com `hp_rate 1400` e `max_hp 1000`, 1 000 passos em 300 tiram 1 400 de HP somados, e 1 000
    passos em 700 tiram 2 800.
  - `tension_from_stick`: o analógico oposto ao puxão com módulo 1000 dá 900; a 90° dá 0; o mesmo lado dá 0; oposto
    com módulo 500 durante um arranco dá 850.
  - `jerk_is_warned`: os passos com `jerk_warning` são exatamente os 30 antes do primeiro com `jerking`.
  - `lasso_window_rule`: (20 dm, 0) → 260; (80, 0) → 140; (20, 100) → 210; (80, 600) → 60. E `lasso_hits(60, 80,
    600) == true`, `lasso_hits(61, 80, 600) == false`.
- [ ] **Step 2:** rodar. Esperado: falha de compilação.
- [ ] **Step 3: implementar.** A tabela das faixas cita `ov000:0x0211C994`. A tensão, o puxão do Digimon e o laço
  citam o desenho.
- [ ] **Step 4:** `ctest --preset dev -R remake_core_rope`. Esperado: passa.

### Task 6: A sessão de caça

**Files:**
- Modify: `remake/core/hunt.hpp`, `remake/core/hunt.cpp`
- Test: `remake/core/tests/test_hunt.cpp`

**Interfaces:**
- Consumes: as tarefas 3 a 5.
- Produces:
  - `struct Wild { Digimon record; bool caught = false; };`
  - `enum class HuntAction { None, Over, NoSuchWild, Caught, TooStrong, Busy, NotLassoed, NotDown, CardFull };`
  - a classe da sessão:

```cpp
class HuntSession {
public:
    std::string gate;
    bool night = false;
    uint32_t season = 0, left_at = 0, minutes_total = 0, minutes_left = 0, max_stage = 0;
    std::vector<Wild> wild;
    std::vector<uint32_t> card;          // indexes into wild, in capture order
    int32_t target = -1;                 // the lassoed wild, -1 none
    Rope rope;
    uint64_t rng = 0;
    bool over() const;
    uint32_t card_used(const SpeciesTable&) const;  // G
    void tick(uint32_t minutes);
    HuntAction lasso(uint32_t wild, uint32_t ring, uint32_t distance_dm, uint32_t speed_cm_s, bool& hit,
                     const HuntData&);
    RopeStep pull(int32_t stick_x, int32_t stick_y);  // nothing without a target
    void release();
    HuntAction capture(uint32_t wild, const SpeciesTable&);
};
inline constexpr uint32_t kCardSlots = 5, kCardCapacity = 32;
std::optional<HuntSession> begin_hunt(Farm&, const HuntData&, const GrowthData&, std::string_view gate,
                                      HuntRefusal& why);
```

- [ ] **Step 1: os testes que falham:**
  - `begin_charges_and_draws`: às 540 de um dia de primavera, com 1 000 de dinheiro e um portão de taxa 300:
    - `money == 700`;
    - `minutes_total == 480`;
    - o gerador da fazenda andou exatamente um `next()`;
    - os selvagens vêm da lista de dia da primavera.

    Recusado com `NoMoney`, a fazenda fica igual (`==`).
  - `tick_ends_hunt`: `tick(479)` dá `!over()`; `tick(5)` dá `over()` com `minutes_left == 0`; e `lasso` responde
    `Over`.
  - `lasso_rules`:
    - um selvagem acima de `max_stage` dá `TooStrong`;
    - um já capturado, `Caught`;
    - com laço em curso, `Busy`;
    - um erro do anel deixa `target == -1`;
    - um acerto põe `target` e a corda com a resistência do estágio do alvo.
  - `pull_until_down_and_capture`, com o analógico sempre oposto ao puxão e módulo 600 (tensão 540 sem arranco) e
    soltando quando a resistência cai abaixo de 40:
    - o HP do alvo chega a 0;
    - `capture` antes disso dá `NotDown`;
    - depois, `None`, com `card == {alvo}`, `caught`, `target == -1`.
  - `snap_lets_go`: uma tensão acima de 1000 arrebenta a corda: `target == -1` e o HP do alvo fica como estava.
  - `card_limits`: com 5 casas cheias, `CardFull`. Com o G acima de 32 (espécies de `size` 12 no fixture: a terceira
    passa de 32), também `CardFull`.
  - `session_deterministic`: duas sessões com a mesma fazenda e as mesmas chamadas são iguais campo a campo.
- [ ] **Step 2:** rodar. Esperado: falha de compilação.
- [ ] **Step 3: implementar.**
  - `max_stage` é o do rank da fazenda (`rules.ranks`).
  - Um passo de `pull` com `snapped` chama `release()`.
  - O dano de HP sai do `record.hp`, sem passar de 0.
  - As citações: a captura com HP 0 (desenho, "A corda"), o cartão (textos 440–442, 626) e o resto do desenho.
- [ ] **Step 4:** `ctest --preset dev -R remake_core_hunt`. Esperado: passa.

### Task 7: As sondas no original

**Files:**
- Create: `remake/tools/hunt_probe.py` (no estilo de `battle_probe.py`, com `open_base` e `tools/player.py`)
- Create: `docs/notes/caca.md` (o que cada sonda mostrou, sem números da ROM além dos do desenho)

- [ ] **Step 1: `fee_refusal`:**
  - com o dinheiro do tamer (`+0x4D4`) abaixo da taxa de Modular Forest (50) e o portão aberto (rank 1);
  - tocar o portão no globo;
  - esperado: nenhuma entrada no overlay 0 e o dinheiro igual.
- [ ] **Step 2: `spawn_shape`:**
  - em Dina Plains, de dia, na primavera, contar os selvagens criados (o arranjo em `0x02137B00`) em 5 entradas
    com sementes diferentes (`--rtc` diferente);
  - esperado: sempre `count` + bandos, e espécies só da lista.
- [ ] **Step 3: `come_home_after_hunt`:**
  - antes de entrar, anotar o relógio (`0x02112518`), o relógio do estágio e a saciedade de cada Digimon;
  - sair da caça pelo menu depois de um tempo medido;
  - esperado, a conferir: o relógio andou os minutos da caça (mais quantos na volta?), e os contadores receberam
    as unidades como depois de uma luta (`arm9:0x020843CC`).

  Anotar a diferença, se houver, como `Ruling:` para a tarefa 8.
- [ ] **Step 4: `captured_record`:**
  - na caça, escrever HP 0 num selvagem laçado (`+0x58` da ficha), tocar com a mão e encerrar;
  - na fazenda, ler a ficha nova (a lista em `0x0211247C`): saciedade, relógio do estágio, fama, natureza, os AP e
    se o HP chega cheio;
  - comparar com "Quem chega" nas decisões deste plano. Cada diferença vira `Ruling:`.
- [ ] **Step 5:** `docs/notes/caca.md` com cada sonda: o comando, o que se esperava, o que se viu e a regra que fica.
  Os despejos e as imagens ficam em `build/hunt/`.

### Task 8: O fim da caça

**Files:**
- Modify: `remake/core/hunt.hpp`, `remake/core/hunt.cpp`, `remake/core/titles.hpp`, `remake/core/titles.cpp`
  (`clock_away_minutes`), `remake/core/farm.hpp` (`EventKind::Caught`), `remake/core/evolution.hpp`,
  `remake/core/evolution.cpp` (`capacity_taken`)
- Test: `remake/core/tests/test_hunt.cpp`

**Interfaces:**
- Consumes: `HuntSession`; `back_at_base`, `away_units`, `AwayClock` (`titles.hpp`).
- Produces:
  - `void clock_away_minutes(Farm&, uint32_t left_at, uint32_t minutes, AwayClock&)`, como `clock_away` mas em
    minutos;
  - `uint64_t capacity_taken(const Farm&, const GrowthData&)`, a soma dos `size` (a mesma conta do bloqueio por
    capacidade, que passa a usá-la);
  - `uint32_t capacity_of(const Farm&, const GrowthData&)`, o `capacity` do rank;
  - `Digimon arrival(const Digimon& wild, const Species&)`;
  - `enum class FinishRefusal { None, BadKeep, OverCapacity };`
  - `FinishRefusal finish_hunt(Farm&, const GrowthData&, const HuntSession&, const std::vector<uint32_t>& keep, std::vector<Event>& events)`.
    `keep` são as posições no cartão.

- [ ] **Step 1: os testes que falham:**
  - `finish_passes_minutes_and_adds`: uma caça das 540 com 120 minutos jogados e um capturado mantido:
    - o relógio está às 660;
    - os contadores dos Digimon que ficaram receberam as unidades, como `back_at_base`;
    - o novo está no fim da lista, pela regra "Quem chega";
    - `guide.seen` contém a espécie;
    - há um evento `Caught` com o índice novo.
  - `finish_at_22` (Review Focus 3): uma caça das 1200 até o fim:
    - um `DayStarted` e uma noite por Digimon que ficou;
    - o capturado entra depois da noite, com satiety cheia;
    - o relógio está às 07:00 do dia seguinte.
  - `finish_refuses`: `keep` com índice repetido dá `BadKeep`; acima da capacidade, `OverCapacity`. Nos dois casos a
    fazenda fica igual.
  - `release_all`: `keep` vazio passa os minutos e não acrescenta ninguém.
  - `evolution_capacity_unchanged`: o teste de bloqueio por capacidade de `remake_core_evolution` continua passando
    com `capacity_taken`.
- [ ] **Step 2:** rodar. Esperado: falha de compilação.
- [ ] **Step 3: implementar** com o que a tarefa 7 decidiu (os minutos extras, os campos de quem chega) e as
  citações da sonda.
- [ ] **Step 4:** `ctest --preset dev -R "remake_core_(hunt|evolution|titles|events|save)"`. Esperado: tudo passa.

### Task 9: A ponte

**Files:**
- Create: `remake/gdext/hunt_core.hpp`, `remake/gdext/hunt_core.cpp`
- Modify: `remake/gdext/farm_core.hpp`, `remake/gdext/farm_core.cpp` (`set_hunt_json`, `gates`, `begin_hunt`,
  `finish_hunt`, `busy` nas três entradas), `remake/gdext/register_types.cpp`, `remake/CMakeLists.txt`
- Modify: `remake/game/scripts/farm_director.gd` (`core.set_hunt_json(RomCache.layer_path("hunt.json"))` ao lado de
  `set_battle_json`)
- Test: `remake/game/tests/test_hunt_core.gd`, `remake/game/tests/hunt_layers.gd` (camada inventada para a Godot,
  como `battle_layers.gd`)

**Interfaces:**
- Consumes: as tarefas 2 a 8.
- Produces, na Godot:
  - `FarmCore.set_hunt_json(path: String)`.
  - `FarmCore.gates() -> Array`: `[{"id", "name", "description", "terrain", "fee", "open", "night", "unlock",
    "value", "title_name", "minutes"}]`, onde `minutes` é `hunt_minutes` de agora.
  - `FarmCore.can_hunt(gate: String) -> String`: `""` ou `no_data`, `no_such_gate`, `closed`, `too_late`,
    `no_money`, `busy`.
  - `FarmCore.begin_hunt(gate: String) -> HuntCore`: `null` e `last_error` quando recusa. Pausa a fazenda.
  - `FarmCore.finish_hunt(hunt: HuntCore, keep: PackedInt32Array) -> Dictionary`: `{"refusal": "" | "no_hunt" |
    "bad_keep" | "over_capacity", "events": [...], "arrived": [índices]}`. Solta a fazenda e grava.
  - `HuntCore` (Node):
    - `snapshot() -> Dictionary`: `{"gate", "night", "season", "minutes_left", "minutes_total", "over",
      "capacity", "capacity_used", "card_slots", "card_capacity", "card_used", "card": [índice],
      "wild": [{"index", "species", "name", "sprite_base", "stage", "size", "hp", "max_hp", "nature", "caught",
      "too_strong"}], "rope": {"target", "durability", "max_durability", "tension", "band", "tug_x", "tug_y",
      "jerk_warning", "jerking"}}`;
    - `advance(delta: float)`;
    - `tick(minutes: int)`;
    - `lasso_window(distance_dm: int, speed_cm_s: int) -> int`;
    - `lasso(wild: int, ring: int, distance_dm: int, speed_cm_s: int) -> Dictionary`: `{"hit", "refusal"}`;
    - `pull(stick: Vector2) -> Dictionary`: o `RopeStep` mais o HP do alvo e `"down"`;
    - `release()`;
    - `capture(wild: int) -> String`;
    - `is_over() -> bool`.

  As recusas em minúsculas, como os enums.

- [ ] **Step 1: os testes que falham**, em `test_hunt_core.gd`, com `hunt_layers.gd`:
  - `test_gates_listed`: três portões, o primeiro aberto e de dia às 540.
  - `test_begin_pauses_and_charges`: o dinheiro cai a taxa, `core.paused` fica verdadeiro e
    `snapshot()["wild"].size() > 0`.
  - `test_full_capture_and_finish`:
    - `lasso` com anel 0 acerta;
    - 2 000 `pull` com o analógico oposto ao `tug` deixam o HP em 0;
    - `capture` responde `""`;
    - `finish_hunt([0])` aumenta a lista da fazenda em 1, `paused` volta a falso e o `farm.json` foi gravado.
  - `test_out_of_order` (Review Focus 2):
    - o segundo `finish_hunt` dá `no_hunt`;
    - `finish_hunt` com outro `HuntCore` dá `no_hunt`;
    - `capture` sem laço dá `not_lassoed`;
    - `begin_battle` durante a caça dá null com `busy`;
    - `begin_hunt` com uma luta em andamento dá `busy`.
  - `test_save_mid_hunt` (Review Focus 1):
    - `save()` durante a caça;
    - um `FarmCore` novo com `start(dir)` carrega a fazenda com a taxa paga e o relógio de antes da caça;
    - o primeiro core ainda termina a caça.
- [ ] **Step 2:** `cmake --build --preset dev --target dwc_remake`, depois `build/godot/godot --headless --path
  remake/game -s res://tests/run_tests.gd -- test_hunt_core > build/godot/hunt_core.log 2>&1; grep -E
  "FAIL|passed" build/godot/hunt_core.log`. Esperado: FAIL (as classes não existem).
- [ ] **Step 3: implementar** no estilo de `BattleCore`/`begin_battle`:
  - `HuntCore` guarda a sessão, um token e os nomes;
  - `FarmCore` guarda o token da caça em andamento.
- [ ] **Step 4:** a mesma linha. Esperado: `passed`, sem FAIL. Depois `ctest --preset dev -R remake_godot`.

### Task 10: A fazenda com vários Digimon

**Files:**
- Modify: `remake/game/scripts/farm_director.gd` (o `Pen` com os outros sprites, o caminho de cada um,
  `sprite_at(screen_pos) -> int`), `remake/game/scripts/farm.gd` (`open_status(index := -1)`, o clique, `sheet_prev`
  e `sheet_next`), `remake/game/ui/status_menu.gd` (`show_index(i)`, o nome "N de M" no topo da ficha),
  `remake/game/project.godot` (as ações), `remake/game/i18n/ui.csv`
- Test: `remake/game/tests/test_farm_pen.gd`

**Interfaces:**
- Consumes: o snapshot de hoje (`digimon` com vários).
- Produces:
  - `FarmDirector.pen_sprites() -> Array[DigimonSprite]`, o primeiro sendo `$Digimon`;
  - `FarmDirector.sprite_at(pos: Vector2) -> int`, que dá -1 quando não acerta ninguém;
  - `StatusMenu.digimon_index`, que passa a ser o mostrado (`refresh` usa `list[digimon_index]`);
  - as ações `sheet_prev` e `sheet_next`.

- [ ] **Step 1: os testes que falham:**
  - `test_three_digimon_drawn`: com uma fazenda de três Digimon (edição do save do fixture), `pen_sprites().size()
    == 3`, todos visíveis e em posições diferentes depois de 2 s de `_process`.
  - `test_sheet_cycles`: com a ficha aberta no 0, `sheet_next` mostra o 1, depois o 2, depois o 0; `sheet_prev`
    vai do 0 ao 2. O título mostra "2 de 3" em português.
  - `test_feed_goes_to_shown`: com a ficha no 1, Alimentar baixa o estoque e põe comida para o 1 (`food_on_floor`
    do 1 sobe; o do 0 não).
  - `test_click_opens_that_one`: `sprite_at` na posição de tela do sprite 2 dá 2, e o clique abre a ficha do 2.
  - `test_one_digimon_unchanged`: com um Digimon, o comportamento e os testes de hoje
    (`test_farm_director`, `test_farm_core`) seguem iguais.
- [ ] **Step 2:** rodar `-- test_farm_pen`. Esperado: FAIL.
- [ ] **Step 3: implementar.**
  - Cada sprite extra tem o seu `RandomNumberGenerator`, semeado por `"%s|%d" % [espécie, índice]`.
  - O ovo não anda.
  - A arte vem de `ArtPacks` e depois do cache (`ArtPacks.from_cache`), sem extrair; sem ela, a silhueta.
- [ ] **Step 4:** `-- test_farm_pen test_farm_director test_farm_core test_digimon_sprite`. Esperado: `passed`.

### Task 11: A tela dos portões

**Files:**
- Create: `remake/game/ui/gate_menu.tscn`, `remake/game/ui/gate_menu.gd` (`class_name GateMenu`)
- Modify: `remake/game/scenes/farm.tscn` (o botão Caçar no HUD e o `GateMenu`), `remake/game/scripts/farm.gd`
  (`open_hunt()` e a ação `open_hunt`, H ou Y), `remake/game/project.godot`, `remake/game/i18n/ui.csv`
- Test: `remake/game/tests/test_gate_menu.gd`

**Interfaces:**
- Consumes: `FarmCore.gates`, `can_hunt`, `begin_hunt`.
- Produces:
  - `signal hunt_started(hunt: HuntCore, gate: Dictionary)`;
  - `GateMenu.open(core: FarmCore)`;
  - `GateMenu.shown() -> Dictionary`: `{"visible", "rows": [{"id", "name", "fee", "open", "night", "reason"}],
    "selected", "description", "enter_disabled", "refusal"}`.

- [ ] **Step 1: os testes que falham:**
  - `test_rows_and_reasons`: três linhas. O fechado diz "Rank 2 necessário" (ou "Vença: <título>"). A noite
    aparece no aberto quando é noite lá.
  - `test_enter_starts_hunt`: Entrar no primeiro emite `hunt_started`, com o `HuntCore`, e fecha a tela.
  - `test_refusal_shown`: sem dinheiro, Entrar fica desligado e mostra "Dinheiro insuficiente". Às 21:40 mostra
    "Não dá tempo de caçar hoje".
  - `test_controller_only`: cima, baixo, A e B navegam, entram e fecham sem mouse.
- [ ] **Step 2:** rodar `-- test_gate_menu`. Esperado: FAIL.
- [ ] **Step 3: implementar** no estilo do `MatchMenu` (lista à esquerda, descrição e taxa à direita, tema de
  `theme.tres`).
- [ ] **Step 4:** a mesma linha. Esperado: `passed`.

### Task 12: O campo e a cena da caça

**Files:**
- Create: `remake/game/scripts/field_builder.gd` (`class_name FieldBuilder`)
- Create: `remake/game/scenes/hunt.tscn`, `remake/game/scripts/hunt_scene.gd` (`class_name HuntScene`)
- Modify: `remake/game/i18n/ui.csv`, `remake/data/remake/hunt.json` (a calibragem da corda)
- Test: `remake/game/tests/test_hunt_scene.gd`, `remake/game/tests/test_field_builder.gd`

**Interfaces:**
- Consumes: `HuntCore`; `DigimonSprite`; `RomCache`/`ArtPacks` (os sprites dos selvagens, extraídos ao abrir, como
  `_extract_missing`).
- Produces:
  - `FieldBuilder.theme_of(terrain: String) -> String`, um dos 8 temas:
    - `meadow`: Grass, Savanna, Oasis;
    - `forest`: Forest, Jungle;
    - `swamp`: Damp, Sewer;
    - `coast`: Seaside;
    - `rock`: Canyon, Crag;
    - `mine`: Mine, Factory;
    - `snow`: Ice;
    - `heat`: Volcano, Desert, Ruins.
  - `FieldBuilder.build(terrain: String, seed: int, night: bool) -> Node3D`, com o chão de 48 × 32 m, as peças e a
    luz.
  - `HuntScene.start(core: FarmCore, hunt: HuntCore, gate: Dictionary)`.
  - `signal finished(result: Dictionary)`, emitido pela tela do fim (tarefa 13).
  - `HuntScene.shown() -> Dictionary`: `{"theme", "wild_count", "tamer", "target", "aim_refusal", "ring",
    "window", "rope": {...}, "clock", "card", "menu_visible"}`.
  - `HuntScene.input_override`, `{"move": Vector2, "stick": Vector2, "throw": bool, "next_target": bool}` ou
    vazio, para os testes e o aceite; vazio lê os eventos.

- [ ] **Step 1: os testes que falham:**
  - `test_field_themes`: os 16 terrenos dão um dos 8 temas. `build` com a mesma semente dá o mesmo número de peças
    nas mesmas posições.
  - `test_scene_spawns_wild`: depois de `start`, `wild_count` é igual ao snapshot, e os sprites estão dentro do
    campo.
  - `test_aim_nearest_in_front`: com o tamer olhando para +x, o alvo é o selvagem mais perto à frente;
    `next_target` passa ao seguinte. Um alvo acima do rank mostra `aim_refusal == "Forte demais para o seu rank"`.
  - `test_throw_and_pull_capture`, com `input_override`:
    - segurar o arremesso até o anel ficar na janela e soltar;
    - puxar com o analógico oposto ao `tug` (módulo 0,6), soltando abaixo de 40 de resistência;
    - capturar;
    - o cartão tem 1 e o selvagem some do campo.
  - `test_menu_ends_hunt`: Start abre o menu, "Encerrar a caça?" e Sim levam à tela do fim.
  - `test_time_up`: `hunt.tick(minutes_left)` leva à tela do fim sozinha, com "O tempo acabou".
  - `test_rope_calibration`: com um selvagem de cada estágio de 2 a 5 do fixture e a política acima, a captura
    leva de 8 a 15 s simulados (480 a 900 passos). Ajustar `hunt.json` até passar.
- [ ] **Step 2:** rodar `-- test_field_builder test_hunt_scene`. Esperado: FAIL.
- [ ] **Step 3: implementar.**
  - O campo: geometria simples (`BoxMesh`, `CylinderMesh`, `SphereMesh`, `PlaneMesh`) com as cores de cada tema e
    o `post_fx` da fazenda.
  - A câmera segue o tamer como a da fazenda (inclinada, `tilt-shift`).
  - O andar dos selvagens é inventado (desenho, "O andar dos selvagens"), e o assustado foge 2 s.
  - O passo da corda vai no `_physics_process` (60 Hz).
  - O anel e a corda: um `MeshInstance3D` de cilindro fino do tamer ao alvo, com a cor pela faixa.
  - O HUD:
    - o medidor de tensão com as três faixas e o risco;
    - a resistência;
    - o HP do alvo;
    - o relógio da caça;
    - as 5 casas do cartão com o G usado;
    - a vibração do controle no aviso do arranco (`Input.start_joy_vibration`).
- [ ] **Step 4:** a mesma linha. Esperado: `passed`.

### Task 13: O fim da caça e a volta à fazenda

**Files:**
- Create: `remake/game/ui/hunt_end.tscn`, `remake/game/ui/hunt_end.gd` (`class_name HuntEnd`)
- Modify: `remake/game/scripts/hunt_scene.gd` (abre o `HuntEnd`), `remake/game/scripts/farm.gd`
  (`_on_hunt_started`, `_on_hunt_finished`, como os da luta), `remake/game/i18n/ui.csv`
- Test: `remake/game/tests/test_hunt_end.gd`

**Interfaces:**
- Consumes: `FarmCore.finish_hunt`; o snapshot do `HuntCore` (`card`, `capacity`, `capacity_used`).
- Produces:
  - `HuntEnd.open(core: FarmCore, hunt: HuntCore, reason: String)`, onde `reason` é `"time"` ou `"left"`;
  - `HuntEnd.shown() -> Dictionary`: `{"rows": [{"name", "size", "keep"}], "used", "capacity", "fits",
    "back_disabled"}`;
  - `HuntEnd.toggle(row: int)`;
  - `signal finished(result: Dictionary)`.

- [ ] **Step 1: os testes que falham:**
  - `test_all_fit`: dois capturados que cabem. "Voltar" está ligado; ao voltar, a fazenda tem os dois e a cena some.
  - `test_none_fits` (Review Focus 4): um capturado maior que a capacidade livre:
    - `back_disabled` é verdadeiro, com "Solte Digimon até caber";
    - soltar o único liga o "Voltar";
    - ao voltar, a fazenda não muda de tamanho e os minutos passaram.
  - `test_empty_card`: sem capturados, só os minutos e "Voltar".
  - `test_farm_flow`: na `farm.tscn`, `open_hunt`, entrar, encerrar, voltar. A fazenda aparece de novo com a
    câmera dela e `core.paused == false`.
- [ ] **Step 2:** rodar `-- test_hunt_end`. Esperado: FAIL.
- [ ] **Step 3: implementar.** Cada linha mostra o sprite pequeno, o nome, o tamanho em G e um interruptor
  manter/soltar. A barra da capacidade ganha a cor de aviso quando passa.
- [ ] **Step 4:** `-- test_hunt_end test_hunt_scene test_gate_menu test_farm_pen`. Esperado: `passed`. Depois
  `ctest --preset dev -R remake_godot`.

### Task 14: O aceite, as imagens e as notas

**Files:**
- Create: `remake/tests/hunt_acceptance.py`, `remake/game/tests/hunt_acceptance.gd` (no estilo de
  `event_acceptance.*`)
- Modify: `remake/CMakeLists.txt` (`remake_hunt_acceptance`, `display`, `RUN_SERIAL`), `remake/tests/shots.py` e
  `remake/game/tests/battle_shots.gd` ou um `hunt_shots.gd` (as imagens: a tela dos portões, o campo de dia e de
  noite, a corda no forte, o fim da caça, a fazenda com três Digimon)
- Modify: `docs/notes/caca.md`, `docs/plano-remake-hd2d.md` (o item 4 dividido em c1, c2 e c3, com c1 feito)

- [ ] **Step 1: o aceite que falha.** Só pelo controle, a partir do save novo:
  - entrar em Dina Plains;
  - laçar, puxar e capturar um selvagem;
  - encerrar e voltar;
  - conferir que a fazenda tem 2 Digimon;
  - salvar;
  - reabrir pelo título e conferir os 2 de novo e o relógio com os minutos da caça.

  Duas vezes, com o mesmo resultado (determinismo pela semente e pelas entradas gravadas).
- [ ] **Step 2:** `ctest --preset dev -R remake_hunt_acceptance`. Esperado: falha enquanto a cena não tem o
  `input_override` completo. Depois, passa.
- [ ] **Step 3:** as imagens com `ctest --preset dev -R remake_hunt_shots` em `build/hunt/shots`. Olhar cada uma.
- [ ] **Step 4:** a suíte inteira:
  - `ctest --preset dev -LE "long|perf" -j3`;
  - os longos: `ctest --preset dev -R "remake_battle_(hits|stats|rewards)"`.

  Esperado: tudo passa, com os testes que pedem a ROM rodando e o `remake_godot` sem FAIL.
- [ ] **Step 5:** as notas. Em `docs/notes/caca.md`:
  - as sondas;
  - as regras inventadas e os números calibrados;
  - os `Ruling:`.

  O plano HD-2D aponta a c2 (a luta de treino) como a próxima.


### Task 14: (substituída pela tarefa 19)

A captura mudou antes do aceite: o aceite, as imagens e as notas vão para a tarefa 19, com a luta e o scan.

### Task 15: A luta e o scan no núcleo (sai a corda)

**Files:**
- Modify: `remake/core/hunt.hpp`, `remake/core/hunt.cpp`, `remake/core/hunt_data.hpp`, `remake/core/hunt_data.cpp`
- Modify: `remake/data/remake/hunt.json` e `remake/data/schema/hunt_rules.schema.json` (sem `ropes`), `remake/CMakeLists.txt`
- Delete: `remake/core/rope.hpp`, `remake/core/rope.cpp`, `remake/core/tests/test_rope.cpp`
- Test: `remake/core/tests/test_hunt.cpp`, `remake/core/tests/hunt_fixture.hpp`

**Interfaces:**
- Consumes: `player_side` (`titles.hpp`), `Battle::start`, `BattleSetup`, `BattleResult`, `BattleData` (`free_field`,
  `free_kind` e os dados de luta por espécie).
- Produces:
  - `inline constexpr uint32_t kFightMinutes = 10, kReachDm = 40;`
  - `bool can_fight(const Digimon&, const BattleData&)`: nem ovo nem espécie sem dados de luta.
  - `std::vector<uint32_t> partners(const Farm&, const BattleData&)`: os índices que podem lutar, em ordem.
  - `HuntRefusal` ganha `NoPartner`, depois de `NoMoney`. `can_hunt(const Farm&, const HuntData*, const BattleData*,
    std::string_view gate, int32_t partner)` e `begin_hunt(Farm&, const HuntData&, const GrowthData&, const BattleData&,
    std::string_view gate, int32_t partner, HuntRefusal&)`, com `partner == -1` valendo o primeiro de `partners`.
  - `HuntSession` perde `target` e `rope`. Ganha `int32_t partner`, `uint32_t partner_tp` e `bool partner_down`.
    Um selvagem caído é o que tem `record.hp == 0`.
  - `enum class HuntAction { None, Over, NoSuchWild, Caught, TooStrong, Down, NoFight, NoPartner, PartnerDown, NotDown,
    CardFull }`.
  - `std::optional<BattleSetup> HuntSession::fight(uint32_t wild, const Farm&, const BattleData&, HuntAction& why)`:
    - recusas na ordem `Over`, `NoSuchWild`, `Caught`, `TooStrong`, `Down`, `NoFight`, `NoPartner`, `PartnerDown`;
    - o lado 0 é `player_side` do parceiro, com `tp = partner_tp`, e o lado 1 é o selvagem com o HP que tem;
    - a semente é um `next()` do gerador da sessão, e o campo e o tipo são os das lutas livres.
  - `void HuntSession::end_fight(uint32_t wild, const BattleResult&, uint32_t wild_hp)`:
    - o HP do selvagem vira `wild_hp`, e o `partner_tp` vem do fim da luta;
    - perdida, sem tempo esgotado: `partner_down = true`;
    - depois, `tick(kFightMinutes)`.
  - `HuntAction HuntSession::scan(uint32_t wild, const SpeciesTable&, const BattleData&)`:
    - recusas `Over`, `NoSuchWild`, `Caught`, `TooStrong`, `NotDown` (de pé e pode lutar) e `CardFull`;
    - aceito, o selvagem vai para o cartão.
  - `capture`, `lasso`, `pull` e `release` saem. `HuntData` perde `rope()`.

- [ ] **Step 1: os testes que falham** (`test_hunt.cpp`; os de corda saem):
  - `partners_skip_eggs_and_babies`: numa fazenda com Digitama, Botamon e Koromon, só o Koromon é parceiro.
  - `begin_needs_a_partner`: uma fazenda só com o Botamon é recusada com `NoPartner`, e o dinheiro não muda. Com o
    Koromon, `partner == 1` e `partner_tp` é o TP dele.
  - `fight_refusals`: `TooStrong` acima do rank; `NoFight` num Bebê selvagem; `Down` num caído; `PartnerDown` depois de
    uma derrota; `Caught` num escaneado.
  - `fight_setup`: 1 contra 1, o parceiro com o HP cheio e o TP da sessão, o selvagem com o HP que tem. Duas sessões
    iguais dão setups iguais, e a semente avança o gerador da sessão.
  - `fight_won_then_scan`: um parceiro forte vence (`Battle::start(...)->run_to_end()`). `end_fight` deixa o selvagem
    com HP 0, e os minutos caem 10. `scan` o põe no cartão, e um segundo `scan` dá `Caught`.
  - `fight_lost`: um parceiro fraco perde, `partner_down` fica verdadeiro, e a próxima luta é `PartnerDown`.
  - `scan_refusals`: `NotDown` num selvagem de pé; um Bebê selvagem é escaneado sem luta; `CardFull` com o cartão cheio.
- [ ] **Step 2:** `cmake --build --preset dev && ctest --preset dev -R "remake_core_hunt"`. Esperado: falha (não
  compila).
- [ ] **Step 3: implementar.** Remover a corda dos dados, do esquema e do CMake.
- [ ] **Step 4:** `ctest --preset dev -R "remake_core_(hunt|determinism|save|evolution|titles)"`. Esperado: passa.

### Task 16: A ponte da luta e do scan

**Files:**
- Modify: `remake/gdext/hunt_core.hpp`, `remake/gdext/hunt_core.cpp`, `remake/gdext/farm_core.hpp`,
  `remake/gdext/farm_core.cpp`
- Test: `remake/game/tests/test_hunt_core.gd`

**Interfaces:**
- Consumes: a tarefa 15; `BattleCore::setup(data, rules, setup, offer, token, labels, error)`.
- Produces:
  - `HuntCore.fight(wild: int) -> BattleCore`, ou `null` com `last_refusal()` (`over`, `no_such_wild`, `caught`,
    `too_strong`, `down`, `no_fight`, `no_partner`, `partner_down`, `busy` com uma luta aberta). A offer da luta é
    `"hunt"`.
  - `HuntCore.finish_fight(battle: BattleCore) -> {"refusal", "won", "time_up", "wild", "wild_hp", "partner_down"}`.
    A recusa `no_fight` vale para uma luta que não é a aberta.
  - `HuntCore.scan(wild: int) -> String`: a recusa, ou `""`.
  - `HuntCore.action(wild: int) -> {"fight": String, "scan": String}`: o que A faria, sem fazer.
  - O snapshot perde `rope` e ganha:
    - `partner`: `{index, species, name, sprite_base, tp, down}`;
    - em cada selvagem, `down` e `can_fight`;
    - `fighting`.
  - `FarmCore.partners() -> Array`, com `{index, name, species, sprite_base}`.
  - `FarmCore.can_hunt(gate, partner := -1)` e `FarmCore.begin_hunt(gate, partner := -1)`. Ambos ganham a recusa
    `no_partner`.
- [ ] **Step 1: os testes que falham** (`test_hunt_core.gd`; o puxão sai):
  - `test_partner_listed`: `partners()` traz o Koromon. Uma fazenda só com o Botamon dá `can_hunt == "no_partner"`.
  - `test_fight_and_scan`:
    - com um Koromon forte (atributos 999), `fight(0)` dá um `BattleCore`;
    - `skip()` e `finish_fight` dão `won`, `wild_hp == 0` e `snapshot().wild[0].down`;
    - `scan(0) == ""` e o cartão fica `[0]`.
  - `test_out_of_order`:
    - `finish_fight` com uma luta de outra caça dá `no_fight`;
    - `fight` com uma luta aberta dá `busy`;
    - `scan` num selvagem de pé dá `not_down`.
  - Os testes que já existem (portões, entrada, salvar no meio da caça) continuam.
- [ ] **Step 2:** `cmake --build --preset dev --target dwc_remake` e `-- test_hunt_core`. Esperado: FAIL.
- [ ] **Step 3: implementar.**
- [ ] **Step 4:** `-- test_hunt_core test_gate_menu test_hunt_end`. Esperado: `passed` em `test_hunt_core`; os outros
  dois são ajustados nas tarefas 17 e 19.

### Task 17: Os portões com o parceiro

**Files:**
- Modify: `remake/game/ui/gate_menu.gd`, `remake/game/ui/gate_menu.tscn`, `remake/game/i18n/ui.csv`
- Test: `remake/game/tests/test_gate_menu.gd`

**Interfaces:**
- Consumes: `FarmCore.partners`, `can_hunt` e `begin_hunt` com o parceiro.
- Produces:
  - `GateMenu.shown()` ganha `partner` (o nome) e `partners` (quantos).
  - `GateMenu.next_partner()`: o botão Parceiro passa ao próximo, com A ou um clique.
- [ ] **Step 1: os testes que falham:**
  - `test_partner_shown`: com dois que lutam, o primeiro aparece, e `next_partner` passa ao segundo. Entrar leva o
    escolhido (o `partner.index` do snapshot da caça).
  - `test_no_partner`: com só o Botamon, Entrar fica desligado, com "Nenhum dos seus Digimon pode lutar ainda".
- [ ] **Step 2:** `-- test_gate_menu`. Esperado: FAIL.
- [ ] **Step 3: implementar.** O botão fica no Footer, à esquerda de Entrar.
- [ ] **Step 4:** a mesma linha. Esperado: `passed`.

### Task 18: A cena: lutar e escanear

**Files:**
- Modify: `remake/game/scripts/hunt_scene.gd`, `remake/game/scenes/hunt.tscn`, `remake/game/scripts/battle_scene.gd`,
  `remake/game/i18n/ui.csv`
- Test: `remake/game/tests/test_hunt_scene.gd`

**Interfaces:**
- Consumes: a tarefa 16; `BattleScene`.
- Produces:
  - O `input_override` da cena passa a ser `{"move": Vector2, "act": bool, "next_target": bool}`.
  - `HuntScene.shown()` perde `ring`, `window`, `holding` e `rope`. Ganha:
    - `action`: `"fight"`, `"scan"` ou `""`, o que A faria agora;
    - `action_refusal`: o texto quando A não pode;
    - `partner`: o snapshot do parceiro;
    - `fight_open` e `scanning`.
  - `HuntScene.fight_scene() -> BattleScene`: a luta aberta, para os testes e o aceite.
  - `BattleScene.start_hunt_fight(hunt: HuntCore, battle: BattleCore)`:
    - a luta da caça, sem Rever;
    - no fim, `hunt.finish_fight` e o resultado com "Escaneie <nome>!", "Seu parceiro precisa descansar" ou
      "Ele fugiu";
    - Continuar envia `finished`.
- [ ] **Step 1: os testes que falham** (os de arremesso, puxão e calibragem saem):
  - `test_aim_nearest_in_front` continua. O alvo forte demais mostra `action_refusal == "Forte demais para o seu rank"`.
  - `test_fight_then_scan`:
    - com um Koromon forte, A no alvo a 3 m abre a luta, e o campo fica escondido;
    - `skip` e Continuar voltam ao campo, com o selvagem caído;
    - A de novo escaneia: depois de 1 s (60 passos), o cartão tem 1 e o selvagem some.
  - `test_partner_falls`:
    - com um Koromon fraco contra um selvagem forte, a luta é perdida;
    - `partner.down` fica verdadeiro, e `action_refusal == "Seu parceiro precisa descansar"` num selvagem de pé.
  - `test_partner_follows`: andar 3 s para +x deixa o parceiro atrás do tamer, a menos de 2,5 m.
  - `test_menu_ends_hunt`, `test_time_up`, `test_scared_one_leaves_the_corner` e `test_scene_spawns_wild` continuam.
- [ ] **Step 2:** `-- test_hunt_scene`. Esperado: FAIL.
- [ ] **Step 3: implementar.**
  - O parceiro é um `DigimonSprite` que segue o tamer a 1,5 m.
  - A luta abre a `battle.tscn` sobre o campo, que fica escondido, e o relógio da caça para durante ela.
  - O scan é um anel de luz que sobe pelo selvagem.
  - O HUD fica com o alvo (nome, HP, caído), o parceiro (nome e "precisa descansar"), o relógio e o cartão.
- [ ] **Step 4:** `-- test_hunt_scene test_hunt_end test_gate_menu test_farm_pen`, depois
  `ctest --preset dev -R remake_godot`. Esperado: `passed`.

### Task 19: O aceite, as imagens e as notas

**Files:**
- Modify: `remake/game/tests/hunt_acceptance.gd`, `remake/tests/hunt_acceptance.py`, `remake/game/tests/hunt_shots.gd`,
  `remake/tests/shots.py`, `remake/game/tests/test_hunt_end.gd` (os capturados por luta e scan)
- Modify: `docs/notes/caca.md`, `docs/plano-remake-hd2d.md` (o item 4 dividido em c1, c2 e c3, com c1 feito)

- [ ] **Step 1: o aceite** (`remake_hunt_acceptance`, duas passadas iguais), só pelo controle e pelos movimentos
  gravados:
  - do save novo com o Digimon feito Koromon forte;
  - o parceiro na tela dos portões e Entrar em Dina Plains;
  - andar até um selvagem, lutar (A), Pular (o ombro) e Continuar, e escanear (A);
  - encerrar e voltar;
  - a fazenda com 2 Digimon e o relógio com os minutos da caça, de novo depois de reabrir pelo título.
- [ ] **Step 2:** as imagens (`remake_hunt_shots`): os portões com o parceiro, o campo de dia, a luta, o selvagem
  caído, o scan, o fim da caça, o campo de noite e a fazenda com três. Olhar cada uma.
- [ ] **Step 3:** a suíte inteira, `ctest --preset dev -LE "long|perf" -j3`, e os longos,
  `ctest --preset dev -R "remake_battle_(hits|stats|rewards)"`. Esperado: tudo passa.
- [ ] **Step 4:** as notas: as sondas, a revisão (por que a corda saiu), as regras inventadas e os `Ruling:`.
