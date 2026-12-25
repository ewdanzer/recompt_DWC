# Plano: a luta de treino entre os seus (frente c2)

> **Para quem executa:** use superpowers:executing-plans (ou superpowers:subagent-driven-development), tarefa a
> tarefa. Os passos usam caixas (`- [ ]`).

**Meta:** o menu de lutas ganha a **Luta de treino** do original (o tipo 5): os Digimon da fazenda em dois times,
Azul e Vermelho, num campo escolhido. A luta é a de sempre. No fim, os dois times recebem a recompensa do tipo 5, sem
dinheiro, fama, título nem rank.

**Arquitetura:**
- **O núcleo** ganha `remake/core/practice.*`: a entrada (`can_practice`, `prepare_practice`), o fim
  (`finish_practice`) e a marca do campo (`field_mark`). `BattleResult` passa a trazer o lado 1 (`rival`).
  `titles.cpp` separa a recompensa de um lado (`apply_side`), a volta para casa (`home_after_battle`) e as recusas de
  um Digimon (`digimon_refusal`), para o treino usar as mesmas regras.
- **A ponte** põe a entrada `"practice"` no fim de `FarmCore.offers()` e ganha `can_practice`, `begin_practice` e
  `field_marks`. `finish_battle` reconhece a luta pela oferta `"practice"`.
- **A Godot:** a página do treino no menu de lutas e o resultado por time. A cena da luta não muda.

**Tecnologia:** C++20, CMake, godot-cpp 10.0.1, Godot 4.8.

**Desenho:** [docs/desenho-remake-treino.md](desenho-remake-treino.md), de 2026-12-25. Ele é a autoridade: em
conflito, vale o desenho, salvo as decisões abaixo, que o refinam.

## Restrições globais

- Valem as dos planos anteriores do remake:
  - os testes C++ são executáveis com `CHECK`, registrados como `remake_*`;
  - os que precisam de tela têm o rótulo `display`; os que levam minutos, `long`.
- **Determinismo:** em `remake/core/` não pode haver `time(`, `clock(`, `std::chrono::system_clock`,
  `std::random_device`, `rand(` nem `srand(` (`remake_core_determinism`). `remake/core/` não inclui Godot e não lê
  arquivos.
- **Cada regra no código cita a origem** numa linha de comentário: `ov019:0x02115C90` (a recompensa do tipo 5), a
  sonda de telas do desenho, ou "invented: docs/desenho-remake-treino.md".
- **Nenhum dado da ROM no repositório.** Os fixtures usam números e nomes inventados. Antes de cada commit:
  `python3 -I tools/check_no_game_data.py --staged`.
- **Textos** em `remake/game/i18n/ui.csv` (inglês e português), sempre por `tr`. Depois de mudar o CSV:
  `build/godot/godot --headless --path remake/game --import`.
- **Os testes Godot** nunca usam o `user://save` nem o `user://packs` de quem joga (pastas `user://test_save_<nome>`).
  Um `.gd` novo leva o seu `.gd.uid`.
- **A luta não muda:** nenhuma tarefa mexe nas regras de `battle.cpp` além de preencher `rival`. No fim do plano
  passam, sem mudança de comportamento, `remake_core_titles`, `remake_core_events`, `remake_core_battle` e os longos
  `remake_battle_hits`, `remake_battle_stats` e `remake_battle_rewards`.
- **O save fica na versão 4** (`kSaveVersion`): nenhum campo novo no `farm.json`.
- **Commits:** um por marco, só quando o usuário pedir; mensagem em inglês com a linha `Co-Authored-By`.

## Decisões do plano (refinam o desenho)

- **A ordem das recusas** em `can_practice`:
  1. `NoData`;
  2. os times: um vazio (`NoTeam`), um acima de 3 (`TooMany`), um índice repetido dentro de um time ou entre os dois
     (`Repeated`);
  3. cada Digimon, o Azul antes do Vermelho, por `digimon_refusal` com estágios `kFirstBattleStage` a 7:
     `NoSuchDigimon`, `IsEgg`, `Unwell`, `Resting`, `Stage`, `NoBattleData` (a ordem de `can_enter`);
  4. o campo: `field >= data.tables().fields` dá `NoSuchField`.

  O campo fica por último, como o dinheiro em `can_enter`.
