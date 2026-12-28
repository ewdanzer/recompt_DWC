# Desenho — Espécies em camadas e save v1 no remake

Item 2 da fila pós-fatia (`docs/plano-remake-hd2d.md`, "Depois da fatia: a ordem da fila"). Decidido em conversa em
2026-12-23: escopo A, os 6 ajustes do conselho e o caminho de construção A (JSON próprio no núcleo).

## Por que

O remake precisa de duas bases antes dos pacotes de arte (item 3) e dos Digimon novos:

- **Espécies descritas por dados:** ID em texto, sem o limite de 224, em camadas que um pacote ou o próprio remake
  podem sobrepor.
- **Um save próprio:** o núcleo hoje sempre começa de `Farm::slice()`, e a fazenda perde tudo ao fechar.

Quem joga ganha progresso que fica de uma sessão para outra. Quem cria pacotes ganha um formato estável, com
esquemas que dizem o que é válido.

## Metas

1. **Esquemas** em `remake/data/schema/`, cobrados pelo núcleo:
   - `species.schema.json`;
   - `evolutions.schema.json`;
   - `new_game.schema.json`;
   - `save.schema.json`.
2. **Camada `base`**, extraída da ROM de quem joga, no cache (`user://rom_cache/`), no formato do esquema. Por
   espécie:
   - ID, índice original, nome, conjunto de sprites e estágio;
   - os **parâmetros de cuidado confirmados por sonda** (ver "Parâmetros de cuidado").
3. **Camada `remake`**, no repositório (`remake/data/remake/`): sobrepõe a `base` por ID. Neste item ela só tem o
   `new_game.json` e a versão dos dados.
4. **IDs em texto com regra congelada** e uma tabela de apelidos.
5. **Save v1** em JSON:
   - versionado, com soma de verificação e cadeia de migração;
   - gravação atômica e reserva;
   - autosave a cada virada do dia e ao fechar.
6. **Tela de título**: Continuar, Novo jogo e Sair.
7. O núcleo passa a carregar a fazenda pelo save ou pelo `new_game.json`, e não mais pelo `Farm::slice()`.

## Fora deste item

- O esquema de golpes vai para o item da batalha, onde terá quem o use.
- Extrair do original as evoluções e os golpes: fica para o item 4 (treino e evolução), onde são testados contra o
  original. Aqui as evoluções têm só o esquema e exemplos de teste.
- O carregador de pacotes (`pack.json`) é o item 3. Espécies novas com arte também.
- Importar o save do DS: o formato dele não foi decifrado.
- Vários saves, save na nuvem e mudanças no caminho `--oracle`.

## O que não pode acontecer

- Nenhum dado derivado da ROM no repositório. A camada `base` só existe no cache de quem joga.
- **Perder um save em silêncio**, ou sobrescrever um save que o programa não conseguiu ler. É a mesma regra que o
  port segue (`docs/notes/m7.md`, "Save").
- O núcleo ler o relógio do sistema: a guarda `remake_core_determinism` continua valendo. A hora real do save
  (`saved_at`) vem da Godot.
- Trocar uma constante do cuidado por um campo da espécie sem sonda que o confirme.

## Restrições

- C++20 no núcleo, sem dependência nova; Godot 4.8 e godot-cpp 10.
- Os testes do cuidado contra o original (`remake_core_oracle`, `remake_care_day`, `remake_care_facts`) continuam
  passando.
- Documentos em português; código, identificadores e mensagens de commit em inglês.

## Caminhos considerados

| Caminho | Ganha | Custa |
|---|---|---|
| **A. JSON próprio no núcleo** (escolhido) | Nenhuma dependência nova; save, migração e camadas testáveis no `ctest` sem a Godot; o esquema é regra, não documentação | Escrever e manter cerca de 600 linhas de JSON e validação |
| B. nlohmann/json + json-schema-validator | JSON Schema completo, menos código próprio | Dois downloads, build mais lento, código de terceiros |
| C. A Godot cuida dos dados | Núcleo sem JSON | Save só se testa pela Godot; as ferramentas C++ não leem save; o esquema vira documentação |

