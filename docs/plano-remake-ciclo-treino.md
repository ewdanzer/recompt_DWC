# Plano: ciclo de vida e treino no remake

> **Para quem executa:** use superpowers:executing-plans (ou superpowers:subagent-driven-development), tarefa a
> tarefa. Os passos usam caixas (`- [ ]`).

**Meta:** o Digimon do remake treina nas instalações da fazenda (com prévia), evolui pelos requisitos e pelo prazo
do original, volta a ovo e nasce de novo, e o guia de evolução mostra os caminhos aos poucos.

**Arquitetura:**
- **`remake-extract`** passa a tirar da ROM de quem joga, para a camada `base`:
  - as evoluções;
  - os tipos de instalação, com os nomes do texto do jogo;
  - a tabela de atributos, os limites por rank e os modificadores;
  - três campos novos por espécie.
- **O núcleo (`remake/core/`)** junta as camadas e ganha:
  - o treino, a prévia e a evolução, dentro de `step`;
  - o ovo e o guia;
  - um gerador próprio;
  - o save v2, com migração da v1.
- **A extensão** expõe `train`, `preview`, `guide` e os eventos novos. A ficha da Godot ganha Treinar e Guia.

**Tecnologia:** C++20, CMake, godot-cpp 10.0.1, Godot 4.8, Python 3 (só biblioteca padrão) nas sondas.

**Desenho:** [docs/desenho-remake-ciclo-treino.md](desenho-remake-ciclo-treino.md), decidido em 2026-12-23 (com a
autonomia dada, e revisado por um segundo modelo). Ele é a autoridade: em conflito, vale o desenho.

## Restrições globais

- Valem as dos planos do cuidado e das espécies:
  - os testes C++ são executáveis com `CHECK`, registrados como `remake_*`;
  - sem a ROM, o `dwc-native` ou o save da fatia, os testes saem com 77; os que precisam de tela têm o rótulo
    `display`.
- **Determinismo:** em `remake/core/` não pode haver `time(`, `clock(`, `std::chrono::system_clock`,
  `std::random_device`, `rand(` nem `srand(` (`remake_core_determinism`). Todo sorteio passa pelo `Rng` da fazenda.
- `remake/core/` não inclui Godot nem `remake/oracle/`, e não lê arquivos: recebe texto.
- **Nenhuma tabela da ROM no repositório.** Os candidatos, as instalações, a tabela de atributos e os modificadores só
  existem na camada `base`, no cache. Nos testes do repositório entram só os valores que o desenho e `rom-facts.md`
  já citam como exemplo (os ramos do Botamon, Empty Lot, Gym, as faixas do Botamon e do Koromon). Antes de cada
  commit: `python3 -I tools/check_no_game_data.py --staged`.
- **Nada de mudar resultado do cuidado:** `remake_core_oracle`, `remake_care_day`, `remake_care_facts` e
  `remake_care_acceptance` passam ao fim de cada tarefa que toca `care.cpp`, `farm.cpp` ou o `new_game.json`.
- **Cada regra no código cita a origem**, numa linha de comentário: o endereço lido, o experimento que a verifica ou
  "invented: docs/desenho-remake-ciclo-treino.md".
- Sondas com `python3 -I`, saídas em `build/`. Os testes Godot nunca usam o `user://save` de quem joga.
- Commits: um por marco, só quando o usuário pedir; mensagem em inglês com a linha `Co-Authored-By`.

## Fatos usados

Todos estão em `docs/rom-facts.md` ("Evolução", "Treino", "Cuidado na base"). Os que as tarefas usam direto:

- **Registro da espécie** (`arm9:0x020C1978 + 0x84·i`):
  - `+0x0C` estágio;
  - `+0x1D` tamanho (byte);
  - `+0x28` prazo (u32);
  - níveis dos atributos: u16 em `+0x30` HP, `+0x32` TP, `+0x34` ataque e `+0x36` defesa; bytes em `+0x38`
    sabedoria e `+0x39` velocidade; bytes de `+0x3C` a `+0x40` para os AP calor, frio, trevas, luz e trovão (a ordem da
    ficha, `+0x78`…`+0x88`).
  - O Botamon (14) tem os níveis 1, 0, 0, 0, 0 e 0, e AP calor 1.
- **Tabela de atributos** (`arm9:0x020CA60C`): 25 linhas de 8 u16. As colunas são HP, TP, ataque, defesa, sabedoria,
  velocidade, AP e uma oitava sem uso conhecido.
  - Faixa do nível `n`: o mínimo é `linha[n]`; o máximo é `linha[min(n+3, 24)]` − 10 (HP) ou − 1 (o resto), lido em
    `arm9:0x020618E8`. Nos AP o mínimo é `linha[max(n−3, 0)]` (o máximo é o mesmo).
  - Botamon: HP 280–510, TP 10–21, ataque 10–21. Koromon: HP 360–590, TP 14–25, ataque 18–29.
- **Evoluções:**
  - o índice está em `arm9:0x020E0620`, 179 × 12 bytes, para as espécies 8..186 (quantidade, ponteiro dos candidatos,
    ponteiro dos antecessores);
  - ele é zero na imagem estática: `__sinit_02098f88` copia os valores na partida, a partir dos pares do *literal pool*
    da própria função (358 palavras de `arm9:0x02099AC0` a `arm9:0x0209A058`);
  - os candidatos (60 bytes, campos em "Evolução") estão na imagem estática: 477 ao todo, idênticos aos do jogo
    rodando.
- **Instalações** (`arm9:0x020C9888`): 37 grupos de 16 bytes. Cada grupo traz os ponteiros dos resultados A, B e C
  (`[peso %, número de pares, (categoria, quantidade)…]`) e o ponteiro dos efeitos (`[número de pares, (tipo,
  quantidade)…]`).
  - Nome do tipo `k`: o texto 494 + `k` de `ui/txt/txt_list_txt.dat`.
  - O formato do arquivo: `utf-16<>\n`, a contagem e `<>\n`, depois as entradas em UTF-16LE separadas pelos bytes
    `<>\n`. O escape é 0x1B mais um caractere.
- **Modificadores:** quatro tabelas por categoria, de 28 palavras cada (22 categorias + 6 tipos de efeito):
  - estação 1 e estação 3: literais `ov018:0x0211C0CC` e `0x0211C0D0`;
  - nível 1 e nível 2: `0x0211C0D4` e `0x0211C0D8`;
  - variação: `0x0211C0DC`.

  Os ponteiros apontam para o ARM9 (`arm9:0x020A0DB8`, `0x020A0C68`, `0x020A0CD8`, `0x020A0D48` e `0x020A0BF8`). Os
  efeitos usam as posições 22 + tipo das mesmas tabelas.