- **A montagem:**
  - `sides[0] = player_side(azul)` e `sides[1] = player_side(vermelho)`;
  - `kind = 5`, o campo escolhido, `adjust = 100`, `round = −1`;
  - a semente é `Rng{cópia de f.rng}.next()`, como em `prepare`.
- **O fim** (`finish_practice`), nessa ordem:
  1. `can_practice` de novo com os times e o campo da montagem; recusado, `NotEntered` e a fazenda igual;
  2. `Rng{f.rng}.next()` (a semente);
  3. `apply_side` do lado 0 com `player_won` e do lado 1 com `!player_won`;
  4. `injury_at_home` com os índices dos finais, Azul e depois Vermelho;
  5. `after_rewards` com as fichas dos dois lados, na ordem da montagem;
  6. `home_after_battle`.
- **A marca do campo:**
  - `field_mark(data, d, field)` dá 1, −1 ou 0 pelo sinal de `field_by_type[tipo da espécie][field]`;
  - dá 0 para uma espécie sem dados de luta e para um campo fora da tabela.
- **A entrada na ponte:**
  - `{"id": "practice", "practice": true, "name": "", "fields": N, "blue": [primeiro que pode lutar], "red":
    [segundo], "refusal": can_practice(blue, red, 0)}`;
  - ela vem depois das outras ofertas, só quando há dados de luta (como as outras);
  - "pode lutar" é `digimon_refusal == None` com os estágios do treino.
- **A página do treino** (`match_menu.gd`, `_page = "practice"`):
  - cada linha tem o botão do time, com o texto `"%s%s · %s"` (nome, marca, time), e o botão da estratégia;
  - o botão do time gira: fora → Azul → Vermelho → fora, pulando um time cheio (3);
  - os nós novos `%Teams` (Label, o resumo) e `%FieldButton` (Button) aparecem só nessa página; `%Rivals` e `%Field`
    ficam escondidos nela;
  - o campo começa em 0 e `cycle_field` gira de 0 a `fields − 1`;
  - Lutar chama `begin_practice` e emite `battle_started(battle, _offer)`.
- **Os textos novos** (`ui.csv`, inglês / português):

  | Chave | Inglês | Português |
  |---|---|---|
  | `MATCH_PRACTICE` | Practice Battle | Luta de treino |
  | `MATCH_PRACTICE_LINE` | Your Digimon in two teams · no prize | Os seus em dois times · sem prêmio |
  | `PRACTICE_BLUE` | Blue | Azul |
  | `PRACTICE_RED` | Red | Vermelho |
  | `PRACTICE_OUT` | Out | Fora |
  | `PRACTICE_TEAMS` | Blue: %s · Red: %s | Azul: %s · Vermelho: %s |
  | `PRACTICE_NO_TEAM` | Each team needs a Digimon that can fight | Cada time precisa de um Digimon que possa lutar |
  | `ENTRY_NO_SUCH_FIELD` | No such field | Esse campo não existe |
  | `HINT_PRACTICE_TEAM` | A: Blue, Red or out · you lead Blue | A: Azul, Vermelho ou fora · você comanda o Azul |
  | `HINT_PRACTICE_FIELD` | A: next field · ▲ favored, ▼ hindered | A: próximo campo · ▲ favorece, ▼ atrapalha |
  | `RESULT_BLUE_WINS` | Blue wins! | Azul venceu! |
  | `RESULT_RED_WINS` | Red wins! | Vermelho venceu! |

  Um time vazio no resumo aparece como "—". O campo usa o `FIELD_N` que já existe ("Campo %d", a partir de 1).
- **O resultado do treino na ponte:** `finish_battle` responde `{"refusal", "practice": true, "won" (o Azul venceu),
  "time_up", "fighters": [{"digimon", "team" (0 ou 1), "battles", "wins", "renown", "stress", "hp", "tp", "fell"}],
  "fee": 0, "prize": 0, "title": "", "rank", "rank_up": false, "qualified": "", "events"}`. A última luta guarda a
  oferta `"practice"` com o nome `""`.

## Onde pode falhar sem que as tarefas peçam (Review Focus)

1. **O jogo fechado no meio do treino** (o `_notification` de `farm.gd` chama `save()`): o save é a fazenda de antes
   da luta, e carregá-lo de novo funciona, sem luta pendurada. Teste na tarefa 3.
