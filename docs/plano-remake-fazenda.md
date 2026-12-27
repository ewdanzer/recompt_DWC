# Fazenda que cresce — plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans (execução nativa). Passos em checkbox.

**Goal:** comprar, melhorar e pôr cercados, dar casa aos Digimon, e as regras de quem mora com quem.

**Architecture:** `core/cages.{hpp,cpp}` tem as casas, o espaço, os comandos e as regras por tique, chamadas de `care.cpp`. A
ponte é `FarmCore`; a tela, uma aba da loja, `CageMenu` e uma linha da ficha; o campo, `scripts/farm_plots.gd`.

**Tech Stack:** C++20, Godot 4.8 (gdext), CTest, Python 3 (`-I`).

**Spec:** `docs/desenho-remake-fazenda.md`; fatos em `docs/rom-facts.md`, "Cercados e fazenda".

## Global Constraints

- Nenhum dado da ROM no repositório; os testes usam números e textos inventados.
- Toda regra cita a origem: um endereço ou "invented: docs/desenho-remake-fazenda.md".
- `remake/core/` não usa Godot, arquivos nem relógio do sistema. Código e comentários em inglês; textos em `ui.csv`.
- Os testes nunca tocam `user://save` nem `user://packs`.
- `LAYER_FORMAT` = `kBaseLayerExtractor` = 10; `kSaveVersion` = 8.

## Review Focus

1. Um save 7 (e um 1) com vários Digimon, sujeira e alguém descansando abre com todos na Sala de Espera e nada perdido (tarefa 1).
2. Guardar o cercado onde alguém mora, come ou descansa; vender ou soltar quem mora com outros (tarefa 2).
3. Sem a camada de crescimento, ou com um cercado que a camada não conhece: a fazenda abre e nada trava (tarefas 2 e 3).
4. A loja ou os cercados abertos enquanto o Digimon some, vira ovo ou o dinheiro acaba (tarefa 4).
5. Mais cercados no terreno do que o rank permite (save editado): o campo e a conta aguentam (tarefas 2 e 5).

---

### Task 1: camada 10 e save 8

**Files:** Modify `rom/{growth,shop}_tables.{hpp,cpp}`, `rom/species_table.hpp`, `rom_cache.gd`, `core/{growth_data,shop,digimon,farm}.hpp`,
`core/{growth_data,shop,farm_json,save}.cpp`, esquemas, `new_game.json`, testes e fixtures com `mini_ice`.

**Interfaces — Produces:** `FacilityKind::{capacity, likes}`; `Rank::{cells, cage_levels}`; `struct CageGood {kind, name, unlock,
value, title, price, upgrade, start}` e `ShopData::cages()`; `Facility {id, level, placed = true}`; `Waste::cage`;
`Digimon::{home = "waiting_room", crowded, cramped, lonely, company, exposed}`.

- [ ] Testes: a camada da ROM (tipo 35 `waiting_room`, lotação 8; 28 `infirmary`), o save 7 migrado e o 1. Falham.
- [ ] Implementar. `ctest --preset dev -R "remake_(core|growth_layer|shop_layer|extract)"` passa.

### Task 2: casas, comandos e regras

**Files:** Create `core/cages.{hpp,cpp}`, `core/tests/test_cages.cpp`. Modify `care.cpp`, `health.cpp`, `commands.cpp`, `training.cpp`, `shop.cpp`.

**Interfaces — Produces:** `cage_of(farm, i, growth*) -> string`; `CageState cage_state(farm, i, growth*)` `{living, capacity,
sick_mates, crowded, cramped, alone}`; `plot_cells`, `used_cells`, `cells_of(kind)`; `enum class CageRefusal {None, NoSuchCage,
NoSuchDigimon, NotOnSale, Owned, NotOwned, NoMoney, RankTooLow, TopLevel, NoSpace, Fixed, Already}`; `can_*` e o comando de
`buy_cage`, `upgrade_cage`, `place_cage`, `store_cage`, `move_home`; `upgrade_price(good, level)`; `cage_tick`, `cage_pass`.

- [ ] Testes, um por linha da tabela do desenho, com os limites (180/181, 240/241, 720/721). Falham.
- [ ] Implementar. `ctest --preset dev -R "remake_core"` passa.

### Task 3: ponte

**Files:** Modify `gdext/farm_core.{hpp,cpp}`; create `game/tests/{cage_layers,test_cage_core}.gd`.

**Interfaces — Produces:** `FarmCore.cages() -> {cells, used, list}` (cada um: id, name, owned, level, placed, price, upgrade, buy_refusal,
upgrade_refusal, place_refusal, unlock, value, title_name, cells, capacity, likes, trains, heals, keeper, living); `buy_cage`,
`upgrade_cage`, `place_cage`, `store_cage`, `move_home` -> recusa ou ""; no retrato de cada Digimon `home`, `home_name`, `cage`, `dirt`;
e `cages` (os do terreno, em ordem).

- [ ] Testes. Falham; implementar; `build/godot/gt.sh test_cage_core test_farm_core` passa.

### Task 4: loja, cercados e ficha

**Files:** Create `game/ui/cage_menu.{gd,tscn}`, `game/tests/test_cage_menu.gd`. Modify `shop_menu.gd`, `status_menu.gd`, `growth_text.gd`,
`hud.tscn`, `farm.gd`, `project.godot`, `ui.csv`.

- [ ] Testes com o controle: comprar, melhorar, guardar, mudar de casa, e a linha Casa. Falham; implementar; passam.

### Task 5: o campo

**Files:** Create `game/scripts/farm_plots.gd`, `game/tests/test_farm_plots.gd`. Modify `farm_director.gd`, `farm.tscn`.

**Interfaces — Produces:** `FarmPlots.apply(cages: Array)`, `FarmPlots.area(id) -> Array[Rect2]` (as células; vazio: sem cercados),
`FarmPlots.point(id, rng, from) -> Vector3` (um ponto a que se chega sem sair do cercado).

- [ ] Testes: cada Digimon anda só no seu, muda de lugar ao mudar de casa, e o que não cabe não é desenhado. Implementar; passam.

### Task 6: aceite, sonda e notas

**Files:** Create `tests/cage_acceptance.py`, `game/tests/{cage_acceptance,cage_shots}.gd`, `cage_shots.tscn`. Modify `care_probe.py`, `shots.py`,
`CMakeLists.txt`, `docs/notes/fazenda.md`, `docs/plano-remake-hd2d.md`.

- [ ] `care_probe.py --only cages` confirma no original solidão, aperto, lotação e gosto.
- [ ] Aceite com o controle: comprar, pôr, mudar de casa, adoecer por contágio, fechar e abrir. Imagens vistas.
- [ ] Suíte inteira, revisão final, uma passada de correções.