- **Ranks:** de 0x24 em 0x24 bytes, a capacidade em `arm9:0x020E323C` (64, 74, 96, 112, 160, 168, 180, 192) e o
  estágio máximo em `arm9:0x020E324C` (3, 3, 4, 4, 5, 5, 6, 6). O rank é um u16 (0 na fatia).
- **Prorrogação:** `ov018:0x0212FEDC` só tem valor em RAM: 60, 5 760, 11 520, 17 280, 24 480, 30 240, 0, 180, por
  estágio atual. Para os estágios 1 a 5, esses valores são os prazos das espécies do estágio seguinte. A tarefa 3
  decide como o extrator os obtém.
- **Categorias** (ordem do jogo, 0..21):
  - 0..10 `virus vaccine data dragon beast aquatic bird machine holy insect_plant dark`, na ficha em
    `+0x108`…`+0x130`;
  - 11..15 `heat cold thunder light darkness`;
  - 16..21 `hp tp attack defense wisdom speed`.
- **Requisitos no candidato:** os mínimos de afinidade vêm em outra ordem, a de `+0x06`…`+0x1A`: vaccine, data, virus,
  dragon, beast, aquatic, bird, insect_plant, holy, dark, machine.
- **Tipos de efeito:** 0 saciedade, 1 HP atual, 2 `+0x1C` (fora), 3 `ov018:0x0211DF98` (fora), 4 batalhas, 5
  cansaço, 6 nada.
- **Fatia:**
  - o Botamon tem todas as afinidades em 0, geração 0, cansaço 0, batalhas 0 e fama 0;
  - AP: calor 13, frio 11, trevas 10, luz 10, trovão 10;
  - rank 0;
  - instalações: Mini Ice (35, a do Botamon), Empty Lot (0), Playground (1), Mini Infirmary (15) e Mini Mountain (36),
    todas no nível 0.
- **No projeto:**
  - a sonda de cuidado é `remake/tools/care_probe.py`, com a classe `Base` e o teste `remake_care_facts`;
  - o relógio da fome é `Digimon::hunger_clock` (`care.cpp`: `tick_minute`, `pass_night`, `eat_minute`);
  - o save é `kSaveVersion = 1`, com `migrations()` vazia;
  - a camada `base` tem `kBaseLayerExtractor = 2`;
  - a ficha é `remake/game/ui/status_menu.gd`;
  - a ponte é `remake/gdext/farm_core.{hpp,cpp}`.
- **Sondas de pesquisa** que a tarefa 1 reescreve, hoje em rascunho fora do repositório: `evolve_diff`,
  `egg_probe2`, `hp_probe`, `ext_probe` e `branch_probe`. Os resultados estão em "Evolução" e "Treino".

## Onde pode falhar sem que as tarefas peçam (Review Focus)

1. **Um save v1 real** (Botamon comendo, comida no chão, sujeira, perto das 22:00) abre como v2 e o cuidado segue
   igual, minuto a minuto. Teste na tarefa 5.
2. **Camada `base` de um extrator antigo** (formato 2) ou uma camada `remake` com evolução para uma espécie
   inexistente: o cache é extraído de novo, ou o erro diz o caminho; nada cai, e o save não é tocado. Testes nas
   tarefas 4 e 10.
3. **Treinar sem parar:**
   - o HP desce até a recusa de 1/10 e nunca abaixo de 1;
   - as afinidades podem ficar negativas;
   - os atributos ficam na faixa;
   - o cansaço vai até 100.

   Testes na tarefa 6.
4. **Horários de borda:**
   - o prazo cruzado às 21:29, às 21:31 e na noite;
   - a checagem antecipada às 07:00 e numa carga às 07:00 do mesmo dia, que não roda de novo;
   - o ovo não tem fome nem sujeira.

   Testes na tarefa 7.
5. **O fim do ciclo nos limites:**
   - na geração 99 ou 100, o ovo é a espécie 7;
   - um ovo nasce quando a tabela não tem nenhum Baby I conhecido (camada vazia): fica ovo, com um aviso;
   - a capacidade cheia só avisa.

   Testes na tarefa 7.

---

### Marco M0 — Fatos e dados

#### Task 1: Sonda do crescimento no original

**Arquivos:**
- criar `remake/tools/growth_probe.py`. Ele importa `Base` de `care_probe.py` e tem as opções `--check`, `--only`,
  `--native`, `--rom`, `--save` e `--base DIR` (a camada `base` extraída, para o experimento `extension_table`);
- mudar `remake/CMakeLists.txt`: o teste `remake_growth_facts` (fixture `remake_slice_save`, `TIMEOUT 1800`, rótulo
  `long`, `SKIP_RETURN_CODE 77`, depois de `remake_extract` para ter a camada);
- mudar `docs/rom-facts.md`: os nomes dos experimentos citados em "Evolução" e "Treino" passam a ser os de
  `growth_probe.py`.

**Produz:** fatos verificados que as tarefas 6, 7 e 9 usam como valores esperados.

- [ ] Escrever os experimentos. Cada um parte da `Base` (save da fatia na base) e falha com o valor medido.
  - `evolve_branch`, quatro casos:
    - escrita na ficha: Sagrado (`+0x128`) 20; Trevas (`+0x130`) 20; os dois em 20; Sagrado 19;
    - o prazo do Botamon (u32 `0x020C1978 + 0x84·14 + 0x28`) vai a 30 e os minutos a 1300;
    - passa-se a noite (`pass_calendar`) e roda-se até a espécie mudar ou 3000 quadros;
    - esperado: 24, 26, 24 e 21.
  - `evolve_early`:
    - Sagrado 20, sem mexer no prazo, minutos 1300, uma noite;
    - esperado: 24 antes das 07:30 do dia seguinte;
    - controle: sem a escrita, continua 14.
  - `stage_clock`: `+0x194` em 1500 de manhã dá 21 em até 600 quadros; em 1400, 21 em até 3000 quadros.
  - `evolve_carry`: depois do caso Sagrado 19, `+0x194` e `+0x198` são 0 no quadro em que a espécie muda.
  - `egg_rank`:
    - as 8 palavras de `0x020E324C + 0x24·r` vão a 1, e o prazo a 30;
    - depois da noite, o ponteiro da ficha vai a 0 em até 1200 quadros;
    - o texto "is lost" não é lido, só o ponteiro.
  - `hp_regen`:
    - HP atual (`+0x58`) em 100 e `+0x48` em 50;
    - depois de 600 quadros (48 minutos), o HP é 106;
    - depois da noite, o HP é o de antes + 10;
    - `+0x48` continua 50.
  - `extension_table`:
    - lê as 8 palavras de `ov018:0x0212FEDC` no jogo rodando;
    - compara com `rules.json` da camada `--base` (`extension_by_stage`);
    - sem `--base`, só imprime.
