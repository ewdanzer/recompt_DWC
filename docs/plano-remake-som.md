# Som e música — plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans (execução nativa). Passos em checkbox.

**Goal:** a música e os efeitos do original no remake, gravados da ROM do jogador no primeiro uso.

**Architecture:** `remake/rom/` ganha o leitor do SDAT, o tocador de sequências e o compressor QOA; `remake-extract --audio` grava
`audio/` no cache. Na Godot, o autoload `Sound` toca música e efeitos por ID; as telas só dizem o que aconteceu.

**Tech Stack:** C++20, Godot 4.8, CTest, Python 3 (`-I`).

**Spec:** `docs/desenho-remake-som.md`; fatos em `docs/rom-facts.md`, "Som".

## Global Constraints

- Nenhum dado da ROM no repositório; os testes usam sons, números e nomes inventados.
- Toda regra cita a origem: um endereço ou "invented: docs/desenho-remake-som.md".
- Código e comentários em inglês; textos em `ui.csv`. Os testes nunca tocam `user://save`, `user://packs` nem `user://settings.cfg`.
- A camada base não muda (`LAYER_FORMAT` = 10, `kSaveVersion` = 8); o som tem o seu formato (`AUDIO_FORMAT` = 1).
- Os testes da Godot rodam sem placa de som (driver Dummy) e sem o cache de áudio: tudo continua mudo e passando.

## Review Focus

1. Sem ROM, sem extrator, disco cheio, `index.json` ou `.qoa` estragado: mudo, sem erro no log a cada quadro (tarefas 3 e 4).
2. Fechar o jogo, ou trocar de tela, enquanto o som ainda é extraído (tarefa 4).
3. Um SDAT com ponteiros fora do arquivo, laços sem tempo (uma volta de 0 tique) ou pilha de chamadas funda: erro claro, nunca laço
   infinito (tarefas 1 e 2).
4. Luta a 4×, pulada ou pausada: sem rajada de efeitos, sem efeito de uma luta que já acabou (tarefa 5).
5. Pacote com `music` que não existe, não é Ogg ou é enorme: vale o som da ROM (tarefa 6).

---

### Task 1: o SDAT e as ondas

**Files:** Create `rom/sound_data.{hpp,cpp}`, `rom/tests/test_sound_data.cpp`, `rom/tests/sdat_builder.hpp`. Modify `CMakeLists.txt`.

**Interfaces — Produces:** `struct Wave {vector<int16_t> samples; int rate; optional<uint32_t> loop}`; `struct Instrument {Wave const* wave; int root,
attack, decay, sustain, release, pan}`; `class SoundData(bytes)` com `sequence_names()`, `effect_names()`, `stream_names()`,
`sequence(i) -> Sequence {bytes, bank, volume}`, `effect(name) -> Wave`, `stream(i) -> Stream {rate, channels, samples}`,
`instrument(bank, program, key) -> optional<Instrument>`; erro: `std::runtime_error`.

- [ ] Testes: um SDAT montado no teste (ADPCM, PCM16, PCM8, laço, bateria, divisão por tecla, dois canais) e versões truncadas. Falham;
  implementar; `ctest --preset dev -R remake_sound_data` passa.

### Task 2: o tocador e o QOA

**Files:** Create `rom/sequence_player.{hpp,cpp}`, `rom/qoa.{hpp,cpp}`, `rom/tests/{test_sequence_player,test_qoa}.cpp`.

**Interfaces — Produces:** `struct Rendered {int rate = 32768; vector<int16_t> stereo; optional<pair<uint32_t,uint32_t>> loop}`;
`Rendered render_sequence(const SoundData&, size_t)`; `vector<uint8_t> qoa_encode(span<const int16_t>, int channels, int rate)`.

- [ ] Testes: altura e duração de uma nota, volume e pan, tempo, laço exato (o trecho depois do laço é igual ao do começo), chamada e retorno, laço
  vazio recusado; QOA: tamanho, cabeçalho e erro pequeno na volta. Falham; implementar; passam.

### Task 3: `remake-extract --audio`

**Files:** Create `rom/audio_layer.{hpp,cpp}`, `data/schema/audio.schema.json`, `tests/sound_reference.py`. Modify `extract_main.cpp`,
`rom/tests/test_extract.py`, `CMakeLists.txt`.

**Interfaces — Produces:** `audio/index.json`: `{schema, extractor, tracks: {ID: {file, rate, channels, samples, loop?}}, arenas: [ID], gates:
{portão: ID}, moves: {golpe: {cast?, hit?}}}`; escrito por último, por troca de nome.

- [ ] Teste: todos os IDs, laços dentro do arquivo, duas gravações iguais. `sound_reference.py` compara as músicas com a gravação do port na rota do título e da
  batalha (tempo e espectro). Falham; implementar; passam.

### Task 4: `Sound`

**Files:** Create `game/scripts/{sound,audio_bank}.gd`, `game/tests/test_sound.gd`. Modify `rom_cache.gd`, `project.godot`.

**Interfaces — Produces:** `RomCache.ensure_audio() -> bool`, `RomCache.audio_ready()`; autoload `Sound`: `music(id)`, `stop_music()`, `effect(id)`,
`ui(kind)`, `arena_music(field)`, `gate_music(id)`, `move_sound(index, "cast"|"hit")`, `set_volume(bus, 0..1)`, `muted`, `problem`.

- [ ] Testes com um cache inventado: troca, mesma música, laço, limite e repetição de efeitos, volumes guardados, tudo que falta. Falham; implementar; passam.

### Task 5: as telas

**Files:** Create `game/ui/options_menu.{gd,tscn}`, `game/tests/test_options_menu.gd`, `game/tests/test_scene_sounds.gd`. Modify `title.gd`, `title.tscn`,
`farm.gd`, `farm_director.gd`, `battle_scene.gd`, `hunt_scene.gd`, `finale.gd`, menus, `ui.csv`.

- [ ] Testes: cada tela pede a sua música e cada momento o seu efeito; pular a luta não toca; Opções com o controle. Falham; implementar; passam.

### Task 6: pacotes de trilha

**Files:** Modify `core/pack.{hpp,cpp}`, `data/schema/pack.schema.json`, `gdext/pack_reader.cpp`, `art_packs.gd`, `packs/README.md` e os testes deles.

**Interfaces — Produces:** `PackManifest::music`; `species` pode faltar quando há `music`; `ArtPacks.music_path(id) -> String`.

- [ ] Testes. Falham; implementar; passam.

### Task 7: aceite e notas

**Files:** Create `tests/sound_acceptance.py`, `game/tests/sound_acceptance.gd`, `docs/notes/som.md`. Modify `CMakeLists.txt`, `docs/plano-remake-hd2d.md`, `CLAUDE.md`.

- [ ] Aceite: jogo com a ROM real; título, fazenda, loja, caça e luta pedem as músicas certas e o misturador da Godot recebe som; captura das Opções vista.
- [ ] Suíte inteira, revisão final, uma passada de correções.
