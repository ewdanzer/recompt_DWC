# Plano: a loja, o kit e os itens de mira (frente c3a)

> **Para quem executa:** use superpowers:executing-plans (ou superpowers:subagent-driven-development), tarefa a
> tarefa. Os passos usam caixas (`- [ ]`).

**Meta:** a fazenda ganha a **Loja** (comida, tiros, bombas, cartões, analisadores e radares). A caça ganha o cartão
maior, as linhas dos analisadores, o mapa do radar e um kit de 5 itens que se usam no alvo.

**Arquitetura:**
- **Dados:** `remake-extract` escreve `shop.json` (os 118 registros) e põe o atributo e as famílias em cada espécie.
  `remake/data/remake/items.json` liga cada item do remake ao seu registro e diz o efeito.
- **Núcleo:** `remake/core/shop.*` junta as duas camadas e tem as regras de venda e do kit. `HuntSession` ganha o uso
  dos itens e o estado de cada selvagem. `Combatant` ganha um estado inicial. O save passa à versão 5.
- **Ponte:** `FarmCore` vende, guarda o kit e gasta os itens na fazenda de verdade. `HuntCore` responde pelos
  analisadores e pelos radares.
- **Godot:** o menu da loja, a página do kit nos portões e o HUD da caça.

**Tecnologia:** C++20, CMake, godot-cpp 10.0.1, Godot 4.8.

**Desenho:** [docs/desenho-remake-loja.md](desenho-remake-loja.md), de 2026-12-25. Ele é a autoridade, salvo as decisões
abaixo, que o refinam. A c3b (itens de chão) terá outro plano.

## Restrições globais

- Valem as dos planos anteriores do remake: testes C++ com `CHECK`, registrados como `remake_*`; rótulos `display` e
  `long`; `remake/core/` sem relógio do sistema, sem sorteio próprio, sem arquivos e sem Godot.
- **Cada regra no código cita a origem:** `arm9:0x020E1670`, `ov008:0x02114968`, `arm9:0x0208BD80`, a sonda da loja, ou
  "invented: docs/desenho-remake-loja.md".
- **Nenhum dado da ROM no repositório.** Fixtures com números e nomes inventados. As descrições dos itens são textos
  nossos.
- **Textos** em `remake/game/i18n/ui.csv` (inglês e português), por `tr`; depois,
  `build/godot/godot --headless --path remake/game --import`.
- **Testes Godot** em `user://test_save_<nome>`, nunca no save de quem joga. Um `.gd` novo leva o `.gd.uid`.
- **As lutas de sempre não mudam:** com `Combatant::status == 0`, `remake_core_battle` e os longos passam sem mudança.
- **Commits:** só quando o usuário pedir.

## Decisões do plano (refinam o desenho)

- **O formato do extrator** passa de 6 para 7 (`kBaseLayerExtractor`, `RomCache.LAYER_FORMAT`): o cache de quem já joga é
  extraído de novo sozinho.
- **Atributo e famílias** ficam na espécie: `Species::attribute` (`std::optional<Attribute>`; vazio com `+0x10 == 0`) e
  `Species::families` (os bits de `+0x18`). No JSON, `"attribute": "vaccine"` e `"families": ["dragon"]`. Os ids das
  famílias são os das afinidades, pela ordem dos bits: `beast, machine, insect_plant, bird, dragon, aquatic, holy, dark`.
  `SpeciesBattle::attribute` sai.
- **`shop.json`:** `{"layer", "format", "extractor", "records": [{"index", "group", "sub", "number", "name", "price",
  "start", "max", "unlock": {"kind", "value", "title"?}}]}`.
- **`items.json`:** `{"format": 1, "items": [{"id", "record", "shelf", ...efeito}]}`, na ordem da loja. `shelf` é `care`,
  `shots`, `bombs`, `cards`, `analyzers` ou `radars`. O efeito:
  - tiros e bombas: `hits`, `power`, `status` (`"sleep"`, `"stun"`, `"blind"`, ausente = nenhum);
  - cartões: `capacity`;
  - analisadores: `reveals` (`stage, family, attribute, hp, nature, size, stats`);
  - radares: `stages`, `attributes` ou `families`.
- **O jogo novo** em `new_game.json`: `"items": {"shot_a": 20, "memory_card_32": 1}` e `"kit": ["shot_a"]`. A migração
  4 → 5 põe os mesmos dois campos. `remake_shop_layer` confere essas quantidades contra a ROM.