- [ ] Rodar `python3 -I remake/tools/growth_probe.py --check --only evolve_branch` e cada um dos outros. Esperado:
  PASSA, com exceção de `extension_table`, que só roda depois da tarefa 3.
- [ ] Rodar `ctest --preset dev -R remake_growth_facts`. Esperado: PASSA, ou PULA o `extension_table` enquanto
  `--base` não existir. O teste passa `--base` depois da tarefa 3.

#### Task 2: Esquemas do crescimento

**Arquivos:**
- mudar:
  - `remake/data/schema/species.schema.json`;
  - `remake/data/schema/evolutions.schema.json` (formato 2);
- criar:
  - `remake/data/schema/facilities.schema.json`;
  - `remake/data/schema/rules.schema.json`;
- mudar `remake/core/tests/test_schema.cpp`.

**Produz:**
- **Espécie:** ganha os campos opcionais (obrigatórios depois da junção, tarefa 4):
  - `deadline` (0..1000000);
  - `size` (0..255);
  - `stat_levels`: objeto com `hp tp attack defense wisdom speed heat cold thunder light darkness`, cada um 0..24,
    todos obrigatórios, sem extras.
- **Evoluções:** `{"layer", "format": 2, "evolutions": [...]}`.
  - Cada evolução é `{from, to, priority (0..100000), default (boolean), requirements}`.
  - Os requisitos, em `oneOf`:
    - `{"kind": "affinity", "affinity": <uma das 11>, "min": -100000..100000}`;
    - `{"kind": "battles", "min": 1..9999}`;
    - `{"kind": "win_rate", "min": 1..100}`;
    - `{"kind": "egg_returns", "min": 1..100}`;
    - `{"kind": "care_mistakes", "max": 0..255}`;
    - `{"kind": "care_mistakes", "min": 1..255}`;
    - `{"kind": "stat", "stat": <hp…speed>, "min": 0..65535}`.
- **Instalações:** `{"layer", "format": 1, "facilities": [{id, index, name, outcomes, effects}]}`.
  - `outcomes`: no máximo três itens `{weight (0..100), gains: [{category (as 22), amount (-1000..1000)}]}`.
  - `effects`: `[{kind: "satiety"|"hp"|"battles"|"fatigue", amount}]`.
- **Regras:** `{"layer", "format": 1, "stat_table", "ranks", "extension_by_stage", "modifiers"}`.
  - `stat_table`: linhas `{hp, tp, attack, defense, wisdom, speed, ap}`.
  - `ranks`: `[{max_stage, capacity}]`.
  - `extension_by_stage`: inteiros.
  - `modifiers`: objeto com as 22 categorias e as 4 chaves de efeito, todas obrigatórias. Cada uma é
    `{summer, winter, level1, level2, jitter}`.
- **Validador:** nenhuma palavra nova. As contagens (25 linhas, 8 ranks, 3 resultados no máximo) são do carregador
  (tarefa 4), não do esquema. Se aparecer a necessidade de `maxItems`, ela entra com teste no validador e um `Ruling:`.

- [ ] Em `test_schema.cpp`, casos novos:
  - uma evolução com cada tipo de requisito valida;
  - `{"kind": "battles", "type": "x", "min": 1}` (o formato 1) falha em `evolutions[0].requirements[0]` com
    "oneOf: no match";
  - uma instalação com `category: "luck"` falha em `facilities[0].outcomes[0].gains[0].category`;
  - `rules` sem `modifiers.holy` falha com "required holy";
  - uma espécie com `stat_levels.hp` 25 falha com "maximum 24".
- [ ] Rodar `ctest --preset dev -R remake_core_schema`. Esperado: FALHA.
- [ ] Escrever os esquemas e rodar de novo. Esperado: PASSA.

#### Task 3: Extrator: evoluções, instalações, regras e os campos novos

**Arquivos:**
- criar:
  - `remake/rom/growth_tables.hpp` e `.cpp`;
  - `remake/rom/game_text.hpp` e `.cpp`;
  - `remake/rom/tests/test_growth_layer.cpp`;
- mudar:
  - `remake/rom/species_table.{hpp,cpp}`;
  - `remake/rom/extract_main.cpp`;
  - `remake/CMakeLists.txt` (teste `remake_growth_layer`, que precisa da ROM);
  - `remake/game/scripts/rom_cache.gd` (os quatro arquivos e o formato 3).

**Consome:** `ntr::Rom` (as imagens do ARM9 e do ov018, e a NitroFS), `remake::core::base_ids` e
`remake::core::species_id`.

**Produz:**
```cpp
namespace remake::rom {
inline constexpr int kBaseLayerExtractor = 3;
struct SpeciesEntry { /* existing + */ uint32_t deadline = 0, size = 0; std::array<uint32_t, 11> stat_levels{}; };
// The game's text file (utf-16<>\n, count<>\n, entries split by "<>\n"); escapes 0x1B+c kept as they are.
std::vector<std::string> read_game_text(const ntr::Rom&, std::string_view path);  // UTF-8
struct Candidate { uint32_t from, to; bool is_default; std::array<int32_t, 11> affinity_min;  // category order
                   uint32_t battles, win_rate, generation, care_mistakes; };
std::vector<Candidate> read_evolutions(const ntr::Rom&);  // in table order, species 8..186
struct Gain { uint32_t category; int32_t amount; };
struct Outcome { uint32_t weight; std::vector<Gain> gains; };
struct Effect { uint32_t kind; int32_t amount; };  // kinds 0, 1, 4, 5 only
struct FacilityKind { uint32_t index; std::string name; std::vector<Outcome> outcomes; std::vector<Effect> effects; };
std::vector<FacilityKind> read_facilities(const ntr::Rom&);  // 37, names from ui/txt/txt_list_txt.dat 494 + index
struct Rules { std::array<std::array<uint32_t, 7>, 25> stat_table; std::array<std::pair<uint32_t, uint32_t>, 8> ranks;
               std::array<uint32_t, 8> extension_by_stage;
               std::array<std::array<int32_t, 5>, 28> modifiers; /* summer, winter, level1, level2, jitter */ };
Rules read_rules(const ntr::Rom&);
// The four base-layer documents of the schemas, IDs by base_ids.
std::string evolutions_layer_json(const std::vector<Candidate>&, const std::vector<SpeciesEntry>&);
std::string facilities_layer_json(const std::vector<FacilityKind>&);
std::string rules_layer_json(const Rules&);
}
```
- **Índice das evoluções:** as 358 palavras do *literal pool* do `__sinit_02098f88` são pares que dizem onde e o quê.
  Antes de escrever o leitor, a primeira etapa é ler o disassembly e descobrir a ordem do par:
  `build/dis-full/_dsd_gap@arm9*.s`, ou `tools/ghidra/decomp.sh arm9:0x02098f88`. O teste confere 179 entradas.
