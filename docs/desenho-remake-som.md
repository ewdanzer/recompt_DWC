# Som e música no remake — desenho

O remake é mudo. Esta frente dá a ele a música e os efeitos do original, tirados da ROM do jogador. Fatos do original:
`docs/rom-facts.md`, "Som". Roteiro: `docs/plano-remake-hd2d.md`, "Som".

## Por quê

Sem som, um golpe, um Digimon doente ou um título ganho não têm peso, e metade da memória do jogo é a música.

**Metas:** a música certa em cada tela, com laço sem emenda; efeitos em menus, cuidado, caça e luta; volumes que o jogador
muda e que ficam guardados; trocar a trilha por pacote. **Fora:** vozes, som ambiente por hora do dia, música reativa, o resto das
opções (frente "conforto"). **O que seria um fracasso:** o jogo não abrir por falta de som, um travamento ao trocar de tela, ou
um efeito repetido até cansar.

## Abordagens

1. Tocar a sequência ao vivo na extensão: sem arquivos, mas não funciona no navegador sem *threads* (roteiro).
2. **Gravar no primeiro uso (escolhida).** O `remake-extract` toca cada sequência uma vez e grava o áudio com os pontos do laço.
   A Godot toca como qualquer som, e um pacote troca o arquivo pelo ID.
3. Gravar a saída do port ou do melonDS: exato, mas exigiria jogar até cada música e traz os efeitos por cima.

## O extrator (`remake/rom/`)

| Decisão | Origem |
|---|---|
| Tempo, envelope, volume, pan, vibrato e afinação do tocador do ARM7 | original |
| Saída a 32 768 Hz, estéreo | original (o misturador do DS) |
| Interpolação linear entre amostras e volume sem os degraus do hardware | inventado: menos chiado; o timbre é o mesmo |
| Laço: grava até o fim da primeira volta mais uma sobra de 4 s, e o laço começa depois dessa sobra | inventado: as notas que atravessam a volta soam no começo dela |
| 20 ms de fusão no fim do laço | inventado: a volta cai entre dois passos do tocador |
| Arquivos em QOA, o formato comprimido que a Godot lê; efeitos em um canal | inventado: 5× menor que WAV |

`remake-extract <rom> <dir> --audio` grava `audio/<ID>.qoa` e `audio/index.json`: por ID, arquivo, frequência, laço; e as tabelas
do original: música por arena e portão, sons de cada golpe. É à parte da camada base: quem só precisa dela não espera pelo
som. IDs: os nomes do SDAT (`SEQ_N_05`, `UI_SE_005_1`, `STRM_BATTLE_081_3`).

## O jogo (`Sound`, um autoload)

- A primeira tela pede o som em outra linha de execução; o jogo segue mudo até ele ficar pronto e então a música da tela entra.
- **Música:** cada tela diz a sua; pedir a que já toca não a recomeça. Troca com fusão de 0,5 s (inventado). A luta e a caça deixam
  a música da fazenda para trás; ao voltar, ela recomeça.
- **Efeitos:** até 12 ao mesmo tempo; o mesmo efeito não repete em menos de 60 ms (inventado: a luta acelerada não vira ruído).
  Pular a luta não toca nenhum.
- **Volumes:** geral, música e efeitos, de 0 a 100%, e mudo (tecla M), em `user://settings.cfg`. A tela **Opções** abre no título.
- **Pacotes:** `music/<ID>.ogg`, com os IDs no campo novo `music` do `pack.json`; a música do pacote repete inteira.

## Que som onde

| Momento | Som | Origem |
|---|---|---|
| Título; fazenda; loja; menu de lutas; escolha do portão; Digimon da caça | a música da cena | original |
| Caça; luta (título, livre, campeonato, treino); resultado | por portão; por arena; ganhou ou perdeu | original |
| Luta da caça | a música 10, a da luta do tutorial | inventado |
| Vencedor do campeonato | 16 | original |
| Focar, confirmar, voltar, recusar | `UI_015_2`, `UI_005_1`, `UI_005_2`, `UI_026_2` | arquivo original; o papel é inventado |
| Golpe e acerto; sem efeito; queda | tabelas do golpe | original |
| Comer, limpar, treinar, remédio, evoluir, ganhar medalha, comprar, tiro, scan | efeitos dos mesmos arquivos | arquivo original; o momento é inventado onde não foi visto |

## Se algo falta

Sem ROM, sem extrator, disco cheio ou arquivo estragado: o jogo fica mudo, diz uma vez nas Opções por quê, e nada mais muda. Um pacote com
som que não abre cai no da ROM.
