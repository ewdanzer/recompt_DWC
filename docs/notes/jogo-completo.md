# O jogo além da primeira batalha: o que foi percorrido

O M7 parou no fim da primeira batalha. Aqui está o que veio depois (2026-12-21): o jogo inteiro no port, do tutorial aos
créditos, à procura de travamentos, quedas e código não traduzido. Saves, capturas e gravações ficam em `build/` (fora do git).

## Defeito achado e corrigido

**Ganhar qualquer título congelava o jogo** numa tela preta. No melonDS, aparece a medalha. Eram duas falhas encadeadas do núcleo:

1. **Recompilador.** A cena da medalha (`ov008:0x0211681C`) é uma corrotina feita com `setjmp`/`longjmp`, a única do jogo.
   A volta ao meio da função não tinha entrada recompilada. Correção: `UPSTREAM.md`, item 15.
2. **Runtime.** O endereço dessa volta coincide com o começo de uma função do `ov000`. Ela rodava mesmo com o `ov008` na
   memória, e a cena recomeçava a cada frame. Correção: item 16.

| Teste | Antes | Agora |
|---|---|---|
| `difftest.py --only resume` (corrotina escrita para o teste, contra o Unicorn) | 0 de 30 | 300 de 300 |
| `ctest --preset dev -R runtime_overlays` (dois overlays inventados no mesmo endereço) | roda a função errada | passa |
| `ctest --preset dev -R dwc_native_title` (vence o primeiro título no jogo) | o programa cai ao entregar a medalha, com o módulo antigo e o runtime novo | passa |

## O que foi percorrido no port

Nenhuma linha abaixo teve queda, travamento ou instrução interpretada, fora o defeito acima.

| O quê | Como | Comparado com o melonDS |
|---|---|---|
| Menus da base: Help, Database, loja, Cage Edit, agenda, Tamer, lista de Digimon, calendário | roteiro | sim; só muda a fase de animações |
| Título "Ace of Spring", com a medalha e o prêmio | roteiro | sim; mesmas telas e save igual |
| Títulos "Bit Agent" (3 contra 3) e "Small Challenger", subida de rank | ao vivo | não |
| Password Battle com duas senhas válidas | roteiro | sim; menus idênticos e save igual |
| Eliminatórias do campeonato (3 lutas) | ao vivo | não |
| Campeonato (5 lutas), "Congratulations!", créditos e ChampTamer | roteiro | sim; os 7 quadros conferidos do final (4 do vencedor, 3 dos créditos) são **idênticos**, com 19 a 22 frames de defasagem, e o save é igual |
| Os 12 mapas de caça, com toques ao acaso | ao vivo, 160 a 200 ações por mapa | não |
| Quatro anos de jogo, dia a dia | robô, 130 dias seguidos | não |
| Partidas ao acaso | 34 de 40 mil frames, 6 de 1,3 milhão e 12 de 60 mil com tudo aberto | não |

- **Atalhos usados para explorar:** a força, a fome e a saúde dos Digimon, a data e a classificação no campeonato foram
  escritas na memória (`tools/player.py`). O campeonato comparado com o melonDS partiu de um save preparado assim; dali
  em diante, só toques. Ninguém jogou os quatro anos vencendo de verdade.
- **Partidas ao acaso não conferem o resultado.** Elas só mostram que nada cai, para ou passa ao interpretador. As 34
  primeiras e as 6 longas rodaram antes da correção.

## Cobertura

Contada por um módulo instrumentado (`build/cov/`): funções em que se entrou ao menos uma vez.

- No total, 5 975 de 10 282. Sem o `ov009` (rede) e a ITCM, **5 478 de 6 939 (79%)**.
- Os 21 overlays com código foram abertos; o `ov020` está vazio.
- **Mais baixos:** `ov009`, 490 de 3 080 (rede: só os menus e os erros sem internet); `ov000` (caça), 427 de 702;
  `main`, 3 310 de 4 248. A ITCM aparece com 7 de 263 porque o decodificador de vídeo roda como um bloco só.

## O que falta

- Luta e troca entre dois consoles, e o Wi-Fi com servidor.
- O desafio do "President" depois dos créditos, e os títulos das outras estações.
- As funções nunca chamadas podem esconder outro caso como o da medalha. O recompilador lista as corrotinas que
  reconhece, e um salto sem destino recompilado agora vai para o interpretador e aparece no log.