- **O kit guardado** pode ter um id que os dados não conhecem (outro jogo mais novo): ele fica no save, mas `kit()` não o
  mostra. Um id repetido no arquivo é descartado ao carregar.
- **O uso é do `FarmCore`** (`use_item(hunt, id, wild)`): ele gasta da `farm_` de verdade, que é a que o fechamento da
  janela salva.
- **O ritmo** (1 s) e o alcance (10 m) são da cena. O pavio também; o núcleo só guarda qual bomba está acesa.
- **O cinza do radar:** os selvagens caídos continuam no mapa até serem escaneados.
- **O estado dos selvagens** no núcleo: `enum class WildStatus : uint8_t { None, Sleep, Stun, Blind }`. Na luta: `Sleep` e
  `Stun` dão o estado 3, `Blind` dá o 2.

## Onde pode falhar sem que as tarefas peçam (Review Focus)

1. **Um cache da ROM do formato 6 com o jogo novo:** o jogo extrai de novo; sem a ROM por perto, a loja diz que não há
   dados e a fazenda continua. Testes nas tarefas 4 e 5.
2. **Um save da versão 4 com a caça de antes:** abre com 20 Shot α, o cartão de 32 G e o kit, e guarda a cópia
   `farm.v4.json`. Teste na tarefa 2.
3. **A janela fechada no meio da caça depois de gastar itens:** o save tem os itens gastos e nenhum Digimon novo. Teste na
   tarefa 4.
4. **A bomba acesa quando o tempo acaba ou o menu abre:** sem erro, sem dano depois do fim. Teste na tarefa 7.
5. **Um item que derruba o selvagem que foge ou dorme:** ele fica caído no lugar, sem andar, e o scan o aceita. Teste na
   tarefa 7.

---

### Task 1: Os dados da ROM

**Files:**
- Create: `remake/rom/shop_tables.hpp`, `remake/rom/shop_tables.cpp`, `remake/rom/tests/test_shop_layer.cpp`,
  `remake/data/schema/shop.schema.json`
- Modify: `remake/rom/species_table.{hpp,cpp}`, `remake/rom/extract_main.cpp`, `remake/core/species.{hpp,cpp}`,
  `remake/data/schema/species.schema.json`, `remake/core/tests/test_species.cpp`, `remake/rom/tests/test_extract.py`,
  `remake/rom/tests/test_species_layer.cpp`, `remake/game/scripts/rom_cache.gd`, `remake/game/tests/test_save_files.gd`,
  `remake/CMakeLists.txt`, `docs/rom-facts.md`

**Interfaces:**
- Produces: `std::vector<ShopRecord> read_shop(const ntr::Rom&)`, `std::string shop_layer_json(const
  std::vector<ShopRecord>&)`; `Species::attribute`, `Species::families` (`uint32_t`); `kFamilyIds` (8 ids) e
  `kAttributeIds` (4 ids) em `species.hpp`; `data/shop.json` no cache; `LAYER_FORMAT == 7`.

- [ ] **Step 1: os testes que falham.**
  - `test_species.cpp`: uma espécie sem `battle` com `"attribute": "vaccine", "families": ["dragon", "holy"]` dá
    `Attribute::Vaccine` e os bits `1 << 4 | 1 << 6`; sem os campos, vazio e 0; `battle.attribute` é recusado pelo esquema.
  - `test_species_layer.cpp`: Agumon é vacina e `dragon`; Devimon é vírus e `dark`.
  - `test_shop_layer.cpp`: 118 registros; o 0 (comida) custa 5, começa com 50, máximo 99, sempre à venda; o 51 (cartão de
    64 G) custa 4850, máximo 1, rank 2; os 15 registros de tipo 0 são os da sonda; a camada passa no esquema.
  - `test_extract.py`: extrator 7 e `shop.json` entre os arquivos.
- [ ] **Step 2:** `cmake --build --preset dev 2>&1 | tail -3`. Esperado: falha de compilação.
- [ ] **Step 3: implementar.** `docs/rom-facts.md` ganha os campos `+0x10` e `+0x18` da espécie e a tabela da loja (só
  endereços e formato).
- [ ] **Step 4:** `cmake --build --preset dev && ctest --preset dev -R "remake_(core_species|species_|shop_layer|extract)"`.
  Esperado: passam.

### Task 2: A loja, o kit e o save no núcleo

