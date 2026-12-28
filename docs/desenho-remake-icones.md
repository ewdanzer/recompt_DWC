# Desenho — os ícones dos itens (remake HD-2D)

A loja, o kit e a caça mostravam os itens só por escrito. Agora usam os ícones do original, tirados da ROM do jogador.

## De onde vêm

Cada registro da tabela da loja guarda o nome de um desenho de `ui/` (docs/rom-facts.md, "Loja"): `itemcage` (cuidado), `itemiconL`
(caça), `setting_obj_plug` (melhorias) e `cage_shop_icon` (cercados). O tipo do registro escolhe a sequência e o número, o quadro.
Os 118 foram conferidos por extração, e os da loja, vistos ao lado dos nomes.

## Como fica

- O `remake-extract` grava `icons/<registro>.png` no cache do jogador, em xBRZ 4×. Cada ícone é recortado e centrado num quadro igual para
  o grupo inteiro, para as listas se alinharem. Nada disso entra no repositório.
  São gravados uma vez (0,4 s); as extrações seguintes, a cada Digimon novo, só completam o que faltar.
- O formato da extração passou de 10 para 11: um cache antigo é refeito sozinho ao abrir o jogo.
- `FarmCore.item_record(id)` diz o registro de um item, e `RomCache.icon(registro)` dá o ícone.
- Aparecem nas linhas da loja e grandes ao lado da descrição, na página do kit, nos itens da caça e no painel de cuidado.
- Sem o arquivo do ícone, a tela fica como era. As máquinas da rotina são do remake e não têm ícone.

## Um defeito achado no caminho

Um ovo tem só 2 animações, mas o extrator gravava nele as poses de luta (índices até 30), e o jogo recusava o desenho: todo ovo extraído
desde a frente da luta aparecia como silhueta. Agora `battle` só entra no `anim.json` quando o desenho tem todas as poses.
Um cache feito antes disso guarda os ovos ruins: apague `rom_cache/sprites/e00*` para que sejam refeitos.

## O que ficou de fora

Os itens no chão da caça, a tela de cercados e ícones trocados por pacotes de arte.
