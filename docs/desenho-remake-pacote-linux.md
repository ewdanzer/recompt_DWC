# O jogo empacotado para Linux — desenho

Até aqui o remake só abre pelo editor da Godot, com a ROM em `rom/`. A meta "nativo primeiro: Linux e Steam Deck"
(docs/plano-remake-hd2d.md, seção 1) pede uma pasta que se abre e se joga, e a seção 2 já diz como: a pasta leva só o que é nosso, e
o que vem da ROM é extraído na máquina de quem joga, no primeiro uso.

## O pacote

`bash tools/package_remake.sh` faz `build/remake-release/DWC-Remake-linux-x86_64/` e o `.tar.gz` dela, nada mais: **publicar é decisão
sua**, e o script não publica.

| Arquivo | O que é |
|---|---|
| `dwc-remake.x86_64`, `dwc-remake.pck` | a Godot 4.8 (modelo de exportação oficial) e o projeto, sem os testes |
| `libdwc_remake.so` | as regras, compiladas em Release |
| `remake-extract` | o extrator, com a libstdc++ e a zlib dentro |
| `LICENSE`, `THIRD-PARTY.txt`, `LEIA-ME.txt` | licenças e como começar |

O projeto é exportado a partir de uma cópia em `build/`: a pasta do repositório e a biblioteca de desenvolvimento não mudam. Uma
guarda recusa o pacote com qualquer pedaço da ROM ou tipo de arquivo inesperado.

## O primeiro uso

- Sem a base da ROM no cache e sem ROM à mão, **Continuar** e **Novo jogo** abrem a tela da ROM.
- Ela aceita o arquivo de três jeitos: um `.nds` **ao lado do jogo** (o mais simples no Steam Deck) é usado sozinho; **Escolher
  arquivo**; ou **arrastar para a janela**. Um `.zip` com um só `.nds` dentro também serve: o `.nds` é copiado para a pasta de dados.
- Conferida a ROM, extrai tudo: tabelas, sons e os 224 conjuntos de sprites, com uma barra. São cerca de 30 segundos, uma vez só; a
  partir daí o arquivo não faz falta. **Jogar já** pula o resto dos sprites, que saem conforme aparecem, como hoje.
- Outra ROM, zip sem `.nds`, disco cheio: a tela diz o motivo e continua ali.
- O caminho fica em `user://rom.txt`. Uma versão nova do extrator usa esse caminho; se o arquivo sumiu, a tela volta.
- `--rom ARQUIVO` na linha de comando faz o mesmo, sem perguntar; `--play` abre direto a fazenda do último save (bom num atalho do Steam).

No editor nada muda: `DWC_ROM`, ou `rom/YDIE.nds`.

## Fora

Publicar; AppImage e Flatpak; Windows; atualizar sozinho.