- **Prioridade:** o candidato `k` de uma espécie com `n` candidatos recebe `(n − k)·10`, e a ordem da tabela é a de
  prioridade decrescente.
- **Requisitos:** um mínimo 0 não vira requisito. O teto de erros de cuidado vira `max` num candidato por requisito
  e `min` num padrão. `win_rate` em % e `egg_returns` vêm de `+0x36`.
- **`extension_by_stage`:** primeiro, procurar a sequência `60, 5760, 11520, 17280, 24480, 30240, 0, 180` nas
  imagens do ARM9 e do ov018. Se ela estiver lá, é lida desse endereço, e o endereço vai para `rom-facts.md`. Se não
  estiver, os estágios 1..5 recebem o prazo da primeira espécie do estágio seguinte, e os estágios 0, 6 e 7 recebem
  0. Ovos não passam por `decide`, e um Mega sem candidato vai a ovo de qualquer jeito. Nos dois casos, `Ruling:`.
- **Modificadores:** a coluna é a posição (0..27); as linhas são estação 1, estação 3, nível 1 e nível 2. O nível 0
  multiplica por 1.

- [ ] Escrever `test_growth_layer.cpp`, que lê a ROM e verifica:
  - `read_evolutions`: 477 candidatos e 179 espécies de origem;
  - os candidatos do Botamon: `[24 Holy≥20, 26 Dark≥20, 21 default]`, nesta ordem (o caso do desenho);
  - nenhum `to` fora de 0..227;
  - `read_facilities`: 37 tipos. Os nomes de 0, 1, 15 e 35 são "Empty Lot", "Playground", "Mini Infirmary" e "Mini
    Ice";
  - Empty Lot: três resultados com pesos 70, 20 e 10; o primeiro é `[(defense, 5), (attack, −4)]`; os efeitos são
    satiety −1, hp −120 e fatigue 1;
  - os tipos 35 e 36 não têm resultados nem efeitos;
  - `read_rules`: `stat_table[0] = {200, 10, 10, 10, 10, 10, 10}` e `stat_table[24].hp = 6200`;
  - `ranks[0] = {3, 64}` e `ranks[7] = {6, 192}`;
  - na posição `holy`: `modifiers.summer = 2` e `jitter = 4`; na posição `hp`: `summer = 10` e `jitter = 20`;
  - o efeito `hp`: `level1 = 2`, `level2 = 3` e `jitter = 50`; o efeito `fatigue`: `winter = 1`;
  - `SpeciesEntry` do Botamon: `deadline = 1440`, `size` igual ao byte `+0x1D` e `stat_levels` com HP = 1 e o resto 0
    nos atributos;
  - as quatro saídas JSON passam nos esquemas da tarefa 2.
- [ ] Rodar `ctest --preset dev -R remake_growth_layer`. Esperado: FALHA (não compila).
- [ ] Implementar e rodar. Esperado: PASSA.
- [ ] `remake-extract` escreve `data/evolutions.json`, `data/facilities.json` e `data/rules.json`; o
  `species.json` ganha os três campos; `rom_cache.gd` aceita o formato 3 e extrai de novo quando ele muda.
  - Rodar `ctest --preset dev -R "remake_extract|remake_species_layer"`. Esperado: PASSA, com o teste de extração
    também conferindo os três arquivos novos.
- [ ] `remake_growth_facts` passa a receber `--base` (a pasta do teste de extração).
  - Rodar `ctest --preset dev -R remake_growth_facts`. Esperado: PASSA, com o `extension_table` (todas as 8 posições,
    se o extrator achou a tabela; os estágios 1..5, se calcula).

### Marco M1 — Núcleo

#### Task 4: Tabelas do crescimento no núcleo

**Arquivos:**
- criar:
  - `remake/core/growth_data.hpp` e `.cpp`;
  - `remake/core/tests/test_growth_data.cpp`;
- mudar:
  - `remake/core/species.{hpp,cpp}` (os campos novos e a obrigatoriedade depois da junção);
  - `remake/CMakeLists.txt` (teste `remake_core_growth_data`).

**Produz:**
```cpp
namespace remake::core {
enum class Category : uint8_t { Virus, Vaccine, Data, Dragon, Beast, Aquatic, Bird, Machine, Holy, InsectPlant, Dark,
                                Heat, Cold, Thunder, Light, Darkness, Hp, Tp, Attack, Defense, Wisdom, Speed };
std::optional<Category> category_from_id(std::string_view);  std::string_view category_id(Category);
struct StatRange { int32_t min, max; };
// Species gains: uint32_t deadline, size; std::array<uint32_t, 11> stat_levels (hp tp attack defense wisdom speed
// heat cold thunder light darkness).
struct Requirement { enum Kind { Affinity, Battles, WinRate, EggReturns, CareMistakesMax, CareMistakesMin, Stat } kind;
                     Category what = Category::Virus; int32_t value = 0; };
struct Evolution { std::string from, to; int64_t priority; bool is_default; std::vector<Requirement> requirements; };
struct FacilityKind { std::string id, name; uint32_t index; std::vector<Outcome> outcomes; std::vector<Effect> effects; };
struct Rules { /* stat_table, ranks, extension_by_stage, modifiers by Category and by effect kind */ };
class GrowthData {
public:
    // base: the three base-layer texts ("" = empty layer); remake: the compiled-in remake/data/remake/evolutions.json
    // (empty list now). Evolutions joined by (from, to): a remake entry replaces, a new pair adds. After the join
    // every from/to exists in `species`, counts are checked (25 stat rows, 8 ranks, at most 3 outcomes, weights
    // summing to at most 100) and the error names the path ("evolutions[3].to: unknown species ghostmon").
    static std::optional<GrowthData> load(std::string_view evolutions, std::string_view facilities,
                                          std::string_view rules, const SpeciesTable& species, std::string& error);
    std::vector<const Evolution*> candidates(std::string_view from) const;  // priority high to low, stable
    const FacilityKind* facility(std::string_view id) const;
    StatRange range(const Species&, Category) const;  // Hp..Speed and Heat..Darkness; affinities: no range
    const Rules& rules() const;
};
}
```
- `SpeciesTable::load` passa a exigir `deadline`, `size` e `stat_levels` depois da junção. Uma camada `base` de
  formato 2, sem esses campos, falha com "joined: botamon lacks deadline". A Godot então extrai de novo.