2. **Chamadas fora de ordem:** `begin_practice` durante uma luta, um evento ou uma caça, e `begin_battle` durante um
   treino. Cada uma dá `busy` e não muda nada. Teste na tarefa 3.
3. **Um prazo nos minutos da luta que muda um Digimon do Vermelho** (evolução ou ovo): as linhas do resultado mostram
   as fichas de antes do prazo, nos dois times. Teste na tarefa 2.
4. **"Rever a última luta" depois de um treino:** a luta revista não mexe na fazenda, e o menu oferece o botão. Teste
   na tarefa 3.
5. **O tempo acaba:** sem vitória do Azul, o Vermelho vence. O resultado diz "Vermelho venceu!" e "O tempo acabou".
   Teste nas tarefas 2 e 5.

---

### Task 1: A entrada do treino no núcleo

**Files:**
- Create: `remake/core/practice.hpp`, `remake/core/practice.cpp`, `remake/core/tests/test_practice.cpp`
- Modify: `remake/core/battle.hpp` (`BattleResult`), `remake/core/battle.cpp` (`Battle::result`),
  `remake/core/titles.hpp`, `remake/core/titles.cpp` (`EntryRefusal::NoSuchField`, `digimon_refusal`),
  `remake/CMakeLists.txt` (a fonte e `remake_core_practice`)

**Interfaces:**
- Produces:
  - `BattleResult::rival` (`std::vector<FighterEnd>`, o lado 1 na ordem da montagem), preenchido em toda luta;
  - `EntryRefusal::NoSuchField`, no fim do enum;
  - `EntryRefusal digimon_refusal(const Farm&, const BattleData&, uint32_t digimon, uint32_t min_stage, uint32_t
    max_stage)`, em `titles.hpp`. `can_enter` passa a usá-la;
  - em `practice.hpp`:
    - `inline constexpr uint32_t kPracticeKind = 5;`
    - `inline constexpr std::string_view kPracticeOffer = "practice";`
    - `inline constexpr uint32_t kPracticeTeam = 3;`
    - `EntryRefusal can_practice(const Farm&, const BattleData&, const std::vector<uint32_t>& blue, const
      std::vector<uint32_t>& red, uint32_t field);`
    - `std::optional<BattleSetup> prepare_practice(const Farm&, const BattleData&, const std::vector<uint32_t>& blue,
      const std::vector<uint32_t>& red, const std::vector<Strategy>& blue_strategies, const std::vector<Strategy>&
      red_strategies, uint32_t field, EntryRefusal& why);`
    - `int32_t field_mark(const BattleData&, const Digimon&, uint32_t field);`

- [ ] **Step 1: os testes que falham** (`test_practice.cpp`). Os ajudantes copiam os de `test_titles.cpp` (`table`,
  `data`, `growth`, `farm`): a fazenda tem o Koromon (0, estágio 2) e o Numemon (1, estágio 3), os dois do tipo 0. O
  fixture tem 3 campos; o tipo 0 gosta do campo 1 e não gosta do 2.
  - `test_refusals`:
    - `can_practice(f, d, {0}, {1}, 0) == None`;
    - com `BattleData::load("", "", table(), error)`, `NoData`;
    - `{}`/`{1}` e `{0}`/`{}`, `NoTeam`;
    - com seis Digimon (cópias do Koromon), `{0,1,2,3}`/`{4}`, `TooMany`;
    - `{0,0}`/`{1}` e `{0}`/`{0}`, `Repeated`;
    - `{0}`/`{9}`, `NoSuchDigimon`;
    - o 1 ovo (estágio 0), `IsEgg`; ferido, `Unwell`; na enfermaria, `Resting`; estágio 1, `Stage`;
    - espécie `"botamon"` com estágio 2, `NoBattleData`;
    - `{0}`/`{1}` com campo 3, `NoSuchField`;
    - a ordem: `{}`/`{1}` com campo 99 dá `NoTeam`; o 0 ferido no Azul e o 1 ovo no Vermelho dá `Unwell`.
  - `test_prepare`:
    - com o HP do Koromon em 100 e as estratégias `{Special}`/`{}`, `prepare_practice(f, d, {0}, {1}, ..., 2, why)`
      dá:
      - `sides[0]` com um, `digimon == 0`, `hp == max_hp`, `strategy == Special`;
      - `sides[1]` com um, `digimon == 1`, `strategy == Normal`;
      - `kind == 5`, `field == 2`, `round == -1`;
      - `seed == Rng{cópia de f.rng}.next()`;
    - a fazenda fica igual (`f == antes`);
    - recusado, `nullopt` e `why` com a recusa.
  - `test_rival_in_the_result`: `Battle::start` com a montagem, `run_to_end()`. Esperado:
    - `result().rival.size() == 1` e `rival[0].digimon == 1`;
    - `result().player[0].digimon == 0`.
  - `test_field_mark`: para o Koromon, o campo 1 dá 1, o 2 dá −1, o 0 dá 0 e o 9 dá 0. A espécie `"botamon"` dá 0.
