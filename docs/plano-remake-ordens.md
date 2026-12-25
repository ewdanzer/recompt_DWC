# Plano: as ordens na luta (frente b2)

> **Para quem executa:** use superpowers:executing-plans (ou superpowers:subagent-driven-development), tarefa a
> tarefa. Os passos usam caixas (`- [ ]`).

**Meta:** a luta do remake ganha o medidor do time, as quatro ordens (focar, golpe forte, recuar, animar), a
obediência pela natureza, o menu de ordens que pausa a luta e rever a última luta, sem mudar em nada a luta de quem
não dá ordens.

**Arquitetura:**
- **O núcleo** (`remake/core/battle.*`, constantes em `orders.hpp`) guarda o medidor, aceita ou recusa cada ordem,
  sorteia a obediência num gerador próprio e faz o efeito dentro do próximo `tick()`, pelo caminho normal da escolha.
  Ele guarda as ordens aceitas e as reaplica no mesmo tick para rever.
- **A ponte** (`BattleCore`, `FarmCore`) expõe as ordens, o medidor e uma luta de rever sem token da fazenda.
- **A Godot** ganha o medidor e o menu de ordens na cena da luta, o balão, o botão Rever no resultado e "Rever a
  última luta" no menu de lutas.

**Tecnologia:** C++20, CMake, godot-cpp 10.0.1, Godot 4.8.

**Desenho:** [docs/desenho-remake-ordens.md](desenho-remake-ordens.md), de 2026-12-24 (com as respostas à checagem
do construtor). Ele é a autoridade: em conflito, vale o desenho, salvo as decisões abaixo, que o refinam.

## Restrições globais

- Valem as dos planos anteriores do remake: os testes C++ são executáveis com `CHECK`, registrados como `remake_*`;
  os que precisam de tela têm o rótulo `display`; os que levam minutos, `long`.
- **Determinismo:** em `remake/core/` não pode haver `time(`, `clock(`, `std::chrono::system_clock`,
  `std::random_device`, `rand(` nem `srand(` (`remake_core_determinism`).
- `remake/core/` não inclui Godot e não lê arquivos.
- **A luta sem ordens é a do b1, evento por evento.** Ao fim de cada tarefa que toca `battle.cpp` ou `battle.hpp`
  passam `remake_core_battle`, `remake_core_damage` e o resumo da tarefa 1 (`remake_core_orders`,
  `test_without_orders_is_b1`); no fim do plano, os longos `remake_battle_hits`, `remake_battle_stats` e
  `remake_battle_rewards`, sem nenhuma mudança neles.
- **Cada regra no código cita a origem** numa linha de comentário. Todas as regras desta frente são do remake:
  "invented: docs/desenho-remake-ordens.md".
- **Nenhuma tabela da ROM no repositório.** Esta frente não usa tabela nova; os fixtures usam números inventados.
  Antes de cada commit: `python3 -I tools/check_no_game_data.py --staged`.
- Textos em `remake/game/i18n/ui.csv` (português e inglês), sempre por `tr`.
- Os testes Godot nunca usam o `user://save` nem o `user://packs` de quem joga (pastas `user://test_save_<nome>`).
- Commits: um por marco, só quando o usuário pedir; mensagem em inglês com a linha `Co-Authored-By`.

## Decisões do plano (refinam o desenho)

- **O evento da ordem.** `Battle::order` não emite nada na hora: põe o evento `Order` numa fila que o próximo `tick()`
  emite antes dos seus. Rever aplica a ordem no começo do `tick()` em que `ticks()` é o tick gravado e emite a mesma
  fila: os dois fluxos de eventos ficam iguais.
- **O evento `Order`**: `actor` = o Digimon, `target` = o alvo do foco (ou −1), `move` = o nome da ordem (`focus`,
  `strong`, `retreat`, `cheer`), `amount` = 1 obedecida, 0 ignorada. O foco gera um evento por Digimon que o recebe.
- **O medidor por golpe** conta só `Hit` e `NoDamage` com `actor >= 0` (o dano de um estado, com ator −1, não é golpe).
  Sofrido: o alvo é do lado 0 (+6). Acertado: o ator é do lado 0 (+3).
- **Golpe forte "cabe"** é `tp_cost <= tp` (a regra é do remake; o `<` estrito da escolha do original não entra).
- **A provocação vence o foco**: um adversário provocando continua sendo o alvo, como no b1; o foco vale fora dela.
- **O gerador das ordens**: splitmix64 semeado por `setup.seed ^ 0x6F72646572730000` ("orders"). Ignorar quando
  `next() % 100 < chance`.
