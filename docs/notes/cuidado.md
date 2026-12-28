# Cuidado básico no remake

Plano: `docs/plano-remake-cuidado.md`. Fatos do original, com as sondas que os conferem: `docs/rom-facts.md`,
"Cuidado na base" (`python3 -I remake/tools/care_probe.py --check`). A fazenda da Godot roda pelo núcleo
(`remake/core/`, nó `FarmCore`) e não inicia o jogo recompilado. `--oracle` ainda segue o original pelo `OracleBridge`.

## Regras do núcleo

Unidade: um tique a cada minuto ímpar jogado (2 minutos), como os contadores do original. A exceção é 07:01, que não
conta.

| Regra | No original | No núcleo |
|---|---|---|
| Relógio: o dia vai de 07:00 a 22:00. Às 22:00 passa para as 07:00 do dia seguinte. Antes das 07:00, vai para as 07:00 | `0x02112518` (minutos), cena 15 = calendário | `calendar.cpp`, `advance` |
| Dias e ano: o contador de dias não sobe quando termina o último dia de uma estação. O ano volta de 3 para 0 depois do dia 31 | `estado + 0x1B98`, `estado + 0x08` | `next_day` |
| Relógio da fome: +1 por tique e +540 na noite | `+0x194` | `hunger_clock` |
| Fome: a saciedade cai 1 quando o relógio chega a `next_hunger`, que então soma 120. Cada ponto comido põe `next_hunger` em relógio + 360 | `+0x17C` até 240, depois `+0x178` até 120 | `tick_minute`, `eat_minute` |
| Noite: perde as quedas que os 540 trariam, menos 2 (2 ou 3 pontos), e não fica abaixo de 3. A próxima queda guarda a fase: (fase + 540) mod 120 | `+0x178` às 22:00 (fase), `+0x08` | `pass_night` |
| Refeição: uma porção vale 4 pontos. O primeiro ponto sai 24 minutos depois (saciedade até 2) ou 40 (3 ou mais), e os seguintes a cada 18. Ela para em 6 ou com o chão vazio. A sobra volta a ser comida quando há espaço | `+0x08`, `+0x19C` (mordidas), estoque `estado + 0x10CC` | `start_meal`, `eat_minute`, `feed` |
| Sujeira: sai quando o contador chega a 190, ou na virada do dia se ele passou de 180 (a noite soma 540) | `+0x198`, tabela `*(estado + 0x9C)` (41 × 24 bytes) | `soil`, `pass_night` |
| Limpar: tira todas as sujeiras daquele Digimon | entrada da tabela inativa | `clean` |
| Recusas: alimentar com o estoque vazio ou com a saciedade no máximo; limpar sem sujeira | — (escolha do remake: no original a comida vai ao chão mesmo cheio) | `Refusal` |

## Como é conferido

- `ctest --preset dev -R remake_core`: as regras do núcleo, com os números das sondas, e a guarda de que o núcleo não lê
  o relógio do sistema nem sorteia nada. `remake_core_oracle` (~50 s) compara o calendário em 6 casos, um dia sem
  comida (434 blocos) e alimentar e limpar contra o original.
- `remake_care_day` (~22 s): o original e o núcleo seguem o mesmo roteiro de cuidado, das 08:40 às 09:00 do dia
  seguinte:
  - alimentar às 09:00, 13:00 e 18:00 quando o núcleo aceita;
  - limpar quando os dois têm sujeira e o Digimon não está comendo.

  O relógio, os dias, o relógio da fome e o estoque são exatos. Saciedade e sujeira dependem do comportamento (quando
  ele anda até a comida, quando a sujeira sai), então as duas curvas podem diferir por um deslocamento de até
  40 minutos. Saída: `care day: matched (437 blocks, 61 matched with a shift of at most 40 minutes; fed 1, refused 2,
  cleaned 3, missed 0)`. Com o atraso da refeição mudado para 80 minutos, o teste falha (16 checagens).
- `remake_care_acceptance` (~18 s, com janela): a Godot pelo núcleo a 60 minutos de jogo por segundo, das 08:40 às
  09:00 do dia seguinte. Um controle simulado usa a ficha: Y abre, esquerda vai ao botão, A aperta, B fecha. Saída:
  `care: all checks passed`. No último teste:
  - 6 comandos: Alimentar às 09:00, 13:00 e 18:00 (os dois últimos recusados por estar cheio) e Limpar às 14:33,
    20:53 e 07:00;
  - 2 510 quadros em 15,3 s (164 por segundo);
  - "Day 2" apareceu e nenhum `dwc-native` rodou;
  - o `FarmCore` terminou igual ao núcleo sozinho com os mesmos comandos (`remake-care-replay`): minuto 1980,
    saciedade 5, comida 49, nenhuma sujeira.
