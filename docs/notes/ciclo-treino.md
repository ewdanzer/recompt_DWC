# Ciclo de vida e treino no remake

Item 4, frente (a), da fila pós-fatia de `docs/plano-remake-hd2d.md`. O desenho está em
`docs/desenho-remake-ciclo-treino.md` e o plano em `docs/plano-remake-ciclo-treino.md`. Os fatos do original estão em
docs/rom-facts.md, nas seções "Evolução" e "Treino".

## O que entrou

- **Treino** nas instalações da fazenda, com os pesos, ganhos e custos do original e uma **prévia** antes de
  confirmar. A prévia mostra a chance de cada resultado, o que ele pode mudar, a falha quando existe e os custos.
- **Evolução** por requisitos e prazo, com a tabela de candidatos da ROM. Inclui a checagem antecipada da manhã, o
  limite de estágio pelo rank, a capacidade da fazenda e a prorrogação pela fama.
- **Fim do ciclo**: a volta a ovo, a geração, e o ovo que choca às 07:00 seguintes num Baby I sorteado.
- **Volta do HP**: +1 a cada 8 minutos jogados e +10 na noite.
- **Guia de evolução**, aberto pela ficha. Os caminhos de uma espécie aparecem em cartões: silhueta e "???" até o
  destino ser visto, e os requisitos com o valor do Digimon, o mínimo ou "??", e ✓ quando cumpridos. Escolher um
  cartão visto abre o estágio seguinte.
- **Ficha** em duas colunas:
  - atributos, o máximo de HP e TP e os 5 AP com a faixa da espécie ("13 (10–25)");
  - o prazo e o que ele traz com os valores de agora: "Evolui", "Volta a ser ovo", "Ganha mais tempo" ou "Não cabe
    na fazenda", "no dia 3 por volta das 07:00". O guia diz o mesmo abaixo do título;
  - as 11 afinidades em barras, geração, cansaço e batalhas;
  - os botões **Treinar** e **Guia**;
  - num ovo, só a hora em que choca.
- **Fazenda**:
  - avisos de evolução, fazenda cheia, volta a ovo, nascimento e prazo prorrogado;
  - o sprite troca na evolução, o ovo usa o sprite da sua espécie de ovo, e um ovo não anda;
  - o sprite de uma espécie que aparece durante o jogo é extraído em segundo plano, com a silhueta enquanto isso. O
    `remake-extract` leva uns 0,3 s por sprite, e a primeira tela da fazenda ainda espera por ele.
- **Save v2**, com migração da v1: afinidades, AP, geração, cansaço, batalhas, o guia (espécies vistas e caminhos
  percorridos) e o estado do sorteio.
- **Camada `base`** extraída da ROM de quem joga: `evolutions.json`, `facilities.json` e `rules.json`, ao lado de
  `species.json`.

## Onde está cada parte

| Parte | O que faz |
|---|---|
| `remake/rom/` (`growth_tables`, `extract_main`) | Extrai candidatos, instalações, tabela de atributos, ranks, prorrogação e modificadores |
| `remake/core/growth_data.{hpp,cpp}` | Carrega as três tabelas e junta a camada `remake` de evoluções |
| `remake/core/training.{hpp,cpp}` | `modified_amount`, `modified_effect`, `preview` e `Farm::train` |
| `remake/core/evolution.{hpp,cpp}` | `decide`, `evolve`, `lose`, nascimento, checagem antecipada, `deadline_at` |
| `remake/core/guide.{hpp,cpp}` | O que o guia mostra de cada caminho |
| `remake/core/rng.hpp` | O gerador do núcleo (splitmix64), com o estado no save |
| `remake/gdext/farm_core.{hpp,cpp}` | `train`, `preview`, `guide`, `facilities`, `set_growth_json`; os sinais `trained`, `evolved`, `blocked`, `extended`, `lost`, `hatched` |
| `remake/game/ui/status_menu.*` | A ficha |
| `remake/game/ui/training_panel.*`, `guide_panel.*` | Os painéis abertos pela ficha |
| `remake/game/ui/growth_text.gd` | Como os números de crescimento se leem na tela (nomes, sinais, faixas, requisitos) |
| `remake/game/scripts/farm_director.gd` | Avisos de crescimento, o ovo parado e a extração em segundo plano |
| `remake/game/scripts/rom_cache.gd` | `cache_dir` (os testes usam uma pasta própria) e `has_all` |

