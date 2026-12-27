# Desenho — Ciclo de vida e treino no remake

Frente (a) do item 4 da fila pós-fatia (`docs/plano-remake-hd2d.md`, "Depois da fatia: a ordem da fila"): treino e
guia de evolução. Escolhida em 2026-12-23 por um conselho e uma segunda opinião (Sonnet), com a autonomia que você me
deu. Os fatos do original estão em `docs/rom-facts.md`, seções "Evolução" e "Treino".

## Por que

Hoje o Digimon do remake come, suja e dorme, mas não muda: nada do que o jogador faz decide em quem ele vira. No
original, o treino e o tempo de vida são o coração do jogo. Duas linhas do plano P1 pedem isso:

- "Guia de evolução (como em Cyber Sleuth): a árvore mostra os caminhos já vistos e revela os requisitos aos poucos";
- "Atributos visíveis, com previsão do que um treino vai render".

Quem joga ganha um motivo para cada dia na fazenda: treinar para chegar a uma forma. A batalha (frente b) ganha
atributos e evoluções para usar.

## Metas

1. **Treino nas instalações** da fazenda, com os resultados do original (pesos, ganhos e perdas, custos) e uma
   **prévia** antes de confirmar.
2. **Evolução** por requisitos e prazo, com a tabela do original, extraída da ROM de quem joga para a camada `base`.
3. **Fim do ciclo:** a volta a ovo, a geração e o ovo que choca.
4. **Guia de evolução** na ficha.
5. **Save v2**, com migração da v1.
6. **Testes contra o original** para cada regra marcada como verificada.

## Fora deste item

- **O que só a batalha produz:** batalhas, vitórias, a fama (`+0x20`) e o rank do tamer. Os requisitos que dependem
  deles são cobrados desde já, mas os números só sobem com a frente (b). A única exceção é o efeito de instalação que
  soma batalhas (tipo 4), que entra.
- **Erros de cuidado.** No original só adoecer os aumenta, e o núcleo ainda não tem doença. O campo existe e é
  cobrado, mas não sobe.
- **Linhagem.** São os Digimon que nascem em estágio alto e a troca do destino pela linhagem no prazo. O remake ainda
  não recebe Digimon de fora.
- **Instalações sem treino.** A enfermaria e as termas curam enquanto o Digimon fica nelas; o momento da cura não foi
  visto.
- **Fora de alcance agora:** melhorar instalações, comprar instalações novas, usar proteína, remédio e curativo, a
  arte das instalações e as animações de treino e de evolução.
- **Campos sem uso conhecido:** a queda de `+0x1C` (−1 a cada 48 minutos, medida) e os efeitos de instalação 2 e 3.
  Esses campos não têm consumidor conhecido.
- Os itens P2: fazenda que cresce e herança no renascimento.

## O que não pode acontecer

- **Nenhuma tabela da ROM no repositório.** Os 477 candidatos, os 37 tipos de instalação, a tabela de atributos e
  os modificadores vão para a camada `base`, no cache de quem joga. No git ficam só endereços, nomes e poucos
  exemplos, como `rom-facts.md` já faz.
- **Perder ou corromper um save v1** na migração. Vale a mesma cadeia do item 2, com a cópia `farm.v1.json` antes de
  migrar.
- **O núcleo ler o relógio ou um gerador do sistema.** O sorteio do treino e do ovo usa um gerador próprio, com o
  estado no save. A guarda `remake_core_determinism` continua valendo.
- **Uma regra inventada apresentada como do original.** Cada regra abaixo diz de onde vem, e o código cita o
  endereço lido.
- **O cuidado mudar de resultado.** `remake_core_oracle`, `remake_care_day` e `remake_care_facts` continuam passando.
  A troca de nome `hunger_clock` → `stage_clock` não muda nenhum número.

## Restrições

- C++20 no núcleo, sem dependência nova; Godot 4.8 e godot-cpp 10.
- Os esquemas continuam cobrados pelo validador próprio (subconjunto do item 2). Uma palavra nova de JSON Schema só
  entra com teste.
- Documentos em português; código, identificadores e mensagens de commit em inglês.

