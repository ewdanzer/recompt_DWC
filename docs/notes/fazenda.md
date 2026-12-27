# A fazenda que cresce no remake

Desenho: docs/desenho-remake-fazenda.md. Plano: docs/plano-remake-fazenda.md. Fatos do original: docs/rom-facts.md,
"Cercados e fazenda". O núcleo está em `remake/core/cages.{hpp,cpp}`.

## O que faz

- **Loja, aba Fazenda:** os cercados à venda e os que se podem melhorar, com espaço, lotação, quem gosta e o que treinam.
  Comprar um que não cabe no terreno o deixa guardado.
- **Cercados** (G, ou o ombro direito no controle): os cercados e a lotação de cada um, pôr ou guardar, e mudar um
  Digimon de casa. Só se treina e se descansa no que está no terreno.
- **O terreno** tem as células do rank, de 14 a 20; a Sala de Espera ocupa sempre quatro.
- **Quem mora com quem** (as contas são do original):
  - gente demais, um Ultimate ou Mega num cercado pequeno e um medroso sozinho: o estresse sobe;
  - companhia: o vínculo sobe, mais com a mesma espécie ou família, menos com o oposto;
  - um doente ao lado contagia;
  - um cercado de que a família gosta tira estresse.
- **Zoo e Ranch** alimentam, com a comida do estoque, e não deixam sujeira.
- **Ficha:** a linha Casa diz o cercado e o que incomoda.
- **Campo:** cada cercado tem chão da sua cor, cerca e placa, e cada Digimon anda no seu. A câmera recuou para mostrar o
  terreno inteiro. Com `--offline` e `--oracle` ela fica onde estava.
- **Save v8**, com a migração da v7: tudo fica no terreno e todos moram na Sala de Espera.

## Diferenças do original

- O terreno é uma conta de células, sem o quebra-cabeça das formas.
- Depois de uma luta, cada um volta para casa; a noite não multiplica o vínculo por 12.
- As reações à toa têm ritmo fixo, a média do que se mediu, em vez de sorteio.
- Limpar limpa o cercado inteiro.

## Como é conferido

- `ctest --preset dev -R remake_core_cages`: as regras.
- `python3 -I remake/tools/care_probe.py --check --only cages`: lotação, solidão, aperto e gosto no original (também em
  `remake_care_facts`). Contágio, companhia e a noite vêm da leitura do código, sem sonda.
- `remake_godot`: a ponte (`test_cage_core`), as telas (`test_cage_menu`, `test_shop_menu`) e o campo (`test_farm_plots`).
- `remake_cage_acceptance` (com janela): só com o controle, comprar um cercado sem espaço, guardar outro, pôr o novo,
  pegar a doença do vizinho, separar os dois, fechar e abrir.
- `remake_cage_shots` (com janela e ROM): seis imagens em `build/cages/shots/`.
