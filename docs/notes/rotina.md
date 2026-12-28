# A rotina de cuidado no remake

Desenho: docs/desenho-remake-rotina.md. O núcleo está em `remake/core/routine.{hpp,cpp}`.

## O que faz

- **Loja, aba Fazenda, "Rotina da fazenda":** o Alimentador e a Limpeza, com três níveis cada. O texto diz as horas das
  rondas do próximo nível.
- **Rondas:** 08:00 no nível 1, também 18:00 no 2 e também 13:00 no 3. A limpeza vem antes da comida.
- **Alimentador:** uma porção do estoque para quem tem lugar para 2 pontos ou mais e nada no chão. Sem comida, a fazenda avisa.
- **Limpeza:** a sujeira e a comida estragada de todos os cercados.
- **Fora da fazenda:** a ronda perdida durante uma luta ou caça é feita na volta, uma só.
- **Pular** não para mais pela sujeira quando há Limpeza.
- **Pausar:** na linha da máquina, esquerda pausa e direita liga; o nível fica (save v13, `routine.off`).
- **No campo:** as máquinas compradas ficam ao lado do celeiro, com uma luz por nível, apagadas em pausa.
- **Save v11**, com a migração da v10: sem máquinas.

## Como é conferido

- `ctest --preset dev -R "remake_core_(routine|save)"`: as compras, as rondas, a volta da luta e o save.
- `remake_godot` (`test_farm_machines`) e `remake_cage_shots`: as máquinas no campo.
- `remake_godot` (`test_routine`): a ponte, a loja, o aviso e o Pular.

## Ficou de fora

Máquinas por cercado; comprar comida sozinho; as máquinas se mexerem na hora da ronda.