## Caminhos considerados

| Caminho | Ganha | Custa |
|---|---|---|
| **A. Regras do original com os dados da ROM** (escolhido) | Evoluções e instalações reais desde o primeiro dia; as regras verificadas viram testes contra o original; um pacote pode acrescentar caminhos | Extrator maior (candidatos, instalações, nomes vindos do texto do jogo); regras que só a batalha alimenta ficam paradas |
| B. Árvore e treino próprios, escritos à mão | Sem extração; liberdade de desenho | Perde a alma do original, que é a meta do remake; dados de jogo inventados em massa |
| C. Só a evolução, sem treino | Item menor | Sem treino, os caminhos com requisito são inalcançáveis: só os padrões acontecem e o guia fica vazio |

A segue o item 2: a camada `base` vem da ROM e o remake sobrepõe.

## Regras e de onde vêm

Marcas:
- **verificada**: sonda no original, que vira teste;
- **lida**: lida no código, com o endereço;
- **inventada**: decisão minha para o remake.

### Evolução

| Regra | Origem |
|---|---|
| Os candidatos de cada espécie são testados em ordem, e o primeiro com todos os requisitos cumpridos vence | lida (`ov018:0x0211A288`); os ramos do Botamon foram verificados (`evolve_branch`) |
| Requisitos de um candidato: mínimos das 11 afinidades, batalhas no estágio, vitórias em %, geração e um teto de erros de cuidado | lida |
| Um candidato **padrão** vale só no prazo, e o requisito dele é só geração e um **piso** de erros de cuidado | lida; Holy 19 → Koromon verificado |
| **Prazo:** o relógio do estágio passa do prazo da espécie | verificada (`stage_clock`) |
| O **relógio do estágio** é o atual `hunger_clock`: +1 nos minutos ímpares (um tique a cada 2 minutos jogados, 450 num dia de 7:00 às 22:00) e +540 na noite. O prazo está nessa unidade: o Botamon (1 440) evolui na manhã do terceiro dia | verificada (item 1 e `stage_clock`) |
| **Checagem antecipada:** uma vez a cada entrada na base (marca `objeto + 0x45A`), só com os candidatos por requisito. No remake, ela roda uma vez por dia: às 07:00, ou ao carregar se ainda não rodou naquele dia (o dia fica no save, para recarregar não repetir) | verificada para a manhã (`evolve_early`); a da carga é adaptação |
| Nenhuma das duas checagens roda depois das 21:30 | lida (`ov018:0x0211E698`) |
| O rank limita o estágio de destino (3, 3, 4, 4, 5, 5, 6, 6) | lida |
| Destino barrado pelo rank: no original o Digimon vai embora ("is lost…") e a fazenda fica vazia. No remake ele volta a ovo como nos outros casos ("Fim do ciclo") | o sumiço é verificado (`egg_rank`); o ovo na fazenda é **inventado** |
| A soma dos tamanhos dos outros Digimon da fazenda (ovos inclusive), mais o tamanho do destino, não pode passar da capacidade pelo rank (64 no rank 0). Se passar, há aviso e nada muda, e a checagem volta a rodar mais tarde | lida (`ov018:0x0211A288`). No prazo, o original segue o caminho do −1; o remake só avisa, e com um Digimon só a fazenda nunca enche |
| No prazo e sem destino possível (nenhum candidato, ou o destino barrado pelo rank): se a fama chega a 50 e o prazo ainda não foi prorrogado, ele é prorrogado uma vez até o prazo do estágio seguinte (60, 5 760, 11 520, 17 280, 24 480, 30 240 por estágio atual, lidos da RAM). Senão, o Digimon se vai | lida; a tabela de prorrogação foi lida no original rodando (`ov018:0x0212FEDC`). O original tem ramos que o remake junta: com fama abaixo de 50, um destino barrado e o "nenhum candidato" até Champion com até 9 batalhas deixam o destino em −1. O efeito disso não foi visto, mas na sonda (`egg_rank`) o barrado sumiu. O remake trata todos esses casos como volta a ovo (**inventada** a junção) |
| Na evolução, o relógio do estágio e o da sujeira voltam a 0 | verificada (`evolve_carry`) |
| Na evolução, as batalhas, as vitórias e os erros de cuidado voltam a 0 | lida (`ov018:0x0211EA90`). Na sonda, batalhas e vitórias ainda estavam lá 10 s depois: o momento não foi visto |
| Os atributos da forma nova | **inventada**: cada atributo vai para o mínimo da faixa nova mais a mesma fração da faixa que tinha na forma anterior. O original sorteia uma base e leva parte do que foi treinado, conforme a geração (`arm9:0x02062584`), mas a soma não fechou na sonda |
| A saciedade e a próxima fome depois da evolução | **inventada**: a saciedade fica (até o máximo novo) e a próxima fome é contada de novo a partir de 0 com os tempos da espécie nova |

