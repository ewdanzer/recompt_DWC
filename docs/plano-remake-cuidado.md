# Plano: tempo e cuidado básico no núcleo do remake

> **Para quem executa:** use superpowers:executing-plans (ou superpowers:subagent-driven-development), tarefa a
> tarefa. Os passos usam caixas (`- [ ]`).

**Meta:** o remake ganha `remake/core/`, com o relógio do jogo, a fome, alimentar, limpar e a idade reescritos em
C++ e conferidos contra o jogo recompilado. A fazenda da Godot passa a rodar pelo núcleo, sem o `dwc-native`, e a
ficha ganha **Alimentar** e **Limpar**.

**Arquitetura:** `remake/core/` é uma biblioteca C++20 sem Godot. Ela expõe `Farm::step(minutos)` e comandos, e
devolve o estado e uma lista de eventos (desenho, seção 4). Os testes de gabarito partem do mesmo estado no
original e no núcleo. O original roda numa `OracleSession`, uma sessão síncrona sobre o `--control`. Os dois avançam
os mesmos minutos do jogo, e o teste compara campo a campo. A extensão entrega o núcleo à Godot como `FarmCore`,
com o mesmo formato de estado da `OracleBridge`.

**Tecnologia:** C++20, CMake, godot-cpp 10.0.1, Godot 4.8, Python 3 (só biblioteca padrão) nas sondas.

**Desenho:** docs/plano-remake-hd2d.md. Valem as seções 2 (determinismo), 4 (fronteira entre regras e
apresentação), 5 (cuidado), 7 (pastas) e o item 1 da fila, no fim da seção 15. A fatia vertical (seção 15, tarefas
1 a 15) está feita: commit `a8c8bdd`.

## Restrições globais

- Valem as da fatia: C++20 no CMake atual. Os testes C++ são executáveis com `CHECK`, registrados no `ctest` como
  `remake_*`. Os que precisam da ROM, do `dwc-native` ou do save da fatia saem com 77 (pulados) sem eles; os que
  precisam de tela têm o rótulo `display`.
- **Determinismo** (desenho, seção 2): "O núcleo de regras não lê relógio nem sorteio do sistema: recebe tempo e
  semente." Em `remake/core/` não pode haver `time(`, `clock(`, `std::chrono::system_clock`, `std::random_device`,
  `rand(` nem `srand(`. Um teste confere isso (tarefa 3).
- `remake/core/` não inclui nada da Godot nem de `remake/oracle/`. Só os testes de gabarito ligam os dois.
- O núcleo leva regras e números do jogo, nunca bytes da ROM. Cada constante tirada do original leva num comentário
  o endereço ou o fato de `docs/rom-facts.md` de onde veio.
- Nada derivado da ROM no git. Sondas em Python rodam com `python3 -I`, e as saídas ficam em `build/`. Antes de cada
  commit: `python3 -I tools/check_no_game_data.py --staged`.
- Commits: um por marco, só quando o usuário pedir; mensagem em inglês com a linha `Co-Authored-By`.
- O núcleo avança em **minutos do jogo**. Na Godot, a velocidade padrão é a do DS: 12,5 quadros por minuto a 60 Hz,
  ou seja, 4,8 minutos do jogo por segundo.

## Fatos usados

Confirmados em 2026-12-22 com `dwc-native --control` e `--watch-write`, a partir do save da fatia
(`build/dev/remake/slice.sav` + `tests/scenarios/continue_to_base.txt`, relógio de teste). A ficha do Botamon fica
em `0x021EDCC4` nesta rota: o ponteiro está em `*0x0211247C + 0x0C`.