- `remake_care_facts` (~90 s): cada fato de "Cuidado na base" no original, incluindo `phase` e `night`.
- Ficha: `remake_godot` (botões, foco, recusas, controle), `remake_menu_shots` (os botões na imagem de 1080p) e
  `remake_slice_acceptance` (a ficha seguindo o original pelo `--oracle`).

## Diferenças conhecidas

- A primeira mordida zera a fome no original cerca de 13 minutos antes do primeiro ponto. O núcleo só a zera no ponto.
  Uma queda que caia nesses 13 minutos sai no núcleo e não no original.
- No original, a refeição da manhã começou entre 29 e 68 minutos depois das 07:00, para o mesmo estado. O núcleo usa
  40 minutos. No meio do dia, o primeiro ponto saiu entre 21 e 33 minutos depois de alimentar, e o núcleo usa 24 ou
  40.
- No original, a sujeira sai entre 184 e 197 do contador, quando o Digimon decide. O núcleo usa 190.
- No original, a noite chega cerca de 125 quadros depois de a base voltar, e os dias sobem 2 minutos depois disso. No
  núcleo, tudo acontece às 07:00.

## Fora deste plano

- Doença e remédio, curativo, proteína, estresse e volta a ovo: vieram depois, em "Saúde", abaixo.
- Save: o núcleo começa sempre de `Farm::slice()`. Salvar e carregar vêm com o item 2 da fila (esquema de espécies e
  save v1).
- Idade e vida: o original não guarda a idade na ficha, e o tempo de vida não foi achado. A ficha não tem linha de
  idade.
- Digivolução: o Botamon vira Koromon no começo do terceiro dia, o que o núcleo ainda não faz.
- Saciedade 0 e sobra que estraga: não vistos no original.
- A comida e a sujeira no chão: vieram depois (docs/desenho-remake-fazenda.md, "Comida e sujeira no chão").

## Conferir a olho

Rodar a Godot sem `--oracle` (`build/godot/godot --path remake/game`) e:

- [ ] abrir a ficha com o controle (Y), o teclado e o mouse;
- [ ] Alimentar pelos três: o número do botão cai 1, a saciedade sobe aos poucos (18 minutos de jogo por ponto);
- [ ] com a saciedade em 6, Alimentar fica apagado e a dica diz "Está satisfeito";
- [ ] sem sujeira, Limpar fica apagado e a dica diz "Não há sujeira". Com sujeira, Limpar zera a contagem;
- [ ] às 22:00, o banner "Dia 2" aparece por 2 s e a manhã segue com a saciedade da regra da noite;
- [ ] com `--oracle`, os botões não aparecem (o jogo recompilado não recebe comandos da ficha);
- [ ] o botão Limpar apagado não tem caixa: o tema não tem estilo de botão desabilitado.

## Saúde

Plano: docs/plano-remake-cuidado-completo.md. Fatos do original: docs/rom-facts.md, "Saúde e estresse". O núcleo está em
`remake/core/health.cpp` e o painel em `remake/game/ui/care_panel.gd`.

- **Estresse** (0 a 100): sobe com sujeira e comida estragada, e com o remédio ou curativo que falha. Desce com carinho,
  barriga cheia e enfermaria. Em 100 o Digimon adoece.
- **Cansaço** (0 a 100): a chance de voltar ferido de uma luta. **Vínculo** (0 a 100): em 50 dá mais prazo para evoluir.
- **Doente ou ferido**, não treina nem luta. Com 1 200 tiques (40 horas acordado) sem cura, com fome pelo mesmo tempo ou
  com HP até um décimo do máximo, fica **à beira da morte**; mais 1 440 tiques assim e volta a ser um ovo.
- A ficha diz o dia e a hora em que piora. A fazenda avisa quando adoece, quando corre perigo, quando sai dele e quando
  volta a ovo por falta de cuidado.
- **Cuidar**: curativo, remédio (com a chance do estágio), proteína (4 pontos de saciedade e força na próxima luta do dia)
  e carinho (uma hora do jogo). O item que não é preciso é recusado e não se gasta.
- **Mudou** o que já existia: a noite na enfermaria não cura mais o ferimento; é preciso um curativo. A força da proteína
  não vale nas lutas da caça, nem se gasta nelas.

Conferido por: `remake_core_health` (as regras), `remake_care_facts` (`--only health`: sete fatos no jogo original),
`remake_godot` (o painel, a ficha e os avisos), `remake_health_acceptance` (com o controle: adoecer, ficar à beira da morte,
comprar remédio, curar, limpar, fechar e abrir de novo) e `remake_health_shots` (as imagens).

A conferir a olho:

- [ ] a ficha tem hoje a altura quase toda da tela em 1080p; ver se o texto do estado cabe com nomes de estado longos;
- [ ] o ritmo: um Digimon alimentado e limpo todo dia não deve adoecer.