- [ ] **Step 2:** `cmake --build --preset dev 2>&1 | tail -3`. Esperado: falha de compilação (`practice.hpp` não
  existe).
- [ ] **Step 3: implementar.** `can_enter` troca o seu laço por `digimon_refusal` sem mudar a ordem.
- [ ] **Step 4:** `cmake --build --preset dev && ctest --preset dev -R "remake_core_(practice|titles|battle|events)$"`.
  Esperado: os quatro passam.

### Task 2: O fim do treino no núcleo

**Files:**
- Modify: `remake/core/titles.hpp`, `remake/core/titles.cpp` (`apply_side`, `home_after_battle`),
  `remake/core/practice.hpp`, `remake/core/practice.cpp`, `remake/core/tests/test_practice.cpp`

**Interfaces:**
- Consumes: a tarefa 1.
- Produces:
  - `void apply_side(Farm&, uint32_t kind, int32_t round, const std::vector<FighterEnd>& ends, bool won,
    std::vector<Event>&)`. `apply_result(f, kind, round, r, events)` passa a ser `apply_side(f, kind, round, r.player,
    r.player_won, events)`;
  - `void home_after_battle(Farm&, const GrowthData&, uint32_t ticks, std::vector<Event>&)`: `come_home` e depois
    `f.step(kMinutesToBase, &growth)`, os eventos em ordem. `finish` passa a usá-la;
  - `CommandResult finish_practice(Farm&, const BattleData&, const GrowthData&, const BattleSetup&, const
    BattleResult&, std::vector<Digimon>* after_rewards = nullptr);`

- [ ] **Step 1: os testes que falham** (`test_practice.cpp`). `ends(won, time_up, ticks)` monta um resultado com
  `player = {{0, 200, 10, false}}` e `rival = {{1, 0, 0, true}}`.
  - `test_both_teams_rewarded`: o Azul vence. Esperado:
    - `refusal == None`;
    - o Koromon com lutas +1, vitórias +1, fama igual, estresse igual e HP 200;
    - o Numemon com lutas +1, vitórias iguais, HP 1 e estresse +20 (caiu +10, perdeu +10);
    - o dinheiro, o rank, `titles_won` e a classificação iguais;
    - os eventos trazem um `Fought` do 0 com `id == 1` e um do 1 com `id == 0`.
  - `test_red_wins_at_time_up` (Review Focus 5): `player_won = false`, `time_up = true`. Esperado: o Numemon com
    vitórias +1; o Koromon com estresse +10 e vitórias iguais.
  - `test_the_same_steps_as_by_hand`: a fazenda depois de `finish_practice` é igual (`==`) a uma cópia em que se fez à
    mão:
    1. `Rng{rng}.next()`;
    2. `apply_side` do 0 com `true` e do 1 com `false`;
    3. `injury_at_home({0, 1})`;
    4. `home_after_battle` com os mesmos ticks.

    Com estresse 100 nos dois, os dois voltam feridos.
  - `test_minutes_like_a_free_battle`: com 1000 ticks, o relógio depois do treino é o mesmo de `finish` de
    `"free:0"` com 1000 ticks, a partir da mesma fazenda.
  - `test_after_rewards_has_both_teams` (Review Focus 3): `after_rewards` tem 2 fichas. A [0] é o Koromon com lutas
    +1, e a [1] é o Numemon com lutas +1, tirados antes dos minutos da luta. Com o prazo do estágio do Numemon dentro
    dos minutos (`stage_clock` perto do fim), a ficha [1] ainda é o Numemon, e a fazenda já tem a evolução.
  - `test_refused_when_no_longer_valid`: o Numemon ferido depois da montagem. Esperado: `NotEntered` e a fazenda
    igual.
