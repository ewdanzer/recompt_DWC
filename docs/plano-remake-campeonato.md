# Plano: eliminatórias, campeonato e o final (frente b3)

> **Para quem executa:** use superpowers:executing-plans (ou superpowers:subagent-driven-development), tarefa a
> tarefa. Os passos usam caixas (`- [ ]`).

**Meta:** o remake ganha as eliminatórias e o campeonato do original:
- o dia e a classificação para entrar;
- as rodadas com o adversário sorteado;
- as recompensas e a recuperação entre as rodadas;
- o prêmio, a classificação e o rank 8;
- o final com parabéns e créditos.

**Arquitetura:**
- **O extrator** leva os dois eventos e os registros 71 a 98 da tabela de adversários para a camada `base`.
- **O núcleo** (`remake/core/events.*`) guarda uma corrida de evento (`EventRun`). Ele monta cada rodada como um
  `BattleSetup` comum, fecha cada rodada (recompensas, recuperação, minutos) e fecha o evento uma vez (ferimento em
  casa, prêmio, classificação, rank, volta à base).
- **A ponte** (`FarmCore`) expõe a corrida.
- **A Godot** encadeia as rodadas na cena da luta, com a tela entre as rodadas, e mostra o final.

**Tecnologia:** C++20, CMake, godot-cpp 10.0.1, Godot 4.8.

**Desenho:** [docs/desenho-remake-campeonato.md](desenho-remake-campeonato.md), de 2026-12-25. Ele é a autoridade: em
conflito, vale o desenho, salvo as decisões abaixo, que o refinam.

## Restrições globais

- Valem as dos planos anteriores do remake:
  - os testes C++ são executáveis com `CHECK`, registrados como `remake_*`;
  - os que precisam de tela têm o rótulo `display`; os que levam minutos, `long`.
- **Determinismo:** em `remake/core/` não pode haver `time(`, `clock(`, `std::chrono::system_clock`,
  `std::random_device`, `rand(` nem `srand(` (`remake_core_determinism`). `remake/core/` não inclui Godot e não lê
  arquivos.