- [ ] Escrever `test_growth_data.cpp`. Os dados são um fixture próprio em `remake/core/tests/growth_fixture.hpp`, com
  números inventados no formato do esquema, exceto os exemplos do desenho. Casos:
  - candidatos em ordem de prioridade, com o padrão por último;
  - uma camada `remake` com o mesmo par troca os requisitos; um par novo acrescenta;
  - `to: ghostmon` → erro "evolutions[0].to: unknown species ghostmon";
  - `range(botamon, Hp)`, com a tabela do fixture e o nível 1, dá `{linha[1].hp, linha[4].hp − 10}`;
  - o ataque com o nível 23 usa `linha[24]` (o teto);
  - `range(botamon, Heat)` (nível 1) dá `{linha[0].ap, linha[4].ap − 1}` (os AP descem 3 linhas);
  - 24 linhas na tabela → erro "rules.stat_table: 25 rows";
  - pesos 70 + 20 + 20 → erro;
  - uma camada `base` sem `deadline` → erro.
- [ ] Rodar `ctest --preset dev -R "remake_core_growth_data|remake_core_species"`. Esperado: FALHA.
- [ ] Implementar e rodar. Esperado: PASSA, e `remake_core_species` continua passando com o fixture atualizado.

#### Task 5: Os campos novos, o `new_game.json` e o save v2

**Arquivos:**
- mudar:
  - `remake/core/digimon.hpp`, `farm.hpp`, `farm_json.cpp`, `care.cpp` (só a troca de nome);
  - `remake/data/schema/farm.schema.json`;
  - `remake/data/remake/new_game.json`;
  - `remake/core/save.{hpp,cpp}`;
  - os testes `test_farm_json.cpp`, `test_save.cpp`, `test_care.cpp` e os outros que usam `hunger_clock`.

**Produz:**
```cpp
struct Digimon { /* hunger_clock renamed stage_clock; + */ std::array<int32_t, 11> affinity{};  // Category 0..10
    int32_t heat = 0, cold = 0, thunder = 0, light = 0, darkness = 0;
    uint32_t generation = 0, care_mistakes = 0, battles = 0, wins = 0, renown = 0, fatigue = 0;
    bool deadline_extended = false;
    uint32_t deadline_override = 0;  // the extended deadline (0: the species'), set by task 7
    uint32_t hatch_at = 0;           // core minutes; eggs only
};
struct Facility { std::string id; uint32_t level = 0; bool operator==(const Facility&) const = default; };
class Farm { /* + */ std::vector<Facility> facilities; uint32_t rank = 0; uint64_t rng = 0;
    std::optional<uint32_t> early_check_day;  // day_of_year + 32·year of the last early check
    Guide guide;  // task 8; std::vector<std::string> seen; std::vector<std::pair<std::string, std::string>> paths
};
inline constexpr int64_t kSaveVersion = 2;  // migrations() gains {1: v1_to_v2}
```
- **Migração v1 → v2:**
  - em cada Digimon, troca `hunger_clock` por `stage_clock` e acrescenta os campos novos com 0 ou `false`;
  - na fazenda, acrescenta `facilities`, `rank` e `rng` do `new_game.json` compilado;
  - põe `deadline_override` 0 em cada Digimon;
  - não grava `early_check_day`;
  - `guide.seen` recebe as espécies presentes, sem repetição, na ordem da lista;
  - `guide.paths` fica vazio.
- **`new_game.json`:** os campos novos do Botamon com os valores da fatia ("Fatos usados"). Também ganha as cinco
  instalações, `rank` 0, `rng` 0x9E3779B97F4A7C15 e `guide.seen` = `["botamon"]`.

- [ ] Testes:
  - `test_farm_json`: ida e volta com todos os campos novos;
  - `test_save`: um save v1 escrito à mão no formato de hoje, que é o Review Focus 1, com o Botamon comendo, comida
    no chão e uma sujeira. Ele vira `Migrated`, e `copy_before_migration` é 1;
  - a fazenda migrada, jogada por 600 minutos, dá os mesmos eventos de cuidado e os mesmos campos de cuidado que a
    mesma fazenda escrita direto em v2;
  - um save v3 → `TooNew`.
- [ ] Rodar `ctest --preset dev -R "remake_core_"`. Esperado: FALHA.
- [ ] Implementar e rodar de novo. Esperado: PASSA.
- [ ] Rodar `ctest --preset dev -R "remake_core_oracle|remake_care_day"`. Esperado: PASSA (a troca de nome não muda
  número).

#### Task 6: Gerador, treino, prévia e a volta do HP

**Arquivos:**
- criar:
  - `remake/core/rng.hpp`;
  - `remake/core/training.hpp` e `.cpp`;
  - `remake/core/tests/test_training.cpp`;
- mudar:
  - `remake/core/farm.hpp` (comandos e eventos);
  - `remake/core/care.cpp` (HP);
  - `remake/CMakeLists.txt` (teste `remake_core_training`).

**Produz:**
```cpp
// splitmix64 (invented: docs/desenho-remake-ciclo-treino.md); below(n) = next() % n.
struct Rng { uint64_t& state; uint64_t next(); uint32_t below(uint32_t n); };
enum class Refusal { /* + */ NoSuchFacility, NoTraining, IsEgg, Unwell, TooWeak };
struct AppliedGain { Category category; int32_t amount; };  // after modifiers and limits, as applied
// Event gains: EventKind::Trained (outcome: 0..2, or -1 for a failed roll) with the applied gains.
CommandResult Farm::train(uint32_t digimon, std::string_view facility, const GrowthData&);
struct GainRange { Category category; int32_t low, high; };      // what an outcome can apply, after limits
struct OutcomePreview { uint32_t weight; std::vector<GainRange> gains; };
struct TrainingPreview { Refusal refusal; std::vector<OutcomePreview> outcomes; uint32_t fail_weight;
                         std::vector<GainRange> effects; };
TrainingPreview preview(const Farm&, uint32_t digimon, std::string_view facility, const GrowthData&);
// The gain step alone, for the tests: amount -> season, level, jitter (r in 0..2j-1 maps to -j..j-1).
int32_t modified_amount(int32_t amount, uint32_t season, uint32_t level, int32_t jitter_draw, const Modifier&);
```
- **A ordem de `train`:**
  1. As recusas, nesta ordem: o Digimon não existe; a instalação não existe na fazenda; o Digimon é ovo; está ferido,
     doente ou à beira da morte; o HP atual não passa de `max_hp / 10`; a instalação não tem resultados.
  2. O sorteio: `r = rng.below(100)` contra os pesos acumulados; acima da soma, `outcome = -1`.
  3. Cada ganho do resultado, com `modified_amount` e uma variação `rng.below(2j)` por par:
     - afinidade sem limite;
     - AP e atributos na faixa da espécie, sem sair dela;
     - o HP máximo arredondado a 10 com o arredondamento de `rom-facts.md`, e o HP atual limitado ao máximo.
  4. Os efeitos, com os modificadores da posição 22 + tipo:
     - saciedade (0..máximo da espécie);
     - HP atual (1..máximo);
     - batalhas;
     - cansaço (0..100).
  5. Com saciedade 0 antes do treino, o cansaço soma 3.