**Files:**
- Create: `remake/core/shop.{hpp,cpp}`, `remake/core/tests/test_shop.cpp`, `remake/core/tests/shop_fixture.hpp`,
  `remake/data/remake/items.json`, `remake/data/schema/items.schema.json`
- Modify: `remake/core/farm.hpp`, `remake/core/farm_json.cpp`, `remake/core/save.{hpp,cpp}`,
  `remake/data/remake/new_game.json`, `remake/data/schema/farm.schema.json`, `remake/core/tests/test_save.cpp`,
  `remake/core/tests/test_farm_json.cpp`, `remake/game/tests/test_save_files.gd`, `remake/rom/tests/test_shop_layer.cpp`,
  `remake/CMakeLists.txt`

**Interfaces:**
- Produces, em `farm.hpp`: `std::map<std::string, uint32_t> Farm::items` (sem zeros) e `std::vector<std::string> Farm::kit`;
  `kSaveVersion == 5`.
- Produces, em `shop.hpp`:
  - `enum class Shelf { Care, Shots, Bombs, Cards, Analyzers, Radars }`; `enum class WildStatus : uint8_t { None, Sleep,
    Stun, Blind }`;
  - `struct ItemDef { std::string id, name, title; Shelf shelf; Unlock unlock; uint32_t value, max, price, start, hits,
    power, capacity, reveals, stages, attributes, families; WildStatus status; bool kit() const; }` (`kit()`: tiros e
    bombas; as listas são bits);
  - `class ShopData { static std::optional<ShopData> load(std::string_view base, std::string& error); ... (base, items,
    error); const std::vector<ItemDef>& items() const; const ItemDef* find(std::string_view) const; }`;
  - `inline constexpr size_t kKitSlots = 5;`
  - `uint32_t held(const Farm&, std::string_view id)`; `bool on_sale(const Farm&, const ItemDef&)`; `uint32_t
    most_to_buy(const Farm&, const ItemDef&)`;
  - `enum class BuyRefusal { None, NoSuchItem, NotOnSale, BadQuantity, Full, NoMoney }`; `BuyRefusal can_buy(const Farm&,
    const ShopData&, std::string_view id, uint32_t quantity)`; `BuyRefusal buy(Farm&, ...)`;
  - `enum class KitRefusal { None, TooMany, Repeated, NoSuchItem, NotHeld }`; `KitRefusal set_kit(Farm&, const ShopData&,
    const std::vector<std::string>&)`;
  - `uint32_t card_capacity(const Farm&, const ShopData&)`; `bool spend(Farm&, std::string_view id)`;
  - `uint32_t reveals(const Farm&, const ShopData&)`; `bool on_radar(const Farm&, const ShopData&, const Species&)`; `bool
    has_radar(const Farm&, const ShopData&)`.

- [ ] **Step 1: os testes que falham** (`test_shop.cpp`, camada inventada em `shop_fixture.hpp` com preços próprios):
  - à venda: tipo 0 sempre; rank 1, 2 e 3 para o valor 2; título vencido num ano passado; senha nunca;
  - `most_to_buy`: `max − tem`; `dinheiro / preço`; 0 cheio;
  - `can_buy`, na ordem: id desconhecido; fora de venda; quantidade 0 ou acima do máximo do item (`BadQuantity`); acima do
    que cabe (`Full`); sem dinheiro. Uma recusa não muda a fazenda;
  - `buy` da comida soma em `stock.food`; o resto em `items`; o dinheiro cai `preço × quantidade`, em 64 bits;
  - comprar um item de gastar fora do kit o põe no fim, se há espaço; o cartão e o analisador nunca entram;
  - `set_kit`: 6 ids, repetido, desconhecido, um cartão (`NoSuchItem`), sem ter (`NotHeld`); um item com 0 que já estava no
    kit continua aceito; vazio aceito;
  - `card_capacity`: 32 sem nada, 64, o maior de 32 e 96;
  - `reveals` junta dois analisadores; `on_radar` por estágio, atributo (dados cobre livre) e família;
  - `ShopData::load` recusa vazio, um item com registro que falta e um id repetido, com o caminho no erro.
  - `test_save.cpp`: a versão 4 migra com os itens e o kit (Review Focus 2); ida e volta com itens e kit; kit com id
    repetido no arquivo perde a repetição. As versões 1 a 3 continuam migrando até a 5.
  - `test_shop_layer.cpp`: com a camada da ROM, `ShopData::load` funciona; `new_game.json` tem as quantidades `start` dos
    itens do remake; os 15 da sonda que o remake vende estão à venda no jogo novo.
