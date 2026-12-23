# Plano: espécies em camadas e save v1 no remake

> **Para quem executa:** use superpowers:executing-plans (ou superpowers:subagent-driven-development), tarefa a
> tarefa. Os passos usam caixas (`- [ ]`).

**Meta:** o núcleo do remake passa a ter espécies descritas por dados (ID em texto, camadas `base` e `remake`,
esquemas cobrados) e um save próprio, versionado e protegido. A Godot abre numa tela de título com Continuar, Novo
jogo e Sair.

**Arquitetura:**
- `remake/core/` ganha cinco peças sem Godot:
  - JSON e CRC-32;
  - um validador do subconjunto de JSON Schema que os esquemas usam;
  - a tabela de espécies em camadas;
  - a fazenda em JSON;
  - o save, com a tabela de decisão do carregamento como função pura.
- Os esquemas e a camada `remake` ficam em `remake/data/`. São compilados no `remake_core` por um passo do CMake.
- A camada `base` sai da ROM pelo `remake-extract`, que usa a mesma regra de IDs do núcleo.
- A extensão Godot só mexe em arquivos: gravação atômica, reserva, cópias à parte. Ela salva sozinha a cada
  `DayStarted` e ao fechar a janela.

**Tecnologia:** C++20, CMake, godot-cpp 10.0.1, Godot 4.8, Python 3 (só biblioteca padrão) nas sondas e nos
aceites.

**Desenho:** [docs/desenho-remake-especies-save.md](desenho-remake-especies-save.md), aprovado em 2026-12-23. Ele é a
autoridade: em conflito, vale o desenho.

## Restrições globais

- Valem as do plano do cuidado:
  - C++20 no CMake atual;
  - testes C++ são executáveis com `CHECK`, registrados como `remake_*`;
  - sem a ROM, o `dwc-native` ou o save da fatia, saem com 77; os que precisam de tela têm o rótulo `display`.
- **Determinismo:** em `remake/core/` não pode haver `time(`, `clock(`, `std::chrono::system_clock`,
  `std::random_device`, `rand(` nem `srand(`. Quem cobra é o `remake_core_determinism`. A hora real do save
  (`saved_at`) vem da Godot, como parâmetro.
- `remake/core/` não inclui nada da Godot nem de `remake/oracle/`, e **não lê arquivos**: recebe texto.
- "Nenhum dado derivado da ROM no repositório. A camada `base` só existe no cache de quem joga." A camada `remake` e
  os esquemas não têm números tirados da ROM, a não ser os da fatia que já estão no núcleo hoje (`Farm::slice()`).
- "Perder um save em silêncio, ou sobrescrever um save que o programa não conseguiu ler" não pode acontecer.
- "Trocar uma constante do cuidado por um campo da espécie sem sonda que o confirme" não pode acontecer: a tarefa 1
  vem antes de qualquer troca.
- IDs: `^[a-z][a-z0-9_]*$`, regra congelada (desenho, "Regra dos IDs"). Uma mudança na regra quebra o teste da
  tarefa 4 de propósito.
- Antes de cada commit: `python3 -I tools/check_no_game_data.py --staged`. Commits: um por marco, só quando o
  usuário pedir; mensagem em inglês com a linha `Co-Authored-By`.
- Sondas com `python3 -I`, saídas em `build/`. Os testes Godot nunca usam o `user://save` de quem joga: usam uma
  pasta própria (`--save-dir` ou `user://test_*`).

## Fatos usados

- **Registro da espécie** (`arm9:0x020C1978 + 0x84·espécie`, `docs/rom-facts.md`, "Ficha do Digimon"): `+0x00` nome,
  `+0x04` sprites, `+0x0C` estágio.
- **Campos candidatos**, vistos em 6 espécies (Punimon 13, Botamon 14, Poyomon 15, Koromon 21, Pyokomon 27, Gabumon
  40):

  | Campo | Estágio 1 | Estágio 2 | Estágio 3 | Hipótese |
  |---|---|---|---|---|
  | byte `+0x1C` (`+0x1D`, `+0x1E`: 12/12, 12/12, 14/14) | 6 | 8 | 10 | saciedade máxima |
  | u16 `+0x20` | 360 | 600 | 960 | `kHungerAfterMeal` (`remake/core/care.cpp`): a próxima queda, em unidades do relógio de fome, depois do último ponto comido |
  | u16 `+0x22` | 420 | 660 | 1020 | ? |
  | u16 `+0x24` / `+0x26` | 30 / 60 | 30 / 60 | 60 / 120 | ? |
  | u32 `+0x28` | 1 440 | 5 760 | 11 520 | tempo até evoluir? (o Botamon vira Koromon no começo do terceiro dia) |

- **Constantes de hoje do núcleo**, que viram os valores padrão de `CareParams`: `max_satiety` 6 (no Digimon da
  fatia) e `kHungerAfterMeal` 360.
- **Nomes repetidos:** na tabela, 225 nomes distintos em 228 entradas; só `OREMON` se repete (224–227). Nenhum nome
  tem caractere fora de `[A-Z0-9_]`.
- **No projeto:**
  - `EventKind::DayStarted` já existe (`remake/core/farm.hpp`);
  - `Waste{digimon, species, minutes}`;
  - quem usa `Farm::slice()` hoje: `test_care`, `test_commands`, `test_core_oracle`, `care_day_oracle`,
    `care_replay` e `FarmCore::start_new`;
  - o `res://` da Godot é `remake/game/`.

## Onde pode falhar sem que as tarefas peçam (Review Focus)