- [ ] **Step 2:** `cmake --build --preset dev 2>&1 | tail -3`. Esperado: falha de compilação (`finish_practice` não
  existe).
- [ ] **Step 3: implementar.**
- [ ] **Step 4:** `cmake --build --preset dev && ctest --preset dev -R "remake_core_"`. Esperado: todos passam,
  `remake_core_titles` sem mudar.

### Task 3: A ponte

**Files:**
- Modify: `remake/gdext/farm_core.hpp`, `remake/gdext/farm_core.cpp`
- Create: `remake/game/tests/test_practice_core.gd` (com `.gd.uid`)

**Interfaces:**
- Consumes: as tarefas 1 e 2.
- Produces:
  - em `offers()`, a entrada do treino no fim (Decisões);
  - `godot::String can_practice(const godot::PackedInt32Array& blue, const godot::PackedInt32Array& red, int field)
    const`. A resposta é a recusa em minúsculas: as de `can_enter`, mais `"no_such_field"`. Um campo negativo é
    `"no_such_field"`;
  - `BattleCore* begin_practice(const godot::PackedInt32Array& blue, const godot::PackedInt32Array& red, const
    godot::PackedStringArray& blue_strategies, const godot::PackedStringArray& red_strategies, int field)`, com as
    mesmas regras de `begin_battle`: `busy`, a fazenda pausada, o token, a oferta `"practice"` e os rótulos;
  - `godot::PackedInt32Array field_marks(int field) const`: `field_mark` de cada Digimon da fazenda, pelo índice;
  - `finish_battle` com a oferta `"practice"`: a resposta das Decisões.

  A leitura das estratégias de `begin_battle` vira um ajudante, usado pelos dois.

- [ ] **Step 1: os testes que falham** (`test_practice_core.gd`). Eles usam `Hunt.core_with(dir, 2)` (dois Koromon,
  `hunt_layers.gd`).
  - `test_the_practice_offer`:
    - com dois, a última entrada de `offers()` tem `id == "practice"`, `practice == true`, `fields == 3`,
      `blue == [0]`, `red == [1]` e `refusal == ""`;
    - com um (`Battle.core_as(dir, "koromon", 2)`), `red == []` e `refusal == "no_team"`.
  - `test_refusals`: `can_practice([0], [0], 0) == "repeated"`, `([0], [1], 3)` e `([0], [1], -1)` dão
    `"no_such_field"`, e `([], [1], 0) == "no_team"`.
  - `test_field_marks`: `field_marks(1) == [1, 1]`, `field_marks(2) == [-1, -1]` e `field_marks(0) == [0, 0]`.
  - `test_a_practice_to_the_end`:
    - `begin_practice([0], [1], ["special"], [], 1)` dá um `BattleCore`;
    - `skip()` e `finish_battle` dão:
      - `refusal == ""` e `practice == true`;
      - dois `fighters`, com `team` 0 e 1, os dois com `battles == 1`, e só um com `wins == 1`;
      - `fee == 0` e `prize == 0`, com o dinheiro igual;
    - `last_battle()["offer"] == "practice"`.
  - `test_busy_and_save` (Review Focus 1 e 2), com um treino aberto:
    - `begin_battle` e `begin_practice` dão `null` com `last_error() == "busy"`;
    - `save()` e outra `FarmCore` na mesma pasta: as fichas com `battles == 0`;
    - depois de `abandon_battle`, `begin_practice` funciona;
    - com uma caça aberta (`begin_hunt`), `begin_practice` dá `busy`.
  - `test_replay_changes_nothing` (Review Focus 4): depois de um treino terminado, `replay_battle()` dá um
    `BattleCore` com `is_replay()`. `skip()` e `finish_battle` dão `"no_battle"`, e o snapshot da fazenda fica igual.
- [ ] **Step 2:** `cmake --build --preset dev --target dwc_remake` e depois
  `build/godot/godot --headless --path remake/game -s res://tests/run_tests.gd -- test_practice_core > build/godot/practice_core.log 2>&1; grep -E "^FAIL|passed" build/godot/practice_core.log`.
  Esperado: FAIL.