- **Códigos de recusa**: `over`, `fighter` (fora do lado 0, inválido ou caído), `target` (o foco sem um adversário de
  pé), `meter`, `pending` (o Digimon já tem golpe forte ou recuar em andamento), `no_special`.
- **A política "gulosa"** das medições mora em `remake/core/tests/order_policy.hpp` (só de testes e ferramentas):
  animar quem está com medo ou raiva; senão golpe forte para quem tem especial de ataque que cabe e nada pendente;
  senão focar o adversário de pé com menos HP, se nenhum Digimon do jogador tem foco. Nunca recua.
- **A tecla do menu de ordens**: a ação `battle_orders`, tecla E e o botão Y do controle (`JOY_BUTTON_Y`, 3), que a
  fazenda não lê enquanto a luta está aberta (`farm.gd` já ignora a entrada com `battle_scene != null`).
- **Rever na Godot** é a mesma cena (`BattleScene`) em modo de rever; da tela de resultado ela volta ao resultado; do
  menu de lutas volta à fazenda. Enquanto se revê a partir do menu, a fazenda fica pausada (`core.paused`) e volta ao
  que era depois.

## Onde pode falhar sem que as tarefas peçam (Review Focus)

1. **Uma ordem quando a luta acabou** (o menu aberto no último tick, ou pular com o menu à vista): recusada com `over`,
   sem tocar no medidor, e o menu fecha. Teste nas tarefas 2 e 7.
2. **O alvo do foco cai durante o foco**: os Digimon voltam ao adversário mais próximo, sem andar até um caído. Teste
   na tarefa 3.
3. **Rever duas vezes, ou rever e continuar**: a fazenda não muda (sem recompensa nem inscrição de novo), e o segundo
   rever dá os mesmos eventos. Teste nas tarefas 6 e 8.
4. **Um Digimon caído no menu**: não aparece entre os que recebem ordens; num 3 contra 3 com dois caídos, o menu não
   pergunta quem. Teste na tarefa 7.
5. **O menu aberto em 4×**: a luta para; ao fechar, volta em 4×; pular e a velocidade não respondem com o menu aberto.
   Teste na tarefa 7.

---

### Marco M1 — Núcleo

#### Task 1: O resumo da luta sem ordens

O resumo é gravado **antes** de qualquer mudança no núcleo; depois ele guarda a promessa "a luta sem ordens é a do b1".

**Files:**
- Create: `remake/core/tests/test_orders.cpp`
- Modify: `remake/CMakeLists.txt` (perto de `remake_core_battle`)

**Interfaces:**
- Produces: `uint64_t digest(const std::vector<BattleEvent>&, const BattleResult&)` (FNV-1a 64 sobre `kind`, `tick`,
  `actor`, `target`, `move`, `amount`, `critical` de cada evento, depois `player_won`, `time_up`, `ticks` e cada
  `FighterEnd`), local ao teste; o executável `test_orders` e o teste `remake_core_orders`.

- [ ] **Step 1: Escrever o teste com os seis cenários e resumos 0**

Copie de `test_battle.cpp` os auxiliares `species()`, `data()`, `rules()`, `at()`, `fighter()`, `one_on_one()` e
`begin()`. Os seis cenários, todos com o fixture (`battle_fixture.hpp`):

| # | Lado 0 | Lado 1 | Semente |
|---|---|---|---|
| 1 | `fighter("koromon")` | `fighter("tokomon")` | 1 |
| 2 | `fighter("koromon", 9)` | `fighter("numemon", 4)` | 2 |
| 3 | `fighter("pagumon")` | `numemon`, `monzaemon`, `andromon`, nível 5 | 3 |
| 4 | o de `test_determinism` (3 contra 3, SP 2 e 3 no `monzaemon`) | | 7 |
| 5 | `fighter("koromon", 6, Strategy::Special)` | `fighter("tokomon", 6, Strategy::Support)` com SP {1, 3} | 11 |
| 6 | `fighter("andromon", 3)` com HP 3000 | `fighter("andromon", 3)` com HP 3000 (até o tempo) | 5 |

```cpp
void test_without_orders_is_b1() {
    const std::array<uint64_t, 6> expected = {0, 0, 0, 0, 0, 0};  // b1's, recorded before the orders (task 1)
    for (size_t k = 0; k < 6; k++) {
        auto b = begin(scenario(k), d);
        const auto events = b->run_to_end();
        const uint64_t got = digest(events, b->result());
        if (got != expected[k]) std::fprintf(stderr, "scenario %zu: digest 0x%016llx\n", k + 1, (unsigned long long)got);
        CHECK(got == expected[k]);
    }
}
```

- [ ] **Step 2: Rodar e ver falhar**

Run: `cmake --preset dev && cmake --build --preset dev --target test_orders && ./build/dev/remake/test_orders`
Expected: FAIL, seis linhas `scenario N: digest 0x…`.