1. **Save hostil ou estragado** (arquivo enorme, aninhamento profundo, número fora do intervalo, metade do
   arquivo): nada cai; o save é tratado como estragado e vai à reserva. Testes nas tarefas 2, 6 e 7.
2. **Disco cheio ou pasta sem permissão:** a gravação falha, o jogo continua com um aviso, e o `farm.json` anterior
   fica intacto. Teste na tarefa 7.
3. **Queda no meio da gravação** (sobrou `farm.json.tmp`, falta o `farm.json`, existe a reserva): o próximo
   carregamento usa a reserva e ignora o `.tmp`. Testes nas tarefas 6 e 7.
4. **Camada `base` ausente ou velha** (sem ROM, ou o formato do extrator mudou): saves carregam com espécies
   desconhecidas, nada é apagado, e o cache é extraído de novo quando o formato muda. Testes nas tarefas 5 e 7.
5. **Save de uma versão mais nova do remake:** nunca é sobrescrito; vira cópia à parte antes de qualquer gravação.
   Testes nas tarefas 6 e 7.

---

### Marco M0 — Fatos, JSON e esquemas

#### Task 1: Pesquisa: os parâmetros de cuidado no registro da espécie

**Arquivos:**
- mudar `remake/tools/care_probe.py` (experimentos novos);
- mudar `docs/rom-facts.md`: na seção "Ficha do Digimon", uma tabela "Registro da espécie" com cada campo
  candidato, o resultado da sonda e o comando que o mostra.

**Produz:** a lista dos parâmetros **confirmados**, com nome, deslocamento, tamanho e a regra do núcleo que cada um
substitui. Os nomes já fixados:
- `max_satiety` (byte `+0x1C`) substitui o `max_satiety` fixo do Digimon;
- `hunger_after_meal` (u16 `+0x20`) substitui `kHungerAfterMeal`.

Um campo novo que se confirme ganha nome em `snake_case` em inglês, registrado no ledger como `Ruling:`. As tarefas
3 a 5 usam exatamente essa lista.

- [ ] Escrever em `care_probe.py` os experimentos `species_max_satiety` e `species_hunger`. Escrever na tabela usa
  palavra inteira: o endereço do campo é `0x020C1978 + 0x84·14 + deslocamento`, e os bytes vizinhos são preservados.
  - `species_max_satiety`:
    - com a saciedade escrita em 2 e o byte `+0x1C` do Botamon em 4, dar duas porções;
    - esperado: a saciedade para em 4 e sobra comida no chão;
    - controle sem a escrita: chega a 6.
  - `species_hunger`:
    - com `+0x20` em 200, dar uma porção;
    - esperado: a primeira queda depois da refeição vem quando o relógio de fome (`+0x194`) passa 200 unidades do
      último ponto, e não 360;
    - controle: 360.
- [ ] Rodar `python3 -I remake/tools/care_probe.py --check --only species_max_satiety` e o mesmo com
  `species_hunger`. Esperado: PASSA (hipótese confirmada) ou FALHA com o valor medido.
- [ ] Se a escrita na tabela não muda nada, o jogo copiou o valor para a ficha:
  - procurar na ficha (`0x1D4` bytes) a palavra com o mesmo valor;
  - repetir o experimento escrevendo nela;
  - achar quem lê a tabela com `--watch-write` e `tools/ghidra/decomp.sh`;
  - o experimento passa a escrever onde o jogo lê, e a nota em `rom-facts.md` diz isso.
- [ ] Para `+0x22`, `+0x24`, `+0x26` e `+0x28`:
  - um experimento cada (`species_x22`, …), escrevendo um valor bem diferente e observando um dia jogado: saciedade,
    sujeira, `+0x17C`/`+0x178`, estágio e espécie;
  - o que mudar algo vira fato com nome;
  - o que não mudar fica na tabela de `rom-facts.md` como "sem efeito observado em um dia", com o valor escrito;
  - evolução e golpes não entram no núcleo neste plano (desenho, "Fora deste item"), mas um efeito visto fica anotado.
- [ ] Registrar os experimentos confirmados em `remake_care_facts` (já roda `care_probe.py --check`). Rodar
  `ctest --preset dev -R remake_care_facts`. Esperado: PASSA.
- [ ] **Parada:** o que não sair em um dia de trabalho continua constante no núcleo, com o que foi tentado em
  `rom-facts.md` e um `Ruling:` no ledger. Se nem `max_satiety` nem `hunger_after_meal` se confirmarem, `CareParams`
  nasce vazio, e o esquema tem `care` como objeto sem campos.

#### Task 2: JSON e CRC-32 no núcleo

**Arquivos:**
- criar `remake/core/json.hpp`, `remake/core/json.cpp` e `remake/core/tests/test_json.cpp`;
- mudar `remake/CMakeLists.txt`: fonte no `remake_core` e teste `remake_core_json`.

**Produz:**
```cpp
namespace remake::core::json {
class Value {  // null, bool, int64, string, array, object (members kept in order)
public:
    enum class Type { Null, Bool, Int, String, Array, Object };
    Value();  Value(bool);  Value(int64_t);  Value(std::string);  Value(const char*);
    static Value array();  static Value object();
    Type type() const;
    bool as_bool() const;  int64_t as_int() const;  const std::string& as_string() const;
    const std::vector<Value>& items() const;  void push(Value);
    const std::vector<std::pair<std::string, Value>>& members() const;
    const Value* find(std::string_view key) const;   // nullptr when absent or not an object
    void set(std::string key, Value);                // replaces the member, or appends it
    bool erase(std::string_view key);
    bool operator==(const Value&) const;
};
struct ParseError { size_t line = 0, column = 0; std::string message; };  // 1-based
std::optional<Value> parse(std::string_view text, ParseError* error = nullptr);
std::string write(const Value&);            // 2-space indent, members in order, one element per line, ends in '\n'
std::string write_canonical(const Value&);  // members sorted by key (bytes), no whitespace
uint32_t crc32(std::string_view bytes);     // IEEE 802.3, as zlib's crc32
}
```