- [ ] **Step 3: implementar.**
- [ ] **Step 4:** a mesma linha com `-- test_practice_core test_battle_core test_match_menu test_event_core
  test_hunt_core`. Esperado: `passed`, sem FAIL.

### Task 4: A página do treino no menu de lutas

**Files:**
- Modify: `remake/game/ui/match_menu.gd`, `remake/game/ui/match_menu.tscn`, `remake/game/i18n/ui.csv`
- Test: `remake/game/tests/test_match_menu.gd`

**Interfaces:**
- Consumes: a tarefa 3.
- Produces:
  - `MatchMenu.choose("practice")` abre a página do treino;
  - `MatchMenu.cycle_team(index: int)`: fora → Azul → Vermelho → fora, pulando um time cheio;
  - `MatchMenu.cycle_field()`;
  - `MatchMenu.fight()` também no treino;
  - `MatchMenu.shown()` ganha:
    - `blue` e `red` (os índices, em ordem);
    - `practice_field` (o texto do botão);
    - `marks` (a marca de cada Digimon: "▲", "▼" ou "");
    - `teams` (o texto do resumo).

    `page` vale `"practice"` nessa página.

- [ ] **Step 1: os testes que falham** (`test_match_menu.gd`):
  - `test_the_practice_row`:
    - com dois, a última linha tem `id == "practice"`, texto que começa com `tr("MATCH_PRACTICE")` e recusa vazia;
    - com um, a recusa é `tr("PRACTICE_NO_TEAM")`.
  - `test_the_practice_page`:
    - `choose("practice")` dá `page == "practice"`, `blue == [0]`, `red == [1]` e Lutar ligado;
    - `cycle_team(0)` dá `blue == []` e `red == [0, 1]`, com Lutar desligado e a dica `tr("PRACTICE_NO_TEAM")`;
    - mais um `cycle_team(0)` dá `red == [1]`;
    - mais um dá `blue == [0]`;
    - o resumo é `tr("PRACTICE_TEAMS") % ["Koromon", "Koromon"]`.
  - `test_a_full_team_is_skipped`: com cinco, `cycle_team` no 2, no 3 e no 4. Esperado: `blue == [0, 2, 3]` e
    `red == [1, 4]`.
  - `test_the_field_and_its_marks`:
    - o campo começa em `tr("FIELD_N") % 1`, com `marks == ["", ""]`;
    - `cycle_field()` dá `tr("FIELD_N") % 2` e `marks == ["▲", "▲"]`;
    - mais dois voltam a `tr("FIELD_N") % 1`.
  - `test_practice_fight_starts_the_battle`: `cycle_strategy(0)` e `fight()` emitem `battle_started` com um
    `BattleCore` de dois lutadores e a oferta `"practice"`. O lutador 0 tem a estratégia `"special"`, lida como no
    `test_the_strategy_goes_into_the_battle`.
  - `test_practice_controller`: com `push_input`, ↓ até a linha do treino e A abrem a página; A num botão de time o
    gira; B volta à lista.
- [ ] **Step 2:** o `--import` (CSV) e depois `-- test_match_menu`. Esperado: FAIL.
- [ ] **Step 3: implementar.** A linha da lista é `tr("MATCH_PRACTICE") + " · " + tr("MATCH_PRACTICE_LINE")`.
- [ ] **Step 4:** `-- test_match_menu`. Esperado: `passed`.

### Task 5: O resultado do treino

**Files:**
- Modify: `remake/game/ui/battle_result.gd`, `remake/game/scripts/battle_scene.gd` (só se o resultado precisar dos
  nomes dos dois times), `remake/game/i18n/ui.csv`
- Test: `remake/game/tests/test_battle_scene.gd`

**Interfaces:**
- Consumes: a resposta de `finish_battle` do treino (tarefa 3).
- Produces: `BattleResult.show_result` com `result["practice"] == true`:
  - o título é `RESULT_BLUE_WINS` ou `RESULT_RED_WINS`, por `won`;
  - a nota é `RESULT_TIME_UP` quando o tempo acabou;
  - as linhas vêm na ordem de `fighters`, cada uma com `tr("PRACTICE_BLUE")` ou `tr("PRACTICE_RED")` + " — " antes
    do nome;
  - sem dinheiro e sem honras; Rever como numa luta livre.