- [ ] **Step 3: Gravar os seis resumos do b1 no teste**

Os valores impressos vão para `expected`. O cenário 6 tem de acabar por tempo (`CHECK(b->result().time_up)` só nele);
se não acabar, suba o HP dos dois até acabar e grave o novo resumo.

- [ ] **Step 4: Rodar e ver passar**

Run: `./build/dev/remake/test_orders && ctest --preset dev -R remake_core_orders`
Expected: PASS.

#### Task 2: O medidor, a ordem e a obediência

**Files:**
- Create: `remake/core/orders.hpp`
- Modify: `remake/core/battle.hpp`, `remake/core/battle.cpp`
- Test: `remake/core/tests/test_orders.cpp`

**Interfaces:**
- Consumes: o resumo da tarefa 1.
- Produces, em `battle.hpp`:
  ```cpp
  enum class OrderKind : uint8_t { Focus, Strong, Retreat, Cheer };
  struct Order { uint32_t tick = 0; OrderKind kind = OrderKind::Focus; uint32_t fighter = 0; int32_t target = -1;
                 bool operator==(const Order&) const = default; };
  struct OrderAnswer { bool accepted = false, obeyed = false; std::string refusal; uint32_t cost = 0; };
  // BattleEventKind gains Order (after End)
  class Battle { …
      OrderAnswer order(OrderKind, uint32_t fighter, int32_t target = -1);  // between ticks
      uint32_t meter() const;
      static uint32_t cost(OrderKind);
      const std::vector<Order>& orders() const;  // the accepted ones, as given
  };
  const char* order_name(OrderKind);              // "focus", "strong", "retreat", "cheer"
  std::optional<OrderKind> order_kind(std::string_view);
  ```
- Produces, em `orders.hpp` (cada linha com "invented: docs/desenho-remake-ordens.md"): `kMeterMax` 100,
  `kMeterStart` 30, `kMeterTicksPerPoint` 30, `kMeterHitTaken` 6, `kMeterHitLanded` 3, `kOrderCost` {40, 60, 30, 50}
  (na ordem de `OrderKind`), `kFocusTicks` 600, `kRetreatTicks` 180, `kIgnoreChance[8][4]` (a tabela do desenho) e
  `kOrderSeedSalt`.

Nesta tarefa a ordem aceita e obedecida só marca o lutador (os campos do foco, do golpe forte e de recuar, e `decide`);
os efeitos na escolha vêm na tarefa 3.

- [ ] **Step 1: Escrever os testes**

```cpp
void test_meter_fills() {
    // starts at 30; +1 every 30 ticks; stops at 100; a hit taken +6, a hit landed +3, by events with actor >= 0
    auto b = begin(one_on_one(fighter("koromon"), fighter("tokomon"), 1), d);
    CHECK(b->meter() == 30);
    uint32_t taken = 0, landed = 0, last = 30;
    for (uint32_t t = 1; t <= 600 && !b->over(); t++) {
        for (const BattleEvent& e : b->tick())
            if ((e.kind == Kind::Hit || e.kind == Kind::NoDamage) && e.actor >= 0)
                (e.target == 0 ? taken : landed)++;
        const uint32_t want = std::min<uint32_t>(100, 30 + t / 30 + 6 * taken + 3 * landed);
        CHECK(b->meter() == want);
        last = b->meter();
    }
    // once over, nothing fills
    b->run_to_end();
    const uint32_t at_end = b->meter();
    b->tick();
    CHECK(b->meter() == at_end);
}
void test_order_refusals() {
    // meter 30: Retreat (30) is paid, Focus (40) is not -> "meter"; a foe as fighter -> "fighter"; focus on a player
    // fighter or an index out of range -> "target"; a second Retreat while the first runs -> "pending"; a fighter
    // with no special or TP 0 -> "no_special"; after the end -> "over". A refused order changes neither the meter
    // nor orders().
}
void test_docile_always_obeys() {
    // nature 0, 50 battles with seeds 1..50: every accepted order is obeyed and costs kOrderCost
}
void test_ignored_costs_half() {
    // nature 6 (bold), Retreat: across 2000 orders on fresh battles the ignored share is 60 % +- 5; an ignored order
    // costs 15 (half of 30, rounded down), emits Order with amount 0 and marks nothing on the fighter
}
void test_rage_and_fear_block_orders() {
    // status 1 (rage): Focus and Retreat always ignored; status 2 (fear): Focus and Strong always ignored; Cheer obeyed
    // in both (nature 0, the status set by a battle state the fixture reaches, or by a test-only setter)
}
void test_an_ignored_order_leaves_the_battle_as_it_was() {
    // nature 6, a Retreat ignored at tick 100: the events after it (minus the Order event) equal scenario 1's
}
void test_order_event_comes_with_the_next_tick() {
    // order() returns at once; the next tick()'s first event is Order (tick = the battle's ticks() when given)
}
```