| O quê | Observado |
|---|---|
| Fome | A saciedade (`+0x08`) é 4 no save e caiu para 3 uma vez só, no quadro 10 488 (minuto 1213, 20:13). Nesse instante o contador `+0x0C` chegou a 360. Ele sobe 1 a cada 2 minutos do jogo (25 quadros) e volta a 0 na virada do dia. **Isso contradiz** o "−1 a cada 120 min" de `docs/rom-facts.md` e do desenho; a tarefa 2 resolve |
| Contadores irmãos | `+0x17C`, `+0x194`, `+0x198` e `+0x1A4` sobem no mesmo ritmo de `+0x0C`. `+0x17C` para em 240; na virada, `+0x194` e `+0x1A4` continuam e `+0x198` vai para 39. Significado desconhecido |
| Vida | `+0x180` vale 374 no save, não muda durante o dia e cai 4 na virada do dia (374 → 370) |
| Fome avisada | Com a saciedade escrita em 1, o jogo grava um evento no estado global (`+0xFAC` = 1, `+0xFB4` = 12, `+0xFB8`/`+0xFBC` posição, `+0xFC4` = −1) e `+0x18C` da ficha (14, 21…). O Botamon mostra um balão de carne |
| Virada do dia | Às 22:00 (minuto 1320 do dia), os minutos pulam para as 07:00 do dia seguinte (+540) e o jogo vai para a cena 15 (calendário), que fica esperando um toque. Os dias (`*0x02103468 + 0x1B98`) não subiram enquanto ela esperava |
| Estoque de cuidado | `*0x02103468 + 0x10CC`: quatro números de 16 bits (comida 50, proteína 10, curativo 10, remédio 10). Quem dá o endereço é `arm9:0x02066AF8(objeto, 3, 0, i)` → `objeto + 0x34 + 2i`; no boot, o estoque começa em 99 e é corrigido para 50/10. Num dia inteiro sem toques, e no tutorial de alimentar, ninguém escreveu nele |
| Ferramentas da base | Barra de baixo, toques em y = 183: mão 40, comida 65, proteína 93, limpeza 118, curativo 146, remédio 172, menu 198, acesso 222. Tocar na comida mostra "50 Food remaining". Tocar no Digimon com a comida escolhida só o seleciona (`+0x1C` = 1) |
| Tutorial | `tests/scenarios/hub_to_hunt.txt`, quadros 12100–13600, alimenta (comida, depois o chão perto do Digimon) e limpa (limpeza, depois cada sujeira e as duas sobras). Fora do tutorial, esses gestos ainda não funcionaram |
| Ajuda do jogo (resumo) | A comida vai ao chão, e as sobras estragam. A sujeira aparece com o tempo; gaiola suja deixa o Digimon doente, e doença sem remédio leva à beira da morte. Fome sem comida enfraquece e mata. No fim do tempo de vida, o Digimon pode voltar a ovo |
| Ritmo | 900 minutos jogados (7:00 às 22:00) levam cerca de 11 250 quadros |

## Onde pode falhar sem que as tarefas peçam (Review Focus)

1. **Passo que atravessa as 22:00.** Avançar das 21:50 por 30 minutos dá 07:20 do dia seguinte, com as regras da
   virada aplicadas uma vez só. Teste na tarefa 3.
2. **Um passo grande ou muitos pequenos.** `step(600)` deixa o mesmo estado que 600 vezes `step(1)`, com os mesmos
   eventos. Testes nas tarefas 3, 4 e 5.
3. **Comando que não pode ser feito.** Alimentar sem comida no estoque ou com a saciedade no máximo, limpar sem
   sujeira, ou um índice de Digimon que não existe: o comando é recusado com o motivo, e o estado não muda. Na ficha,
   o botão fica desabilitado e a dica diz o motivo. Testes nas tarefas 5 e 7.
4. **Fazenda vazia, ou Digimon perdido** (vida 0 ou fome extrema). O núcleo não cai, o estado fica sem aquele
   Digimon, a ficha aberta fecha e a fazenda fica vazia sem erro. Testes nas tarefas 4 e 7.
5. **Quadro longo na Godot** (janela arrastada, uma pausa de 2 s). O relógio não pula horas de uma vez: cada quadro
   avança no máximo 60 minutos, e o resultado é o mesmo para os mesmos `delta`. Teste na tarefa 6.

---

### Marco M0 — O gabarito do cuidado

#### Task 1: Sessão síncrona com o original e os campos do cuidado

**Arquivos:** criar `remake/oracle/control_process.{hpp,cpp}` e `remake/oracle/oracle_session.{hpp,cpp}`;
mudar `remake/oracle/oracle_client.cpp` (passa a usar `control_process`), `remake/oracle/farm_snapshot.{hpp,cpp}` e
`remake/CMakeLists.txt`; criar `remake/oracle/tests/test_oracle_session.cpp`.