- **HP:** no minuto de cuidado, quando `stage_clock` fica múltiplo de 4, o HP atual soma 1 até o máximo (1 a cada 8
  minutos jogados). Na noite, soma 10. Ovos não regeneram.

- [ ] Escrever `test_training.cpp`:
  - `modified_amount`:
    - quantidade 7, estação 0, nível 0, sorteio da variação no meio, j 4: o sorteio 4 dá a variação 0 → 7;
    - estação 1 → 9;
    - estação 1 com a quantidade −2 vira 0 e então −1;
    - nível 1 → ×2 e nível 2 → ×3;
    - o sorteio 0 (variação −4) com a quantidade 4 não aplica, porque zeraria → 4.
  - `train` no Empty Lot do fixture, com o estado do gerador fixado:
    - o `outcome` bate com o `r` calculado à mão;
    - Defesa e Ataque mudam e param na faixa;
    - o HP atual cai pelo efeito;
    - o cansaço sobe.
  - **Recusas:** cada uma, sem mudar a fazenda e sem eventos.
  - **Review Focus 3:**
    - treinar 50 vezes seguidas: o HP nunca fica abaixo de 1, a recusa `TooWeak` chega, o cansaço fica em 100 e as
      afinidades podem ficar negativas;
    - os atributos nunca saem da faixa.
  - **`preview`:** percorrendo os 100 sorteios do resultado e todos os da variação, todo resultado de `train` cai
    dentro das faixas da prévia, e os extremos aparecem.
  - **HP:**
    - 48 minutos jogados de dia dão +6;
    - a noite dá +10;
    - o máximo não passa;
    - um ovo fica igual.
- [ ] Rodar `ctest --preset dev -R remake_core_training`. Esperado: FALHA.
- [ ] Implementar e rodar. Esperado: PASSA. Rodar também `remake_core_care`, `remake_core_oracle` e
  `remake_care_day`. Esperado: PASSA. O HP não é comparado por esses testes; se for, a regra nova precisa bater com
  o original, e a diferença vira um `Ruling:`.

#### Task 7: Evolução, ovo e nascimento

**Arquivos:**
- criar:
  - `remake/core/evolution.hpp` e `.cpp`;
  - `remake/core/tests/test_evolution.cpp`;
- mudar:
  - `remake/core/farm.{hpp,cpp}` (`step`, `enter`, eventos);
  - `remake/core/care.cpp` (ovos sem cuidado);
  - `remake/CMakeLists.txt` (teste `remake_core_evolution`).

**Produz:**
```cpp
enum class EventKind { /* + */ Trained, Evolved, Blocked, Extended, Lost, Hatched };
// Event gains `std::string species` (the target, or the egg) where it applies.
bool meets(const Digimon&, const Requirement&);
enum class CheckMode { Early, Deadline };
// The decision of ov018:0x0211A288 with the design's simplifications: the first candidate met wins (defaults only
// in Deadline); rank limit and capacity; extension; otherwise Lost.
struct Decision { enum { None, Evolve, Blocked, Extend, Lose } what; std::string to; };
Decision decide(const Farm&, uint32_t digimon, CheckMode, const GrowthData&, const SpeciesTable&);
void evolve(Farm&, uint32_t digimon, const std::string& to, const GrowthData&, const SpeciesTable&,
            std::vector<Event>&);   // stats by range position, stage_clock/since_waste 0, counters 0, guide
void lose(Farm&, uint32_t digimon, const SpeciesTable&, std::vector<Event>&);  // egg in place, generation + 1
// When the deadline is reached, as a played day and minute (pure; simulates the ticks); nullopt for no deadline.
std::optional<Clock> deadline_at(const Farm&, uint32_t digimon, const SpeciesTable&);
void Farm::enter(const GrowthData&, const SpeciesTable&, std::vector<Event>&);  // the early check, once a day
```
- `Farm::step` passa a receber `const GrowthData*` e `const SpeciesTable*` (nulos: sem crescimento, como hoje, para
  os testes do cuidado).
- **Em cada minuto, depois do cuidado:**
  - para cada Digimon que não é ovo, com `stage_clock > species.deadline` e o minuto do dia ≤ 21:30, roda
    `decide(Deadline)`;
  - às 07:00 (depois de `DayStarted`), roda `decide(Early)` se `early_check_day` não for hoje, e grava hoje;
  - um ovo com `hatch_at ≤ minutes` nasce às 07:00.
- **`decide`:**
  - **Rank:**
    - o estágio atual ≥ `ranks[rank].max_stage`, com um vencedor → `Extend`, se `deadline_extended` é falso e (modo
      `Early`, ou fama ≥ 50);
    - senão, no modo `Deadline` → `Lose`;
    - no modo `Early`, sem prorrogar → `None`.
  - **Capacidade:** a soma dos `size` dos outros Digimon (ovos inclusive) + o `size` do destino > `capacity` →
    `Blocked`.
  - **Sem vencedor no prazo:** `Extend` se ainda não prorrogou e fama ≥ 50; senão, `Lose`.
  - **Prorrogação:** grava `deadline_extended` e põe `deadline_override` em `extension_by_stage[estágio]` (campo da
    tarefa 5). A partir daí, o prazo do Digimon é `deadline_override` quando ele não é 0.
- **`lose`:** troca o Digimon pelo ovo.
  - A espécie é a de estágio 0 cujo índice é `min(geração + 1, 7)`, procurada pelo `index` da camada `base`. Sem
    ela, usa a primeira espécie de estágio 0, e sem nenhuma, a do próprio Digimon, com um aviso.
  - A geração soma 1, até 100.
  - `hatch_at` são as 07:00 do dia seguinte.
  - Os outros contadores voltam a 0; o cuidado fica parado.
