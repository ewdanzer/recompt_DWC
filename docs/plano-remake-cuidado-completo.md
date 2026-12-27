# Cuidado completo — plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans (execução nativa). Passos em checkbox.

**Goal:** a sujeira, a fome e o cansaço adoecem e ferem, e curativo, remédio, proteína e carinho servem para alguma coisa.

**Architecture:** `core/health.cpp` guarda as regras do estresse, da doença e da beira da morte, chamadas do tique, da noite
e da volta de uma luta (`care.cpp`). Comandos `feed_protein`, `cure` e `pet` em `Farm`. Ponte em `FarmCore`; `CarePanel` na
ficha.

**Tech Stack:** C++20, Godot 4.8 (gdext), CTest, Python 3 (`-I`).

**Spec:** `docs/desenho-remake-cuidado-completo.md`; fatos em `docs/rom-facts.md`, "Saúde e estresse".

## Global Constraints

- Nenhum dado da ROM no repositório; os testes usam números e textos inventados.
- Toda regra cita a origem: um endereço ou "invented: docs/desenho-remake-cuidado-completo.md".
- `remake/core/` não usa Godot, arquivos nem relógio do sistema. Código e comentários em inglês; textos em `ui.csv`.
- Os testes nunca tocam `user://save` nem `user://packs`.
- `LAYER_FORMAT` = `kBaseLayerExtractor` = 9; `kSaveVersion` = 7.

## Review Focus

1. Um save 6 com estresse e fama abre com cansaço e vínculo iguais, e nada mais muda (tarefa 1).
2. Doente ou à beira da morte no meio de uma refeição, do descanso ou do carinho: nada trava nem conta em dobro (tarefa 2).
3. O item acaba, ou o Digimon sara, com o painel aberto: o botão muda e o item não se gasta (tarefa 4).
4. Um Digimon volta a ovo por descuido com a ficha, o painel ou o menu de times abertos (tarefas 2 e 4).
5. A camada antiga no cache, ou nenhuma: a fazenda abre e as regras que não dependem dela valem (tarefas 1 e 2).

---

### Task 1: nomes, camada 9 e save 7

**Files:** Modify `remake/rom/growth_tables.cpp`, `species_table.hpp`, `rom_cache.gd`, `core/{digimon,growth_data}.hpp`,
`growth_data.cpp`, `farm_json.cpp`, `save.{hpp,cpp}`, esquemas, `new_game.json`, testes que usam os nomes antigos.

**Interfaces — Produces:** `EffectKind {Satiety, Hp, Battles, Stress, Bond, Fatigue}` (`"stress"`, `"bond"`, `"fatigue"`);
`Digimon::{bond, fatigue, stress, boost, protein_bites, protein_on_floor, food_age, since_dirty, untreated, starving, dying,
petting}` (u32), salvos com esses nomes.

- [ ] Teste do save: v6 com `stress` 40 e `renown` 7 abre com `fatigue` 40, `bond` 7, `stress` 0 e os novos em 0. Falha.
- [ ] Renomear, migrar, extrair os efeitos 2 e 3. `ctest --preset dev -R "remake_core|remake_growth_layer|remake_extract"` passa.

### Task 2: as regras

**Files:** Create `remake/core/health.{hpp,cpp}`, `core/tests/test_health.cpp`. Modify `care.cpp`, `commands.cpp`, `evolution.cpp`,
`farm.{hpp,cpp}`, `titles.cpp`, `battle.{hpp,cpp}`, `mail.cpp`.

**Interfaces — Produces:** `EventKind::{Sick, NearDeath, Recovered, Cured}` (`Cured`: outcome 1 curou, 0 falhou; id do item);
`Refusal::{Rotten, NotNeeded, NoItem, Busy}`; `Farm::feed_protein(i)`, `Farm::cure(i, Cure::{Bandage, Medicine})`,
`Farm::pet(i)`, `can_*` sem mudar nada; `uint32_t cure_chance(Cure, stage)`; `Combatant::boost`.

- [ ] Testes, um por linha da tabela do desenho, com os limites (60/61 tiques, 1 199/1 200, 1 440/1 441, HP 10 % e acima). Falham.
- [ ] Implementar. `ctest --preset dev -R "remake_core"` passa.

### Task 3: loja e cartas

**Files:** Modify `core/shop.cpp`, `data/remake/{items,letters}.json`, `core/mail.cpp`, `ui.csv`, testes.

- [ ] Testes: comprar proteína, curativo e remédio enche o estoque até o máximo; a carta 84 chega uma vez. Falham; implementar; passam.

### Task 4: ponte e telas

**Files:** Create `game/ui/care_panel.{gd,tscn}`, `game/tests/test_care_panel.gd`. Modify `gdext/farm_core.{hpp,cpp}`,
`status_menu.{gd,tscn}`, `farm_director.gd`, `battle_result.gd`, `growth_text.gd`, `ui.csv`.

**Interfaces — Produces:** `FarmCore.care_options(i) -> {bandage|medicine|protein|pet: {count, refusal, chance}}`,
`feed_protein(i)`, `cure(i, "bandage"|"medicine")`, `pet(i)` → "" ou a recusa; o snapshot do Digimon com os campos novos,
`hours_left` (até piorar ou voltar a ovo) e `rotten`; sinal `health_changed(digimon, kind, ok)`.

- [ ] Testes da ponte e do painel; falham; implementar; `gt.sh test_care test_farm test_status test_shop test_mail` passa.

### Task 5: aceite, imagens e notas

- [ ] `care_probe.py`: experimento `health`. Aceite: adoecer, curar, piorar, comprar, salvar e reabrir. Imagens do painel.
- [ ] `docs/notes/cuidado.md`, `plano-remake-hd2d.md`, `desenho-remake-loja.md`; suíte inteira; `check_no_game_data.py`.
