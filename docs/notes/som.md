# Som e música no remake

Desenho: docs/desenho-remake-som.md. Plano: docs/plano-remake-som.md. Fatos do original: docs/rom-facts.md, "Som".

## O que faz

- **De onde vem:** da ROM do jogador. Na primeira vez, `remake-extract <rom> <cache> --audio` toca as 27 músicas e
  converte os efeitos e *streams* em QOA (35 MB, cerca de 1 s), em outra linha de execução. Nada disso entra no git.
- **`Sound`** (`remake/game/scripts/sound.gd`, um autoload): cada tela diz a sua música, cada momento o seu efeito, pelos
  nomes do original. Troca de música com fusão de 0,5 s; até 12 efeitos juntos; o mesmo não repete em 60 ms.
- **Menus:** focar, confirmar, voltar e botão desligado soam sozinhos, sem código em cada menu.
- **Luta:** a música da arena, o som de cada golpe ao começar e ao acertar, sem efeito, queda, vitória ou derrota. Pular
  a luta não toca nenhum golpe.
- **Opções**, no título: volume geral, música, efeitos e sem som (tecla M em qualquer tela), em `user://settings.cfg`.
- **Pacotes** trocam músicas com `music/<ID>.ogg` (`remake/packs/README.md`).
- Um som estragado no cache: os outros seguem tocando, as Opções avisam e a próxima abertura extrai tudo de novo.
- Sem ROM, sem extrator, sem saída de áudio ou com arquivo estragado: o jogo fica mudo e as Opções dizem por quê.

## Diferenças do original

- Interpolação linear e volume sem os degraus do hardware: menos chiado, o mesmo timbre.
- Os sons de comer, limpar, curar, evoluir, chocar, adoecer, carta, tiro, bomba e scan são arquivos do original, mas o
  momento de cada um foi escolhido para o remake. A luta da caça usa a música 10.
- Os golpes de apoio são mudos: no original o som deles é o arquivo de silêncio.

## Como é conferido

- `ctest --preset dev -R "remake_(sound_data|sequence_player|qoa)"`: leitor do SDAT, tocador e QOA, com sons inventados.
- `remake_extract_audio`: a extração da ROM, duas vezes, com os mesmos bytes; e com o disco cheio, sem deixar restos.
- `remake_sound_reference`: título, narração e fazenda contra o som do jogo recompilado, no caminho até a fazenda. Espectro
  com correlação de 0,994, 0,990 e 0,977 (mínimo aceito 0,96) e volume a 1 % do original.
- `remake_godot`: `test_sound`, `test_scene_sounds`, `test_options_menu`, `test_music_packs`.
- `remake_sound_acceptance` (com janela e ROM): percorre as telas, confere cada música e mede o que sai do misturador. O
  som não sai pela placa.
- Os testes do leitor, do tocador e do QOA, e a extração da ROM inteira, passam sob os sanitizadores de endereço e de
  comportamento indefinido.
- Os aceites entram por `res://tests/launch.gd`: a Godot compila o script de `-s` antes de existirem os autoloads, e `Sound`
  não seria encontrado (a janela ficava cinza).