**Produz:**
```cpp
namespace remake::oracle {
// Spawns dwc-native --headless --control over a socketpair (the code OracleClient has today, moved here).
struct ControlProcess { bool start(const OracleConfig&, std::string& error); std::string ask(const std::string& line);
                        void stop(); pid_t pid() const; };
class OracleSession : public RamReader {          // synchronous: one command, one answer
public:
    bool start(const OracleConfig&, std::string& error);       // speed and fast-forward are ignored
    uint64_t run(uint32_t frames);                             // returns the frame number reached
    std::vector<uint8_t> read(uint32_t address, uint32_t size) override;
    void write(uint32_t address, uint32_t word);
    void touch(int x, int y, int hold_frames = 6);             // bottom screen, on the next frame
    uint64_t run_until_scene(uint32_t scene, uint32_t limit);  // 25-frame chunks; returns the frame or 0
    void stop();
};
struct CareFields { uint32_t hunger_ticks = 0, life = 0, record_address = 0; };  // +0x0C, +0x180
struct Stock { uint32_t food = 0, protein = 0, bandages = 0, medicine = 0; };    // global state + 0x10CC
}
```
`DigimonState` ganha `CareFields care`, e `FarmSnapshot` ganha `Stock stock`. `read_farm` preenche os dois.

- [ ] Escrever `test_oracle_session.cpp` (`remake_oracle_session`; precisa do `dwc-native`, da ROM e do save da
  fatia, fixture `remake_slice_save`, senão 77). Ele chega à base (`run_until_scene(3, 6000)`) e espera:
  - saciedade 4, `hunger_ticks` 18, `life` 374 e estoque 50/10/10/10;
  - depois de `write(record + 8, 2)`, ler 2;
  - depois de `run(25)`, `hunger_ticks` 19;
  - depois de `stop()`, nenhum `dwc-native` desta sessão vivo.

  Os testes atuais de `remake_oracle_client*` e `remake_farm_snapshot*` continuam passando.
- [ ] Rodar `ctest --preset dev -R "remake_oracle|remake_farm_snapshot"`. Esperado: FALHA (a sessão não existe).
- [ ] Implementar. Mover o `posix_spawn` e o socket do `OracleClient` para o `ControlProcess`, sem mudar o
  comportamento. Antes de qualquer `kill`, conferir que o pid é maior que 0. Testes que matam o processo rodam no
  `unshare` (como `remake_oracle_client`).
- [ ] Rodar de novo. Esperado: PASSA.

#### Task 2: Pesquisa: as regras do cuidado que faltam

**Arquivos:** criar `remake/tools/care_probe.py` (`python3 -I`, usa `tools/player.py`); mudar `docs/rom-facts.md`
(nova seção "### Cuidado na base"; corrigir a linha da saciedade) e a tabela da seção 4 de
`docs/plano-remake-hd2d.md` ("fome (−1 a cada 120 min)"); registrar o teste `remake_care_facts` no
`remake/CMakeLists.txt`.

**Produz:** a seção "Cuidado na base" de `docs/rom-facts.md`, com uma linha por regra: endereço, regra em uma frase
e o comando da sonda que mostra a regra. As tarefas 3 a 5 implementam exatamente essas linhas. Responder:

1. **Fome.**
   - O limite de `+0x0C` (360 no Botamon) depende do estágio ou da espécie? Comparar um Digimon de cada estágio,
     escrevendo a espécie, ou achar a comparação no código.
   - O que acontece em saciedade 0? Ver `+0x18C`, o HP e a contagem até "à beira da morte" (`+0x188`).
   - O contador anda fora da base (menus, caça)?
2. **Alimentar.**
   - Qual gesto funciona fora do tutorial? Ponto de partida: os toques do tutorial, com o intervalo que ele usa.
   - O que muda ao alimentar: saciedade (+quanto, máximo por estágio), estoque, objeto de comida no chão.
   - Quanto tempo até o Digimon comer, e até a sobra estragar.
   - Vigiar com `--watch-write` a saciedade e o estoque durante o gesto. As palavras da pilha que caem no código
     levam à função; decompilar com `tools/ghidra/decomp.sh`.
3. **Sujeira.**
   - Quando aparece: qual contador, na ficha ou na gaiola, com que intervalo e com que máximo.
   - Onde fica a contagem e o que "limpar" zera. Ponto de partida: os contadores irmãos de `+0x0C` e o tutorial
     (quadros 13300–13600).
