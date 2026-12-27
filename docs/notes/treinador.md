# O treinador da rotina no remake

Desenho: docs/desenho-remake-treinador.md. O núcleo está em `remake/core/routine.{hpp,cpp}`, com as outras máquinas.

## O que faz

- **Loja, aba Fazenda:** o Treinador, com três níveis (10:00; 16:00; 20:00).
- **Ficha, Treinar:** "Treinar aqui todo dia" marca o cercado daquele Digimon; o botão diz por que uma sessão espera.
- **A sessão** é o treino do painel, com os mesmos sorteios e custos. Pula quem não pode treinar, quem tem saciedade 0 e quem
  tem estresse 50 ou mais. Com cansaço 30 ou mais, o Digimon descansa em vez de treinar (−5).
- **Fora da fazenda:** as sessões perdidas viram uma, na volta.
- **Save v12**, com a migração da v11: sem treinador e sem planos.

## Como é conferido

- `ctest --preset dev -R "remake_core_(routine|save)"`: a sessão igual à feita à mão, quem é pulado, a volta e o save.
- `remake_godot` (`test_routine`): a loja, o botão do painel, o aviso.

## Ficou de fora

Escolher horas; planos de vários cercados; parar numa meta; desenhar o Treinador no campo.