- [ ] **Step 1: os testes que falham** (`test_battle_scene.gd`):
  - `test_a_practice_result`: uma cena com `begin_practice([0], [1], [], [], 0)` numa fazenda de dois. Depois de
    `skip()`:
    - o título é `tr("RESULT_BLUE_WINS")` se `result()["won"]`, senão `tr("RESULT_RED_WINS")`;
    - duas linhas, a primeira começando com `tr("PRACTICE_BLUE") + " — "` e a segunda com `tr("PRACTICE_RED") +
      " — "`;
    - o dinheiro e as honras escondidos, e Rever visível.
  - `test_a_practice_time_up` (Review Focus 5): `show_result` com `{"practice": true, "won": false, "time_up": true,
    "fighters": [...]}` feito à mão. Esperado: o título `tr("RESULT_RED_WINS")` e a nota `tr("RESULT_TIME_UP")`.
- [ ] **Step 2:** `-- test_battle_scene`. Esperado: FAIL.
- [ ] **Step 3: implementar.**
- [ ] **Step 4:** `-- test_battle_scene test_match_menu test_practice_core` e depois
  `ctest --preset dev -R remake_godot`. Esperado: `passed` e tudo verde.

### Task 6: O aceite, as imagens e as notas

**Files:**
- Create: `remake/game/tests/practice_acceptance.gd`, `remake/tests/practice_acceptance.py`,
  `remake/game/tests/practice_shots.gd`, `remake/game/tests/practice_shots.tscn` (com os `.uid`),
  `docs/notes/treino.md`
- Modify: `remake/CMakeLists.txt` (`remake_practice_acceptance`, `remake_practice_shots`), `remake/tests/shots.py`
  (o modo `practice`), `docs/plano-remake-hd2d.md` (a c2 feita)

**Interfaces:**
- Consumes: as tarefas 1 a 5; o jeito de `hunt_acceptance` (`battle_acceptance.run`) e de `hunt_shots`.

- [ ] **Step 1: o aceite.** `practice_acceptance.gd` parte da tela de título, nos layers inventados (como
  `hunt_acceptance.gd`). O save novo é editado para dois Koromon: o 0 forte (`Layers.STRONG`) e o 1 fraco
  (`Layers.WEAK`). O caminho, pelo controle:
  1. Continuar;
  2. o menu de lutas;
  3. ↓ até a linha do treino e A;
  4. Lutar;
  5. A em Pular e A em Continuar.

  `practice_acceptance.py` roda duas vezes, em duas pastas, e confere:
  - a página com `blue == [0]` e `red == [1]`;
  - o título "Azul venceu!" e duas linhas;
  - no save, o 0 com `battles == 1` e `wins == 1`, o 1 com `battles == 1` e `wins == 0`;
  - o dinheiro igual;
  - nenhum erro da Godot;
  - o `user://save` de quem joga intocado.

  Registrar como `remake_practice_acceptance` (`display`, `RUN_SERIAL`, TIMEOUT 900, as fixtures de
  `remake_hunt_acceptance`).
- [ ] **Step 2: as imagens.** O modo `practice` de `shots.py` grava `practice_page`, `practice_battle` e
  `practice_result` com os layers da ROM (como `hunt_shots`, com a fazenda editada para dois Digimon fortes) e confere
  que as três existem e diferem entre si. Registrar como `remake_practice_shots`. Olhar as três imagens.
- [ ] **Step 3: as notas.** `docs/notes/treino.md` traz:
  - a sonda de telas do original (o que foi visto e o que não foi);
  - como ficou;
  - os `Ruling:` do ledger.

  Em `docs/plano-remake-hd2d.md`, a c2 fica feita, com o link para o desenho e as notas.
- [ ] **Step 4: verificar.**
  - `ctest --preset dev -R "remake_practice_(acceptance|shots)"`. Esperado: os dois passam.
  - `ctest --preset dev -LE "long|perf" -j3`. Esperado: tudo verde.
  - `ctest --preset dev -R "remake_battle_(hits|stats|rewards)"`. Esperado: passam, sem mudança.
  - `python3 -I tools/check_no_game_data.py`. Esperado: limpo.