4. **Idade.**
   - O que é `+0x180` (vida restante?) e de onde vem o valor inicial (tabela de espécies?).
   - Existe um campo de idade em dias? O que acontece quando a vida chega a 0 (sem a volta a ovo, que fica para
     outro plano)?
5. **Virada do dia.**
   - Tudo o que muda na ficha e no estado global entre 21:59 e o fim da cena 15, inclusive os 39 de `+0x198`.
   - Quais toques passam do calendário, quando os dias (`+0x1B98`) sobem, e o que acontece no fim do ano.

- [ ] Escrever `care_probe.py --check`. Para cada linha da seção, ele refaz o experimento a partir do save da
  fatia e confere o valor documentado (saída `care facts: N checked`; sem a ROM, o `dwc-native` ou o save, 77).
  Registrar como `remake_care_facts`.
- [ ] Rodar `ctest --preset dev -R remake_care_facts`. Esperado: FALHA (a seção ainda não existe).
- [ ] Pesquisar, documentar e rodar de novo. Esperado: PASSA, com as cinco perguntas respondidas.
- [ ] **Parada:** um ponto que não sair em um dia de trabalho fica na seção como "não achado", com o que foi
  tentado, e entra no ledger como `Ruling:`. As tarefas seguintes deixam esse ponto de fora (por exemplo, a
  sujeira sem o efeito na doença), sem inventar regra.

**Commit do M0** (quando o usuário pedir).

### Marco M1 — Núcleo: relógio, fome e idade

#### Task 3: `remake/core/` e o calendário

**Arquivos:** criar `remake/core/{calendar.hpp,calendar.cpp}`, `remake/core/tests/test_calendar.cpp`,
`remake/core/tests/test_core_oracle.cpp` (o arquivo dos testes de gabarito; este passo cria o caso do calendário) e
`remake/core/tests/no_system_clock.py`; mudar `remake/CMakeLists.txt` (biblioteca `remake_core`, testes
`remake_core_calendar`, `remake_core_oracle` e `remake_core_determinism`).

**Produz:**
```cpp
namespace remake::core {
inline constexpr uint32_t kMinutesPerDay = 1440, kDaysPerSeason = 8, kSeasonsPerYear = 4;  // arm9:0x020C9050
inline constexpr uint32_t kDayStart = 7 * 60, kDayEnd = 22 * 60;                           // the played day
struct Clock { uint32_t minutes = 0; uint32_t year = 0; uint32_t days = 0; };  // as 0x02112518, +0x08, +0x1B98
uint32_t minute_of_day(const Clock&);
uint32_t day_of_year(const Clock&);    // 0..31
uint32_t season(const Clock&);         // 0 spring, 1 summer, 2 autumn, 3 winter
uint32_t day_of_season(const Clock&);  // 0..7
struct ClockStep { uint32_t days_started = 0, years_started = 0; };
ClockStep advance(Clock&, uint32_t minutes);  // played minutes; reaching kDayEnd jumps to kDayStart of the next day
}
```
- [ ] Escrever `test_calendar.cpp`. Com `Clock{530}`, `minute_of_day` dá 530. Com `Clock{1440 * 8 + 600}`, a estação
  é 1 e o dia da estação 0. `advance` a partir de `Clock{1310}` por 30 minutos deixa `minutes = 1440 + 440`,
  `days_started = 1` e os dias +1 (item 1 do Review Focus). O fim do ano segue a resposta 5 da tarefa 2.
  `advance(c, 600)` deixa o mesmo relógio que 600 vezes `advance(c, 1)` (item 2).
- [ ] Escrever o caso do calendário em `test_core_oracle.cpp` (`remake_core_oracle`, 77 sem o original). No
  original, escrever os minutos 1300, rodar até a cena 15 e passar o calendário com os toques da resposta 5. Os
  minutos e os dias devem bater com os do núcleo depois de `advance` pelos mesmos minutos jogados.
- [ ] Escrever `no_system_clock.py` (`remake_core_determinism`): procura em `remake/core/` as chamadas proibidas
  pelas restrições globais e sai com 1, listando cada uma.
- [ ] Rodar `ctest --preset dev -R remake_core`. Esperado: FALHA (`remake_core` não existe).
- [ ] Implementar e rodar de novo. Esperado: PASSA.