A segue o padrão do projeto (PNG e leitor de sprites próprios) e cumpre o ajuste de cobrar os esquemas.

## Como fica

### Núcleo (`remake/core/`)

- **`json`:**
  - leitor estrito: UTF-8, sem comentários nem vírgula sobrando, com a posição do erro;
  - escritor determinístico: chaves na ordem do objeto, inteiros sem notação científica, indentação fixa;
  - números são inteiros com sinal de 64 bits. Os dados deste item não têm frações.
- **`schema`:** validador do subconjunto de JSON Schema que os esquemas usam:
  - `type`, `required`, `properties`, `additionalProperties: false`, `items`, `enum`, `minimum`, `maximum`,
    `pattern` (só a forma do ID: `^[a-z][a-z0-9_]*$`), `$ref` dentro do próprio arquivo e `oneOf` para os requisitos
    de evolução;
  - um esquema que use outra palavra é recusado ao ser carregado, para o subconjunto não crescer sem teste;
  - o erro diz o caminho (`species[3].care.max_satiety`) e a regra.
- **`species`:** junta as camadas na **tabela de espécies tipada** (`SpeciesTable`):
  - lê `base` e depois `remake`; uma entrada da `remake` com ID existente sobrepõe os campos que traz, e um ID novo
    acrescenta a espécie;
  - cada camada é validada antes da junção, e o resultado também;
  - o núcleo não lê arquivos: recebe o texto da camada `base` (e, no item 3, dos pacotes). Os esquemas e a camada
    `remake` são arquivos do repositório **compilados no `remake_core`**: o CMake os transforma numa fonte gerada em
    `build/`. Assim o núcleo, os testes e a extensão usam os mesmos arquivos, e nada de fora do `res://` (que é
    `remake/game/`) precisa ir junto na exportação.
- **`save`:**
  - `Farm` ↔ texto JSON;
  - soma CRC-32 da forma canônica: o save sem o campo `checksum`, com as chaves em ordem alfabética e sem espaços.
    Reindentar ou reordenar chaves à mão não muda a soma; mudar um valor muda;
  - cadeia de migração `vN → vN+1` sobre a árvore JSON. A v1 é a primeira versão real; os testes usam uma v0
    fictícia, só no teste, para provar a cadeia. Antes de migrar, o arquivo original é copiado uma vez para
    `farm.v<N>.json`, para que uma migração com defeito não leve o save junto.
- **`Digimon.species`** e **`Waste.species`** passam a ser o ID em texto. O índice original fica só na camada `base`,
  para o extrator e os testes.

### Regra dos IDs (congelada)

- Os passos:
  - o nome da tabela em minúsculas;
  - o que não for `[a-z0-9_]` vira `_`;
  - nomes repetidos recebem `_<índice original>` em **todas** as ocorrências: `oremon_224` a `oremon_227`;
  - os demais ficam sem sufixo (`botamon`, `digitama_0`).
- Um teste fixa a regra com os casos conhecidos.
- `remake/data/aliases.json` (vazio agora) leva um ID antigo a um novo: o save e as camadas passam por ele ao
  carregar. Assim um ID nunca é renomeado sem o apelido.

### Camadas e arquivos

| Camada | Onde | Quem escreve |
|---|---|---|
| `base` | `user://rom_cache/data/species.json` (com a versão do extrator) | `remake-extract`, a partir da ROM de quem joga |
| `remake` | `remake/data/remake/species.json` (sobreposições; vazio agora), `remake/data/remake/new_game.json`, `remake/data/remake/data.json` (`data_version`) | o repositório |
| pacotes | item 3 | — |

- O `species.json` antigo do cache (índice, nome, sprite, estágio) é trocado pelo novo. Uma versão do formato do
  cache faz o `RomCache` extrair de novo quando ela muda.
- `new_game.json` é o estado do `Farm::slice()` de hoje:
  - 08:40 do dia 0 do ano 0;
  - 10 000 bits;
  - estoque 50/10/10/10;
  - um `botamon` com os números da fatia.

  O `Farm::slice()` some, ou passa a ler esse arquivo nos testes.

### Parâmetros de cuidado