- [ ] **Step 2:** compilar. Esperado: falha.
- [ ] **Step 3: implementar.**
- [ ] **Step 4:** `ctest --preset dev -R "remake_(core_|shop_layer)"`. Esperado: passam.

### Task 3: Os itens na caça, no núcleo

**Files:**
- Modify: `remake/core/hunt.{hpp,cpp}`, `remake/core/battle.{hpp,cpp}`, `remake/core/tests/test_hunt.cpp`,
  `remake/core/tests/test_battle.cpp`

**Interfaces:**
- Consumes: a tarefa 2.
- Produces:
  - `Wild::status` (`WildStatus`); `HuntSession::card_capacity` (`uint32_t`, `kCardCapacity` por padrão), usada por `scan`;
    `HuntSession::bomb` (`std::string`, a acesa);
  - `begin_hunt(..., HuntRefusal& why, uint32_t card_capacity = kCardCapacity)`;
  - `HuntAction` ganha `FuseLit`, `NoItem`;
  - `struct ItemHit { uint32_t wild, hp; bool down; WildStatus status; }`;
  - `HuntAction use_refusal(const Farm&, const ShopData&, std::string_view id, int32_t wild) const`;
  - `HuntAction use_item(Farm&, const ShopData&, std::string_view id, int32_t wild, std::vector<ItemHit>& hits)`;
  - `std::vector<ItemHit> explode(const ShopData&, const std::vector<uint32_t>& wild)`;
  - `void clear_status(uint32_t wild)`;
  - `Combatant::status` (`uint32_t`, 0).

- [ ] **Step 1: os testes que falham.**
  - um tiro de 10 tira 10 e gasta 1; três acertos de 20 tiram 60; HP 5 com um tiro de 10 dá 0 e `down`, e o scan aceita;
  - sono, paralisia e cegueira ficam em `Wild::status`; um tiro comum acorda quem dorme e não tira a paralisia; um
    selvagem a 0 fica sem estado;
  - recusas na ordem do desenho: `Over`, `FuseLit`, `NoItem` (0, desconhecido ou um cartão), `NoSuchWild`, `Caught`,
    `TooStrong`, `Down`; nenhuma gasta;
  - bomba: `use_item` gasta 1, não tira HP e fica acesa; `explode({0, 1})` tira 40 dos dois, pula o escaneado, o caído, o
    forte demais e o índice fora, e apaga; `explode` sem bomba ou com a caça no fim não faz nada; `explode({})` só apaga;
  - `fight` e `scan` com o pavio aceso dão `FuseLit`;
  - `fight` de um que dorme monta `sides[1][0].status == 3` e o cego, 2; o do campo volta a `None`;
  - `begin_hunt` com 64 aceita no cartão o que 32 recusa;
  - na luta, `Combatant::status = 3` dá, no primeiro tick, um evento `Status` do lutador e o estado na `view()`; com 0, os
    eventos são os de sempre.
- [ ] **Step 2:** compilar. Esperado: falha.
- [ ] **Step 3: implementar.** `Battle::start` guarda os eventos dos estados iniciais e o primeiro `tick` os devolve antes.
- [ ] **Step 4:** `ctest --preset dev -R "remake_core_"`. Esperado: passam.

### Task 4: A ponte

**Files:**
- Modify: `remake/gdext/farm_core.{hpp,cpp}`, `remake/gdext/hunt_core.{hpp,cpp}`,
  `remake/game/scripts/farm_director.gd`, `remake/game/scripts/rom_cache.gd` (`shop.json`),
  `remake/game/tests/hunt_layers.gd`
- Create: `remake/game/tests/test_shop_core.gd`

**Interfaces:**
- Consumes: as tarefas 2 e 3.
- Produces em `FarmCore`:
  - `set_shop_json(path)`;
  - `shop() -> Array` de `{"id", "name", "shelf", "price", "held", "max", "most", "on_sale", "unlock", "value",
    "title_name"}`; vazia sem dados;
  - `money() -> int`;
  - `buy(id, quantity) -> String` (`""`, `no_data`, `busy`, `no_such_item`, `not_on_sale`, `bad_quantity`, `full`,
    `no_money`); emite `snapshot_updated` e salva;
  - `kit() -> Array` e `kit_choices() -> Array` de `{"id", "name", "held", "in_kit"}`; `set_kit(PackedStringArray) ->
    String`;
  - `use_item(hunt, id, wild) -> Dictionary` `{"refusal", "bomb", "status", "hits": [{"wild", "hp", "down", "status"}]}`.
