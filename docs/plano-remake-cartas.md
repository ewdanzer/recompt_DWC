# Cartas e desafios — plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans (execução nativa). Passos em checkbox.

**Goal:** a fazenda recebe cartas (dicas, avisos, ofertas, desafios) e o President desafia o campeão.

**Architecture:** o extrator escreve `letters.json` e as lutas das cartas em `titles.json`. O módulo `mail` do núcleo envolve
`Farm::step` minuto a minuto e reage aos acontecimentos; a luta passa pelas mesmas funções de `titles.hpp`. A ponte expõe a
caixa, e o Godot ganha `MailMenu`.

**Tech Stack:** C++20, Godot 4.8 (gdext), CTest, Python 3 (`-I`).

**Spec:** `docs/desenho-remake-cartas.md`; fatos em `docs/rom-facts.md`, "Cartas (`ov018`)".

## Global Constraints

- Nenhum dado da ROM no repositório: os testes usam números e textos inventados; a lista de registros pulados só tem números.
- Toda regra no código cita a origem: um endereço ou "invented: docs/desenho-remake-cartas.md".
- `remake/core/` não usa Godot, arquivos nem relógio do sistema; `Farm::step` não muda.
- Código e comentários em inglês; textos da tela em `ui.csv`, em inglês e português.
- Os testes nunca tocam `user://save` nem `user://packs`.
- `LAYER_FORMAT` = `kBaseLayerExtractor` = 8; `kSaveVersion` = 6.

## Review Focus

1. Vender um Digimon do meio da lista: a sujeira e as outras cartas continuam apontando para os Digimon certos (tarefa 2).
2. O jogo fecha com cartas na caixa, e um save aponta para um Digimon que não existe: a carta some, o save abre (tarefa 2).
3. A camada nova falta ou é recusada: a fazenda segue sem cartas (tarefa 4).
4. O desafio aceito e abandonado no menu de time: a carta continua lá, e a mesma luta não paga duas vezes (tarefa 3).
5. O President com a caixa cheia de cartas: a carta dele espera um lugar, não se perde (tarefa 2).

---

### Task 1: a camada das cartas

**Files:** Create `remake/rom/letter_tables.{hpp,cpp}`, `remake/data/schema/letters.schema.json`,
`remake/rom/tests/test_letter_layer.cpp`. Modify `remake/rom/battle_tables.{hpp,cpp}`, `remake/rom/extract_main.cpp`,
`remake/rom/species_table.hpp`, `remake/data/schema/titles.schema.json`, `remake/CMakeLists.txt`, `remake/game/scripts/rom_cache.gd`.

**Interfaces — Produces:** `LetterTables read_letters(const ntr::Rom&)`;
`std::string letters_layer_json(const LetterTables&, const std::vector<SpeciesEntry>&)`; `TitleTables::challenges`;
`letters.json`: `senders[{index,name}]`, `letters[{record,sender,text,minutes,forced,attachment?{kind,value,prize?,challenge?}}]`,
`prices[{species,price}]`, `challenge_stages[10]`; `titles.json`: `challenges[{id "challenge_<n>",index,name,rule,prize,kind 2,team}]`.

- [ ] Teste `test_letter_layer`: 200 registros, 12 remetentes, textos não vazios e sem a barra de quebra, 10 estágios que não descem,
  51 lutas (101 a 151) de 1 a 3 rivais com prêmio, todo anexo de luta com a sua luta, um preço por espécie; as camadas passam nos
  esquemas. Rodar: falha por falta das funções.
- [ ] Implementar o leitor, a escrita e os esquemas; subir o formato para 8.
- [ ] `ctest --preset dev -R "remake_(letter|battle|shop)_layer|remake_extract"` passa.

### Task 2: as regras no núcleo

**Files:** Create `remake/core/mail.{hpp,cpp}`, `remake/data/remake/letters.json`, `remake/data/schema/letter_rules.schema.json`,
`remake/core/tests/{mail_fixture.hpp,test_mail.cpp}`. Modify `farm.hpp`, `farm_json.cpp`, `save.{hpp,cpp}`, `new_game.json`,
`farm.schema.json`, `tests/test_save.cpp`, `tests/test_farm_json.cpp`.