## As regras por origem

As três origens:

- **verificada**: sondada no original rodando; virou teste;
- **lida**: lida no código, com o endereço;
- **inventada**: decisão do remake.

**Verificadas** (`remake/tools/growth_probe.py`, no teste longo `remake_growth_facts`, e o teste longo
`remake_growth_oracle`, que compara o núcleo com o original em quatro casos):

- os ramos do Botamon (Sagrado 20 → Tokomon, Trevas 20 → Pagumon, Sagrado 19 → Koromon);
- o prazo pelo relógio do estágio (+1 nos minutos ímpares, +540 na noite);
- a checagem antecipada da manhã;
- os relógios zerados na evolução;
- o sumiço do Digimon barrado pelo rank;
- a volta do HP (+1 a cada 8 minutos, +10 na noite);
- o cansaço que não cai sozinho.

**Lidas**:

- a ordem dos candidatos (`ov018:0x0211A288`);
- o candidato padrão, que vale só no prazo;
- a faixa de atributos de cada nível;
- os ranks (estágio máximo e capacidade);
- a tabela de prorrogação (`ov018:0x0212FEDC`);
- o ganho do treino com estação, nível e variação (`ov018:0x0211B77C`);
- os efeitos (`ov018:0x0211C0EC`);
- a recusa de treino com HP até 1/10 (`ov018:0x02120E80`).

**Inventadas**:

- **Destino barrado pelo rank**: o Digimon volta a ovo na fazenda. No original ele vai embora.
- **Casos sem destino**: a junção dos casos de "sem destino" numa volta a ovo.
- **Atributos da forma nova**: mantêm a posição na faixa.
- **Depois da evolução**:
  - a saciedade fica;
  - a próxima fome é contada de novo.
- **Efeitos de instalação**: valem uma vez por treino.
- **Sorteio**: usa o gerador do núcleo; não copia a tabela de 103 valores.
- **Ovo**: fica na fazenda e choca num Baby I sorteado.
- **Checagem antecipada**: roda uma vez por dia, às 07:00 ou ao carregar (o original a roda a cada entrada na base).
- **Guia**: todo inventado.

## Decisões tomadas na execução

O ledger teve 39 decisões na execução e 16 na revisão final. As que mudam o que se vê ou o que se guarda:

- **Formato no save**:
  - o estado do sorteio vai como 16 dígitos hexadecimais;
  - afinidades e AP vão como objetos com nome.
- **Variação do treino**: é uniforme no mesmo intervalo do original.
- **Efeitos de instalação**: seguem a regra dos efeitos do original; uma variação pode zerar um efeito.
- **AP e atributos**:
  - param no topo da faixa;
  - um valor que já estava fora da faixa fica onde está.
- **O efeito de saciedade** muda só a saciedade; no original ele também move a fase da fome.
- **Limite pelo rank**: compara o estágio do destino.
- **Prorrogação**: só acontece se o prazo seguinte for maior; um Ultimate não é prorrogado.
- **Destino barrado no prazo**: é decidido a cada minuto, mas o aviso vem uma vez por hora jogada.
- **Na evolução**:
  - o valor fora da faixa antiga entra nela antes da conta;
  - o HP máximo desce a um múltiplo de 10;
  - o TP mantém a fração.
- **Dados que a tabela não conhece**:
  - um destino desconhecido é pulado;
  - um Digimon de espécie desconhecida não tem prazo.
- **Ficha**:
  - o botão Treinar repete a ordem de recusas do núcleo, como Alimentar já fazia, para não calcular a prévia a cada
    quadro;
  - num ovo, só a hora em que choca.
- **Guia**:
  - destino não visto: silhueta neutra, que não entrega a forma;
  - destino visto: a arte do pacote ou do cache, ou a silhueta;
  - o guia nunca extrai sprites;
  - cabem 5 cartões, o máximo de caminhos de uma espécie na camada `base`; mais do que isso rola para o lado.
