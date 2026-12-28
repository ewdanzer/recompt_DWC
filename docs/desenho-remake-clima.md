# Desenho — as estações e o clima (remake HD-2D)

O ano do jogo tem quatro estações de 8 dias, e elas mudam quem aparece na caça, mas a fazenda tinha a mesma cara o ano todo.

## O que entrou

- **O clima do dia** (`remake/game/scripts/weather.gd`) sai só do calendário (ano e dia): o mesmo dia tem sempre o mesmo clima,
  nada vai para o save e nenhuma regra da fazenda, da caça ou da luta depende dele. O primeiro dia de um jogo novo é limpo.
- **As chances são inventadas:** chuva em 25% dos dias da primavera, 15% do verão e 30% do outono; neve em 45% dos do inverno.
- **A neve se acumula e derrete** em três passos: um dia de neve soma dois, um dia sem ela tira um, e o resto some nos primeiros dias da
  primavera. Também sai só do calendário. Pouca neve fica em manchas sobre a grama da fazenda e da luta; no campo da caça e nos
  cercados, que têm cor lisa, ela clareia o chão aos poucos. Os passos são inventados.
- **Na fazenda:** a grama muda com a estação e fica branca sob a neve; a chuva e a neve caem, o sol enfraquece e o céu fica
  cinza. As folhas e os vaga-lumes não aparecem no inverno, nem com chuva ou neve.
- **Na caça:** o verde dos campos, das florestas e dos pântanos segue a estação. Chove ou neva como na fazenda, menos na mina,
  na fábrica, no esgoto, no deserto, no vulcão e nas ruínas; no gelo só neva. O que cai acompanha o domador.
- **Nos cercados:** a neve cobre o chão de todos, menos os quentes (vulcão e fontes).
- **Na luta:** a grama, a luz e o que cai são os do dia. A arena continua de terra, para os
  lutadores se lerem bem. O rever usa o clima de hoje, porque a luta não guarda o dela.

- **Na luta da caça** o chão, as peças, o céu e a luz são os do portão (`BattleScene.show_field`), e a arena é um tom mais escuro do mesmo
  chão. As peças que cairiam na arena vão para o fundo. À noite, a luta é mais clara que a caça e a luz vem da frente, para os
  lutadores se lerem.
- **O som da chuva** (`rain_sound.gd`) é um ruído feito pelo remake, porque não vem da ROM: 2 segundos que se repetem, uns 17 dB abaixo
  das músicas, no volume dos efeitos. Entra e sai em 1 segundo com a cena que o jogador vê. A neve não tem som.

## O que ficou de fora

- Efeitos nas regras: o texto de ajuda do original fala do clima, mas as listas da caça não dependem dele.
- Neve no telhado, nas cercas e pegadas.