- **Cada regra no código cita a origem** numa linha de comentário: o endereço do original (os do desenho, seção "O
  que o original faz") ou "invented: docs/desenho-remake-campeonato.md".
- **Nenhuma tabela da ROM no repositório.** Os fixtures usam números e nomes inventados. Antes de cada commit:
  `python3 -I tools/check_no_game_data.py --staged`.
- **Textos** em `remake/game/i18n/ui.csv` (português e inglês), sempre por `tr`.
- **Os testes Godot** nunca usam o `user://save` nem o `user://packs` de quem joga (pastas `user://test_save_<nome>`).
- **A luta de uma rodada é a do b1:** nenhuma tarefa muda `battle.cpp`. No fim do plano passam, sem mudança, os longos
  `remake_battle_hits`, `remake_battle_stats` e `remake_battle_rewards`.
- **Commits:** um por marco, só quando o usuário pedir; mensagem em inglês com a linha `Co-Authored-By`.

## Decisões do plano (refinam o desenho)

- **Ids:** `event_qualifiers` e `event_championship`. O id da oferta é o do evento, como `title_N` nos títulos.
  `EventData::index` é o `+0xCE8` do original: 0 eliminatórias, 1 campeonato.
- **Os textos** contam como `GameText::at` (o `text.at` do extrator):
  - nome do evento: 799 + índice; regra: 801 + índice;
  - nome de cada time: o u32 `+0x0C` do registro da tabela de adversários (874 a 901).
- **A fama** usa o `fame_for(0, round)` que já existe, com `setup.kind = 0` e `setup.round = índice do evento` (o
  `+0xCE8` do original; o nome do campo vem do b1).
- **O sorteio do adversário** consome o gerador da fazenda: `Rng{f.rng}.below(times)` em `prepare_round`. Depois dele,
  a semente da luta é espiada (`Rng{peek}.next()`) e consumida em `finish_round`, como `prepare`/`finish` fazem.
- **O campo** é 10 nas duas lutas de evento: `ov010:0x02118B00` escreve 10 no campo da ficha da luta (`+0xFCBC`,
  o `+0x10` da ficha em `+0xFCAC`) quando o tipo é 0. Na luta livre (tipo 2), o mesmo endereço recebe um campo
  sorteado de 0 a 10, sem 6, 8, 9 e 10; por isso é o campo da luta. O `+0x10` do registro do evento (6 e 3) não é lido.
- **O tempo do evento.** `come_home` se divide em duas partes:
  - o relógio da luta (`advance` + `away_units`), que cada rodada faz;
  - a passada da base (`pass_away` com as unidades, as noites dos dias que começaram e `grow_minute`), que o fim do
    evento faz uma vez.

  `come_home(f, growth, ticks)` vira a composição das duas e dá os mesmos eventos de hoje (`remake_core_titles` e
  `remake_battle_rewards` não mudam).
- **O save durante o evento.** `FarmCore` guarda uma cópia da fazenda de antes do evento. `save()` com um evento em
  andamento grava essa cópia; o fim do evento grava a fazenda nova.
- **Abandonar** uma rodada (`abandon_battle` com o `BattleCore` da rodada) é desistir: `end_event` sem a rodada.
- **Rever:** cada `finish_round` põe a rodada como a última luta. Rever só aparece no resultado do fim do evento (a
  última rodada), nunca na tela entre as rodadas.
- **Códigos novos:**
  - recusa de entrada `not_qualified`;
  - erros da ponte `no_event` (não há evento em andamento ou ele acabou) e `busy` (já há luta ou evento);
  - evento do registro `qualified`, com `outcome` = a classificação nova.
- **O extrator** passa a `kBaseLayerExtractor = 5` e `RomCache.LAYER_FORMAT = 5`, para quem joga extrair de novo.
  `"events"` é opcional na camada `titles`: sem ele não há evento (os fixtures antigos continuam valendo).

## Onde pode falhar sem que as tarefas peçam (Review Focus)

1. **O jogo fechado no meio do evento** (o `_notification` de `farm.gd` chama `save()`): o save deve ser a fazenda de
   antes da inscrição, não uma fazenda com o relógio adiantado e sem a volta à base. Teste na tarefa 6.
2. **Chamadas fora de ordem na ponte:**
   - `finish_round` duas vezes, ou com o `BattleCore` errado;
   - `next_round` com o evento acabado;
   - `begin_event` com uma luta ou um evento em andamento;
   - `begin_battle` durante um evento.

   Cada uma é recusada, sem mudar nada. Teste na tarefa 6.
3. **As rodadas passam das 22:00 ou da meia-noite:** uma noite só no fim, e o relógio certo. Teste na tarefa 5.
4. **Um save v4 com classificação fora de 0 a 3:** o esquema recusa, e a tabela de carga trata como save estragado.
   Teste na tarefa 3.
5. **Um Digimon que cai numa rodada vencida pelo time** segue na seguinte com HP 1 mais a recuperação, sem quebrar
   nada. Teste na tarefa 5.

---

### Task 1: Os eventos na camada `base`

**Files:**
- Modify: `remake/rom/battle_tables.hpp` (structs `EventTeamEntry`, `EventEntry`; `TitleTables::events`)
- Modify: `remake/rom/battle_tables.cpp` (`read_titles`, `titles_layer_json`)
- Modify: `remake/rom/species_table.hpp:44` (`kBaseLayerExtractor = 5`), `remake/game/scripts/rom_cache.gd`
  (`LAYER_FORMAT = 5`)
- Modify: `remake/data/schema/titles.schema.json` (`events`, opcional)
- Test: `remake/rom/tests/test_battle_layer.cpp`

**Interfaces:**
- Produces:
  - `struct EventTeamEntry { uint32_t record = 0; std::string name; std::vector<Member> team; }` (`Member` é o tipo
    de `TitleEntry::team`);
  - `struct EventEntry { uint32_t index = 0, prize = 0, field = 0; std::string name, rule; std::vector<std::vector<EventTeamEntry>> rounds; }`;
  - `TitleTables::events` (2 entradas, eliminatórias e depois campeonato);
  - no JSON, `"events": [{"id", "index", "name", "rule", "prize", "field", "kind": 0, "team_size": 3,
    "rounds": [{"teams": [{"name", "team": [membro...]}]}]}]`.

- [ ] **Step 1: o teste que falha.** Em `test_battle_layer.cpp`, depois do bloco dos títulos:

```cpp
    // the qualifiers and the championship (docs/desenho-remake-campeonato.md, "Os eventos")
    CHECK(titles.events.size() == 2);
    if (titles.events.size() == 2) {
        const EventEntry& q = titles.events[0];
        const EventEntry& c = titles.events[1];
        const auto sizes = [](const EventEntry& e) {
            std::vector<size_t> n;
            for (const auto& r : e.rounds) n.push_back(r.size());
            return n;
        };
        CHECK(q.index == 0 && q.prize == 50000 && sizes(q) == (std::vector<size_t>{6, 6, 4}) && q.field == 10);
        CHECK(c.index == 1 && c.prize == 300000 && sizes(c) == (std::vector<size_t>{4, 3, 2, 2, 1}) && c.field == 10);
        CHECK(q.name == text.at(799) && c.name == text.at(800) && q.rule == text.at(801));
        CHECK(q.rounds[0][0].record == 71 && c.rounds[4][0].record == 98 && c.rounds[4][0].name == text.at(901));
        CHECK(std::all_of(q.rounds.begin(), q.rounds.end(), [](const auto& r) {
            return std::all_of(r.begin(), r.end(), [](const EventTeamEntry& t) { return t.team.size() == 3; });
        }));
    }
```

- [ ] **Step 2: rodar e ver falhar.**
  - Run: `cmake --build --preset dev --target test_battle_layer && ctest --preset dev -R remake_battle_layer --output-on-failure`
  - Expected: falha de compilação (`events` não existe).
- [ ] **Step 3: `read_titles` lê os eventos.**
  - Registros: `kEventRecords = {0x020AA210, 0x020AA200}`, `0x14` bytes. `+0x00` byte rodadas, `+0x04` prêmio, `+0x0C`
    a lista (8 bytes por rodada, o byte `+0` é a quantidade). O campo é a constante 10 (`ov010:0x02118B00`).
  - Os times saem da tabela de adversários a partir do registro 71 (`kFirstEventRecord`), em sequência, com as
    quantidades da lista. O ponteiro da lista aponta para a BSS, então não é seguido.
  - Membros: como os dos títulos (`member_of`, pulando o modelo de espécie 228).
  - Erro (`std::runtime_error`) se as rodadas não forem 3 e 5, ou se o último registro passar de 98.
  - Cite `arm9:0x020AA210`, `arm9:0x020AA200`, `arm9:0x0209A058` e `ov010:0x02118518`.
- [ ] **Step 4: `titles_layer_json` escreve `"events"`**, com o formato das Interfaces e os ids da decisão. O
  esquema `titles.schema.json` ganha `events` opcional, com `rounds` de 1 a 5 e de 1 a 6 times por rodada. As
  constantes do extrator vão a 5.
- [ ] **Step 5: rodar e ver passar.**
  - Run: `ctest --preset dev -R "remake_battle_layer|remake_extract" --output-on-failure`
  - Expected: passa (o documento valida no esquema).

### Task 2: Os eventos no `BattleData` e no fixture

**Files:**
- Modify: `remake/core/battle_data.hpp`, `remake/core/battle_data.cpp`
- Modify: `remake/core/tests/battle_fixture.hpp` (`titles_layer()` ganha dois eventos inventados)
- Modify: `remake/game/tests/battle_layers.gd` (`titles_layer()` igual)
- Test: `remake/core/tests/test_battle_data.cpp`

**Interfaces:**
- Consumes: o JSON da tarefa 1.
- Produces:
  - `struct EventTeam { std::string name; std::vector<TeamMember> team; }`;
  - `struct EventData { std::string id, name, rule; uint32_t index = 0, prize = 0, field = 0, kind = 0, team_size = 3; std::vector<std::vector<EventTeam>> rounds; }`;
  - `const std::vector<EventData>& BattleData::events() const`;
  - `const EventData* BattleData::event(std::string_view id) const`.

- [ ] **Step 1: o fixture.** Os dois eventos inventados entram no `titles_layer()`.
  - `event_qualifiers`: índice 0, prêmio 5 000, campo 1, rodadas de 2, 2 e 1 times.
  - `event_championship`: índice 1, prêmio 30 000, campo 2, rodadas de 2, 1, 1, 1 e 1 times.
  - Os times usam as espécies de `kBattleSpecies`, com nomes inventados ("Team A1"…). O mesmo vai para
    `battle_layers.gd`.
- [ ] **Step 2: o teste que falha**, `test_events_load` em `test_battle_data.cpp`:
  - `d.events().size() == 2`;
  - `d.event("event_championship")->rounds.size() == 5`;
  - `d.event("event_qualifiers")->rounds[0].size() == 2`;
  - `d.event("nope") == nullptr`.

  E três recusas de `load`, com a mensagem que aponta o caminho:
  - um time de espécie desconhecida (`"titles: events[0].rounds[0].teams[0].team[0].species: unknown species …"`);
  - um evento sem rodadas;
  - ids repetidos.

  E: uma camada sem `"events"` carrega com `events().empty()`.
- [ ] **Step 3: rodar e ver falhar.**
  - Run: `cmake --build --preset dev --target test_battle_data && build/dev/remake/test_battle_data`
  - Expected: falha de compilação.
- [ ] **Step 4: `BattleData::load` lê `"events"`**, com as mesmas checagens dos times dos títulos.
- [ ] **Step 5: rodar e ver passar.**
  - Run: `ctest --preset dev -R "remake_core_battle_data|remake_core_titles|remake_core_battle$" --output-on-failure`
  - Expected: passam.

### Task 3: A classificação na fazenda e o save v4

**Files:**
- Modify: `remake/core/farm.hpp` (`Farm::classification`, `EventKind::Qualified`)
- Modify: `remake/core/farm_json.cpp`, `remake/core/save.hpp`, `remake/core/save.cpp` (v3 → v4)
- Modify: `remake/data/schema/farm.schema.json`, `remake/data/schema/save.schema.json` (o que cada um define)
- Test: `remake/core/tests/test_save.cpp`, `remake/core/tests/test_farm_json.cpp`

**Interfaces:**
- Produces:
  - `uint32_t Farm::classification = 0;` (0 a 3; `*(estado + 4) + 0x4D8`);
  - `EventKind::Qualified` (`outcome` = a classificação nova);
  - `kSaveVersion == 4`.

- [ ] **Step 1: os testes que falham.**
  - `test_farm_json`: o vaivém de uma fazenda com `classification = 2`.
  - `test_save`:
    - `test_v3_to_v4`: um save v3 com `rank: 5` migra para `classification: 1`, e um com `rank: 3`, para `0`;
    - um v4 com `classification: 4` é `Invalid` (o esquema limita a 0–3).
- [ ] **Step 2: rodar e ver falhar.**
  - Run: `cmake --build --preset dev --target test_save test_farm_json && build/dev/remake/test_save; build/dev/remake/test_farm_json`
  - Expected: falha de compilação.
- [ ] **Step 3: implementar.**
  - O campo e o JSON (`"classification"`).
  - O esquema com `minimum` 0 e `maximum` 3.
  - `v3_to_v4`: `classification = rank >= 4 ? 1 : 0` (invented: docs/desenho-remake-campeonato.md, "Save v4"), na
    cadeia `{3, v3_to_v4}`. O comentário do topo de `save.hpp` ganha a v4.
- [ ] **Step 4: rodar e ver passar.**
  - Run: `ctest --preset dev -R "remake_core_save|remake_core_farm_json|remake_save" --output-on-failure`
  - Expected: passam.

### Task 4: A oferta do dia, a inscrição e a classificação pelos títulos

**Files:**
- Create: `remake/core/events.hpp` (constantes e, na tarefa 5, a corrida)
- Modify: `remake/core/titles.hpp`, `remake/core/titles.cpp`
- Create: `remake/core/tests/test_events.cpp`; Modify: `remake/CMakeLists.txt` (`test_events`, ctest
  `remake_core_events`)
- Test: `remake/core/tests/test_titles.cpp`

**Interfaces:**
- Consumes: tarefas 2 e 3.
- Produces (em `events.hpp`):
  - `kEventSeason = 2`, `kEventDay = 5` (o dia, contando de 1, como `Title::day`), `kEventStart = 420`,
    `kEventEnd = 910`, `kChampionshipYear = 3`, `kQualifyingRank = 4`, `kChampionRank = 8`, `kAllTitlesRank = 9`;
  - `const EventData* todays_event(const Farm&, const BattleData&)`: o evento do dia (o campeonato no ano 3, as
    eliminatórias nos outros), ou `nullptr` fora do dia 5 do outono.

  Em `titles.hpp`:
  - `Offer` ganha `bool event = false; uint32_t rounds = 1;`;
  - `EntryRefusal` ganha `NotQualified`.

- [ ] **Step 1: os testes que falham.** Em `test_events.cpp`, com o fixture e uma fazenda de um Rookie saudável:
  - `test_the_event_of_the_day`:
    - no dia 5 do outono, ano 0, as ofertas incluem `event_qualifiers` (`event`, `rounds == 3`, `fee == 0`,
      `prize == 5000`, `team_size == 3`);
    - no ano 3, `event_championship`;
    - no dia 4 do outono e no dia 5 da primavera, nenhuma.
  - `test_entering_an_event`, na ordem das checagens:
    - fora do dia → `NotToday`; `event_championship` no ano 0 → `NotToday`;
    - às 6:59 e às 15:10 → `Closed`;
    - classificação 0 nas eliminatórias → `NotQualified`; classificação 1 no campeonato → `NotQualified`;
    - classificação 1 nas eliminatórias às 7:00 e às 15:09 → `None`;
    - um ovo → `IsEgg`; quatro Digimon → `TooMany`.
  - `test_entering_again_the_same_day`: depois de uma entrada aceita, `can_enter` continua `None` (nada guarda as
    tentativas).

  Em `test_titles.cpp`:
  - `test_rank_four_qualifies`: o título que leva o rank a 4 põe `classification = 1` e emite `Qualified` (outcome 1)
    depois do `RankUp`; com a classificação já 2, ela fica 2.
  - `test_rank_nine_with_every_title`: no rank 8, a vitória que completa os títulos do ano leva ao rank 9, com
    `RankUp` (9). "Os títulos do ano" são os da `BattleData` com índice `< kYearTitles`: 61 na camada real, 3 no
    fixture. Com um título faltando, o rank fica 8.
- [ ] **Step 2: rodar e ver falhar.**
  - Run: `cmake --build --preset dev --target test_events test_titles && build/dev/remake/test_events; build/dev/remake/test_titles`
  - Expected: falha de compilação.
- [ ] **Step 3: implementar.**
  - `offers()` acrescenta `todays_event` depois dos títulos.
  - `resolve()` reconhece o id de um evento.
  - `can_enter` confere, nesta ordem: dia, janela, classificação (≥ 1 nas eliminatórias e ≥ 2 no campeonato), e
    depois as regras de time de sempre (`min_stage = kFirstBattleStage`, `max_stage = 6`, `team_size = 3`, sem
    inscrição).
  - Em `finish`:
    - a subida ao rank 4 põe a classificação 1 (`ov008:0x02114B48`, o `cmp r0, #4` em `ov008:0x02114DC4`);
    - no rank 8, todos os títulos do ano vencidos levam ao 9 (`docs/rom-facts.md`, "Rank").
- [ ] **Step 4: rodar e ver passar.**
  - Run: `ctest --preset dev -R "remake_core_(events|titles|battle_data)" --output-on-failure`
  - Expected: passam.

### Task 5: A corrida do evento no núcleo

**Files:**
- Modify: `remake/core/events.hpp`; Create: `remake/core/events.cpp` (na lista de fontes de `remake_core`)
- Modify: `remake/core/titles.hpp`, `remake/core/titles.cpp` (as partes comuns, abaixo)
- Test: `remake/core/tests/test_events.cpp`

**Interfaces:**
- Consumes: a tarefa 4.
- Produces (em `titles.hpp`, partes de `prepare`, `finish` e `come_home` sem mudar o comportamento delas):
  - `std::vector<Combatant> player_side(const Farm&, const std::vector<uint32_t>& team, const std::vector<Strategy>&)`;
  - `void add_opponents(BattleSetup&, const std::vector<TeamMember>&)` (naturezas da semente, como hoje);
  - `void injury_at_home(Farm&, const std::vector<int32_t>& digimon, std::vector<Event>&)`;
  - `struct AwayClock { uint32_t units = 0, days_started = 0; }`;
  - `void clock_away(Farm&, uint32_t left_at, uint32_t ticks, AwayClock&)` (`advance` e `away_units`);
  - `std::vector<Event> back_at_base(Farm&, const GrowthData&, const AwayClock&)` (`pass_away`, noites,
    `grow_minute`).

  Em `events.hpp`:
  - `struct EventRun { std::string offer; uint32_t event = 0, round = 0, won = 0, left_at = 0; std::vector<uint32_t> team; std::vector<Strategy> strategies; AwayClock away; std::optional<uint32_t> opponent; bool over = false; }`;
  - `std::optional<EventRun> begin_event(const Farm&, const BattleData&, std::string_view offer, const std::vector<uint32_t>& team, const std::vector<Strategy>&, EntryRefusal& why)`;
  - `std::optional<BattleSetup> prepare_round(Farm&, const BattleData&, EventRun&)`;
  - `CommandResult finish_round(Farm&, const BattleData&, const GrowthData&, EventRun&, const BattleSetup&, const BattleResult&)`;
  - `CommandResult end_event(Farm&, const BattleData&, const GrowthData&, EventRun&)`;
  - `uint32_t round_recovery(uint32_t max)` = `3 * (max / 10)`.

- [ ] **Step 1: os testes que falham**, em `test_events.cpp`. Cada rodada é jogada até o fim com `Battle` sobre o
  `BattleSetup` de `prepare_round`. Um time forte vence; um fraco perde (as edições de atributo do fixture, como em
  `test_titles`).
  - `test_the_round_opponent_is_drawn`: o `opponent` está dentro da lista da rodada, o `sides[1]` é esse time, e a
    mesma fazenda dá o mesmo sorteio. `f.rng` muda pelo sorteio (a semente só é consumida no fecho).
  - `test_a_won_round_recovers`: depois da rodada 0 vencida, cada Digimon do time tem
    `hp == min(max_hp, hp_do_fim + round_recovery(max_hp))` (o mesmo para o TP). A fama sobe 3 nas eliminatórias e
    10 no campeonato. `round == 1`, `won == 1`, `!over`, e não há `TitleWon` nem `money` novo.
  - `test_the_last_round_gives_no_recovery`: a última rodada vencida não soma a recuperação.
  - `test_a_lost_round_ends_it`: `over`, sem prêmio, classificação igual, `prepare_round` → `nullopt`.
  - `test_winning_the_qualifiers`: as três rodadas vencidas dão `money += 5000` e `classification = 2`, com o evento
    `Qualified` (2). Com a classificação já 3, ela fica 3.
  - `test_winning_the_championship`: as cinco rodadas vencidas dão `money += 30000`, `classification = 3`,
    `rank = 8` e `RankUp` (8). Com o rank já 9, ele fica 9.
  - `test_giving_up`: `end_event` depois da rodada 0 dá `over`, sem prêmio, e uma volta à base só.
  - `test_the_farm_waits_between_rounds`: entre as rodadas nenhum `Hungry`, `Soiled` nem tique de estágio. O
    `stage_clock` só muda no fim, com as unidades somadas (`away_units` com o guardado). `minute_of_day` no fim é o
    começo + a soma de `battle_clock` das rodadas + `kMinutesToBase`.
  - `test_rounds_past_the_night` (Review Focus 3): rodadas longas (`ticks` = 7 200 cada) a partir das 14:00 passam
    das 22:00. Uma noite só (`DayStarted` uma vez) e o relógio certo.
  - `test_a_fallen_digimon_goes_on` (Review Focus 5): um trio em que um cai na rodada 0 vencida segue na rodada 1
    com `hp == 1 + round_recovery(max_hp)`. `prepare_round` o põe no `sides[0]`.
  - `test_come_home_is_unchanged`: `come_home(f, g, t)` dá os mesmos eventos e a mesma fazenda que
    `clock_away` + `back_at_base` para três valores de `t` (a refatoração não muda o b1).
- [ ] **Step 2: rodar e ver falhar.**
  - Run: `cmake --build --preset dev --target test_events && build/dev/remake/test_events`
  - Expected: falha de compilação.
- [ ] **Step 3: implementar.**
  - **As partes comuns** saem de `prepare`, `finish` e `come_home`, que passam a usá-las.
  - **`begin_event`** confere `can_enter` e guarda `left_at = minute_of_day`.
  - **`prepare_round`:**
    - sorteia o time da rodada (`ov010:0x02118518`);
    - monta o lado 0 com `player_side` e as fichas de agora, e o lado 1 com `add_opponents`;
    - `field = EventData::field`, `kind = 0`, `round = índice do evento`;
    - a semente espiada como em `prepare`.
  - **`finish_round`:**
    - consome a semente;
    - `apply_result(f, 0, índice, result, events)` (`ov019:0x02115C90`);
    - `clock_away(f, run.left_at, result.ticks, run.away)`;
    - vitória: `won++`, `round++`; com rodadas pela frente, a recuperação de HP e TP de cada Digimon do time, até o
      máximo (`ov019:0x02115C90`);
    - vitória na última rodada, ou derrota: `end_event`.
  - **`end_event`:**
    - `injury_at_home` do time (`arm9:0x0205F3F0`);
    - com todas as rodadas vencidas (`ov008:0x02114B48`, tipo 0): o prêmio; nas eliminatórias a classificação vai a
      2 se estiver abaixo; no campeonato vai a 3 e o rank a 8 se estiverem abaixo;
    - `back_at_base` e `f.step(kMinutesToBase, &growth)`;
    - `over = true`.
- [ ] **Step 4: rodar e ver passar**, com os do b1 que tocam as partes comuns.
  - Run: `ctest --preset dev -R "remake_core_(events|titles|battle|orders|determinism)" --output-on-failure`
  - Expected: passam.

### Task 6: A ponte

**Files:**
- Modify: `remake/gdext/farm_core.hpp`, `remake/gdext/farm_core.cpp`
- Test: `remake/game/tests/test_event_core.gd` (com `.uid`)

**Interfaces:**
- Consumes: a tarefa 5.
- Produces (`FarmCore`):
  - `offers()`: cada oferta ganha `"event"` e `"rounds"`. `can_enter` e `begin_battle` dão `"not_qualified"`.
    `snapshot()` ganha `"classification"`.
  - `BattleCore* begin_event(String offer, PackedInt32Array team, PackedStringArray strategies)`: a rodada 0, com a
    fazenda pausada. `null` e `last_error` (a recusa, ou `"busy"`).
  - `Dictionary finish_round(BattleCore*)`, que devolve:
    - `"refusal"` (`""` ou `"no_battle"`), `"won"`, `"time_up"`;
    - `"round"` (a rodada jogada, de 0), `"rounds"`, `"over"`;
    - `"fighters"`, como em `finish_battle`.

    Com `"over"`, também: `"prize"`, `"champion"` (campeonato vencido), `"qualified"` (`""`, `"preliminaries"` ou
    `"championship"`), `"rank"`, `"rank_up"` e `"events"`.
  - `BattleCore* next_round()`: `null` e `"no_event"` quando não há rodada a jogar.
  - `Dictionary give_up()`: o mesmo dicionário com `"over"`. `{"refusal": "no_event"}` sem evento.
  - `Dictionary event_state() const`: `{}` sem evento, ou:
    - `"offer"`, `"name"`, `"round"`, `"rounds"`, `"won"`;
    - `"next"`: `{"name", "species": [ids]}`, o adversário sorteado da rodada a jogar;
    - `"team"`: `[{"digimon", "hp", "max_hp", "tp", "max_tp"}]`.
  - `finish_battle` ganha `"qualified"` (`"preliminaries"` quando um título leva ao rank 4).
  - `save()` com evento em andamento grava a fazenda de antes do evento.
  - `abandon_battle` com a rodada de um evento é desistir.

- [ ] **Step 1: o teste que falha**, `test_event_core.gd`, com `battle_layers.gd` e uma fazenda forte (as edições de
  `test_abandoned_battle_is_not_the_last`) no dia 5 do outono, classificação 1:
  - `test_an_event_through_the_bridge`:
    - a oferta tem `event`;
    - as três rodadas, cada uma com `finish_round` e depois `next_round`;
    - o `event_state` entre as rodadas tem `round` 1 e 2 e um `next` com nome;
    - o fim dá `over`, `prize == 5000`, `qualified == "championship"` e `snapshot().classification == 2`.
  - `test_out_of_order_calls` (Review Focus 2):
    - `finish_round` de novo com a mesma rodada → `"no_battle"`;
    - `next_round` depois do fim → `null` (`"no_event"`);
    - `begin_event` e `begin_battle` com um evento em andamento → `null` (`"busy"`);
    - `give_up` sem evento → `"no_event"`.
  - `test_saving_in_the_middle` (Review Focus 1):
    - depois da rodada 0, `save()` grava um save cuja fazenda tem o relógio e o dinheiro de antes da inscrição;
    - depois do fim, o save tem a classificação nova.
  - `test_giving_up_through_the_bridge`: `give_up` entre as rodadas dá `over`, sem prêmio, com a fazenda despausada.
  - `test_not_qualified`: classificação 0 → `can_enter == "not_qualified"`.
- [ ] **Step 2: rodar e ver falhar.**
  - Run: `cmake --build --preset dev --target dwc_remake && build/godot/godot --headless --path remake/game -s res://tests/run_tests.gd -- test_event_core > build/godot/b3-t6.log 2>&1; grep -E "FAIL|passed" build/godot/b3-t6.log`
  - Expected: FAIL (métodos ausentes).
- [ ] **Step 3: implementar** como nas Interfaces. `EventRun`, o `BattleSetup` da rodada e a cópia da fazenda de antes
  ficam no `FarmCore`. Os rótulos dos lutadores são os de `begin_battle` (uma função comum). Cada `finish_round` põe
  a rodada em `last_battle_`.
- [ ] **Step 4: rodar e ver passar**, com os testes da ponte de antes.
  - Run: o mesmo do passo 2 com `test_event_core test_battle_core test_battle_orders test_match_menu`
  - Expected: todos passam.

### Task 7: O menu, a cena entre as rodadas e o resultado do evento

**Files:**
- Modify: `remake/game/ui/match_menu.gd` (linha do evento, `fight()` chama `begin_event`)
- Create: `remake/game/ui/round_panel.gd`, `remake/game/ui/round_panel.tscn` (classe `RoundPanel`, com `.uid`)
- Modify: `remake/game/scenes/battle.tscn` (instância `%RoundPanel`), `remake/game/scripts/battle_scene.gd`
- Modify: `remake/game/ui/battle_result.gd` (as linhas do evento)
- Modify: `remake/game/i18n/ui.csv`
- Test: `remake/game/tests/test_event_scene.gd` (com `.uid`), `remake/game/tests/test_match_menu.gd`

**Interfaces:**
- Consumes: a tarefa 6.
- Produces:
  - `RoundPanel`:
    - sinais `next_requested` e `give_up_requested`;
    - `show_round(result: Dictionary, state: Dictionary)`;
    - `shown() -> Dictionary`: `{"visible", "title", "lines", "bracket", "next"}`. `bracket` é uma lista de textos
      por rodada: "✓ Team A1", "▶ Team B2", "?".
  - `BattleScene`:
    - `next_round()` e `give_up()`;
    - `shown()` ganha `"round_panel"` (o `shown()` do painel) e `"event"` (o `event_state`).
  - Textos:
    - `OFFER_ROUNDS` ("%d lutas"), `ENTRY_NOT_QUALIFIED`;
    - `ROUND_TITLE` ("Rodada %d de %d"), `ROUND_WON`, `ROUND_NEXT_FOE`, `ROUND_NEXT`, `ROUND_GIVE_UP`;
    - `RESULT_ELIMINATED`, `RESULT_QUALIFIED_PRELIMINARIES`, `RESULT_QUALIFIED_CHAMPIONSHIP`, `RESULT_CHAMPION`;
    - `HINT_ROUND`.

    Os de `qualified` usam o sentido dos textos do original, em palavras do remake.

- [ ] **Step 1: os testes que falham.** `test_event_scene.gd`, com a fazenda forte da tarefa 6:
  - `test_rounds_chain_in_the_scene`:
    - a cena começa com `begin_event`; `skip()` termina a rodada;
    - o painel aparece com "Rodada 1 de 3", o HP depois da recuperação e o próximo adversário;
    - `next_round()` começa a rodada 2 (o painel some, a luta anda);
    - depois da terceira, o resultado com o prêmio e "Classificado para o campeonato!".
  - `test_giving_up_in_the_scene`: `give_up()` no painel mostra o resultado "Eliminado", sem prêmio.
  - `test_a_lost_round_shows_the_result`: um time fraco perde a rodada 0; o resultado vem direto, sem painel.
  - `test_replay_only_at_the_end`: o painel não tem Rever; o resultado final tem, e revê a última rodada.

  `test_match_menu.gd`: `test_the_event_row` mostra "3 lutas" no dia 5 do outono e a recusa
  `ENTRY_NOT_QUALIFIED` com a classificação 0.
- [ ] **Step 2: rodar e ver falhar.**
  - Run: `build/godot/godot --headless --path remake/game -s res://tests/run_tests.gd -- test_event_scene test_match_menu > build/godot/b3-t7.log 2>&1; grep -E "FAIL|passed" build/godot/b3-t7.log`
  - Expected: FAIL.
- [ ] **Step 3: implementar.**
  - `_on_over` com `_offer.event`: `finish_round`; sem `over`, o painel; com `over`, o resultado (o final entra na
    tarefa 8).
  - "Próxima rodada": `next_round()` → `_detach()` + `_attach()`.
  - "Desistir": `give_up()` → o resultado.
  - O painel segue o estilo do `BattleResult` (o mesmo tema, foco no botão "Próxima rodada", B não desiste).
- [ ] **Step 4: rodar e ver passar**, com os testes da cena de antes.
  - Run: o do passo 2 com `test_event_scene test_match_menu test_battle_orders test_battle_scene`
  - Expected: todos passam.

### Task 8: O final

**Files:**
- Create: `remake/game/scenes/finale.tscn`, `remake/game/scripts/finale.gd` (classe `Finale`, com `.uid`)
- Create: `remake/game/credits.txt` (os créditos do remake; uma linha por entrada, `#` para títulos de seção)
- Modify: `remake/game/scripts/battle_scene.gd`, `remake/game/i18n/ui.csv` (`FINALE_CONGRATULATIONS`,
  `FINALE_CHAMPIONS`, `FINALE_SKIP`)
- Test: `remake/game/tests/test_event_scene.gd`

**Interfaces:**
- Consumes: a tarefa 7.
- Produces:
  - `Finale`:
    - `start(team: Array)`, com `[{"name", "species", "sprite_base"}]`;
    - sinal `finished`;
    - `shown() -> Dictionary`: `{"page": "congratulations" | "credits", "names", "credits_lines"}`;
    - `skip()`.
  - `BattleScene.shown()` ganha `"finale"` (o `shown()` dele, ou `{}`).

- [ ] **Step 1: o teste que falha.** `test_the_championship_ends_in_the_finale`:
  - a fazenda forte, ano 3, classificação 2, cinco rodadas com `skip()` e `next_round()`;
  - o final aparece com a página `congratulations` e os nomes do time;
  - `skip()` vai aos créditos, e outro `skip()` ao resultado;
  - o resultado tem "Campeão Digimon!", "Novo rank: 8" e o prêmio de 30 000.

  `credits.txt` não pode estar vazio e tem a linha que reconhece o original.
- [ ] **Step 2: rodar e ver falhar.**
  - Run: `build/godot/godot --headless --path remake/game -s res://tests/run_tests.gd -- test_event_scene > build/godot/b3-t8.log 2>&1; grep -E "FAIL|passed" build/godot/b3-t8.log`
  - Expected: FAIL.
- [ ] **Step 3: implementar.**
  - A página de parabéns: os sprites do time e o texto, por uns segundos.
  - Os créditos rolam de baixo para cima, lidos de `credits.txt`.
  - A ou B pulam cada página. `finished` leva ao resultado.
  - O texto dos créditos: o remake, as ferramentas e bibliotecas usadas (Godot, godot-cpp, xBRZ, o port e o
    melonDS), e "Baseado em *Digimon World Championship* (Bandai Namco, 2008). Projeto de fã, sem fins lucrativos."
    (em inglês e português, nas duas metades do arquivo, escolhidas pelo idioma).
- [ ] **Step 4: rodar e ver passar.** O mesmo do passo 2, mais `test_battle_scene`.

### Task 9: Contra o original e o balanço

**Files:**
- Modify: `remake/tools/battle_probe.py` (subcomando `event`)
- Modify: `remake/CMakeLists.txt` (ctest `remake_battle_event`, rótulo `long`, com os fixtures do `remake_battle_rewards`)
- Modify: `remake/core/tests/battle_report.cpp` (`--event qualifiers|championship`)
- Test: o próprio subcomando

**Interfaces:**
- Consumes: a camada `base` da tarefa 1 e o núcleo da tarefa 5.

- [ ] **Step 1: a sonda.** `battle_probe.py event`:
  - abre o save da fatia (`open_base`);
  - escreve um Digimon forte, o ano 0, o dia 5 do outono às 8:00 e a classificação 1 (`*(estado + 4) + 0x4D8`);
  - entra nas eliminatórias pelo menu de lutas (o item "Championship" do `ov010`) e vence a rodada 0 com os
    adversários de HP 1 (como `fight(harmless=True)`);
  - na tela entre as rodadas, lê:
    - o HP e o TP do Digimon (esperado: o do fim da luta + `3 × (máximo / 10)`, até o máximo);
    - a fama (+3);
    - `+0xCEC` (1);
    - os modelos do time da rodada 1 (`estado + 0x160 + 0x4C`), que têm de ser de um dos registros 77 a 82.

  Escreve `build/battle/event.json` e sai com 0 quando tudo confere.
- [ ] **Step 2: rodar.**
  - Run: `python3 -I remake/tools/battle_probe.py build/dev/dwc-native event --out build/battle/event.json`
  - Expected: `event: all checks passed`.
  - Se o menu do evento não se deixar percorrer em até 2 horas de trabalho, registre
    `Task 9: Ruling: a sonda não chega às eliminatórias — <motivo>` e fique com a leitura do código (o teste do núcleo
    já fixa as regras).
- [ ] **Step 3: o balanço.** `battle_report --event qualifiers` e `--event championship` medem, em 200 sementes, a
  chance de vencer cada rodada e o evento inteiro, com:
  - o Digimon mais forte de cada estágio (Champion, Ultimate, Mega) no nível do modelo mais alto da rodada;
  - um trio deles.

  A saída vai para `build/battle/report-events.txt`; os números vão para as notas da tarefa 10. É só medição: nenhuma
  constante muda.
- [ ] **Step 4: o ctest.** `remake_battle_event` roda o passo 1 (se ele existir).
  - Run: `ctest --preset dev -R remake_battle_event --output-on-failure`
  - Expected: passa.

### Task 10: O aceite, as imagens e as notas

**Files:**
- Create: `remake/game/tests/event_acceptance.gd`, `remake/tests/event_acceptance.py`; Modify:
  `remake/CMakeLists.txt` (ctest `remake_event_acceptance`, rótulo `display`)
- Modify: `remake/game/tests/battle_shots.gd`, `remake/tests/shots.py` (as imagens `round` e `finale`)
- Create: `docs/notes/campeonato.md`
- Modify: `docs/plano-remake-hd2d.md` (b3 feito; a luta de treino na caça; o item novo "cartas e desafios"),
  `docs/notes/batalha.md` (a linha do b3)

- [ ] **Step 1: o aceite que falha.** `event_acceptance.gd` joga pela fazenda de verdade (`farm.tscn`), só com
  entradas de controle, a partir de um save preparado:
  - quarto ano, dia 5 do outono às 8:00, classificação 2;
  - um trio forte, com as edições do `battle_acceptance`.

  O caminho:
  1. abre o menu de lutas e escolhe o campeonato;
  2. monta o time e luta;
  3. em cada rodada, 4× até o fim e "Próxima rodada";
  4. no final, A duas vezes;
  5. no resultado, Continuar.

  Ele confere: a classificação 3, o rank 8, o dinheiro + 300 000 (o da camada `base` real), o save com isso, e
  nenhum erro no log. `event_acceptance.py` valida o JSON que a cena escreve, como `battle_acceptance.py`.
- [ ] **Step 2: rodar e ver falhar, implementar o que faltar, rodar e ver passar.**
  - Run: `ctest --preset dev -R remake_event_acceptance --output-on-failure`
  - Expected: passa.
- [ ] **Step 3: as imagens.** `battle_shots` ganha `round` (o painel entre as rodadas) e `finale` (os parabéns).
  `shots.py` confere as onze imagens. Olhe as duas a olho.
  - Run: `ctest --preset dev -R remake_battle_shots --output-on-failure`
  - Expected: passa.
- [ ] **Step 4: as notas.** `docs/notes/campeonato.md`, no formato de `docs/notes/ordens.md`:
  - o que entrou e onde está cada parte;
  - as regras com as origens;
  - o balanço da tarefa 9;
  - as decisões tomadas na execução;
  - o que fica: a luta de treino na caça, o President nas cartas, `+0x4DC`/`+0x4E0`, os campos `+0x08`/`+0x10`;
  - os testes e o que conferir com os olhos.
- [ ] **Step 5: a suíte inteira e a guarda.**
  - Run: `ctest --preset dev > build/dev/b3-full.log 2>&1; tail -5 build/dev/b3-full.log; python3 -I tools/check_no_game_data.py`
  - Expected: `100% tests passed`, e a guarda limpa.
