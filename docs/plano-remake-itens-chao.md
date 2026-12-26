# Plano: os itens de chão da caça (frente c3b)

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans. Execução nativa, sem commits até o usuário
> pedir (memória `autonomy.md`).

**Goal:** os 18 itens que a caça põe no chão: fios, carnes, chamarizes, luzes, minas e armadilhas de captura, à venda e no
kit.

**Architecture:** os números vêm de `items.json`; o núcleo (`HuntSession`) guarda o que foi posto, gasta o item e decide o
que cada toque faz; a cena (`HuntGround`, nova) guarda lugares, distâncias e tempos, como na c3a.

**Tech Stack:** C++20, godot-cpp, Godot 4.8. **Spec:** docs/desenho-remake-loja.md, "Os itens de chão (c3b)".

## Global Constraints

- Nada da ROM no repositório; os testes usam números inventados. Toda regra cita a origem ("invented: desenho").
- O save continua na versão 5. Um save da versão 5 não ganha itens; o jogo novo, e um save mais antigo ao
  migrar, têm as 10 Normal Meat da tabela.
- Uma recusa não gasta nada. A armadilha nunca captura quem o scan recusaria (forte demais, cartão cheio).

## Regras fechadas aqui

- **Pôr:** X, 1,5 m à frente, sem precisar de alvo. Recusas, nesta ordem: a caça acabou; bomba acesa; sem o item; luz de
  dia; ninguém viria (a lista da noite é vazia); campo cheio (passaria de 30 selvagens); sem espaço (da cena: fora do
  campo, a menos de 1 m de um selvagem ou de outro item). O item é gasto e salvo na hora. 1 s entre usos, como os tiros.
- **Forte demais para o rank:** não é atraído, não dispara mina nem armadilha e não come. O fio o barra, sem efeito.
- **Fio:** barra todos; quem bate segue o caminho mais curto em volta dos fios até aonde ia. O efeito (Magnet: preso 10 s; Spark: dano) vale
  uma vez por selvagem em cada fio. 60 s.
- **Carne:** 60 s no chão. Quem chega primeiro (0,5 m) a morde: a carne some para os outros, o efeito vale na hora e ele
  fica 5 s comendo. Um cego não é atraído; quem foge do tamer foge antes de ir à isca.
- **Veneno:** estado novo, 10 s, com −3 % do HP máximo (ao menos 1) aos 3, 6 e 9 s; pode derrubar. Na luta é o estado 7.
- **Chamariz:** anda 1,5 m/s, vira nas bordas e passa pelos fios; os seguidores param a 1 m. Quem é atraído anda a pelo
  menos 1,5 m/s. **Luz:** os novos saem do sorteio do portão para
  a noite e a estação, do gerador da sessão, e andam da borda até ela; ela brilha 60 s. Mesmo um
  forte demais para o rank vai até a luz que o chamou.
- **Mina e armadilha:** 0,75 m; ficam até serem pisadas ou a caça acabar. A DigiCatch recusa acima de Rookie ("pequena
  demais"); com o cartão cheio, a armadilha fica armada e avisa.
- **Pausas:** o menu e a luta param tudo no chão. O fim da caça tira tudo.
- **Loja:** a aba Caça ganha Fios, Iscas (carnes, chamarizes, luzes), Minas e Armadilhas, entre as bombas e os cartões.

## Review Focus

1. Uma isca do outro lado de um fio: o selvagem contorna, não treme preso.
2. Um selvagem que pisa na mina ou na armadilha enquanto é o alvo, está sendo escaneado ou come: sem erro, uma vez só.
3. O selvagem que a luz trouxe entra em tudo: mira, radar, tiro, bomba, scan, fim da caça.
4. A luta aberta com itens no chão: nada anda nem conta; depois, tudo continua.
5. O cartão cheio, ou a caça acabando, com armadilhas armadas: ninguém é capturado além do limite.

---

### Task 1: Dados e núcleo

**Files:** Modify `remake/data/remake/{items,new_game}.json`, `remake/data/schema/items.schema.json`,
`remake/core/{shop,hunt}.{hpp,cpp}`; Test `remake/core/tests/{test_shop,test_hunt}.cpp`, `remake/rom/tests/test_shop_layer.cpp`.

**Produces:** `enum class Ground {None, Wire, Meat, Decoy, Light, Mine, Catch}`; em `ItemDef`: `ground`, `length`, `reach`,
`seconds`, `hold`, `adds`, `max_stage`; `WildStatus::Poison`; `HuntAction::{NotNight, NoOne, Crowded, Touched, TooBig}`;
`HuntSession::ground` (`vector<GroundItem{id, spent, touched}>`), `place_refusal(farm, shop, hunt_data, id)`,
`place(farm, shop, hunt_data, growth, id, added)`, `touch(shop, species, item, wild, hit)`, `poison(wild)`.

- [x] Testes: recusas em ordem sem gastar; cada item gasta 1; fio uma vez por selvagem; mina uma vez só; carne com e sem
  estado; veneno 3 % e derruba; captura (estágio, cartão cheio, forte demais, caído); luz de noite, determinística, com o
  limite; tudo recusado com a caça acabada; veneno entra na luta como 7. Ver falhar, implementar,
  `ctest --preset dev -R "remake_(core_|shop_layer)"` passa.

### Task 2: Ponte

**Files:** Modify `remake/gdext/{farm_core,hunt_core}.{hpp,cpp}`; Test `remake/game/tests/test_shop_core.gd`.

**Produces:** `FarmCore.can_place_item(hunt, id)`, `place_item(hunt, id) -> {"refusal", "index", "ground", "length", "reach",
"seconds", "hold", "added"}`; `HuntCore.touch(item, wild) -> {"refusal", "caught", "hit"}`, `poison(wild) -> {} ou o acerto`,
`lurable() -> [{"species", "name", "sprite_base"}]`; `kit()` ganha `ground`.

- [x] Testes, ver falhar, implementar, `gt.sh test_shop_core test_hunt_core` passa.

### Task 3: Cena e menus

**Files:** Create `remake/game/scripts/hunt_ground.gd`; Modify `hunt_scene.gd`, `hunt.tscn`, `farm.gd`, `shop_menu.gd`,
`i18n/ui.csv`; Test `test_hunt_scene.gd`, `test_shop_menu.gd`.

- [x] Testes: pôr sem alvo e as recusas; o fio barra e o selvagem o contorna (Review Focus 1); Magnet e Spark; a carne
  atrai, prende, envenena; o chamariz; a luz acrescenta selvagens que a mira e o tiro alcançam (3); mina e armadilhas (2, 5);
  a luta e o menu param tudo (4); o fim limpa. Ver falhar, implementar, passar.

### Task 4: Fecho

- [x] Aceite (`shop_acceptance`: depois dos tiros, põe uma mina por onde um selvagem é atraído), imagens (`shop_shots`: fio,
  carne e mina de dia; luz de noite), notas e plano geral, suíte inteira, guarda. Depois, uma revisão final e uma passada
  de correções.