- **Fazenda**:
  - o `connect_core` mantém uma camada de espécies já posta no núcleo (os testes usam isso);
  - avisos também para nascimento e prazo prorrogado.
- **Aceite** (`remake_growth_acceptance`):
  - roda sobre o fixture;
  - a instalação de teste é o Empty Lot com um único resultado, Sagrado +7, que custa só cansaço. Só as evoluções têm
    camada `remake`, e o Sagrado de 10 % do fixture deixaria o Digimon fraco demais antes de chegar a 20;
  - a arte vem de um pacote de teste na pasta do teste.

## Revisão final

**Corrigido**, cada um com um teste que falhou antes:

- **O prazo prometia evolução** onde ele traz a volta a ovo: todo Rookie no rank 0, o único rank deste item. Sem
  dados de crescimento, a ficha também mostrava um prazo, que agora não aparece.
- **O save v1 pela ponte** não tinha teste. O teste agora usa um save v1 de verdade, com a soma. O RED foi visto com
  a cópia para `farm.v1.json` tirada da ponte.
- **A fazenda congelava** durante a extração do sprite de uma espécie nova, uns 17 quadros na hora da evolução.
- **A ficha não mostrava a faixa** dos AP nem a do máximo de HP e TP.

**Medido na revisão** (base do jogador):

- a maior prévia real tem 16 000 casos;
- os 477 candidatos sobem todos exatamente um estágio;
- a extração de um sprite leva 0,28 s.

**Ficou para depois** (menores):

- o teste da migração não cruza a noite;
- o aviso de um ovo sem Baby I fala em fazenda cheia;
- os avisos da carga são apagados;
- Treinar fica desligado com o Digimon fraco;
- os painéis não se atualizam com o relógio andando;
- o guia mostra as batalhas da forma atual nos estágios seguintes;
- o atalho da prévia acima de 2 milhões de casos;
- alimentar um ovo, e a sujeira que fica sob o ovo;
- conferir no teste da camada que todo candidato sobe um estágio;
- três comentários imprecisos;
- três lacunas de teste.

## O que fica para a batalha (frente b)

- **Batalhas e vitórias**: só sobem com a batalha. Os requisitos de batalhas, taxa de vitória e fama já são cobrados,
  mas os números ficam parados. A exceção é o efeito de instalação que soma batalhas, que já entra.
- **Fama** (`+0x20`) e o **rank do tamer**: a prorrogação pela fama e o limite de estágio estão prontos, mas a fama
  não sobe.
- **Erros de cuidado**: o campo existe e é cobrado, mas não sobe enquanto o núcleo não tiver doença.
- **Linhagem**: os Digimon que nascem em estágio alto.

## Testes

- `ctest --preset dev -R remake_core_` passa pelos testes `test_training`, `test_evolution`, `test_guide`,
  `test_growth_data`, `test_schema` e `test_save`.
- O teste longo `ctest --preset dev -R remake_growth_oracle` compara o núcleo com o original nos ramos do Botamon.
- O `remake_godot` roda `test_training_panel.gd`, `test_guide_panel.gd`, `test_status_menu.gd`,
  `test_farm_director.gd`, `test_farm_core.gd` e `test_save_files.gd`. Este último tem o save v1 aberto como v2.
- `remake_menu_shots` mostra a ficha com Treinar e Guia numa imagem de 1920×1080.
- O aceite `remake_growth_acceptance` faz o seguinte, numa janela e a partir do título:
  - Jogo novo;
  - alimenta até a saciedade;
  - treina pela ficha até o guia mostrar o caminho de Sagrado cumprido (3 sessões);
  - passa a noite;
  - o Botamon vira Tokomon às 07:00 do dia 2;
  - fecha e abre de novo pelo Continuar, e tudo volta igual.

## Para conferir com os olhos

1. Rode `build/godot/godot --path remake/game -- --offline --open-status`: a ficha mostra as duas colunas.
2. Troque `--open-status` por `--open-training` e por `--open-guide`: os painéis abrem por cima da ficha.
3. No jogo normal, treine o Botamon algumas vezes e abra o Guia. As linhas de requisito mostram o valor atual e
   "??" até o caminho ser cumprido.