### Treino

| Regra | Origem |
|---|---|
| Cada tipo de instalação tem até três resultados com peso (quase sempre 70, 20 e 10). O sorteio vai de 0 a 99 contra os pesos acumulados, e acima da soma o treino falha | lida (`arm9:0x0204F410`, tabela `arm9:0x020C9888`) |
| Cada resultado é uma lista de pares (categoria, quantidade), em geral um ganho e uma perda na categoria oposta | lida |
| As categorias: 11 afinidades, 5 AP e 6 atributos. As afinidades não têm limite; os AP e os atributos param nos limites da espécie, e o HP máximo anda de 10 em 10 | lida (`ov018:0x0211B77C`) |
| Modificadores, nesta ordem: <br>• estação 1 soma 2 (10 no HP), e a quantidade que daria 0 vira −1; <br>• nível 1 da instalação ×2, nível 2 ×3; <br>• variação de −j a j − 1, que só se aplica se não zerar a quantidade (j = 4 nas afinidades, 20 no HP e 2 no resto) | lida (`ov018:0x0211B77C`). A estação 1 é tomada como o verão do núcleo (`season() == 1`), porque a fatia é primavera e o calendário do núcleo segue o do jogo. A estação 3 tem uma tabela de zeros |
| Efeitos da instalação depois do resultado: saciedade, HP atual (não abaixo de 1), batalhas, cansaço (0 a 100). Eles têm os mesmos modificadores, com valores próprios: o nível multiplica o custo de HP por 2 ou 3, a variação do HP é de ±50 e o inverno soma 1 ao cansaço | lida (`ov018:0x0211C0EC`). Os efeitos 2 e 3 ficam de fora |
| Treinar com saciedade 0 soma 3 ao cansaço | lida |
| Não treina se estiver ferido, doente ou à beira da morte, ou se o HP atual não passar de 1/10 do máximo | lida (`ov018:0x02120E80`) |
| Um treino é soltar o Digimon numa instalação; no remake, é um comando da ficha | lida; o comando é adaptação |
| O HP atual sobe 1 a cada 8 minutos jogados, até o máximo, e 10 na noite | verificada (`hp_regen`) |
| O cansaço não cai sozinho, nem de dia nem de noite | verificada (`hp_regen`) |
| Quando os efeitos valem: uma vez por sessão ou a cada tanto enquanto o Digimon fica na jaula | não visto; o remake aplica uma vez por treino (**inventada**) |
| O sorteio | **inventada**: um gerador próprio do núcleo (splitmix64), com o estado no save. O original usa uma tabela de 103 valores por canal (`arm9:0x0204265C`), que não é copiada |

### Fim do ciclo

| Regra | Origem |
|---|---|
| Na volta a ovo, a geração sobe 1 (até 100) e o ovo é a espécie da geração + 1 (1 a 7) | lida (`ov018:0x0211E034`) |
| O que acontece com o ovo e quem nasce dele | **não achado**. No remake (**inventada**): o ovo fica na fazenda no lugar do Digimon e choca às 07:00 seguintes num Baby I sorteado entre os da tabela. Ele guarda a geração e os atributos no mínimo da espécie |

### Guia

Todo **inventado**, no espírito do Cyber Sleuth:

- **Espécie vista:** uma espécie fica "vista" quando um Digimon da fazenda é ou foi dela, no jogo novo, num
  nascimento ou numa evolução.
