# Espécies em camadas e save v1 no remake

Item 2 da fila pós-fatia de `docs/plano-remake-hd2d.md`. Desenho: `docs/desenho-remake-especies-save.md`.
Plano: `docs/plano-remake-especies-save.md`.

## Camadas de espécies

- **`base`**: vem da ROM do jogador.
  - O `remake-extract` a grava em `user://rom_cache/data/species.json`.
  - Formato do extrator: 2.
  - Nunca entra no repositório.
- **`remake`**: fica no repositório, em `remake/data/remake/species.json`, e por enquanto está vazia.
  - Sobrepõe a `base` campo a campo, pelo `id`.
  - Os apelidos de IDs renomeados ficam em `remake/data/remake/data.json`.
  - Uma espécie nova pode vir sem `sprite_base`: a arte dela vem só de pacotes (`remake/packs/README.md`).
- **Esquemas**: `remake/data/schema/*.schema.json` (espécies, evoluções, dados, fazenda e save).
  - São compilados no `remake_core` junto com a camada `remake` e o `new_game.json`.
  - O validador é próprio (`remake/core/schema.cpp`) e aceita só o subconjunto do JSON Schema que os arquivos usam.
- **IDs**: o nome em minúsculas, com cada byte fora de `[a-z0-9_]` trocado por `_`.
  - Nomes repetidos ganham `_<índice>` em todas as entradas: `oremon_224` … `oremon_227`.
  - A regra está congelada: mudá-la quebra todos os saves.
- **Cache velho**: o `RomCache` só considera o cache completo se `data/species.json` tiver `"extractor": 2`.
  Com outro valor, extrai de novo.

## Save v1

Arquivos em `user://save/` (a tela de título; `--save-dir PASTA` troca a pasta):

| Arquivo | O que é |
|---|---|
| `farm.json` | o save |
| `farm.bak.json` | a reserva, que é o save anterior |
| `farm.broken-<n>.json` | um save estragado, ou de versão mais nova, posto à parte (menor `n` livre a partir de 1) |
| `farm.v<N>.json` | cópia do save de versão `N`, feita uma vez antes de migrar |

- **Conteúdo**:
  - `version` (1);
  - `checksum`: CRC-32 da forma canônica (chaves ordenadas, sem espaços) do save sem o próprio `checksum`;
  - `data_version`, a do `data.json`;
  - `saved_at`, a hora local, só para mostrar;
  - `farm`, conforme `farm.schema.json`: relógio, dinheiro, estoque, os Digimon com o ID da espécie e todos os
    campos do núcleo, e a sujeira. Os parâmetros de cuidado não são gravados: vêm da tabela ao carregar.
- **Gravação**:
  1. escreve `farm.json.tmp`;
  2. renomeia `farm.json` para `farm.bak.json`;
  3. renomeia o `.tmp` para `farm.json`.

  Se o `.tmp` não puder ser escrito, nada é renomeado.
- **Quando salva**: no `DayStarted`, ao fechar a janela e no Novo jogo.
  - A fazenda aberta direto (os testes, `--offline`, `--oracle`) não salva, a não ser com `--save-dir`.
- **Espécie desconhecida**:
  - o Digimon fica com os números do save e é marcado `unknown`;
  - o cuidado usa a primeira espécie do mesmo estágio, ou os valores padrão do núcleo;
  - a fazenda mostra uma silhueta e a ficha mostra o ID;
  - o ID é gravado de volta como estava.

### Tabela do carregamento e o teste de cada linha