- Produces em `HuntCore`: `explode(PackedInt32Array) -> Array`; `clear_status(wild)`; `wild_info(wild) -> Dictionary` só com
  as chaves reveladas (`stage`, `families`, `attribute`, `hp`, `max_hp`, `nature`, `size`, `attack`, `defense`, `wisdom`,
  `speed`); `radar() -> Dictionary` `{"on", "wild": [índices não escaneados]}`; `snapshot()["wild"][i]["status"]` e
  `["bomb"]`.

- [ ] **Step 1: os testes que falham** (`test_shop_core.gd`): sem `shop.json`, `shop() == []` e `buy` dá `no_data`; comprar
  3 de comida; cada recusa; comprar numa luta ou caça dá `busy`; o kit ida e volta no save; `use_item` na caça gasta da
  fazenda e, depois de `save()`, outra `FarmCore` na pasta tem um a menos e nenhum Digimon novo (Review Focus 3); uma caça de
  outro token é recusada; a bomba explode; `wild_info` vazio sem analisador e com as chaves certas com cada um; o radar.
- [ ] **Step 2:** `-- test_shop_core`. Esperado: FAIL.
- [ ] **Step 3: implementar.**
- [ ] **Step 4:** `-- test_shop_core test_hunt_core test_practice_core test_save_files test_farm_director`. Esperado:
  `passed`.

### Task 5: O menu da loja

**Files:**
- Create: `remake/game/ui/shop_menu.{gd,tscn}`, `remake/game/tests/test_shop_menu.gd`
- Modify: `remake/game/ui/hud.tscn`, `remake/game/scripts/farm.gd`, `remake/game/project.godot` (`open_shop`: L, Start),
  `remake/game/i18n/ui.csv`

**Interfaces:**
- Produces: `ShopMenu.open(core)`, `close()`, `closed`, `show_tab(tab: String)` (`care`, `hunt`, `upgrades`),
  `select(id)`, `change_quantity(by: int)`, `buy()`, `shown() -> {"visible", "tab", "rows", "selected", "quantity", "total",
  "money", "buy_disabled", "refusal"}`; o argumento `--open-shop`.

- [ ] **Step 1: os testes que falham:** as três abas e os grupos; uma linha trancada com "Rank 2" e desligada; a
  quantidade fica entre 1 e `most`; comprar muda o dinheiro e o "tem" na tela; cheio e sem dinheiro dizem por quê; sem dados,
  a loja abre com o aviso (Review Focus 1); o relógio para com a loja aberta e volta ao que era ao fechar; pelo controle:
  L1/R1 trocam de aba, ↓ anda, ◀ ▶ mudam a quantidade, A compra, B fecha; a loja não abre sobre outro menu nem outro menu
  sobre ela.
- [ ] **Step 2:** `-- test_shop_menu`. Esperado: FAIL.
- [ ] **Step 3: implementar.**
- [ ] **Step 4:** `-- test_shop_menu test_match_menu test_gate_menu test_status_menu`. Esperado: `passed`.

### Task 6: A página do kit

**Files:**
- Modify: `remake/game/ui/gate_menu.{gd,tscn}`, `remake/game/i18n/ui.csv`, `remake/game/tests/test_gate_menu.gd`

**Interfaces:**
- Produces: `GateMenu.open_kit()`, `toggle_item(id)`, `close_kit()`; `shown()` ganha `kit_visible`, `kit` (ids na ordem) e
  `kit_rows`.

- [ ] **Step 1: os testes que falham:** a lista tem os itens com contagem e os do kit com 0; A põe e tira; o sexto é
  recusado com aviso; reabrir mostra a mesma ordem; B na página volta aos portões, e outro B fecha; sem itens, o aviso.
- [ ] **Step 2:** `-- test_gate_menu`. Esperado: FAIL.
- [ ] **Step 3: implementar.**
- [ ] **Step 4:** `-- test_gate_menu`. Esperado: `passed`.

### Task 7: Os itens na cena da caça

**Files:**
- Modify: `remake/game/scripts/hunt_scene.gd`, `remake/game/scenes/hunt.tscn`, `remake/game/project.godot` (`hunt_use`: F,
  X; `hunt_kit`: R, Y), `remake/game/i18n/ui.csv`, `remake/game/tests/test_hunt_scene.gd`