- **Cartões:** o guia mostra os candidatos da espécie atual em ordem, com o padrão por último. Cada cartão traz o
  sprite e o nome se o destino foi visto; senão, a silhueta e "???".
- **Requisitos:** cada linha mostra o tipo (por exemplo, "Sagrado") e o valor atual do Digimon. O mínimo aparece só
  se o caminho já foi percorrido por algum Digimon da fazenda ou se o Digimon atual já o cumpre; senão, aparece "??".
  Treinar, então, revela os números aos poucos.
- **Destinos barrados pelo rank:** aparecem com "Requer rank N".
- **Navegação:** o jogador pode andar para o estágio seguinte a partir de qualquer espécie vista.
- **Prazo:** aparece como o dia e a hora em que ele evolui ("Evolui no dia 3 por volta das 10:20, ou numa manhã
  antes, se cumprir um caminho"). Uma função pura do núcleo simula os tiques a partir do relógio de agora: um a cada
  minuto ímpar jogado, nenhum às 07:01 e 540 na noite.

## Como fica

### Camada `base` (extraída; `kBaseLayerExtractor` = 3)

O `remake-extract` passa a escrever:

- **`data/species.json`:** cada espécie ganha
  - `deadline` (`+0x28`);
  - `size` (`+0x1D`);
  - `stat_levels`: os 11 níveis de `+0x30`–`+0x40`, para HP, TP, ataque, defesa, sabedoria, velocidade e os 5 AP.
- **`data/evolutions.json`:** a tabela de `arm9:0x020E0620`. O índice é a reserva que `__sinit_02098f88` preenche, então
  o extrator lê os pares do *literal pool* dela. Os candidatos estão na imagem estática.
  - Cada candidato vira `{from, to, priority, default, requirements}`, com os IDs da regra congelada (`base_ids`),
    por isso estáveis.
  - As 228 espécies ganham os campos novos, inclusive os ovos (0 a 7, estágio 0) e as Mega (187 a 223), que não têm
    candidatos mas podem ser destino. Depois da junção, todo `from` e `to` precisa existir na tabela.
  - A prioridade segue a ordem da tabela, de 10 em 10, para que um pacote possa intercalar.
- **`data/facilities.json`:** os 37 tipos, cada um com `id`, `index`, `name`, os três resultados e os efeitos.
  - O nome do tipo `k` é o texto 494 + `k` de `ui/txt/txt_list_txt.dat`, e os 37 têm nome: Empty Lot (0), Playground
    (1)… (errado do tipo 27 em diante; corrigido em docs/desenho-remake-fazenda.md: 35 é a Waiting Room e 36 a Lid).
  - Os IDs seguem a regra congelada das espécies (`empty_lot`, `waiting_room`).
- **`data/rules.json`:**
  - a tabela de atributos (`arm9:0x020CA60C`, 25 linhas);
  - os limites por rank (estágio máximo e capacidade);
  - os modificadores por categoria (estação, nível e variação).

Os esquemas novos ou alterados são `species` (os três campos), `evolutions` (formato 2), `facilities` e `rules`.

**Requisitos do formato 2** (`egg_returns` é a geração do original, byte `+0x44`: quantas vezes voltou a ovo; o
máximo sobe de 99 para 100, o teto da geração):
- `affinity` (`affinity`, `min`);
- `battles` (`min`);
- `win_rate` (`min`);
- `egg_returns` (`min`, até 100);
- `care_mistakes` (`max` nos candidatos por requisito e `min` nos padrões);
- `stat` (`stat`, `min`), que o original não usa e fica para os pacotes.

`age_days` e `personality` saem, porque não têm regra por trás.

A camada `remake` pode acrescentar ou trocar uma evolução pela chave (`from`, `to`), como as espécies fazem pelo ID.

**Faixa de cada atributo:** para um nível `n`, o mínimo é `tabela[n]` e o máximo é `tabela[min(n + 3, 24)]` menos 10
(HP) ou menos 1 (o resto). Os cinco AP começam mais abaixo: o mínimo é `tabela[max(n − 3, 0)]` e o máximo é o mesmo
`tabela[min(n + 3, 24)]` − 1. Isso é lido em `arm9:0x020618E8` e bate com o Botamon e o Koromon da sonda (o calor 13
do Botamon, nível 1, fica entre 10 e 25).

### Núcleo (`remake/core/`)

- **`Digimon`** ganha:
  - `affinity` (11 inteiros com sinal: virus, vaccine, data, dragon, beast, aquatic, bird, machine, holy,
    insect_plant, dark);
  - os 5 AP (`heat`, `cold`, `thunder`, `light`, `darkness`);
  - `generation`, `care_mistakes`, `battles`, `wins`, `renown` (`+0x20`), `fatigue` (`+0x48`) e
    `deadline_extended` (`+0x54`);
  - `hatch_at`, usado quando é ovo (estágio 0).

  `hunger_clock` passa a se chamar `stage_clock`. As faixas dos atributos vêm da espécie e não são guardadas.
- **`Farm`** ganha:
  - `facilities` (`{id, level}`);
  - `rank` (0 a 7; o 0 é a primeira linha das tabelas do original; no original é um u16 em `estado + 4`, `+0xAF4`);
  - `rng` (estado do gerador);
  - `early_check_day` (o último dia em que a checagem antecipada rodou);
  - `guide` (espécies vistas e caminhos percorridos).
- **`train(digimon, facility)`:**
  - As recusas: não existe, não treina, é ovo, ferido, doente ou à beira da morte, ou HP baixo.
  - Sem recusa, aplica o resultado e os efeitos e devolve o evento `Trained`, com o índice do resultado (ou falha) e
    os ganhos aplicados.
- **`preview(digimon, facility)`:** função pura, sem sorteio. Devolve a recusa, se houver, e, para cada resultado, o
  peso e a faixa de cada ganho depois dos modificadores e dos limites. Inclui também os efeitos.
- **Evolução dentro de `step`:**
  - a cada minuto, a checagem do prazo;
  - às 07:00 (`DayStarted`), a antecipada;
  - a mesma antecipada em `Farm::enter()`, que a extensão chama depois de carregar, se `early_check_day` não for o dia
    de hoje. Antes das 07:00 e depois das 21:30 ela não roda.
  - Eventos: `Evolved`, `Blocked` (fazenda cheia), `Extended`, `Lost` (vira ovo) e `Hatched`.
- **Regras existentes:**
  - o cuidado não age sobre ovos;
  - a regeneração de HP entra no minuto de cuidado e na noite.

### Save v2

- `version` 2. A migração v1 → v2 faz o seguinte:
  - renomeia `hunger_clock`;
  - preenche os campos novos com 0 (`false` nos booleanos);
  - dá à fazenda as instalações, o rank e a semente do `new_game.json`;
  - deixa `early_check_day` vazio, para a checagem rodar na carga;
  - marca como vistas as espécies presentes.
- A migração não mexe nos atributos. Um valor fora da faixa da espécie fica como está até um treino ou uma evolução
  o levar para dentro: o treino limita só o resultado, e a prévia mostra a faixa.
- O `new_game.json` ganha as instalações da fazenda da fatia: Empty Lot e Playground, que treinam, e os tipos sem
  treino (a enfermaria e as duas jaulas pequenas).
- Ganha também o rank da fatia e os campos novos do Botamon, lidos da ficha da fatia:
  - o rank é 0;
  - as afinidades, a geração, o cansaço e as batalhas são 0;
  - os AP são 13, 11, 10, 10 e 10, na ordem da ficha: calor, frio, trevas, luz e trovão.

### Godot

- **Ficha:**
  - as 11 afinidades, os AP e os atributos com a faixa, em barras;
  - a geração, o cansaço, as batalhas e as vitórias;
  - o prazo;
  - os botões **Treinar** e **Guia**, ao lado de Alimentar e Limpar.
- **Treinar:**
  - a lista das instalações da fazenda que treinam;
  - a instalação em foco mostra a prévia ("70 %: Defesa +3 a +8, Ataque −1 a −7…" e os custos);
  - confirmar mostra o resultado numa linha, no padrão dos avisos da ficha.
- **Guia:** os cartões descritos acima; controle, teclado e mouse; pt e en.
- **Ovo:** fica na fazenda com o sprite da espécie de ovo; a ficha mostra "Choca às 07:00".
- **Avisos:** "Botamon evoluiu para Koromon!", "Fazenda cheia: Koromon não pôde evoluir" e "zxc voltou a ser um ovo".

## Como se confere

- **`ctest` do núcleo, sem Godot:**
  - cada requisito;
  - a ordem dos candidatos;
  - o padrão só no prazo;
  - a prorrogação;
  - o rank e a capacidade;
  - a volta a ovo e o nascimento;
  - o treino com sorteios fixos: cada modificador, o HP de 10 em 10, os limites, a falha e as recusas;
  - a prévia contém todo resultado possível de `train`, conferida percorrendo os sorteios;
  - o guia e as revelações;
  - a ida e volta do save v2 e a migração da v1.
- **Com a ROM:**
  - a camada `base` passa nos esquemas;
  - 179 espécies com candidatos, 477 ao todo;
  - os caminhos do Botamon: Tokomon, Pagumon e o padrão Koromon, nessa ordem;
  - 37 instalações, com Empty Lot e Playground como na fatia;
  - as faixas do Botamon e do Koromon iguais às da sonda.
- **Contra o original:**
  - `remake/tools/growth_probe.py` (novo, sobre a `Base` da sonda de cuidado) com os experimentos `evolve_branch`,
    `evolve_early`, `stage_clock`, `evolve_carry`, `egg_rank` e `hp_regen`. Hoje eles existem só como sondas de
    pesquisa, fora do repositório; o plano os reescreve.
  - O teste próprio `remake_growth_facts` é longo, cerca de 1,5 min por experimento.
  - Um teste C++ no padrão de `care_day_oracle` escreve os mesmos valores nos dois lados e compara a espécie às 07:30
    da manhã seguinte. No original, as afinidades vão para a ficha da fatia e o prazo para o registro da espécie. No
    núcleo, a afinidade vai para a fazenda do `new_game.json` e o prazo para uma camada `remake` de teste. Os casos
    são Sagrado 20, Trevas 20 e Sagrado 19, cada um com prazo 30 e com o prazo normal.
- **Godot:**
  - a ficha com os campos novos;
  - o treino com prévia e resultado;
  - o guia do Botamon, com Tokomon revelado depois de Sagrado 20;
  - o ovo e o nascimento;
  - um save v1 que abre como v2.
- **Aceite com janela:** treinar no Empty Lot até um caminho do Botamon. Na manhã seguinte ele vira a forma do
  caminho, e o guia mostra o caminho percorrido.

## Escolhas minhas, para conferir

1. Seguir os dados do original (caminho A), extraídos para a camada `base`.
2. A checagem antecipada também roda ao carregar o save, porque no original a carga é uma entrada na base.
3. Os atributos da forma nova mantêm a posição na faixa (inventada; o original não fechou na sonda).
4. O ovo fica na fazenda e choca às 07:00 seguintes num Baby I sorteado (inventada; o original não foi achado).
5. O guia revela o mínimo de um requisito quando o caminho já foi feito ou o Digimon atual já o cumpre.
6. As instalações sem treino aparecem só como nome, sem uso.
7. O gerador é o splitmix64, com o estado no save.
8. Os requisitos de batalha, vitória, fama e rank ficam cobrados e parados até a frente (b). Com o rank 0 da fatia e a
   fama 0, um Rookie no prazo volta a ovo, junto com todo caso sem destino. No original ele some da fazenda; o remake
   guarda o ovo, para a fazenda nunca ficar vazia.
9. A prioridade das evoluções vai de 10 em 10, na ordem da tabela, para os pacotes poderem intercalar.

## O que fica para quem constrói

- Os nomes de classes e funções; como a extensão expõe `train`, `preview` e o guia.
- O texto exato dos avisos e da prévia, em pt e en, e o desenho das barras e dos cartões.
- Se `Farm::enter()` é um método ou um passo de `start`.