#### Task 4: Digimon, fazenda, fome e idade

**Arquivos:** criar `remake/core/{digimon.hpp,farm.hpp,farm.cpp,care.cpp}` e `remake/core/tests/test_care.cpp`;
mudar `remake/core/tests/test_core_oracle.cpp` e `remake/CMakeLists.txt` (teste `remake_core_care`).

**Consome:** `Clock`, `advance` (tarefa 3); `OracleSession`, `CareFields` (tarefa 1); as linhas de fome, idade e
virada da tarefa 2.

**Produz:**
```cpp
namespace remake::core {
struct Digimon {
    uint32_t species = 0, stage = 0;
    int32_t satiety = 0; uint32_t hunger_ticks = 0;  // +0x08, +0x0C
    uint32_t life = 0, age_days = 0;                 // +0x180; age as task 2 answers
    uint32_t hp = 0, tp = 0, max_hp = 0, max_tp = 0, attack = 0, defense = 0, wisdom = 0, speed = 0;  // carried
    bool injured = false, sick = false, near_death = false;                                         // carried
};
struct Stock { uint32_t food = 0, protein = 0, bandages = 0, medicine = 0; };
enum class EventKind { DayStarted, Hungry, Lost };  // task 5 adds Ate, Soiled, Cleaned
struct Event { EventKind kind; int32_t digimon; uint32_t minutes; };  // digimon -1: the whole farm
class Farm {
public:
    Clock clock; std::vector<Digimon> digimon; Stock stock;
    static Farm slice();                                      // the slice save at the base: docs/rom-facts.md
    std::vector<Event> step(uint32_t minutes);
};
}
```
- [ ] Escrever `test_care.cpp`:
  - `Farm::slice()` tem o relógio em 530, o estoque 50/10/10/10 e o Botamon com saciedade 4, `hunger_ticks` 18 e
    `life` 374;
  - `step(683)` leva a saciedade a 3 e gera um `Hungry`, no minuto da regra da tarefa 2;
  - a virada do dia zera `hunger_ticks`, tira 4 de `life` (ou o que a tarefa 2 disser) e gera `DayStarted`;
  - um passo grande é igual a muitos passos de 1 minuto (item 2);
  - um Digimon com `life` que chega a 0 sai da lista com `Lost`, e `step` continua com a fazenda vazia (item 4).
- [ ] Escrever o caso da fome em `test_core_oracle.cpp`.
  - Partir da base, escrever `hunger_ticks` 350 e iniciar o núcleo com o estado lido do original.
  - Avançar o original em blocos de 25 quadros até as 22:00 e passar o calendário; o núcleo avança os minutos que o
    original andou em cada bloco.
  - Depois de cada bloco, comparar `minutes`, `satiety`, `hunger_ticks` e `life`. A primeira diferença aparece na
    falha, com o quadro.
- [ ] Rodar `ctest --preset dev -R "remake_core_care|remake_core_oracle"`. Esperado: FALHA.
- [ ] Implementar e rodar de novo. Esperado: PASSA.

**Commit do M1** (quando o usuário pedir).

### Marco M2 — Alimentar e limpar

#### Task 5: Os comandos de cuidado no núcleo

**Arquivos:** criar `remake/core/commands.cpp` e `remake/core/tests/test_commands.cpp`; mudar
`remake/core/{digimon.hpp,farm.hpp,care.cpp}`, `remake/core/tests/test_core_oracle.cpp` e `remake/CMakeLists.txt`
(teste `remake_core_commands`).

**Consome:** as linhas de alimentar e de sujeira da tarefa 2.

**Produz:**
```cpp
namespace remake::core {
enum class Refusal { None, NoSuchDigimon, NoFood, Full, NothingToClean };
struct CommandResult { Refusal refusal = Refusal::None; std::vector<Event> events; };
// Farm gains:
CommandResult feed(uint32_t digimon);   // one portion of food for this Digimon, as the original's food tool
CommandResult clean(uint32_t digimon);  // everything the original's waste tool removes from its cage
// Digimon gains the waste and food-on-the-floor state that task 2 found; EventKind gains Ate, Soiled, Cleaned.
}
```
Em "Alimentar", a ficha decide pelo jogador onde a comida cai: perto do Digimon, como no tutorial. Se o original
come com atraso, a porção fica no estado e é comida dentro de `step`.

