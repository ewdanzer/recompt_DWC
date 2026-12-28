# Códigos de time no remake

Desenho e formato: docs/desenho-remake-codigos.md. O texto está em `remake/core/team_code.{hpp,cpp}` e a luta, em
`remake/core/practice.{hpp,cpp}` (`can_friend`, `prepare_friend`, `finish_friend`).

## O que faz

- **Menu de lutas, "Luta com amigo":** copiar o código do seu time, colar o do amigo, escolher o campo e lutar.
- **O fim** é o da luta de treino, só para o seu time: contam a luta e a vitória; não há prêmio, fama nem rank.
- **Um código ruim** diz o motivo e deixa no lugar o time que já estava.
- **A lista de Digimon** do menu de lutas rola a partir do quinto, em todas as páginas de time.
- **Times guardados:** os 8 últimos códigos colados ficam em `friends.txt`, ao lado de `settings.cfg`
  (`remake/game/scripts/friend_teams.gd`); o botão ao lado do campo passa por eles, e o último colado já está na página quando o jogo abre.
  Cada um pode ter um nome, e dá para apagá-lo.
- O save não muda.

## Como é conferido

- `ctest --preset dev -R "remake_core_(team_code|practice)"`: ida e volta, texto cortado ou com um caractere trocado, limites,
  recusas e recompensas.
- `remake_godot` (`test_friend_battle`): a ponte, o menu com uma área de transferência de teste, o controle e a fazenda cheia.
- `remake_practice_shots`: a imagem da página.

## Ficou de fora

Digitar o código com o controle; QR; nome do jogador; os dois verem a mesma luta.