- **Nascimento:** `rng.below(n)` entre as espécies de estágio 1 que têm candidatos, na ordem da tabela. Os atributos
  ficam no mínimo da faixa, a saciedade no máximo e a geração se mantém. Sem nenhum Baby I: o ovo fica, com `Blocked`.
- **Evolução:**
  - cada atributo e AP vai para `novo.min + (velho − velho.min)·(novo.max − novo.min)/(velho.max − velho.min)`, com
    divisão inteira e 0 quando a faixa velha é vazia;
  - o HP atual mantém a fração do máximo;
  - a saciedade vai até o máximo novo;
  - `stage_clock`, `since_waste`, `battles`, `wins` e `care_mistakes` voltam a 0, e `deadline_extended` a falso;
  - `next_hunger` vira `kHungerAfterMeal` (360, de `care.cpp`), contado a partir do relógio 0;
  - o guia registra a espécie e o caminho.

- [ ] Escrever `test_evolution.cpp`, com o fixture da tarefa 4 e o Botamon do `new_game.json`:
  - **`meets`:** cada tipo de requisito, de um lado e do outro do limite; `win_rate` com 0 batalhas é 0.
  - **Ramos (os do original):**
    - Sagrado 20 → Tokomon, Trevas 20 → Pagumon, os dois → Tokomon, Sagrado 19 → Koromon (padrão);
    - no modo `Early`, o padrão não vale: Sagrado 19 → `None`.
  - **`step` com o prazo 30 do fixture:**
    - às 21:29 com o prazo passado evolui;
    - às 21:31 não;
    - na noite não;
    - às 07:00 do dia seguinte evolui (Review Focus 4).
  - **`enter`:** às 07:00 roda e grava o dia; uma segunda `enter` no mesmo dia não roda; às 06:59 (antes do dia)
    não roda.
  - **Rank:**
    - o rank 0 com um Rookie do fixture e fama 0 → `Lose`, depois um ovo de geração 1 e espécie de ovo índice 1;
    - fama 50 → `Extend` e, no prazo novo, `Lose`.
  - **Capacidade:** com a capacidade do fixture em 20 e dois Digimon de tamanho 12 → `Blocked`, e nada muda.
  - **Ultimate sem candidato no prazo** → `Lose`.
  - **Geração 99 e 100** → ovo índice 7, geração 100 (Review Focus 5).
  - **Ovo:** não tem fome nem sujeira; nasce às 07:00 num Baby I do fixture escolhido pelo estado do gerador. Com a
    tabela sem Baby I, fica ovo com `Blocked`.
  - **Atributos na evolução:** ataque 21 na faixa 10–21 vai para 29 na faixa 18–29; ataque 10 vai para 18.
  - **`deadline_at`:** o Botamon de `new_game.json` (relógio 13, prazo 1440) evolui no dia 2, entre 07:00 e 07:30.
- [ ] Rodar `ctest --preset dev -R remake_core_evolution`. Esperado: FALHA.
- [ ] Implementar e rodar. Esperado: PASSA, e todos os `remake_core_*` também.

#### Task 8: Guia

**Arquivos:**
- criar:
  - `remake/core/guide.hpp` e `.cpp`;
  - `remake/core/tests/test_guide.cpp`;
- mudar `remake/CMakeLists.txt` (teste `remake_core_guide`).

**Produz:**
```cpp
struct Guide { std::vector<std::string> seen; std::vector<std::pair<std::string, std::string>> paths;
               void see(const std::string&); void take(const std::string& from, const std::string& to); };
struct RequirementView { Requirement::Kind kind; Category what; std::optional<int32_t> value;  // nullopt: "??"
                         int32_t current; bool met; };
struct PathView { std::string to; bool seen; bool is_default; bool taken; std::optional<uint32_t> needs_rank;
                  std::vector<RequirementView> requirements; };
struct GuideView { std::string species; std::optional<Clock> deadline; std::vector<PathView> paths; };
// For a Digimon of the farm (its current values) or, with digimon = nullopt, any seen species (current values 0).
GuideView guide_view(const Farm&, std::optional<uint32_t> digimon, std::string_view species, const GrowthData&,
                     const SpeciesTable&);
```
- As regras de revelação são as do desenho, em "Guia".
- `needs_rank` é o menor rank cujo `max_stage` alcança o estágio do destino, quando o rank atual não alcança.

- [ ] Escrever `test_guide.cpp`:
  - Botamon novo: três caminhos, com Koromon por último e `is_default`;
  - os destinos não vistos têm `seen` falso;
  - os requisitos de Sagrado e Trevas têm `value` nulo e `current` 0;
  - com Sagrado 20, a linha de Sagrado do caminho Tokomon mostra 20 e `met`;
  - depois de uma evolução Botamon → Tokomon de outro Digimon (`take`), o caminho fica `taken`, com todos os valores
    visíveis;
  - um destino Champion visto a partir de um Rookie com rank 0 tem `needs_rank` 2;
  - `deadline` igual a `deadline_at`.
- [ ] Rodar `ctest --preset dev -R remake_core_guide`. Esperado: FALHA.
- [ ] Implementar e rodar. Esperado: PASSA.

#### Task 9: O núcleo contra o original na evolução

**Arquivos:**
- criar `remake/core/tests/growth_oracle.cpp`, no padrão de `care_day_oracle.cpp`;
- mudar `remake/CMakeLists.txt` (teste `remake_growth_oracle`: fixture `remake_slice_save`, depois de
  `remake_extract`, `TIMEOUT 1800`, rótulo `long`).

**Consome:** `OracleSession` (`remake/oracle/`), a camada `base` extraída pelo teste de extração e as tarefas 4 a 7.

- [ ] Para cada caso, nos dois lados:
  - **Casos:** (Sagrado 20, prazo 30), (Trevas 20, prazo 30), (Sagrado 19, prazo 30) e (Sagrado 20, prazo normal).
  - **No original:** escrever a ficha (`+0x128` ou `+0x130`) e, quando for o caso, o prazo no registro da espécie;
    minutos 1300; a noite; rodar até as 07:30.
  - **No núcleo:** a fazenda do `new_game.json` com a mesma afinidade, o prazo vindo de uma camada `remake` de teste
    (`{"id": "botamon", "deadline": 30}`) e os mesmos minutos jogados.
  - **Comparar** a espécie. Depois, o relógio do estágio e `since_waste` são 0 nos dois.