- [ ] Escrever `test_commands.cpp`:
  - `feed` gasta 1 de comida e, depois do tempo da tarefa 2, sobe a saciedade pela regra;
  - recusas (item 3), cada uma deixando o estado byte a byte igual: `NoFood` com estoque 0, `Full` com a saciedade
    no máximo da tarefa 2, `NothingToClean` sem sujeira e `NoSuchDigimon` com índice 5;
  - a sujeira aparece no intervalo da tarefa 2 e `clean` zera o que a tarefa 2 disser;
  - um passo grande é igual a muitos pequenos, com uma porção no chão (item 2).
- [ ] Escrever o caso dos comandos em `test_core_oracle.cpp`. Alimentar e limpar no original com os gestos da
  tarefa 2 e no núcleo com `feed` e `clean`, nos mesmos minutos; depois comparar saciedade, estoque e sujeira por
  2 horas do jogo.
- [ ] Rodar `ctest --preset dev -R "remake_core_commands|remake_core_oracle"`. Esperado: FALHA.
- [ ] Implementar e rodar de novo. Esperado: PASSA.

**Commit do M2** (quando o usuário pedir).

### Marco M3 — A fazenda pelo núcleo

#### Task 6: `FarmCore` na extensão

**Arquivos:** criar `remake/gdext/src/farm_core.{hpp,cpp}` e `remake/game/tests/test_farm_core.gd`; mudar
`remake/gdext/src/register_types.cpp` e `remake/gdext/CMakeLists.txt` (liga `remake_core`).

**Consome:** `Farm`, `feed`, `clean`, `Event`, `Refusal` (tarefas 4 e 5).

**Produz:** classe `FarmCore` (`Node`):
- `start_new()`: cria `Farm::slice()`.
- `snapshot() -> Dictionary`: as mesmas chaves da `OracleBridge` (`frame` fica −1), e mais:
  - na raiz, `"stock": {food, protein, bandages, medicine}`;
  - em cada Digimon, `"age_days"`, `"life"` e os campos de sujeira e de comida da tarefa 5.
- `"name"` e `"sprite_base"` vêm de `species_json` (propriedade: caminho do `species.json` do `RomCache`); sem ele,
  ficam vazios.
- `feed(i) -> String` e `clean(i) -> String`: `""` se deu certo, senão o nome da recusa (`"no_food"`, `"full"`,
  `"nothing_to_clean"`, `"no_such_digimon"`).
- `minutes_per_second` (padrão 4.8) e `paused`.
- Sinais `snapshot_updated(Dictionary)` e `event(kind: String, digimon: int)`.
- `_process(delta)` acumula minutos e chama `step` com os minutos inteiros, no máximo 60 por quadro. O que sobra
  (a fração e o que passou de 60) fica guardado e entra nos quadros seguintes, sempre até 60 por quadro.

- [ ] Escrever `test_farm_core.gd`:
  - as chaves de `snapshot()` contêm todas as do `DEMO_SNAPSHOT` do `FarmDirector`;
  - `feed(0)` com estoque 0 devolve `"no_food"` e não muda o estado;
  - um `_process(2.0)` avança 9 minutos (não 9,6: o resto fica guardado);
  - um `_process(30.0)` avança no máximo 60 minutos (item 5);
  - duas instâncias com os mesmos `delta` dão o mesmo `snapshot()`;
  - com `paused`, o relógio não anda.
- [ ] Rodar `ctest --preset dev -R remake_godot`. Esperado: FALHA (`FarmCore` não existe).
- [ ] Implementar e rodar de novo. Esperado: PASSA.

#### Task 7: Fazenda e ficha pelo núcleo

**Arquivos:** mudar `remake/game/scripts/farm_director.gd`, `remake/game/scripts/farm.gd`,
`remake/game/scenes/farm.tscn` (nó `FarmCore`), `remake/game/ui/status_menu.{gd,tscn}`,
`remake/game/i18n/ui.csv`, `remake/game/tests/test_status_menu.gd`, `remake/game/tests/test_farm_director.gd`,
`remake/game/tests/acceptance.gd` (o aceite da fatia passa a pedir a fonte `oracle`) e `remake/tests/shots.py`
(modo `menu`).