`test_rage_and_fear_block_orders` precisa pôr um estado num lutador: se nenhum cenário do fixture o põe num tick
previsível, a tarefa cria `void Battle::set_status_for_test(uint32_t fighter, uint32_t status)` (comentado "tests
only") em vez de procurar uma semente.

- [ ] **Step 2: Rodar e ver falhar** (não compila: `order`, `meter`, `OrderKind`)

Run: `cmake --build --preset dev --target test_orders`
Expected: erro de compilação.

- [ ] **Step 3: Implementar**

O medidor anda no fim de cada `tick()` que a luta não acabou: o tempo e os eventos do próprio tick. `order()`
confere a recusa nesta ordem: `over`, `fighter`, `target` (só no foco), `pending` (não no foco), `no_special` (só no
golpe forte: nenhuma das vagas 1 e 2 com `tp_cost <= tp`), `meter`. Depois sorteia a obediência (raiva e medo antes da
tabela), cobra, marca o lutador e põe o evento na fila. O foco sorteia e marca cada Digimon do lado 0 de pé.

- [ ] **Step 4: Rodar e ver passar**

Run: `cmake --build --preset dev --target test_orders test_battle test_damage && ./build/dev/remake/test_orders && ctest --preset dev -R "remake_core_(orders|battle|damage|determinism)"`
Expected: PASS, com `test_without_orders_is_b1` inalterado.

#### Task 3: Os efeitos das quatro ordens

**Files:**
- Modify: `remake/core/battle.hpp` (`FighterView`), `remake/core/battle.cpp` (`choose`, `step`)
- Test: `remake/core/tests/test_orders.cpp`

**Interfaces:**
- Consumes: `Battle::order` e os campos marcados da tarefa 2.
- Produces: `FighterView` ganha `int8_t order = -1` (o `OrderKind` em andamento: `Strong` pendente ou `Retreat`
  correndo; −1 nenhum), `int32_t focus = -1` (o alvo do foco, enquanto vale) e `uint32_t order_ticks = 0` (o que falta
  do foco ou de recuar).

- [ ] **Step 1: Escrever os testes**

```cpp
void test_focus_picks_the_target() {
    // 3 against 3, nature 0, meter raised by playing until >= 40, Focus on the farthest foe: every player strike for
    // the next 600 ticks hits that foe while it stands (unless a foe provokes); after 600 ticks, back to the nearest
}
void test_focus_target_falls() {
    // Focus on a foe with HP 1: once it falls, the next choices target the nearest standing foe (Review Focus 2)
}
void test_strong_uses_the_strongest_special() {
    // a fighter with both slots (fixture specials of different power, TP enough for both): Strong -> the next player
    // strike is the slot of higher power, even with the Normal strategy and the phase's TP budget at 0
}
void test_strong_waits_for_the_cooldown() {
    // given right after a strike: the special comes once the cooldown is out, not before; the order shows in
    // view().order until then
}
void test_retreat_walks_away() {
    // Retreat: for 180 ticks no Hit/Support event has the fighter as actor and its distance to the nearest foe does
    // not shrink below Pace's farthest keep_at once reached; view().order_ticks counts down from 180
}
void test_cheer_clears_the_status_and_acts() {
    // a fighter with a status (set_status_for_test if needed): Cheer -> status 0 at once and a choice on the next tick
}
void test_a_strike_in_progress_is_not_cut() {
    // an order given between a strike's start and its impact: the impact still comes (its Hit event)
}
```

- [ ] **Step 2: Rodar e ver falhar**

Run: `cmake --build --preset dev --target test_orders && ./build/dev/remake/test_orders`
Expected: FAIL nos sete testes novos.

- [ ] **Step 3: Implementar em `choose` e `step`**

Em `choose`: recuar correndo → andar para `Pace::keep_at` mais longe, sem golpe nem SP; golpe forte pendente e recarga
zerada → o especial de ataque de maior poder com `tp_cost <= tp` (empate, a vaga 1), alvo pelo foco se houver; senão o
caminho do b1, com `nearest_foe` trocado pelo alvo do foco quando ele está de pé. Em `step`: o foco e recuar contam
ticks; um golpe pendente cuja recarga zera marca `decide`. Animar já tirou o estado na tarefa 2 (`decide`).

- [ ] **Step 4: Rodar e ver passar**

Run: `cmake --build --preset dev --target test_orders test_battle && ./build/dev/remake/test_orders && ctest --preset dev -R "remake_core_(orders|battle|damage|determinism)"`
Expected: PASS, resumo da tarefa 1 inalterado.

#### Task 4: Rever

**Files:**
- Modify: `remake/core/battle.hpp`, `remake/core/battle.cpp`
- Test: `remake/core/tests/test_orders.cpp`

**Interfaces:**
- Produces: `void Battle::schedule(std::vector<Order>)` — cada ordem é aplicada por `order()` no começo do `tick()` em
  que `ticks()` é igual ao seu `tick`, antes do resto do tick; uma ordem agendada que seria recusada é uma falha de
  rever (`std::fprintf` e a ordem descartada; o teste a pega).

- [ ] **Step 1: Escrever os testes**

```cpp
void test_replay_gives_the_same_battle() {
    // for scenarios 3 and 4, nature 6 (orders obeyed and ignored): play with the greedy policy (task 5's header may
    // not exist yet: a fixed list of orders at fixed ticks is enough), keep the events, the result and orders();
    // a fresh battle with schedule(orders()) and run_to_end() gives the same events, the same result and the same
    // orders(); a second replay too (Review Focus 3)
}
void test_replay_without_orders_is_the_battle() {
    // schedule({}) -> the digest of task 1
}
```

- [ ] **Step 2: Rodar e ver falhar**

Run: `cmake --build --preset dev --target test_orders`
Expected: erro de compilação (`schedule`).

- [ ] **Step 3: Implementar `schedule`**

- [ ] **Step 4: Rodar e ver passar**

Run: `./build/dev/remake/test_orders && ctest --preset dev -R "remake_core_(orders|battle)"`
Expected: PASS.

#### Task 5: A régua do conselho (calibração)

**Files:**
- Create: `remake/core/tests/order_policy.hpp`
- Modify: `remake/core/tests/test_orders.cpp`, `remake/core/tests/battle_report.cpp`, e `remake/core/orders.hpp` se a
  calibração mexer nos números

**Interfaces:**
- Produces: `std::optional<Order> greedy_order(const Battle&)` (a política das decisões do plano; `tick` vem de
  `ticks()`) e `uint32_t play_greedy(Battle&)` (joga até o fim dando a ordem gulosa a cada tick, devolve quantas
  foram aceitas). `battle_report` ganha `--orders greedy`, que imprime a coluna "com ordens" ao lado da de hoje.

- [ ] **Step 1: Achar no fixture um confronto de cerca de 50 %**

Com `koromon` contra `tokomon`, nature 0, 200 sementes, varie o nível do lado 0 (e, se preciso, o do lado 1) até as
vitórias sem ordens ficarem entre 40 % e 60 %. Esse par vira `balanced()` no teste, com um comentário de como foi achado.
O confronto perdido é `fighter("koromon", 3)` contra três `fighter("andromon", 8)`: sem ordens, até 5 % das vitórias.

- [ ] **Step 2: Escrever os testes da régua**

```cpp
void test_orders_turn_close_battles() {
    // balanced(), seeds 1..200: wins with play_greedy minus wins without, in points, within [10, 30]
}
void test_orders_do_not_win_lost_battles() {
    // the lost match-up, seeds 1..200: wins with play_greedy <= 10 %
}
void test_orders_a_battle_affords() {
    // balanced(), seeds 1..200: the mean of play_greedy's count within [2, 4]
}
```

- [ ] **Step 3: Rodar e ler os números**

Run: `cmake --build --preset dev --target test_orders && ./build/dev/remake/test_orders`
Expected: os três testes imprimem as medidas (`wins without/with`, `mean orders`), passem ou não.

- [ ] **Step 4: Calibrar**

Se uma medida sai da faixa, mude `kMeterStart`, os ganhos ou os custos em `orders.hpp`, um passo por vez, e meça de
novo. Cada mudança é uma linha `Ruling:` no registro da execução, com as medidas antes e depois. O formato das ordens
e a tabela da natureza não mudam. Se nenhuma combinação razoável fecha as três faixas, a régua mais importante é a do
confronto perdido (o desenho, "O que não pode acontecer"); registre a que ficou fora.

- [ ] **Step 5: A camada real**

Run: `./build/dev/remake/battle_report --base build/dev/remake/extract-test/a --orders greedy` e o mesmo com
`--title` dos seis títulos da tabela de `docs/notes/batalha.md`.
Expected: os quatro de primavera continuam vencidos no dia 1; o "Tough Digitizer" e o "Wild Hunters" ficam abaixo de
10 % com ordens. A saída fica em `build/battle/report-orders.txt` para as notas da tarefa 9.

- [ ] **Step 6: Rodar tudo do núcleo**

Run: `ctest --preset dev -R "remake_core"`
Expected: PASS.

### Marco M2 — Ponte

#### Task 6: `BattleCore` e `FarmCore` com ordens e rever

**Files:**
- Modify: `remake/gdext/battle_core.hpp`, `remake/gdext/battle_core.cpp`, `remake/gdext/farm_core.hpp`,
  `remake/gdext/farm_core.cpp`
- Test: `remake/game/tests/test_battle_core.gd`

**Interfaces:**
- Consumes: `Battle::order`, `meter`, `cost`, `orders`, `schedule`, `FighterView` (tarefas 2–4).
- Produces:
  - `BattleCore.order(kind: String, fighter: int, target: int) -> Dictionary` (`accepted`, `obeyed`, `refusal`,
    `cost`); um `kind` desconhecido é recusado com `refusal` = `kind`.
  - `BattleCore.meter() -> int`, `BattleCore.costs() -> Dictionary` (`{"focus": 40, "strong": 60, "retreat": 30,
    "cheer": 50}`), `BattleCore.is_replay() -> bool`.
  - `snapshot()` ganha `"meter"` e, por lutador, `"order"` (`""`, `"strong"` ou `"retreat"`), `"focus"` (int, −1) e
    `"order_ticks"`.
  - `battle_event` ganha o tipo `"order"`, com `"order"` (o nome) e `"obeyed"` (bool), além de `actor` e `target`.
  - `FarmCore.last_battle() -> Dictionary`: `{}` sem registro; senão `{"offer": id, "name": nome da oferta, "won",
    "orders": quantas}`. Só uma luta que passou por `finish_battle` vira a última.
  - `FarmCore.replay_battle() -> BattleCore`: `null` sem registro; senão um `BattleCore` novo, com os mesmos rótulos,
    `schedule` das ordens e token 0 — `finish_battle` o recusa com `"no_battle"` e `abandon_battle` não faz nada.

- [ ] **Step 1: Escrever os testes**

```gdscript
func test_orders_through_the_bridge() -> bool:
	# the Spring Cup (1 vs 3, battle_layers.gd): meter() == 30; costs() as above; order("retreat", 0, -1) accepted
	# (nature of the fixture's Digimon) and meter() lower by 30 or 15; order("focus", 0, 1) refused "meter" when
	# short; order("dance", 0, -1) refused "dance"; the next advance() emits one battle_event of kind "order"
func test_snapshot_shows_the_meter_and_the_order() -> bool:
	# after an obeyed Retreat: snapshot()["meter"] and fighters[0]["order"] == "retreat", order_ticks > 0
func test_replay_is_the_same_battle_and_changes_nothing() -> bool:
	# a battle with an order, played to the end and finished: last_battle() has orders == 1; the farm's snapshot is
	# kept; replay_battle() played with skip() emits the same events (kind, tick, actor, target, amount) as the
	# battle; finish_battle(replay)["refusal"] == "no_battle"; the snapshot equals the kept one; a second replay too
func test_abandoned_battle_is_not_the_last() -> bool:
	# begin_battle then abandon_battle: last_battle() stays {} (or the one before)
```

- [ ] **Step 2: Rodar e ver falhar**

Run: `cmake --build --preset dev --target dwc_remake && build/godot/godot --headless --path remake/game -s res://tests/run_tests.gd -- test_battle_core > build/godot/b2-t6.log 2>&1; grep -E "FAIL|passed" build/godot/b2-t6.log`
Expected: FAIL nos quatro novos.

- [ ] **Step 3: Implementar**

`FarmCore::finish_battle` guarda o registro (o `BattleSetup`, as ordens, os rótulos, a oferta) depois de aplicar a
luta; `begin_battle` não o apaga.

- [ ] **Step 4: Rodar e ver passar**

Run: o comando do passo 2 e `ctest --preset dev -R "remake_godot"`
Expected: PASS.

### Marco M3 — Godot

#### Task 7: O medidor e o menu de ordens na cena

**Files:**
- Create: `remake/game/ui/orders_menu.gd`, `remake/game/ui/orders_menu.tscn` (e os `.uid`)
- Modify: `remake/game/scenes/battle.tscn`, `remake/game/scripts/battle_scene.gd`, `remake/game/project.godot`
  (ação `battle_orders`), `remake/game/i18n/ui.csv`
- Test: `remake/game/tests/test_battle_orders.gd` (novo)

**Interfaces:**
- Consumes: a ponte da tarefa 6.
- Produces:
  - `OrdersMenu` (`class_name`): `open(battle: BattleCore, names: Array[String])`, `close()`, `shown() -> Dictionary`
    (`{"visible", "step": "order"|"digimon"|"target", "orders": [{"kind", "cost", "enabled", "reason"}], "choices":
    [nomes]}`), `pick(index: int)` (escolhe na lista do passo atual, como o botão), sinais `order_chosen(kind: String,
    fighter: int, target: int)` e `closed`.
  - `BattleScene.open_orders()`, `BattleScene.give_order(kind: String, fighter: int, target: int) -> Dictionary` (o
    que `battle.order` responde, com o balão e a linha do registro), e `shown()` ganha `"meter"`, `"orders_open"`,
    `"balloons"` (os textos à vista).
  - Textos: `ORDERS`, `ORDER_FOCUS`, `ORDER_STRONG`, `ORDER_RETREAT`, `ORDER_CHEER`, `ORDER_COST_N`,
    `ORDER_REFUSED_METER`, `ORDER_REFUSED_PENDING`, `ORDER_REFUSED_NO_SPECIAL`, `ORDER_REFUSED_TARGET`,
    `ORDER_REFUSED_OVER`, `ORDER_PICK_DIGIMON`, `ORDER_PICK_TARGET`, `ORDER_IGNORED`, `LOG_ORDER`,
    `LOG_ORDER_IGNORED`.

- [ ] **Step 1: Escrever os testes**

```gdscript
func test_the_menu_pauses_the_battle() -> bool:
	# scene at 4x; open_orders(): shown()["orders_open"]; 120 frames of _frames(): battle.snapshot()["ticks"] does
	# not move; cycle_speed() and skip() do nothing while open; close(): ticks move again at 4x (Review Focus 5)
func test_orders_short_of_meter_are_disabled_with_the_reason() -> bool:
	# meter 30: retreat enabled; focus, strong, cheer disabled, reason "ORDER_REFUSED_METER" translated
func test_one_digimon_skips_the_choice() -> bool:
	# 1 vs 3: pick(retreat) emits order_chosen("retreat", 0, -1) at once; pick(focus) asks the target (3 foes)
func test_fallen_digimon_are_not_offered() -> bool:
	# 3 vs 3 with two of the player's down (battle_layers.gd HP edits): the menu does not ask which Digimon
	# (Review Focus 4)
func test_order_shows_a_balloon_and_a_log_line() -> bool:
	# give_order("retreat", 0, -1): a balloon (the order's name, or ORDER_IGNORED) and, after the next frame, a log
	# line LOG_ORDER or LOG_ORDER_IGNORED
func test_order_after_the_end_is_refused() -> bool:
	# skip(), then give_order(...)["refusal"] == "over" and the meter unchanged; open_orders() does nothing (Review
	# Focus 1)
```

- [ ] **Step 2: Rodar e ver falhar**

Run: `build/godot/godot --headless --path remake/game -s res://tests/run_tests.gd -- test_battle_orders > build/godot/b2-t7.log 2>&1; grep -E "FAIL|passed" build/godot/b2-t7.log`
Expected: FAIL (arquivo e classe ainda não existem).

- [ ] **Step 3: Implementar**

O medidor é uma barra embaixo, no centro, com uma marca em cada custo; o botão **Ordens** fica ao lado de 4× e
Pular. `advance` não avança a luta com o menu aberto. O menu é uma lista com foco do teclado e do controle, no tema da
interface; cancelar volta um passo e, no primeiro, fecha. Rode `--import` depois de criar a classe.

- [ ] **Step 4: Rodar e ver passar**

Run: o comando do passo 2 e `ctest --preset dev -R "remake_godot"`
Expected: PASS.

#### Task 8: Rever

**Files:**
- Modify: `remake/game/scripts/battle_scene.gd`, `remake/game/scenes/battle.tscn`, `remake/game/ui/battle_result.gd`,
  `remake/game/ui/battle_result.tscn`, `remake/game/ui/match_menu.gd`, `remake/game/ui/match_menu.tscn`,
  `remake/game/scripts/farm.gd`, `remake/game/i18n/ui.csv`
- Test: `remake/game/tests/test_battle_orders.gd`, `remake/game/tests/test_match_menu.gd`

**Interfaces:**
- Consumes: `FarmCore.last_battle()`, `FarmCore.replay_battle()`, `BattleCore.is_replay()`.
- Produces:
  - `BattleResult` ganha o botão **Rever** e o sinal `replay_requested`.
  - `BattleScene.replay()` (da tela de resultado: troca a luta pela de rever, sem menu de ordens, com 1×/2×/4×,
    Pausar, Pular e Voltar; no fim, ou com Voltar, mostra o mesmo resultado de antes) e
    `BattleScene.start_replay(core: FarmCore, battle: BattleCore)` (do menu de lutas: no fim, ou com Voltar, emite
    `finished({})`). `shown()` ganha `"replay"` e `"paused"`.
  - `MatchMenu` ganha "Rever a última luta" (visível com `last_battle()` não vazio) e o sinal
    `replay_started(battle: BattleCore)`; `farm.gd` abre a cena com `start_replay`, pausa a fazenda e a devolve ao
    estado de antes no `finished`.
  - Textos: `REPLAY`, `REPLAY_LAST`, `REPLAY_BACK`, `REPLAY_PAUSE`, `REPLAY_RESUME`.

- [ ] **Step 1: Escrever os testes**

```gdscript
func test_replay_from_the_result_shows_the_same_log() -> bool:
	# a battle with one order through give_order, played at 4x to the end; the result's lines kept; replay(): the
	# orders menu cannot open, shown()["replay"]; played to the end at 4x the log lines equal the battle's; the result
	# panel shows again with the same lines; the farm's snapshot equals the one after finish (Review Focus 3)
func test_replay_pause_and_back() -> bool:
	# replay(): pause stops the ticks, resume moves them; Back shows the result at once
func test_replay_twice_is_the_same() -> bool:
	# replay() twice: the same log both times
```

E em `test_match_menu.gd`:

```gdscript
func test_replay_last_appears_after_a_battle() -> bool:
	# no battle yet: the button hidden; after begin_battle + skip + finish_battle: visible; pressing it emits
	# replay_started with a BattleCore whose is_replay() is true
```

- [ ] **Step 2: Rodar e ver falhar**

Run: `build/godot/godot --headless --path remake/game -s res://tests/run_tests.gd -- test_battle_orders test_match_menu > build/godot/b2-t8.log 2>&1; grep -E "FAIL|passed" build/godot/b2-t8.log`
Expected: FAIL nos quatro novos.

- [ ] **Step 3: Implementar**

- [ ] **Step 4: Rodar e ver passar**

Run: o comando do passo 2 e `ctest --preset dev -R "remake_godot"`
Expected: PASS.

#### Task 9: Imagens, aceite, notas e a suíte

**Files:**
- Modify: `remake/game/tests/battle_shots.gd`, `remake/tests/shots.py`, `remake/game/tests/battle_acceptance.gd`,
  `remake/tests/battle_acceptance.py`
- Create: `docs/notes/ordens.md`
- Modify: `docs/plano-remake-hd2d.md` (o b2 feito, com o link das notas), `docs/notes/batalha.md` ("O que fica para o
  b2 e o b3": o b2 aponta para as notas novas)

- [ ] **Step 1: As imagens**

`battle_shots.gd` ganha, depois de `battle_1`: `orders` (o menu aberto, no passo das ordens), uma ordem dada e
`order_balloon` (o balão à vista); depois de `result`: `replay` (a cena revendo, uns quadros depois de Rever).
`BATTLE_SHOTS` em `shots.py` ganha os três nomes, e o painel do menu de ordens entra na conferência de painéis dentro
da imagem (`orders_panel`).

Run: `ctest --preset dev -R remake_battle_shots` e olhar as nove imagens em `build/battle/shots/`.
Expected: PASS; o medidor, o menu e o balão legíveis em 1080p.

- [ ] **Step 2: O aceite**

Em `battle_acceptance.gd`, na primeira luta (a "Spring Cup"): antes de 4×, abrir as ordens pelo controle (Y), dar
recuar ao Digimon (o único), conferir o balão; no resultado, Rever (A no botão), 4×, até o fim, conferir que o
registro tem a linha da ordem e que o resultado voltou com as mesmas linhas; Continuar. O resto do roteiro não muda:
os três títulos, o rank 2, o prazo e a evolução. `battle_acceptance.py` confere os campos novos do `<run>.json`
(`order_given`, `replay_log_matches`).

Run: `ctest --preset dev -R remake_battle_acceptance`
Expected: PASS.

- [ ] **Step 3: As notas**

`docs/notes/ordens.md`, no formato de `docs/notes/batalha.md`: o que entrou; onde está cada parte; as regras (todas do
remake) com os números finais da calibração; a tabela do `battle_report` com e sem ordens (de
`build/battle/report-orders.txt`); as decisões; os testes; como conferir com os olhos (`--open-match`, uma luta, o
menu de ordens, Rever).

- [ ] **Step 4: A suíte inteira**

Run: `cmake --build --preset dev && ctest --preset dev > build/dev/b2-full.log 2>&1; tail -15 build/dev/b2-full.log`
(em segundo plano: cerca de 32 minutos) e `python3 -I tools/check_no_game_data.py`.
Expected: 100 % dos testes (os longos `remake_battle_hits`, `remake_battle_stats` e `remake_battle_rewards` sem
mudança); a guarda limpa.