Candidatos do registro da espécie (`arm9:0x020C1978 + 0x84·espécie`), vistos no dump de 6 espécies; nenhum
confirmado ainda:

| Campo | Estágio 1 | Estágio 2 | Estágio 3 | Hipótese |
|---|---|---|---|---|
| byte `+0x1C` | 6 | 8 | 10 | saciedade máxima (6 é a do Botamon) |
| u16 `+0x20` / `+0x22` | 360 / 420 | 600 / 660 | 960 / 1020 | tempo da fome (360 é a primeira queda medida no Botamon) |
| u16 `+0x24` / `+0x26` | 30 / 60 | 30 / 60 | 60 / 120 | ? |
| u32 `+0x28` | 1 440 | 5 760 | 11 520 | tempo até evoluir? |

Método, como na tarefa 2 do cuidado:
- escrever o campo no registro em RAM com o jogo rodando (`OracleSession::write`) e medir o efeito;
- exemplos: saciedade máxima 4 → para de comer em 4; trocar 360 por 200 → a queda se adianta.

O que se confirmar ganha:
- um campo no bloco `care` do esquema;
- a leitura no `remake-extract`;
- o uso pelo núcleo no lugar da constante;
- uma checagem em `care_probe.py` e em `docs/rom-facts.md`.

O jogo pode copiar o valor para a ficha do Digimon quando ele nasce ou evolui. Nesse caso, escrever na tabela com o
Digimon já criado não muda nada: a sonda então escreve na ficha e procura quem lê a tabela.

O que não se confirmar continua constante, com o resultado da sonda anotado. Com o Botamon, os testes do cuidado
contra o original não podem mudar de resultado.

### Save v1

- Arquivos:
  - `user://save/farm.json`, o save;
  - `farm.bak.json`, a reserva;
  - `farm.broken-<n>.json`, os estragados guardados à parte.
- Conteúdo:
  - `version`, `checksum`, `data_version` e `saved_at` (hora local real em ISO 8601, vinda da Godot, só para
    mostrar);
  - o relógio (`minutes`, `year`, `days`), o dinheiro e o estoque;
  - a sujeira (dono, espécie e minuto);
  - cada Digimon com o ID da espécie e todos os campos do núcleo.
- **Gravação atômica:** escreve `farm.json.tmp`, faz do `farm.json` atual o `farm.bak.json` e renomeia o `.tmp`
  para `farm.json`. Quem mexe em arquivos é a extensão Godot (`user://`, o que também serve à web).
- **Ao carregar**, nesta ordem:

  | Situação | O que acontece |
  |---|---|
  | JSON válido, esquema válido, soma certa | carrega |
  | Soma errada com JSON e esquema válidos | carrega e avisa "editado fora do jogo" |
  | Versão mais antiga | migra e carrega; a próxima gravação já sai na versão atual |
  | JSON quebrado, esquema inválido ou versão mais nova que a do jogo | tenta a reserva |
  | Reserva boa | carrega e avisa o que voltou, com dia e hora ("Restaurado o save do Dia 3, 07:00") |
  | Reserva também ruim | guarda os dois como `farm.broken-<n>.json` e começa o jogo novo, com aviso |

- **Espécie ausente** (um pacote removido, um ID sem apelido): o Digimon fica, com os números do save, marcado como
  espécie desconhecida.
  - O cuidado usa os parâmetros da primeira espécie do mesmo estágio na tabela. Se não houver nenhuma, usa os
    valores de hoje do núcleo. A saciedade é limitada ao máximo desses parâmetros.
  - A fazenda mostra uma silhueta, e a ficha mostra o ID.
  - Nunca é apagado.
- **Quando salva:** no evento `DayStarted` do núcleo e ao fechar a janela.
- **Novo jogo com save existente:** pede confirmação e faz do save atual a reserva antes de gravar o novo.

### Tela de título

Nova cena principal (`title.tscn`). Controle, teclado e mouse, em pt e en, no padrão de foco e dicas da ficha:

```
                  DWC Remake
              ▶ Continuar   (Dia 3, 14:20)
                Novo jogo
                Sair
```

- O nome mostrado é o `config/name` do projeto (`DWC Remake`). O título completo do original fica de fora, porque o
  plano não deixa material da Bandai no repositório nem num lançamento.