**Interfaces — Produces:**
`struct Letter {uint32_t record, minutes; bool read; int32_t digimon = -1; uint32_t price; std::string challenge; uint32_t field;}`,
`struct Mail {std::vector<Letter> letters; std::vector<uint32_t> told; uint32_t tip; std::optional<uint32_t> day, title_day;}`,
`Farm::mail`, `EventKind::Letter` (outcome: o registro);
`MailData::load(base, rules, error)`; `play(Farm&, uint32_t minutes, const GrowthData*, const MailData&, const BattleData&)`;
`back_home(Farm&, const MailData&, const BattleData&, std::vector<Event>&)`;
`due(const Farm&, const MailData&) -> int`; `read(Farm&, const MailData&, size_t)`;
`accept(Farm&, const MailData&, size_t) -> LetterRefusal {None, NoSuchLetter, Nothing, LastDigimon, Battle}`; `drop(Farm&, size_t)`.

- [ ] Testes, um por regra: carta da estação no dia 0; dica em ordem, pulando as da lista; conversa em 1 de 25; quinta carta
  perdida; prazo que acaba; aviso do título até as 15:00, uma vez; primeira vez só até ser lida; oferta com preço de 80 a 110 % e o
  Digimon do estágio; nenhuma oferta com um Digimon só; oferta depois do título com 5; desafio pelo rank e pelo estágio; President
  com a caixa cheia; revanche na estação; venda do Digimon do meio; recusa do último; dinheiro recebido; `play` sem cartas
  igual a `Farm::step`; save v5 para v6 e carta com índice inválido.
- [ ] Implementar até passar: `ctest --preset dev -R remake_core_`.

### Task 3: a luta do desafio

**Files:** Modify `battle_data.{hpp,cpp}`, `titles.{hpp,cpp}`, `tests/test_titles.cpp`, `tests/test_battle_data.cpp`.

**Interfaces — Produces:** `struct Challenge {std::string id, name, rule; uint32_t index, prize, kind; std::vector<TeamMember> team;}`,
`BattleData::challenge(id)`; `Offer::challenge`; `std::optional<Offer> challenge_offer(const Farm&, const BattleData&, std::string_view)`.

- [ ] Testes: só entra com a carta na caixa; campo e prêmio da carta; vencer paga, dá fama 1 e nenhum título; ganhar ou perder tira a
  carta; `finish` repetido é recusado; `offers()` não lista desafios.
- [ ] Implementar; `ctest --preset dev -R remake_core_` passa.

### Task 4: a ponte

**Files:** Modify `remake/gdext/farm_core.{hpp,cpp}`, `farm_director.gd`; Create `game/tests/test_mail_core.gd`, `game/tests/mail_layers.gd`.

**Interfaces — Produces:** `set_letters_json(path)`; `mail() -> Array` de `{index, record, sender, text, read, minutes, forced, kind ("",
"money", "buy", "battle"), amount, digimon, name, offer}`; `mail_due() -> int`; `read_letter(i)`; `accept_letter(i) -> String`;
`drop_letter(i) -> String`; `snapshot()["mail"] = {"count", "unread"}`; o evento `"letter"`.

- [ ] Testes: as cartas chegam com o tempo, o texto troca os marcadores, vender muda a fazenda e o save, o desafio luta e paga, sem
  camada nada acontece. Implementar; `build/godot/gt.sh test_mail` passa.

### Task 5: a caixa na tela

**Files:** Create `remake/game/ui/mail_menu.{gd,tscn}`, `game/tests/test_mail_menu.gd`. Modify `match_menu.gd` (`open_challenge`),
`farm.gd`, `farm_director.gd`, `hud.tscn`, `project.godot` (`open_mail`), `ui.csv`.

- [ ] Testes: abre com o relógio parado; mostrar é ler; "Certo" tira; vender pede dois toques; recusar; fechar tira as comuns lidas;
  aceitar leva ao time e voltar mantém a carta; a carta do President abre a caixa; o botão conta as cartas. Implementar;
  `build/godot/gt.sh test_mail test_match test_farm` passa.

### Task 6: aceite, imagens, notas e suíte

**Files:** Create `remake/tests/mail_acceptance.py`, `game/tests/mail_acceptance.gd`, `game/tests/mail_shots.gd`, `docs/notes/cartas.md`.
Modify `shots.py`, `CMakeLists.txt`, `docs/plano-remake-hd2d.md`.

- [ ] Aceite em dois processos com a ROM; imagens olhadas; notas; `ctest --preset dev -LE "long|perf" -j3` verde; guarda de dados limpa.
