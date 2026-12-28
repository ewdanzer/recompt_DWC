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

A tela de cercados e ícones trocados por pacotes de arte.

## No campo da caça

Os itens de chão, as bombas e os tiros também têm o desenho do original, lido da ROM de quem joga: `remake-extract` (formato 12) grava
`field/<conjunto>/{sheet.png, sheet_hd.png, anim.json}` no cache, no formato dos Digimon, e `HuntArt` os mostra. Sem o cache, voltam as
formas simples.

- A carne é comida em três mordidas, até o osso; a isca anda; a luz pisca (e continua iluminando); a mina e a bomba piscam.
- Bomba e mina explodem com o desenho do jogo, a 60% do alcance: inteiro, tapava a tela. O tiro faz a faísca e a fumaça da cor do seu estado.
- DigiCatch e DigiPrison fecham quando pegam. O DigiCatch armado aparece com as placas em pé: no original ele fica quase invisível.
- Os fios continuam em formas simples (o original só tem um poste e um pedaço de fio de 8 pixels).