**Regras do leitor:**
- recusa com mensagem e posição: vírgula sobrando, comentário, chave repetida, número com fração ou expoente,
  número fora de `int64`, aninhamento acima de 64, UTF-8 inválido, caractere de controle sem escape e lixo depois do
  valor;
- aceita os escapes de JSON, incluindo `\uXXXX` com pares substitutos;
- o escritor escapa `"`, `\` e os bytes abaixo de `0x20` (`\n`, `\t`… ou `\u00XX`) e escreve o resto em UTF-8 como
  está.

- [ ] Escrever `test_json.cpp`:
  - ida e volta: `parse(write(v)) == v` para `{"a": [1, -2, true, null, "x\u00e9\n"], "b": {}}`;
  - `write` de `{"b": 1, "a": [1, 2], "c": [], "d": {}}` é exatamente
    `"{\n  \"b\": 1,\n  \"a\": [\n    1,\n    2\n  ],\n  \"c\": [],\n  \"d\": {}\n}\n"`;
  - `write_canonical` do mesmo valor é `{"a":[1,2],"b":1,"c":[],"d":{}}`;
  - erros:
    - `{"a":1,}` → linha 1, coluna 8;
    - `{"a":\n 1.5}` → linha 2;
    - `{"a":1,"a":2}`, `"\x01"`, `"\xff"`, `[` repetido 65 vezes, `9223372036854775808` e `1 2` → `nullopt` com
      mensagem não vazia;
  - `-9223372036854775808` é aceito;
  - `crc32("123456789") == 0xCBF43926` e `crc32("") == 0`.
- [ ] Rodar `ctest --preset dev -R remake_core_json`. Esperado: FALHA (não compila: `json.hpp` não existe).
- [ ] Implementar. Rodar de novo. Esperado: PASSA, e `remake_core_determinism` continua PASSA.

#### Task 3: Validador de esquemas, arquivos de dados compilados e os esquemas de espécies e evoluções

**Arquivos:**
- criar:
  - `remake/core/schema.hpp`, `remake/core/schema.cpp`, `remake/core/data_files.hpp`;
  - `remake/data/embed_data.cmake`;
  - `remake/data/schema/species.schema.json`, `evolutions.schema.json`, `data.schema.json`;
  - `remake/data/remake/species.json`, `remake/data/remake/data.json`;
  - `remake/core/tests/test_schema.cpp`;
- mudar `remake/CMakeLists.txt`: passo que gera `${CMAKE_CURRENT_BINARY_DIR}/generated/remake_data.cpp` a partir de
  todo `remake/data/**/*.json`, com `DEPENDS` neles; o gerado entra no `remake_core`; teste `remake_core_schema`.

**Produz:**
```cpp
namespace remake::core {
// The repository's data files compiled in (remake/data/), by path under remake/data/: "schema/species.schema.json".
std::string_view data_file(std::string_view path);  // "" when there is none
struct SchemaError { std::string path; std::string rule; };  // "species[3].care.max_satiety", "minimum 1"; root: ""
class Schema {
public:
    // nullopt (and the keyword) for a keyword outside the subset, a pattern other than the ID's, or a $ref that
    // does not exist.
    static std::optional<Schema> load(const json::Value& schema, std::string& error);
    static std::optional<Schema> builtin(std::string_view name, std::string& error);  // "species" -> schema/species.schema.json
    std::vector<SchemaError> validate(const json::Value& doc) const;  // empty: valid
};
std::string describe(const std::vector<SchemaError>&);  // "species[3].care.max_satiety: minimum 1; ..."
}
```
- **Subconjunto:**
  - `$schema`, `$id`, `title`, `description`, `$defs`, `$ref` (só `#/$defs/<nome>`);
  - `type` (texto ou lista: `null`, `boolean`, `integer`, `string`, `array`, `object`);
  - `required`, `properties`, `additionalProperties` (só `false`), `items`, `enum`, `const`, `minimum`, `maximum`,
    `oneOf`;
  - `pattern`, só com `^[a-z][a-z0-9_]*$`.
- **`oneOf`:** dá um erro só no caminho dele: "oneOf: no alternative matches", ou "oneOf: N alternatives match".
- **`species.schema.json`:** documento `{"layer": "base"|"remake", "format": 1, "species": [...]}`. Cada entrada tem:
  - `id` (obrigatório, padrão do ID);
  - `index` (inteiro de 0 a 65535);
  - `name` (texto);
  - `sprite_base` (padrão do ID);
  - `stage` (de 0 a 6);
  - `care`: um campo por parâmetro confirmado na tarefa 1 (`max_satiety` de 1 a 255; `hunger_after_meal` de 1 a 65535).

  Sem campos extras. Só `id` é obrigatório na entrada, porque a camada `remake` sobrepõe só o que traz. A entrada
  completa é cobrada depois da junção (tarefa 4).
- **`evolutions.schema.json`:** documento `{"layer", "format": 1, "evolutions": [...]}`. Cada evolução é
  `{from, to, priority (0..1000), requirements: [...]}`, e cada requisito é um destes (`oneOf` com `kind` em
  `const`):
  - `{"kind": "battles", "type": id, "min": 1..9999}`;
  - `{"kind": "egg_returns", "min": 1..99}`;
  - `{"kind": "stat", "stat": "hp"|"tp"|"attack"|"defense"|"wisdom"|"speed", "min": 0..65535}`;
  - `{"kind": "age_days", "min": 0..9999}`;
  - `{"kind": "personality", "value": id}`.
- **`data.schema.json`:** `{"format": 1, "data_version": >=1, "aliases": [{"from": id, "to": id}]}`. Decisão do
  plano: os apelidos ficam no `data.json` da camada `remake`, ao lado da `data_version`. Assim há um esquema só, e não
  um `remake/data/aliases.json` à parte.
- **Conteúdo inicial:**
  - `remake/data/remake/species.json` é `{"layer": "remake", "format": 1, "species": []}`;
  - `data.json` é `{"format": 1, "data_version": 1, "aliases": []}`.

- [ ] Escrever `test_schema.cpp`:
  - para cada palavra do subconjunto, um documento aceito e um recusado, com esquemas escritos no teste;
  - `Schema::load` recusa `{"format": "date"}`, `{"pattern": "^x$"}` e `{"$ref": "#/$defs/nada"}`, e o erro cita a
    palavra;
  - o caminho do erro: uma camada com 4 espécies em que `species[3].care.max_satiety` é 0 dá
    `{"species[3].care.max_satiety", "minimum 1"}`;
  - os três esquemas embutidos carregam por `Schema::builtin`;
  - `remake/species.json` e `remake/data.json` embutidos validam;
  - uma evolução com os cinco tipos de requisito valida;
  - `{"kind": "stat", "stat": "luck", "min": 1}` falha em `evolutions[0].requirements[0]` com "oneOf: no
    alternative matches";
  - uma evolução sem `to` falha em `evolutions[0]` com "required to".
- [ ] Rodar `ctest --preset dev -R remake_core_schema`. Esperado: FALHA (não compila).
- [ ] Implementar: o `embed_data.cmake` usa `file(READ … HEX)` e escreve um vetor de bytes por arquivo, sem Python.
  Rodar de novo. Esperado: PASSA. Mudar um `.json` de `remake/data/` e recompilar regenera o arquivo, sem precisar
  rodar o CMake de novo.

**Commit do M0** (quando o usuário pedir).

### Marco M1 — Espécies em camadas no núcleo

#### Task 4: Regra dos IDs, tabela de espécies e a camada `base`

**Arquivos:**
- criar:
  - `remake/core/species.hpp`, `remake/core/species.cpp`;
  - `remake/core/tests/test_species.cpp`;
  - `remake/rom/tests/test_species_layer.cpp`;
- mudar:
  - `remake/rom/species_table.{hpp,cpp}` (lê os parâmetros confirmados; `base_layer_json`);
  - `remake/rom/extract_main.cpp`: escreve `<dir>/data/species.json` e deixa de escrever `<dir>/species.json`;
  - `remake/rom/tests/test_extract.py`;
  - `remake/CMakeLists.txt`: `remake_rom` e `remake-extract` ligam `remake_core`; testes `remake_core_species` e
    `remake_species_layer`, este com a ROM.

**Consome:** `json`, `Schema::builtin`, `data_file` (tarefas 2 e 3) e a lista da tarefa 1.

**Produz:**
```cpp
namespace remake::core {
struct CareParams {  // one field per parameter confirmed in task 1; defaults: today's constants (care.cpp)
    uint32_t max_satiety = 6;
    uint32_t hunger_after_meal = 360;
    bool operator==(const CareParams&) const = default;
};
struct Species { std::string id; std::optional<uint32_t> index; std::string name, sprite_base; uint32_t stage = 0;
                 CareParams care; };
std::string species_id(std::string_view name);  // lower case; every byte outside [a-z0-9_] becomes '_'
// The base layer's IDs, in table order: species_id(name), plus "_<index>" on every entry whose name repeats.
std::vector<std::string> base_ids(const std::vector<std::pair<std::string, uint32_t>>& names_and_indexes);
class SpeciesTable {
public:
    // Validates each layer (species.schema.json; data.schema.json for `data`), joins remake over base by id, checks
    // every joined entry has name, sprite_base, stage and care, and checks the aliases (target exists and is not an
    // alias itself). nullopt and `error` ("base: species[0].stage: maximum 6", "joined: newmon lacks sprite_base",
    // "remake: duplicate id botamon") when anything fails. An empty base text is an empty base layer.
    static std::optional<SpeciesTable> load(std::string_view base, std::string_view remake, std::string_view data,
                                            std::string& error);
    static std::optional<SpeciesTable> load(std::string_view base, std::string& error);  // remake and data: compiled in
    std::string resolve(std::string_view id) const;  // the alias target, or the id itself
    const Species* find(std::string_view id) const;  // after resolve; nullptr when unknown
    const Species* first_of_stage(uint32_t stage) const;
    const std::vector<Species>& all() const;
    int64_t data_version() const;
};
}
namespace remake::rom {
// SpeciesEntry gains the confirmed parameters (task 1).
// The base layer: {"layer": "base", "format": 1, "extractor": 2, "species": [...]}, IDs from core::base_ids.
std::string base_layer_json(const std::vector<SpeciesEntry>&);
}
```
- [ ] Escrever `test_species.cpp`:
  - IDs:
    - `species_id("BOTAMON") == "botamon"`, `species_id("DIGITAMA_0") == "digitama_0"` e
      `species_id("WAR-GREYMON") == "war_greymon"`;
    - `base_ids({{"BOTAMON", 14}, {"OREMON", 224}, {"OREMON", 225}})` dá `{"botamon", "oremon_224", "oremon_225"}`;
  - junção, com camadas escritas no teste:
    - a `remake` com `{"id": "botamon", "name": "Botamon"}` troca o nome e mantém estágio e `care`;
    - uma espécie nova completa entra; uma incompleta dá erro com `joined` e o campo que falta;
  - camadas erradas:
    - `base` com estágio 9 dá erro com `base`, `species[0].stage` e `maximum 6`;
    - ID repetido numa camada dá erro;
  - apelidos:
    - `{"from": "oldmon", "to": "botamon"}` faz `find("oldmon") == find("botamon")`;
    - apelido para ID que não existe dá erro;
    - apelido para outro apelido dá erro;
  - `first_of_stage(2)` é a primeira espécie de estágio 2 na ordem da tabela;
  - `load("", erro)` dá uma tabela vazia, sem erro.
- [ ] Escrever `test_species_layer.cpp` (`remake_species_layer`, com `YDIE_ROM`). A partir de `read_species` e
  `base_layer_json`, carregar `SpeciesTable::load` sem erro e conferir:
  - 228 espécies, todos os IDs distintos e `oremon_224` a `oremon_227`;
  - `botamon` com índice 14, estágio 1 e os parâmetros confirmados com os valores da tarefa 1 (`max_satiety` 6,
    `hunger_after_meal` 360);
  - `koromon` com estágio 2.
- [ ] Mudar `test_extract.py`:
  - espera `data/species.json`, que valida (lido com `json.loads`) com `layer` `base`, `format` 1 e `extractor` 2;
  - o arquivo é idêntico nas duas execuções;
  - `species.json` na raiz não existe mais.
- [ ] Rodar `ctest --preset dev -R "remake_core_species|remake_species_layer|remake_extract"`. Esperado: FALHA (não
  compila).
- [ ] Implementar e rodar de novo. Esperado: PASSA, e `remake_species_table` continua PASSA.

#### Task 5: O núcleo usa a tabela: ID em texto, parâmetros da espécie e o `new_game.json`

**Arquivos:**
- criar:
  - `remake/core/farm_json.hpp`, `remake/core/farm_json.cpp`;
  - `remake/data/schema/farm.schema.json`, `remake/data/remake/new_game.json`;
  - `remake/core/tests/species_fixture.hpp`, `remake/core/tests/test_farm_json.cpp`;
- mudar:
  - `remake/core/digimon.hpp`: `Digimon::species` e `Waste::species` viram `std::string`; `max_satiety` sai do
    Digimon e entram `CareParams care` e `bool unknown_species`;
  - `remake/core/care.cpp` e `remake/core/commands.cpp`: usam `d.care.*` no lugar das constantes confirmadas;
  - `remake/core/farm.{hpp,cpp}`: `Farm::slice()` sai;
  - `test_care.cpp`, `test_commands.cpp`, `test_core_oracle.cpp`, `care_day_oracle.cpp`, `care_replay.cpp`: usam
    `slice_farm()` da fixture;
  - `remake/gdext/farm_core.cpp`: `start_new` usa `new_game`;
  - `remake/CMakeLists.txt`: teste `remake_core_farm_json`.

**Consome:** `SpeciesTable`, `CareParams` (tarefa 4) e `Schema::builtin`.

**Produz:**
```cpp
namespace remake::core {
// Care parameters for a Digimon: its species; unknown, the first species of its stage; none, CareParams{}.
// Sets unknown_species and clamps satiety to care.max_satiety.
void apply_species(Digimon&, const SpeciesTable&);
json::Value farm_to_json(const Farm&);  // the shape of farm.schema.json; species written as resolved IDs
// Validates against farm.schema.json, resolves aliases, applies species. nullopt and `error` when the schema fails or
// a waste names a Digimon index that does not exist.
std::optional<Farm> farm_from_json(const json::Value&, const SpeciesTable&, std::string& error);
std::optional<Farm> new_game(const SpeciesTable&, std::string& error);  // remake/data/remake/new_game.json
}
// species_fixture.hpp (tests only)
remake::core::SpeciesTable botamon_table();  // a base layer with botamon: index 14, stage 1, the slice's care values
remake::core::Farm slice_farm();             // new_game(botamon_table())
```
- **`farm.schema.json`:** `{clock {minutes 0..46079, year 0..3, days 0..9999}, money 0..2147483647, stock {food,
  protein, bandages, medicine: 0..65535}, digimon [...], waste [{digimon >=0, species id, minutes >=0}]}`.
  - Cada Digimon tem `species` (ID), `stage` (0..6) e os campos de cuidado e atributos do núcleo, todos obrigatórios,
    inteiros de 0 a 2147483647 ou booleanos.
  - Sem campos extras. `care` e `unknown_species` não vão para o arquivo: vêm da tabela ao carregar.
- **`new_game.json`:** o `Farm::slice()` de hoje (`remake/core/farm.cpp`), com `"species": "botamon"`.

- [ ] Escrever `test_farm_json.cpp`:
  - `test_new_game_equals_the_old_slice`: os campos de `slice_farm()` são exatamente os de hoje:
    - relógio {520, 0, 0}, estoque 50/10/10/10, dinheiro 10000, sem sujeira;
    - um Digimon `botamon`, estágio 1, saciedade 4, `care.max_satiety` 6, `hunger_clock` 13, `next_hunger` 360,
      `since_waste` 13, HP 320/320, TP 11/11, ataque 10, defesa, sabedoria e velocidade 11, não desconhecido;
  - ida e volta: uma fazenda no meio de uma refeição, com sujeira, passa por
    `farm_from_json(farm_to_json(f)) == f`;
  - espécie desconhecida:
    - `"species": "ghostmon", "stage": 2`, numa tabela que tem `koromon` estágio 2 com `max_satiety` 8, carrega com
      `unknown_species` e `care.max_satiety` 8;
    - com saciedade 12, fica 8;
    - sem espécie do estágio, fica com `CareParams{}`;
    - `farm_to_json` escreve `ghostmon` de volta (nunca apaga);
  - apelido: `"oldmon"` com o apelido para `botamon` carrega como `botamon`, e `farm_to_json` escreve `botamon`;
  - erros: sujeira com `"digimon": 3` numa fazenda de um Digimon, estágio 7 e campo extra dão `nullopt` com erro.
- [ ] Rodar `ctest --preset dev -R remake_core`. Esperado: FALHA (não compila: `farm_json.hpp`, `slice_farm`).
- [ ] Implementar. Trocar as constantes confirmadas por `d.care.*`, cada uso com o comentário do campo da espécie
  (`docs/rom-facts.md`, "Registro da espécie"). `test_core_oracle.cpp` compara a espécie por
  `species_id(o.digimon[0].name) == f.digimon[0].species`.
- [ ] Rodar `ctest --preset dev -R "remake_core|remake_care_day|remake_care_facts"`. Esperado: PASSA, com a mesma
  linha "care day: matched" de antes (o desvio máximo continua até 40 minutos).
- [ ] Rodar `ctest --preset dev -R "remake_godot|remake_care_acceptance"`. Esperado: PASSA. Em `test_farm_core.gd`,
  a espécie esperada passa a ser `"botamon"`; em `farm_director.gd`, a semente do passeio vem de
  `String(d.get("species", "")).hash()`.

**Commit do M1** (quando o usuário pedir).

### Marco M2 — Save v1

#### Task 6: O save no núcleo: soma, migração e a tabela do carregamento

**Arquivos:**
- criar:
  - `remake/core/save.hpp`, `remake/core/save.cpp`;
  - `remake/data/schema/save.schema.json`;
  - `remake/core/tests/test_save.cpp`;
- mudar `remake/CMakeLists.txt` (teste `remake_core_save`).

**Consome:** `farm_to_json`, `farm_from_json`, `new_game` (tarefa 5), `json::crc32` e `write_canonical`.

**Produz:**
```cpp
namespace remake::core {
inline constexpr int64_t kSaveVersion = 1;
// One step turns a save of version v (the key) into v + 1; false and `error` when it cannot.
using Migrations = std::map<int64_t, std::function<bool(json::Value&, std::string&)>>;
const Migrations& migrations();  // the real chain: empty while v1 is the only version
// {"version", "checksum", "data_version", "saved_at", "farm"}; checksum = crc32(write_canonical(save without
// "checksum")), as an integer.
std::string write_save(const Farm&, int64_t data_version, std::string_view saved_at);
enum class SaveStatus { Ok, EditedOutside, Migrated, Invalid, TooNew };
struct SaveRead {
    SaveStatus status = SaveStatus::Invalid;
    std::optional<Farm> farm;
    int64_t version = 0;      // as found in the file
    std::string saved_at;
    std::string error;        // why Invalid or TooNew
};
SaveRead read_save(std::string_view text, const SpeciesTable&, const Migrations& = migrations());
enum class LoadOutcome { NewGame, Loaded, LoadedEdited, Migrated, RestoredBackup, BothBroken };
struct LoadPlan {
    LoadOutcome outcome = LoadOutcome::NewGame;
    Farm farm;                    // what to play
    std::string saved_at;         // of the save that was loaded; "" for a new game
    bool keep_main = false;       // put the main save aside (farm.broken-<n>.json) before anything writes over it
    bool keep_backup = false;     // the same for the backup
    std::optional<int64_t> copy_before_migration;  // write farm.v<N>.json (once) from the main save's bytes
    std::string error;            // what was wrong with what was set aside
};
// The design's load table. main/backup: the file's text, or nullopt when there is no file.
LoadPlan plan_load(std::optional<std::string_view> main, std::optional<std::string_view> backup,
                   const SpeciesTable&, const Migrations& = migrations());
}
```
**`save.schema.json`:** `version` (≥ 0), `checksum` (0..4294967295), `data_version` (≥ 1), `saved_at` (texto) e
`farm` (objeto), todos obrigatórios, sem extras. O conteúdo de `farm` é validado por `farm_from_json`.

**Ordem de `read_save`:**
1. JSON quebrado ou envelope fora do esquema → Invalid.
2. `version` acima de `kSaveVersion` → TooNew.
3. `version` abaixo: aplicar a cadeia (passo que falta → Invalid) → Migrated.
4. Fazenda inválida → Invalid.
5. Soma diferente → EditedOutside, ou Migrated quando migrou.
6. Senão → Ok.

A soma é conferida antes de migrar, sobre o texto do arquivo.

- [ ] Escrever `test_save.cpp`, com `botamon_table()` e um save bom feito por `write_save(slice_farm(), 1,
  "2026-12-23T10:00:00")`, uma linha por caso:
  1. principal bom → `Loaded`, fazenda igual;
  2. principal com a saciedade trocada à mão (soma velha) → `LoadedEdited`; o mesmo save reindentado e com as
     chaves em outra ordem (soma certa) → `Loaded`;
  3. versão 0 com uma cadeia de teste `{0: renomeia "fazenda" para "farm"}` → `Migrated` e
     `copy_before_migration == 0`; versão 0 com a cadeia real (vazia) → vai para a reserva;
  4. principal com JSON quebrado e reserva boa → `RestoredBackup`, `saved_at` da reserva e `keep_main`;
  5. principal com estágio `"x"` → reserva;
  6. principal com `version` 2 → reserva, com `keep_main` (a cópia à parte acontece antes de qualquer gravação);
  7. os dois estragados → `BothBroken`, fazenda igual a `slice_farm()`, `keep_main` e `keep_backup`;
  8. nenhum dos dois → `NewGame`;
  9. sem principal e com reserva boa → `RestoredBackup`;
  10. principal cortado ao meio, e principal vazio → reserva;
  11. save com espécie `ghostmon` → `Loaded`, com o Digimon desconhecido e preservado;
  12. um número 10¹² na saciedade → reserva (fora do intervalo do esquema).
- [ ] Rodar `ctest --preset dev -R remake_core_save`. Esperado: FALHA (não compila).
- [ ] Implementar e rodar de novo. Esperado: PASSA.

#### Task 7: Arquivos do save na Godot, autosave e o cache da camada `base`

**Arquivos:**
- mudar:
  - `remake/gdext/farm_core.{hpp,cpp}`;
  - `remake/game/scripts/rom_cache.gd`, `remake/game/scripts/farm_director.gd`, `remake/game/scripts/farm.gd`;
  - `remake/game/tests/test_farm_core.gd`;
- criar `remake/game/tests/test_save_files.gd`.

**Consome:** `SpeciesTable::load`, `plan_load` e `write_save` (tarefas 4 a 6).

**Produz** (métodos do `FarmCore`):
- `snapshot()`: `species` passa a ser o ID em texto, e cada Digimon ganha `"unknown"` (bool);
- propriedade `species_json`: agora o caminho da camada `base` (`user://rom_cache/data/species.json`). Se faltar,
  ou não validar, a camada `base` fica vazia, a fazenda roda e o erro vai para `last_error()`;
- `Dictionary start(String save_dir)`:
  - executa `plan_load` sobre `farm.json` e `farm.bak.json` da pasta;
  - antes de começar, faz as cópias pedidas: `farm.broken-<n>.json`, com o menor `n` livre a partir de 1, e
    `farm.v<N>.json` só se não existir;
  - devolve `{"outcome": "new_game"|"loaded"|"loaded_edited"|"migrated"|"restored_backup"|"both_broken",
    "saved_at": String, "day": int, "minute_of_day": int}`, com o dia de `FarmDirector.day_index + 1`;
  - arquivo acima de 4 MiB é tratado como estragado sem ser lido;
- `Dictionary peek(String save_dir)`: o mesmo resumo, sem copiar nada nem começar (para a tela de título);
  `{"outcome": "new_game"}` quando não há save;
- `bool save()`:
  - escreve `farm.json.tmp`, depois renomeia `farm.json` para `farm.bak.json`, depois `farm.json.tmp` para
    `farm.json`;
  - se a escrita do `.tmp` falha, nada é renomeado: devolve `false` e `last_error()`;
  - `saved_at` é a hora local de `Time.get_datetime_string_from_system()`;
  - sem `save_dir` (os testes e o `--offline`), não faz nada e devolve `false`;
- `void start_new_game(String save_dir)`: se há `farm.json`, ele vira `farm.bak.json`; depois começa o
  `new_game` e salva;
- `String last_error()`;
- o autosave: `advance` chama `save()` depois dos eventos em que houver `DayStarted`;
- `farm.gd`: em `NOTIFICATION_WM_CLOSE_REQUEST`, chama `core.save()`. Para salvar, a fazenda precisa vir da tela de
  título (`Title.save_dir`, tarefa 8) ou do argumento `--save-dir PASTA`. Sem nenhum dos dois, segue como hoje:
  `start_new()`, sem salvar;
- `RomCache.ensure` considera o cache completo só se `RomCache.layer_is_current(path) -> bool` for verdadeiro:
  `data/species.json` existe e tem `"extractor": 2` (a constante `RomCache.LAYER_FORMAT`). Senão, extrai de novo.

- [ ] Escrever `test_save_files.gd`, cada teste numa pasta própria `user://test_save_<nome>/`, limpa no começo:
  - autosave: `start` numa pasta vazia → `new_game`; com `minutes_per_second` 600, `advance(0.1)` repetido até o
    evento `day_started` → existe `farm.json`, e um `FarmCore` novo com `start` na mesma pasta dá `loaded` e o mesmo
    `snapshot()`;
  - estragado: `farm.json` com `{"vers` e `farm.bak.json` bom → `restored_backup`, `farm.broken-1.json` com os
    mesmos bytes estragados, e a fazenda é a da reserva;
  - os dois estragados → `both_broken`, as duas cópias à parte e uma fazenda nova;
  - `farm.json.tmp` sobrando, sem `farm.json`, com reserva boa → `restored_backup`, e o `.tmp` não é lido;
  - save com `version` 2 → a cópia à parte existe antes do primeiro `save()`, e os bytes dela não mudam depois
    dele;
  - `start_new_game` com save existente → o save antigo vira `farm.bak.json`, e o novo `farm.json` tem minuto 520;
  - gravação impossível: `save_dir` apontando para um arquivo comum → `save()` devolve `false`, `last_error()` não é
    vazio e `advance` continua andando;
  - `.tmp` que não pode ser escrito: com uma **pasta** chamada `farm.json.tmp` ao lado de um `farm.json` bom,
    `save()` devolve `false`, e `farm.json` e `farm.bak.json` ficam com os mesmos bytes;
  - `RomCache.layer_is_current`: um `data/species.json` com `"extractor": 1`, ou sem o campo, dá `false`; com 2, dá
    `true`;
  - arquivo de 5 MiB → tratado como estragado.
- [ ] Mudar `test_farm_core.gd`:
  - uma camada `base` escrita pelo teste com `ghostmon` ausente e um save com `ghostmon` estágio 2 → o
    `snapshot()` tem `"species": "ghostmon"`, `"unknown": true` e `"name": ""`;
  - `species_json` apontando para um arquivo que não existe → a fazenda começa e `last_error()` diz qual arquivo.
- [ ] Rodar `ctest --preset dev -R remake_godot`. Esperado: FALHA (os métodos não existem).
- [ ] Implementar e rodar de novo. Esperado: PASSA. Rodar `ctest --preset dev -R remake` (sem os testes de imagem,
  se a tela estiver ocupada). Esperado: PASSA.

**Commit do M2** (quando o usuário pedir).

### Marco M3 — Tela de título e aceite

#### Task 8: Tela de título, silhueta da espécie desconhecida e o aceite com janela

**Arquivos:**
- criar:
  - `remake/game/scenes/title.tscn`, `remake/game/scripts/title.gd`;
  - `remake/game/tests/test_title.gd`;
  - `remake/game/tests/save_acceptance.gd`, `remake/tests/save_acceptance.py`;
  - `docs/notes/especies-save.md`;
- mudar:
  - `remake/game/project.godot`: `run/main_scene="res://scenes/title.tscn"`;
  - `remake/game/i18n/ui.csv`: textos em pt e en;
  - `remake/game/scripts/digimon_sprite.gd` e `farm_director.gd`: silhueta;
  - `remake/game/ui/status_menu.gd`: a ficha mostra o ID quando a espécie é desconhecida;
  - `remake/CMakeLists.txt`: teste `remake_save_acceptance` com os rótulos `display`, `RUN_SERIAL` e `TIMEOUT 300`;
  - `docs/plano-remake-hd2d.md`: item 2 da fila "(feito: docs/notes/especies-save.md)".

**Consome:** `FarmCore.peek`, `start_new_game` e `start` (tarefa 7).

**Produz:**
- `class_name Title`, com `static var save_dir := "user://save"`. O `--save-dir PASTA` troca a pasta, para os testes.
- **O que mostra:**
  - o nome do projeto (`application/config/name`, "DWC Remake");
  - os botões **Continuar** (com "Dia N, HH:MM" vindo de `peek`), **Novo jogo** e **Sair**;
  - uma linha de aviso acima do menu, conforme o `outcome`:
    - `restored_backup`: "Restaurado o save do Dia N, HH:MM";
    - `loaded_edited`: "Save editado fora do jogo";
    - `both_broken`: "Save estragado guardado à parte; jogo novo".
- **Regras:**
  - sem save: Continuar não aparece e o foco começa em Novo jogo;
  - Novo jogo com save pede confirmação (`ConfirmationDialog`); o cancelamento não muda nada;
  - no navegador (`OS.has_feature("web")`, ou `Title.web` nos testes), Sair não aparece.
- **Para onde vai:**
  - Continuar e Novo jogo levam à fazenda com `Title.save_dir`;
  - a fazenda chama `start(save_dir)`, e o aviso do carregamento real substitui o do `peek`, se mudou.
- **Controles:** foco e dicas no padrão da ficha (`ui_accept` com Enter, Espaço e botão 0 do controle), mouse e
  teclado.
- **Silhueta:** `DigimonSprite.show_silhouette()` desenha uma elipse escura gerada com `Image`, sem arquivo de arte.
  O diretor a usa quando `unknown` é verdadeiro ou quando os sprites faltam.

- [ ] Escrever `test_title.gd`, com a pasta `user://test_title_<nome>/`:
  - sem save: Continuar escondido e o foco em Novo jogo;
  - com save do minuto 1440 + 600: Continuar visível com "2" e "10:00" no texto;
  - Novo jogo com save abre a confirmação; confirmar deixa o save antigo como `farm.bak.json`;
  - reserva restaurada mostra o aviso com o dia;
  - `Title.web = true` esconde Sair;
  - espécie desconhecida: o diretor chama `show_silhouette`, e a ficha mostra `ghostmon`.
- [ ] Escrever `save_acceptance.gd` e `save_acceptance.py`:
  - **primeira execução:** com janela, `--save-dir` em `build/…/save` vazia e `minutes_per_second` 60:
    - Novo jogo pelo controle (`ui_accept`);
    - jogar até depois do primeiro `DayStarted` e anotar o `snapshot()` do autosave;
    - fechar pela janela (`NOTIFICATION_WM_CLOSE_REQUEST`);
  - **segunda execução:** Continuar mostra "Dia 2"; a fazenda começa igual ao `snapshot()` salvo;
  - **igual ao núcleo sozinho:** saciedade, estoque e relógio são os do `remake-care-replay --until <minuto>` sem
    comandos;
  - nenhum arquivo fora da pasta do teste foi criado em `user://save`.
- [ ] Rodar `ctest --preset dev -R "remake_godot|remake_save_acceptance"`. Esperado: FALHA (a cena não existe).
- [ ] Implementar e rodar de novo. Esperado: PASSA.
- [ ] Escrever `docs/notes/especies-save.md`: formato do save e da camada `base`, a tabela do carregamento com o
  teste que cobre cada linha, os parâmetros de cuidado confirmados e os não confirmados, e a lista para conferir com
  os olhos (título, avisos, silhueta). Marcar o item 2 em `docs/plano-remake-hd2d.md`.
- [ ] Rodar a suíte do remake: `ctest --preset dev -R remake`. Esperado: 100%, com o número de testes de antes mais
  os novos (`remake_core_json`, `remake_core_schema`, `remake_core_species`, `remake_species_layer`,
  `remake_core_farm_json`, `remake_core_save` e `remake_save_acceptance`).

**Commit do M3** (quando o usuário pedir).