**Consome:** `FarmCore` (tarefa 6).

- A fazenda usa o núcleo por padrão. `--oracle` volta ao `OracleBridge` (desenvolvimento), e `--offline` continua
  valendo para as fotos.
  - `FarmDirector.connect_core(core)` substitui `connect_bridge` quando a fonte é o núcleo.
  - O `force_minute` continua valendo para a luz.
- A ficha ganha:
  - as linhas Idade e Sujeira;
  - os botões **Alimentar (N)** (N = comida no estoque) e **Limpar**.

  Cada botão chama `FarmCore` e atualiza a ficha. Se o comando for recusado, o botão fica desabilitado, e a dica diz
  o motivo (chaves `REFUSAL_NO_FOOD`, `REFUSAL_FULL`, `REFUSAL_NOTHING_TO_CLEAN`). O foco percorre linhas e botões
  com o controle e o teclado, como na fatia.
- `DayStarted` mostra "Dia N" no HUD por 2 segundos. `Lost` fecha a ficha se ela for daquele Digimon (item 4).

- [ ] Escrever:
  - em `test_status_menu.gd`:
    - Alimentar gasta 1 de comida e o texto passa a "Alimentar (49)";
    - com estoque 0, o botão fica desabilitado, e a dica diz "Não há comida";
    - Limpar sem sujeira fica desabilitado;
    - a ficha aberta fecha quando o Digimon dela é perdido;
  - em `test_farm_director.gd`: a fazenda sem `--oracle` não inicia nenhum `dwc-native`, mostra o Botamon e anda o
    relógio;
  - em `shots.py menu`: os dois botões aparecem na imagem.
- [ ] Rodar `ctest --preset dev -R "remake_godot|remake_menu_shots"`. Esperado: FALHA.
- [ ] Implementar e rodar de novo. Esperado: PASSA. `remake_farm_shots`, `remake_sky_shots`, `remake_post_shots`,
  `remake_perf` e `remake_slice_acceptance` continuam passando (o aceite da fatia usa `--oracle`).

**Commit do M3** (quando o usuário pedir).

### Marco M4 — Aceite

#### Task 8: Um dia de cuidado contra o original, e as notas

**Arquivos:** criar `remake/core/tests/care_day_oracle.cpp` (`remake_care_day`), `remake/tests/care_acceptance.py`
(`remake_care_acceptance`, rótulo `display`) e `docs/notes/cuidado.md`.

- [ ] `remake_care_day`: a partir do save da fatia, o original e o núcleo seguem o mesmo roteiro de cuidado:
  - alimentar às 09:00, 13:00 e 18:00;
  - limpar quando houver sujeira;
  - não alimentar numa segunda volta, para ver a fome.

  Os dois vão até as 07:00 do dia seguinte. Depois de cada bloco de 25 quadros, comparar relógio, dias, saciedade,
  `hunger_ticks`, vida, estoque e sujeira. Esperado: `care day: identical (<N> blocks)`.
- [ ] `remake_care_acceptance`: a Godot com janela, pelo núcleo, com `minutes_per_second` 60, das 08:50 às 07:00 do
  dia seguinte. Alimentar e limpar pela ficha com um controle simulado, nos mesmos minutos do roteiro. Conferir:
  - o estado do `FarmCore` no fim é igual ao do núcleo puro (`remake_care_day`) com o mesmo roteiro;
  - o "Dia 2" aparece;
  - nenhum `dwc-native` foi iniciado;
  - nenhum erro no log;
  - pelo menos 60 quadros por segundo.

  Esperado: `care: all checks passed`.
- [ ] `docs/notes/cuidado.md`: as regras implementadas (com o endereço de cada uma), os números do aceite, o que
  ficou de fora (doença e remédio, curativo, proteína, estresse, volta a ovo, save) e a lista para conferir a olho
  (Alimentar e Limpar pelo controle, pelo teclado e pelo mouse; recusas; "Dia N").

**Commit do M4** (quando o usuário pedir).

### Depois deste plano

A fila do desenho continua com o **esquema JSON de espécies e evoluções e o formato de save v1** (item 2). O núcleo
deste plano passa a salvar e carregar por ele, no lugar de `Farm::slice()`. Doença, remédio, curativo, proteína,
estresse e volta a ovo vêm num plano de cuidado completo, com o mesmo método.
