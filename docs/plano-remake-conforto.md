# Conforto — plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans (execução nativa). Passos em checkbox.

**Goal:** ritmo do relógio, controles, três saves, tamanho do texto e cores ao gosto de quem joga.

**Architecture:** `FarmCore` ganha `time_scale` e `skip`; o autoload `Settings` guarda velocidade, texto, cores e controles em
`user://settings.cfg` e os aplica; as telas novas são a barra do relógio, a página de controles e a de espaços.

**Tech Stack:** C++20 (gdext), Godot 4.8, CTest, Python 3 (`-I`).

**Spec:** `docs/desenho-remake-conforto.md`.

## Global Constraints

- Nenhum dado da ROM no repositório. Cada regra cita "invented: docs/desenho-remake-conforto.md".
- Código e comentários em inglês; textos em `ui.csv`, em inglês e português.
- Os testes nunca tocam `user://save`, `user://packs` nem `user://settings.cfg`; rodam mudos.
- `kSaveVersion` = 8 e `LAYER_FORMAT` = 10 não mudam. O save atual do jogador é o espaço 1, no mesmo lugar.
- Aceites com `SceneTree` próprio entram por `tests/launch.gd`.

## Review Focus

1. `settings.cfg` estragado ou editado à mão (texto onde vai número, tecla que não existe, ação sem nenhuma entrada): vale o
   padrão, e sempre dá para confirmar e voltar (tarefa 2).
2. Pular quando algo já está ruim (fome, doente), ou com o jogo minimizado e quadros longos: para, não passa do evento, não
   gira para sempre (tarefa 1).
3. Som e `Settings` escrevem o mesmo arquivo: um não apaga o que é do outro (tarefa 2).
4. Espaço 1 estragado com o 2 bom, ou uma pasta de espaço sem permissão: Continuar abre o bom; nada é apagado (tarefa 5).
5. Mudar um botão no meio do jogo com ele apertado, ou para o que abriu a tela: a captura não pega o próprio Confirmar
   (tarefa 4).

---

### Task 1: `time_scale` e `skip` no FarmCore

**Files:** Modify `gdext/farm_core.{hpp,cpp}`. Create `game/tests/test_clock.gd`.

**Interfaces — Produces:** propriedade `time_scale: float` (0 a 8, padrão 1); `skip() -> bool`; `stop_skip()`; `skipping() -> bool`;
sinal `skip_ended(kind: String, digimon: int)` (`kind` "" quando interrompido); `peek`/`start` com `money`, `species: PackedStringArray`.

- [ ] Testes: 2× anda o dobro; 0 para; a caça dura o mesmo a 4×; pular para no minuto do evento (o mesmo minuto que 1× dá), com um
  quadro de 10 s também; `paused` interrompe; comer não para. Falham; implementar; passam.

### Task 2: autoload `Settings`

**Files:** Create `game/scripts/settings.gd` (`class_name GameSettings`, autoload `Settings`), `game/tests/test_settings.gd`. Modify
`project.godot`, `ui.csv`.

**Interfaces — Produces:** `clock_speed: float`, `text_size: int` (0 a 2), `safe_colors: bool`; `changed` (sinal);
`load_settings()`, `save_settings()`; `const ACTIONS` (ação → telas em que vale); `shown(action, pad: bool) -> String`;
`assign(action, event) -> String` ("" ou a recusa: `fixed`, `not_here`); `restore_controls()`; `say(key) -> String` (troca `{ação}` pelo botão);
`color(name: String) -> Color`.

- [ ] Testes: padrões sem conflito; trocar, trocar com outra ação, recusar tecla fixa; guardar e ler; arquivo estranho; `Sound` e
  `Settings` no mesmo arquivo; `say` com teclado e controle. Falham; implementar; passam.
- [ ] As dicas do `ui.csv` que citam botões passam a `{ação}` e as telas usam `Settings.say`.

### Task 3: barra do relógio

**Files:** Create `game/ui/clock_bar.{gd,tscn}`, testes em `test_clock.gd`. Modify `hud.tscn`, `farm.gd`, `project.godot`.

- [ ] Testes: botões e ações mudam a velocidade; a ficha limita a 1×; pausar; pular e o aviso; menus interrompem; não aparece com
  `--offline` nem `--oracle`. Falham; implementar; passam.

### Task 4: Opções na fazenda e página de controles

**Files:** Create `game/ui/controls_menu.{gd,tscn}`, `game/tests/test_controls_menu.gd`. Modify `options_menu.{gd,tscn}`, `farm.gd`, `hud.tscn`,
`test_options_menu.gd`.

- [ ] Testes: abrir por Esc e B com o relógio parado; sair para o título salva; capturar tecla e botão, cancelar, tempo esgotado,
  restaurar. Falham; implementar; passam.

### Task 5: espaços de save

**Files:** Create `game/ui/slots_menu.{gd,tscn}`, `game/tests/test_slots.gd`. Modify `title.{gd,tscn}`.

- [ ] Testes: Continuar abre o mais recente; carregar outro; novo jogo em espaço vazio e em ocupado; espaço 1 estragado; o save de hoje é
  o espaço 1, byte a byte igual. Falham; implementar; passam.

### Task 6: texto e cores

**Files:** Modify `settings.gd`, `hunt_radar.gd`, `battle_scene.gd`, `status_menu.gd`, cenas com tamanho próprio; `test_settings.gd`.

- [ ] Testes: em 130 % todos os painéis de todas as telas ficam dentro de 1920×1080; a paleta troca barras, estados, elementos e
  radar; voltar ao normal desfaz. Falham; implementar; passam.

### Task 7: aceite, imagens e notas

**Files:** Create `tests/comfort_acceptance.py`, `game/tests/comfort_acceptance.gd`, `docs/notes/conforto.md`. Modify `CMakeLists.txt`,
`docs/plano-remake-hd2d.md`.

- [ ] Aceite só com o controle: velocidade, pular, trocar um botão e usá-lo, texto maior, sair, novo jogo no espaço 2, fechar, abrir e
  Continuar. Imagens olhadas. Suíte completa e desempenho.