- Atrás do painel há uma campina (`title_backdrop.gd`) na estação, no tempo e na hora do save de **Continuar**, com até seis
  Digimon dele andando, só os que já têm desenho no cache ou num pacote. Sem save, é um dia claro de primavera, sem ninguém.
- Sem save, **Continuar** não aparece e o foco começa em **Novo jogo**.
- No navegador, **Sair** não aparece.
- Os avisos do carregamento (reserva restaurada, editado fora do jogo, save estragado guardado) aparecem numa linha
  acima do menu.
- `--oracle`, `--offline` e os testes de imagem abrem a fazenda direto, como hoje.

### Esquema das evoluções

`{from, to, priority, requirements: [...]}`. Cada requisito é um destes (`oneOf`):
- `battles` (`type`, `min`);
- `egg_returns` (`min`);
- `stat` (`stat`, `min`);
- `age_days` (`min`);
- `personality` (`value`).

Neste item só os exemplos de teste usam o esquema. Os testes do grafo (toda espécie alcançável, nenhum requisito
impossível) entram com os dados, no item 4.

## Como se confere

- `ctest` do núcleo, sem Godot:
  - JSON: ida e volta, erros com posição, saída determinística;
  - validador: cada palavra aceita e recusada, caminho do erro;
  - junção das camadas, regra dos IDs e apelidos;
  - save: ida e volta igual, soma, cada linha da tabela de carregamento e a migração fictícia.
- **Começo igual ao de hoje:** a `Farm` lida do `new_game.json` é igual, campo por campo, à do `Farm::slice()` de
  antes, que vira só um valor esperado no teste.
- **Teste com a ROM:** `remake-extract` gera a camada `base` e ela passa no esquema. As 228 espécies estão lá, com IDs
  únicos e `oremon_224` a `oremon_227`.
- **Cuidado intacto:** `remake_core_oracle`, `remake_care_day` e `remake_care_acceptance` passam com a fazenda vinda do
  `new_game.json`. Um parâmetro confirmado por sonda ganha uma checagem em `remake_care_facts`.
- **Godot:**
  - a tela de título com e sem save;
  - Novo jogo com confirmação;
  - autosave na virada do dia;
  - fechar e continuar dá a mesma fazenda;
  - os avisos de save estragado e restaurado;
  - espécie desconhecida na fazenda e na ficha.
- **Aceite com janela:** jogar até depois da primeira virada do dia, fechar, abrir, Continuar. A fazenda volta igual,
  e o resultado do cuidado continua igual ao do núcleo sozinho.

## Decidido na conversa e escolhas minhas

Decidido por você em 2026-12-23:
- o escopo A;
- os 6 ajustes do conselho: soma que só avisa, Novo jogo guarda reserva, golpes adiados, parâmetros só com sonda,
  espécie desconhecida preservada com a versão dos dados no save, IDs congelados com apelidos e reserva anunciada;
- o caminho de construção A.

Escolhas minhas, para conferir:
1. Um único save, autosave na virada do dia (`DayStarted`) e ao fechar.
2. Esquemas e camada `remake` compilados no `remake_core`, porque `remake/data/` fica fora do `res://`.
3. Soma sobre a forma canônica com chaves em ordem alfabética: reindentar ou reordenar não conta como edição.
4. Cópia `farm.v<N>.json` antes de qualquer migração.
5. Espécie desconhecida usa os parâmetros da primeira espécie do mesmo estágio.
6. A tela de título mostra `DWC Remake`, e não o título do original. No navegador, sem Sair.
7. Os IDs com sufixo em todas as ocorrências de um nome repetido (`oremon_224`…`oremon_227`), não só a partir da
   segunda.

## O que fica para quem constrói

- Os nomes de classes e funções; como a extensão expõe save e load para a Godot.
- O texto exato dos avisos (pt e en) e a silhueta da espécie desconhecida.
- Se a `SpeciesTable` vai para o `FarmCore` por propriedade ou por método.
- A ordem das tarefas, desde que as sondas dos parâmetros de cuidado venham antes de qualquer troca de constante.