- [ ] Rodar `ctest --preset dev -R remake_growth_oracle`. Esperado: PASSA nos quatro casos.

### Marco M2 — Godot

#### Task 10: A ponte: treino, prévia, guia e eventos

**Arquivos:**
- mudar:
  - `remake/gdext/farm_core.{hpp,cpp}`;
  - `remake/game/tests/test_farm_core.gd`;
  - `remake/game/scripts/rom_cache.gd` (os caminhos dos três arquivos novos).

**Produz** (métodos ligados):
- **Carga dos dados:**
  - `set_growth_json(evolutions_path, facilities_path, rules_path)`;
  - sem os arquivos (sem ROM), o treino e a evolução ficam desligados, e `train` responde `"no_data"`.
- **`train(digimon: int, facility: String) -> Dictionary`:**
  - `{"refusal": ""|"no_such_digimon"|"no_such_facility"|"no_training"|"is_egg"|"unwell"|"too_weak"|"no_data",
    "outcome": int, "gains": [{"category", "amount"}]}`.
- **`preview(digimon, facility) -> Dictionary`:**
  - `{"refusal", "outcomes": [{"weight", "gains": [{"category", "low", "high"}]}], "fail_weight", "effects": [...]}`.
- **`guide(digimon: int, species: String) -> Dictionary`:** o `GuideView` em chaves. `species` vazio é a espécie
  atual.
- **`facilities() -> Array`:** `[{"id", "name", "level", "trains"}]`.
- **`snapshot()`:**
  - ganha, por Digimon: `affinity` (dicionário pelos IDs), os AP, as faixas (`ranges`), `generation`, `fatigue`,
    `battles`, `wins`, `is_egg`, `hatch_at` e `deadline` (dia e minuto);
  - ganha, na fazenda: `rank`.
- **Sinais novos:**
  - `trained(digimon, outcome, gains)`;
  - `evolved(digimon, from, to)`;
  - `blocked(digimon, to)`;
  - `extended(digimon)`;
  - `lost(digimon, egg)`;
  - `hatched(digimon, species)`.
- **`start`/`start_new`** chamam `Farm::enter` depois de carregar.

- [ ] Em `test_farm_core.gd`:
  - `train` no Empty Lot muda o snapshot e emite `trained`;
  - `preview` tem três resultados com pesos que somam 100;
  - `guide` do Botamon tem três caminhos;
  - com o prazo da espécie trocado por uma camada de teste, `advance` até a manhã emite `evolved`;
  - sem os arquivos de crescimento, `train` dá `"no_data"`, e o cuidado segue (Review Focus 2).
- [ ] Rodar `ctest --preset dev -R remake_godot`. Esperado: FALHA. Implementar; esperado: PASSA.

#### Task 11: A ficha: Treinar, Guia, ovo e avisos

**Arquivos:**
- mudar:
  - `remake/game/ui/status_menu.{gd,tscn}`;
  - `remake/game/i18n/ui.csv`;
  - `remake/game/scripts/farm.gd` e `farm_director.gd` (o ovo e os avisos);
- criar:
  - `remake/game/ui/training_panel.{gd,tscn}`;
  - `remake/game/ui/guide_panel.{gd,tscn}`;
  - `remake/game/tests/test_training_panel.gd`;
  - `remake/game/tests/test_guide_panel.gd`.

- [ ] **Ficha:**
  - linhas novas: afinidades (as 11, em barras com o valor), AP, atributos com a faixa, geração, cansaço, batalhas e
    vitórias, e o prazo ("Evolui no dia 3 por volta das 10:20");
  - botões **Treinar** e **Guia**, com o mesmo padrão de foco, dicas e recusas de Alimentar e Limpar;
  - num ovo, só "Choca às 07:00".
- [ ] **Painel de treino:**
  - mostra as instalações que treinam;
  - a instalação em foco mostra a prévia, com as linhas de resultado ("70 %: Defesa +3 a +8 · Ataque −1 a −7"), a
    falha quando existe e os custos;
  - Aceitar treina e mostra o resultado numa linha; Voltar fecha;
  - funciona com controle, teclado e mouse, em pt e en.
- [ ] **Painel do guia:**
  - os cartões da espécie atual, com sprite ou silhueta, nome ou "???", requisitos com o valor ou "??" e ✓, "padrão"
    e "Requer rank N";
  - escolher um cartão de espécie vista abre o estágio seguinte; Voltar retorna.
- [ ] **Fazenda:**
  - o ovo aparece com o sprite da espécie de ovo, da camada `base`;
  - os avisos `evolved`, `blocked` e `lost` aparecem na linha de avisos, em pt e en;
  - na evolução, o sprite troca.
- [ ] **Testes:**
  - `test_training_panel.gd`: foco, prévia, treino e recusa `too_weak` com o botão desligado e a dica;
  - `test_guide_panel.gd`: três cartões no Botamon; "??" antes e 20 depois de Sagrado 20; o rank no Champion;
  - `test_status_menu.gd`: as linhas novas;
  - todos rodam sem tela: `remake_godot`. Esperado: PASSA.

#### Task 12: Aceite com janela e notas

**Arquivos:**
- criar:
  - `remake/game/tests/growth_acceptance.gd`;
  - `docs/notes/ciclo-treino.md`;
- mudar:
  - `remake/CMakeLists.txt` (teste `remake_growth_acceptance`, rótulo `display`);
  - `docs/plano-remake-hd2d.md` (o item 4a feito, com o link para as notas).

- [ ] **`growth_acceptance.gd`:**
  - abre a fazenda com uma pasta de save de teste;
  - treina no Empty Lot pela ficha até o guia mostrar um caminho cumprido do fixture; se nenhum resultado do Empty
    Lot alcançar os caminhos do Botamon, usa uma instalação de teste com Sagrado +7, de uma camada `remake` de teste,
    e registra um `Ruling:`;
  - passa a noite;
  - na manhã, o Digimon evolui para a forma do caminho, o guia mostra o caminho percorrido e a ficha mostra a espécie
    nova;
  - fecha, abre e Continuar: tudo volta igual.
- [ ] Rodar `ctest --preset dev -R remake_growth_acceptance`. Esperado: PASSA.
- [ ] **`docs/notes/ciclo-treino.md`:**
  - o que entrou;
  - as regras por origem (verificada, lida ou inventada);
  - os `Ruling:` do ledger;
  - o que ficou para a batalha.
- [ ] Rodar a suíte inteira: `ctest --preset dev`. Esperado: PASSA, e os testes longos passam com `-L long`.
  Depois, `python3 -I tools/check_no_game_data.py --staged` antes do commit pedido.