**Interfaces:**
- Consumes: a tarefa 4.
- Produces: `ITEM_REACH_M := 10.0`, `ITEM_WAIT := 1.0`, `HOLD_SECONDS := 2.0`, `FUSE_SECONDS := 1.0`, `BLAST_M := 3.0`,
  `STATUS_SECONDS := {"sleep": 60.0, "stun": 10.0, "blind": 10.0}`; `input_override` ganha `use` e `next_item`; `shown()`
  ganha `kit` (`[{"id", "held"}]`, só os conhecidos), `kit_slot`, `fuse`, `statuses`.

- [ ] **Step 1: os testes que falham:**
  - usar o tiro baixa a barra e a contagem; a 11 m diz `HUNT_TOO_FAR` e não gasta; sem alvo não gasta; dois usos em menos
    de 1 s gastam um;
  - o acertado para por 2 s; o que dorme não anda nem foge, e anda depois de 60 s; o cego anda e não foge;
  - um selvagem que fugia e é derrubado fica no lugar, e A o escaneia (Review Focus 5);
  - a bomba tira HP só de quem está a até 3 m depois de 1 s; com o pavio aceso, A não abre luta; o menu para o pavio; o
    tempo que acaba com ela acesa abre a tela do fim sem erro (Review Focus 4);
  - o próximo espaço pula os vazios; tudo a 0 diz "Acabou"; o kit vazio esconde os espaços.
- [ ] **Step 2:** `-- test_hunt_scene`. Esperado: FAIL.
- [ ] **Step 3: implementar.**
- [ ] **Step 4:** `-- test_hunt_scene test_hunt_end`. Esperado: `passed`.

### Task 8: Os analisadores e o radar na tela

**Files:**
- Create: `remake/game/ui/hunt_radar.gd`
- Modify: `remake/game/scripts/hunt_scene.gd`, `remake/game/scenes/hunt.tscn`, `remake/game/i18n/ui.csv`,
  `remake/game/tests/test_hunt_scene.gd`

**Interfaces:**
- Produces: `HuntRadar.show_points(field: Vector2, tamer: Vector2, points: Array)`; `HuntScene.shown()` ganha `info` (as
  linhas) e `radar` (`[{"wild", "at", "stage", "down", "target"}]`, ou `null` sem radar).

- [ ] **Step 1: os testes que falham:** sem analisador, `info == []`; com o Ω da fixture, todas as linhas; uma espécie sem
  atributo mostra "—"; sem radar, escondido; com o radar de Rookies, só os Rookies; o caído fica; o escaneado some.
- [ ] **Step 2:** `-- test_hunt_scene`. Esperado: FAIL.
- [ ] **Step 3: implementar.**
- [ ] **Step 4:** `-- test_hunt_scene`. Esperado: `passed`.

### Task 9: O aceite, as imagens, a sonda e as notas

**Files:**
- Create: `remake/game/tests/shop_acceptance.gd`, `remake/tests/shop_acceptance.py`,
  `remake/game/tests/shop_shots.{gd,tscn}`, `remake/tools/shop_probe.py`, `docs/notes/loja.md`
- Modify: `remake/CMakeLists.txt`, `remake/tests/shots.py`, `docs/plano-remake-hd2d.md`, `docs/desenho-remake-loja.md` (o
  que mudou)

- [ ] **Step 1: o aceite** (`remake_shop_acceptance`, como `practice_acceptance`, duas vezes): do título e só pelo
  controle, compra comida e um tiro, confere o kit, entra na caça, derruba um selvagem com itens, escaneia, encerra. O save
  tem o dinheiro, os itens e o Digimon novo certos, e as duas rodadas são iguais.
- [ ] **Step 2: as imagens** (`remake_shop_shots`): as três abas, o kit, a caça com os itens, a caça com analisador e radar.
  Olhar todas.
- [ ] **Step 3: a sonda** (`shop_probe.py`): repete no port as cinco conferências do desenho e compara com o núcleo.
- [ ] **Step 4: as notas** e o plano geral, com a c3a feita e a c3b por fazer.
- [ ] **Step 5: verificar.** `ctest --preset dev -LE "long|perf" -j3`, `ctest --preset dev -R
  "remake_battle_(hits|stats|rewards)"` e `python3 -I tools/check_no_game_data.py`. Esperado: tudo verde e limpo.
