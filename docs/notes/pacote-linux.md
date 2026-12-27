# O remake empacotado para Linux

Desenho: docs/desenho-remake-pacote-linux.md.

## Fazer o pacote

    bash tools/setup_godot.sh templates   # uma vez: editor e modelos de exportação
    bash tools/package_remake.sh

Sai `build/remake-release/DWC-Remake-linux-x86_64/` (78 MB) e o `.tar.gz` dela (32 MB). A primeira vez compila a godot-cpp inteira
(minuto e meio com 12 núcleos ou mais); as outras levam segundos. O script não publica nada.

## Onde está cada parte

| Parte | O que faz |
|---|---|
| `tools/package_remake.sh` | compila em Release, exporta de uma cópia do projeto em `build/`, junta as licenças e passa a guarda |
| `remake/package/` | o preset de exportação, o LEIA-ME e o script que tira da Godot as licenças dela |
| `remake/game/ui/rom_panel.{gd,tscn}` | a tela da ROM: ao lado do jogo, escolhida ou arrastada; a barra; Jogar já |
| `remake/game/scripts/rom_cache.gd` | `use_rom`, `needs_rom`, `missing_sets`; onde ficam a ROM e o extrator dentro e fora do editor |
| `tools/check_no_game_data.py --package` | só os 7 arquivos esperados, o executável igual ao modelo da Godot, nenhum pedaço da ROM |

## Como é conferido

- `remake_godot` (`test_rom_panel`): o título pergunta antes; arquivos que não servem; o primeiro uso com a ROM de quem desenvolve.
- `ctest --preset dev -R remake_package` (rótulo `long`, uns 3 minutos, abre janelas): faz o pacote, copia para uma pasta com espaços,
  com a pasta de dados vazia, e joga: sem ROM espera; com ela ao lado extrai os 224 conjuntos e desenha a fazenda; na segunda vez a
  ROM não é precisa; a guarda recusa um arquivo a mais.

## Cuidados

- O extrator roda por `OS.execute_with_pipe`, sem shell: com `OS.execute` e saída, um `$(comando).nds` executava o comando.
- O pacote só leva o que está no git, e o LEIA-ME diz o commit do código-fonte (GPL). Para entregá-lo a alguém, faça-o de uma árvore
  sem mudanças e com o commit já enviado ao GitHub.
- A guarda recusa caminhos deste computador nos binários.
- Se a ROM sumir com sprites por extrair, a tela volta a pedi-la; Jogar já segue assim mesmo, com silhuetas.

## Limites

- Precisa de glibc 2.38 ou mais nova, a do computador que compila (Ubuntu 24.04). Não foi testado num Steam Deck.
- O seletor de arquivos do sistema, o arrastar e o `.zip` com a ROM de verdade não têm teste automático.
- Sem ícone próprio, AppImage nem Flatpak.