| Situação | O que acontece | Testes |
|---|---|---|
| JSON e esquema válidos, soma certa | carrega (`loaded`) | `test_save.cpp` `test_good_main`; `test_save_files.gd` `test_autosave_on_day_started` |
| Soma errada, JSON e esquema válidos | carrega com o aviso "editado fora do jogo" (`loaded_edited`) | `test_save.cpp` `test_edited_outside` (e o mesmo save reordenado carrega sem aviso) |
| Versão mais antiga | copia para `farm.v<N>.json`, migra e carrega (`migrated`) | `test_save.cpp` `test_migration` (cadeia fictícia v0 → v1; com a cadeia real, vazia, vai para a reserva) |
| JSON quebrado, esquema inválido, número fora do intervalo, arquivo cortado ou vazio | tenta a reserva | `test_save.cpp` `test_broken_main` |
| Versão mais nova | posto à parte antes de qualquer gravação, e tenta a reserva | `test_save.cpp` `test_broken_main`; `test_save_files.gd` `test_newer_save_is_set_aside_before_any_write` |
| Arquivo acima de 4 MiB | estragado, sem ser lido | `test_save_files.gd` `test_file_over_4_mib_is_broken_unread` |
| Reserva boa | carrega e avisa "Restaurado o save do Dia N, HH:MM" (`restored_backup`) | `test_save_files.gd` `test_broken_main_restores_the_backup`; `test_title.gd` `test_restored_backup_shows_the_warning_with_the_day` |
| Sobrou `farm.json.tmp`, sem `farm.json` | usa a reserva e não lê o `.tmp` | `test_save_files.gd` `test_leftover_tmp_is_not_read` |
| Reserva também ruim | põe os dois à parte e começa o jogo novo, com aviso (`both_broken`) | `test_save.cpp` `test_both_broken_and_none`; `test_save_files.gd` `test_both_broken_start_a_new_game` |
| Nenhum arquivo | jogo novo (`new_game`) | `test_save.cpp` `test_both_broken_and_none`; `test_title.gd` `test_without_a_save_new_game_has_the_focus` |

Falhas de gravação:
- pasta impossível: `test_save_into_a_file_fails_and_the_farm_goes_on`;
- `.tmp` impossível: `test_unwritable_tmp_leaves_the_saves_alone`.

Nos dois casos o jogo continua, e a fazenda mostra "Não foi possível salvar".

De ponta a ponta, com janela: `ctest --preset dev -R remake_save_acceptance` (`remake/tests/save_acceptance.py`).
1. Novo jogo pelo controle.
2. Autosave no dia seguinte.
3. Fechar a janela.
4. Continuar mostra "Dia 2", e a fazenda volta igual.
5. O save confere com o núcleo sozinho (`remake-care-replay`).

## Parâmetros de cuidado

Registro da espécie em `arm9:0x020C1978 + 0x84·índice` (`docs/rom-facts.md`, "Registro da espécie"). As sondas estão
em `remake/tools/care_probe.py`, e `ctest -R remake_care_facts` as roda.

| Campo | Situação |
|---|---|
| byte `+0x1C`, saciedade máxima (6/8/10 por estágio) | **confirmado** (`species_max_satiety`); é o único em `CareParams` |
| u16 `+0x20`/`+0x22`, faixa da vida sorteada no nascimento | confirmado (`species_life`); documentado, fora do núcleo |
| u32 `+0x28`, prazo da evolução | confirmado (`species_evolve`: 30 faz o Botamon virar Koromon depois da noite); fica para o item 4 |
| u16 `+0x24`/`+0x26` | sem efeito visível em um dia; só exploração (`--explore`) |
| intervalo da fome depois de comer (360 unidades) | **não** está no registro; continua constante no núcleo |

## Adiado para o item 4

- Esquema de golpes (`moves.schema.json`).
- Extração das evoluções e dos atributos para a camada `base`. O esquema de evoluções já existe e valida os 5 tipos
  de requisito, mas nenhuma camada traz evoluções ainda.
- Prazo da evolução (`+0x28`) no núcleo.

## Para conferir com os olhos

1. **Tela de título** (`godot --path remake/game`):
   - "DWC Remake" no alto;
   - Continuar com "Dia N, HH:MM";
   - Novo jogo pede confirmação quando há save;
   - foco visível e dica embaixo de cada botão;
   - em pt e en.
2. **Avisos**:
   - apague o meio do `farm.json` com a reserva boa → "Restaurado o save do Dia N, HH:MM";
   - mude um número do `farm.json` → "Save editado fora do jogo";
   - estrague os dois → "Save estragado guardado à parte; jogo novo".
3. **Silhueta**: troque `"species": "botamon"` por outro ID no `farm.json`.
   - A fazenda mostra a elipse escura.
   - A ficha mostra o ID no lugar do nome.
