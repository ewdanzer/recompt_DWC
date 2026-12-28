# Remake HD-2D de *Digimon World Championship*

Desenho aprovado em 2026-12-21, com três ajustes: Forward+ nativo primeiro (seções 7 e 11), o tempo e o cuidado
básico como primeiro sistema do núcleo depois da fatia, e o esquema de dados e o save logo em seguida (seção 15).
O plano da fatia vertical está na seção 15.

## 1. Intenção

Um **jogo novo com a alma do DWC**, com cara de 2027 e **publicado para todos**. A alma é a do bichinho virtual:
cuidar de vários Digimon numa base, treiná-los, vê-los evoluir, envelhecer e renascer, e levá-los a títulos e ao
campeonato do ciclo de quatro anos. Todo o resto pode mudar.

O port recompilado deixa de ser o jogo e passa a ser o **gabarito**: ele diz como cada regra original funciona, e os
testes provam que o remake a reproduz quando ela for mantida. A ROM de cada jogador fornece sprites, sons, textos e
tabelas, extraídos na máquina dele.

**Sucesso**: um jogador abre o remake, aponta a própria ROM e, em menos de um minuto, cuida de um Digimon numa
fazenda HD-2D em tela única 16:9, com controle, e reconhece o DWC sem sentir que está num emulador.

### Metas

- Tela única 16:9 em alta resolução; controle, teclado e mouse; nenhuma mecânica de toque.
- Visual HD-2D: sprites nítidos num mundo 3D com luz dinâmica, dia e noite, sombras, desfoque *tilt-shift*, bloom e partículas.
- Interface de jogo comercial.
- Mecânicas modernizadas (seção 5) e conteúdo expandido por dados externos (seção 10).
- **Nativo primeiro**: Linux e Steam Deck, depois Windows. O navegador só se a prova do marco M0 passar, e sem
  rebaixar o visual nativo por causa dele.

### Fora de escopo (por enquanto)

- Jogo online, Wi-Fi e luta entre consoles.
- Celular e tablet.
- Reproduzir o DS exatamente: isso o port já faz.

### Anti-metas: o remake falhou se…

- precisar do código da ROM para rodar a versão publicada;
- virar um RPG ou um jogo de ação genérico, sem cuidado diário nem ciclo de vida;
- o repositório ou um lançamento levar qualquer dado do jogo ou arte de personagem da Bandai;
- a interface parecer a de um emulador (duas telas, *pixels* esticados, menus de 256×192 ampliados).

## 2. Restrições

- **Distribuição.** O repositório e os lançamentos levam só código e arte original feita para o remake. Tudo o que
  vem da ROM é extraído na máquina do jogador, no primeiro uso, para a pasta de dados do usuário. As regras do
  `CLAUDE.md` continuam valendo: nada de `rom/ extract/ build/ golden/` no git, guarda antes de cada commit.
- **Arte dos Digimon.** Os sprites HD dos Digimon originais são gerados na máquina do jogador a partir da própria
  ROM, ou vêm de **pacotes** distribuídos por terceiros. O remake só sabe carregá-los pelo ID da espécie. Os Digimon
  que não estão no jogo só ganham imagem por pacotes. Os dados deles (atributos, evoluções, golpes) podem ir em JSON
  no repositório: é o risco já aceito ao abrir o projeto.
- **Licença.** GPL-3.0-or-later. Godot e godot-cpp são MIT, compatíveis.
- **Determinismo.** O núcleo de regras não lê relógio nem sorteio do sistema: recebe tempo e semente. É isso que
  permite comparar com o original e repetir partidas.
- **Mudanças em `engine/ntr/`** continuam exigindo entrada em `engine/ntr/UPSTREAM.md`.

## 3. O que a auditoria da base mostrou

| Parte | O que existe | Peso para o remake |
|---|---|---|
| Código | 10 287 funções recompiladas, 0 instruções interpretadas na rota de 38 400 quadros; o jogo inteiro percorrido até os créditos | Gabarito executável de qualquer regra |
| Digimon | 224 conjuntos de sprites, um por espécie (`digimon/eNNN_nome_{main,sub}`), em células animadas (NCGR, NCLR, NCER, NANR), um para cada tela do DS. A lista oficial tem 216 obtíveis | A arte mais barata de refazer |
| Cenários | Fazenda, mapas de caça (`field_hm…`) e arenas (`field_bm…`) são fundos 2D em blocos | O mundo 3D HD-2D tem de ser **construído do zero**: o maior custo de arte |
| 3D | 33 modelos: efeitos (clima, buffs, impactos), o globo da caça e o cubo do menu | Referência visual só |
| Som | `sound_data.sdat` (6,5 MB): sequências, bancos e ondas tocados pelo ARM7 | Precisa de um tocador de SSEQ nosso |
| Vídeo | 2 vídeos Actimagine VX (abertura) | Descartados |
| Conhecido | Ficha do Digimon (`0x1D4` bytes), tabela de espécies (`0x84` bytes por espécie em `arm9:0x020C1978`), relógio e estações, regras de fome e doença, campeonato, sorteio, cenas e overlays, regras do laço da caça (`docs/rom-facts.md`) | O começo do mapa das regras |
| Desconhecido | Fórmulas da batalha (`ov019`), requisitos de evolução, crescimento por treino, tempo de vida | Engenharia reversa por sistema, com o gabarito |

O jogo original, pela documentação pública ([Wikimon](https://www.wikimon.net/Digimon_Championship)): volta às raízes
do bichinho virtual (alimentar, limpar, lutar), com vários Digimon ao mesmo tempo; não mostra os números da
evolução; Digimon que passam do tempo de vida voltam a ovo, e essas voltas contam nos requisitos ocultos de
evolução; a caça acontece por portões num globo, com a corda (D-Rope), armadilhas, tiros, bombas e fios; as lutas
são automáticas, em terceira pessoa; títulos em dias certos dão medalhas e rank; o campeonato acontece a cada quatro
anos do jogo.

**Regras e desenho estão misturados no código recompilado**: as mesmas funções calculam e escrevem direto na
memória de vídeo do DS. Não há uma camada de regras pronta para separar. É por isso que o remake reescreve as regras
num núcleo próprio e usa o original como gabarito.

## 4. Fronteira entre regras e apresentação

### O que se aproveita do jogo recompilado

Nada dele roda na versão publicada. Ele entra de duas formas:

| Como | O quê |
|---|---|
| **Gabarito** (testes que comparam o núcleo com o original) | Relógio e calendário (1 440 min por dia, 8 dias por estação, 4 estações por ano), fome (docs/rom-facts.md, "Cuidado na base"), doença e "à beira da morte", tempo de vida e volta a ovo, crescimento por treino, requisitos de evolução, simulação da batalha automática, calendário de títulos e regras do campeonato |
| **Dados** (extraídos da ROM no primeiro uso) | Tabela de espécies, golpes, requisitos de evolução, textos em inglês, sprites, sons |

### O que é descartado ou reescrito

| Do DS | No remake |
|---|---|
| Duas telas de 256×192 | Uma tela 16:9, interface própria |
| Laço desenhado com a caneta, cubo que gira com a caneta, listas arrastadas | Seção 9, "Fim do toque" |
| 224 espécies fixas; save com campos curtos (HP até 8 191, atributos até 511) | Listas sem limite, IDs em texto, save novo e versionado |
| Desenho do NitroSystem (células, OAM, fundos em blocos) | Cena 3D da Godot |
| Wi-Fi da Nintendo, senhas de luta | Códigos de time em texto (seção 5); online fica fora |
| Vídeos VX | Cenas no próprio motor |

### Como as partes se falam

```
 Godot (apresentação)                     núcleo C++ (regras)              ROM do jogador
 ┌──────────────────────┐  comandos   ┌──────────────────────┐   dados   ┌──────────────┐
 │ cenas HD-2D, UI,     │ ──────────► │ Sim: fazenda, cuidado,│ ◄──────── │ extrator     │
 │ entrada, som         │ ◄────────── │ treino, evolução,     │           │ (1º uso)     │
 └──────────────────────┘  estado +   │ batalha, calendário   │           └──────────────┘
                           eventos    └──────────────────────┘
                                               ▲ testes comparam
                                      ┌──────────────────────┐
                                      │ jogo recompilado     │  só no desenvolvimento
                                      │ (ntr-runtime)        │  (ROM de quem desenvolve)
                                      └──────────────────────┘
```

- O núcleo expõe `step(minutos)`, comandos (alimentar, treinar, montar time, lutar…) e devolve um retrato do estado
  e uma lista de eventos ("evoluiu", "adoeceu", "venceu"). A apresentação nunca muda o estado por conta própria.
- **Na fatia vertical**, como você pediu, o estado vem do jogo recompilado rodando por baixo, sem tela (ponte
  `OracleBridge`, só em builds de desenvolvimento). Depois, cada sistema passa para o núcleo, um de cada vez, com o
  teste contra o original provando a troca. É a mesma ponte que alimenta os testes.

## 5. Game design: o que muda

As propostas abaixo são minhas, para você cortar ou trocar. P1 entra cedo; P2 e P3 depois.

### O que fica, porque é a alma

- Cuidar de vários Digimon ao mesmo tempo numa base, com fome, sujeira, doença e humor.
- Evolução com mistério, e a **volta a ovo** fazendo parte do caminho.
- Tempo de vida, morte e renascimento como Digitama.
- Caçar para recrutar Digimon selvagens em portões pelo mundo.
- **Lutas automáticas**: o tamer prepara (time, treino, estratégia), o Digimon luta.
- O ciclo de quatro anos, com títulos por estação e o campeonato.

### O que sai ou fica mais simples

| No DS | Proposta | Prioridade |
|---|---|---|
| Laçar desenhando um círculo com a caneta | Captura com mira e tensão da corda: travar no alvo, segurar o gatilho, soltar no tempo certo. Armadilhas, tiro, bomba e fio num menu radial | P1 |
| Evolução sem nenhuma pista | **Guia de evolução** (como em *Cyber Sleuth*): a árvore mostra os caminhos já vistos e revela os requisitos aos poucos (ao evoluir uma vez ou pesquisando no Database). Mantém o mistério sem obrigar a ler um guia na internet | P1 |
| Números escondidos | Atributos visíveis, com previsão do que um treino vai render | P1 |
| Limpar tocando em cada sujeira, alimentar um por um | Rotina de cuidado: alimentador e limpeza que se compram e melhoram; o cuidado manual continua dando bônus. Os "erros de cuidado" continuam existindo, com menos microgestão | P2 |
| Relógio que corre sempre na mesma velocidade | Velocidade ajustável, pausa nos menus, pular até o próximo evento | P1 |
| Cubo e menus de toque | Base com abas (L/R), cursor que lembra a posição | P1 |
| Morte que apaga tudo | Herança no renascimento (como em *Next Order* e *Cyber Sleuth*): o ovo herda parte dos atributos e um golpe | P2 |
| Senhas de luta | Códigos de time em texto, para lutar contra o time de um amigo sem servidor | P3 |

### O que entra, inspirado nos jogos novos

- **Ordens na luta automática** (como o *order power* de *Next Order*): um medidor que enche durante a luta e
  permite poucas ordens (focar um alvo, usar o golpe forte, recuar, animar). Luta em 2× e 4×, pular e rever. P1.
- **Disciplina e vínculo** (*Next Order*): pesam em quanto o Digimon obedece às ordens. P2.
- **Personalidade que puxa a evolução** (como o carma de *Survive*): o jeito de cuidar e lutar desloca o Digimon
  num eixo que abre ramos diferentes. P2.
- **Fazenda que cresce** (as ilhas de *Cyber Sleuth*, a cidade de *Next Order*): instalações de treino que se
  constroem e treinam os Digimon enquanto você caça. P2.
- **Evolução por fusão** (DNA de *Cyber Sleuth*) para parte das espécies novas. P3.
- Qualidade de vida: salvamento automático, vários espaços de save, revanche imediata, controles remapeáveis,
  tamanho de texto e opções para daltônicos. P1.

## 6. Abordagens consideradas

| Caminho | Prós | Contras | Decisão |
|---|---|---|---|
| **Godot 4 + núcleo C++ como GDExtension** | Editor de cenas; luz, sombras, desfoque, bloom e partículas prontos; interface com tema; exporta para Linux, Windows, macOS e navegador; MIT | Dependência grande; no navegador, o motor pesa ~8 MB compactados; no navegador, a extensão precisa de build própria para a web (provada no M0) | **Escolhido** |
| Renderizador próprio em C++ sobre o SDL3 atual, com RmlUi | Controle total, uma linguagem só, site leve | Escrever e manter tudo o que a Godot já tem, inclusive um editor de cenas; iteração visual lenta | Descartado |
| Unity, Unreal | Motores maduros | Licenças incompatíveis com a GPL-3 | Descartado |
| Bevy, raylib | Livres | Sem editor (Bevy); baixo nível demais para HD-2D (raylib) | Descartado |

**Quem decidiu**: você escolheu o jogo novo com a alma do DWC e delegou a escolha do motor; a Godot é escolha minha,
porque o HD-2D é quase todo conteúdo e ajuste fino de luz, cenário e menus, e é aí que um editor vale mais. Com as
regras no núcleo C++, trocar de motor um dia não obriga a reescrever o jogo.

## 7. Arquitetura

### Versões

- **Godot 4.8-stable** (2026-12-10) e **godot-cpp 10.0.1** (2026-12-14). Conferir no M0 qual versão da API da Godot
  o godot-cpp 10 tem como alvo.
- Renderizador **Forward+** (Vulkan), no Linux e no Steam Deck primeiro. Os shaders do HD-2D usam o que o Forward+
  oferece, sem se limitar ao WebGL 2. No navegador só existe o **Compatibility** (WebGL 2): se o M0 provar que a web
  é viável, ela ganha depois versões reduzidas dos efeitos, sem mexer nas do nativo.

### Pastas

| Pasta | O que é |
|---|---|
| `remake/core/` | Biblioteca C++20 sem dependência da Godot: modelo (espécie, golpe, Digimon, fazenda, calendário), sistemas, sorteio determinístico, save. Testes no `ctest` |
| `remake/rom/` | Extrator em C++: lê e confere a ROM (reaproveita `src/game/known_rom.cpp`), o NitroFS e os formatos (NCGR, NCLR, NCER, NANR, SDAT, textos), e grava atlas PNG, JSON de animação, sons e tabelas na pasta de dados do usuário |
| `remake/gdext/` | Extensão: expõe núcleo, extrator e tocador de som à Godot. Nos builds de desenvolvimento, também a `OracleBridge` (ntr-runtime + `libydie_game.so` de quem desenvolve) |
| `remake/game/` | Projeto Godot: cenas, shaders, interface, mapa de entrada e a arte original do remake |
| `remake/packs/` | Formato e ferramentas dos pacotes de arte; nenhum pacote no git |

- O núcleo e a extensão entram no CMake atual. O projeto Godot é exportado com `godot --headless --export-release`.
- **Navegador**: o M0 provou que a extensão carrega numa exportação web de uma *thread* da Godot 4.8 servida sem
  cabeçalhos de isolamento, como no GitHub Pages, no Chromium e no Firefox, com ou sem PWA
  (docs/notes/remake-web.md). Decisão: GDExtension também na web, sem módulo de motor próprio, com o Emscripten
  fixado na versão dos modelos da Godot (6.0.12 na 4.8). O motor com extensões pesa cerca de 10 MB com gzip.

### Som

O SDAT tem sequências (SSEQ), bancos de instrumentos (SBNK) e ondas (SWAR). O núcleo ganha um **tocador de SSEQ**
que, no primeiro uso, grava cada música em áudio com pontos de laço, guardado na pasta de dados. Na Godot, toca como
áudio comum. Gerar som em tempo real não funciona no navegador sem *threads* (a mesma documentação), por isso o
caminho único é gravar antes. Pacotes de trilha remasterizada usam o mesmo ID de música.

## 8. Interface

- **Controles da própria Godot** (`Control`, `Theme`), não RmlUi. Se o caminho fosse o renderizador próprio, a
  escolha seria RmlUi (HTML e CSS para menus, navegação por controle); Dear ImGui só para painéis de depuração;
  Nuklear não tem cara de jogo comercial.
- Controle primeiro: vizinhos de foco em toda tela, mouse e teclado funcionando também.
- Fontes próprias, com licença OFL, em vez das NFTR do DS. Textos da interface em pt e en no repositório; textos do
  jogo (nomes, descrições) em inglês, extraídos da ROM. Traduções desses textos só como pacote.

## 9. Arte, sprites e fim do toque

### Da ROM ao sprite

1. O extrator decodifica cada espécie: blocos (NCGR), paleta (NCLR), montagem das células (NCER) e sequências
   (NANR). Sai um atlas PNG e um JSON com quadros, deslocamentos e durações. Qual das duas versões (`main` ou
   `sub`) serve melhor ao billboard é conferido no M1.
2. Escolha da imagem, nesta ordem: **pacote HD** → **ampliação local** → **original ampliado em múltiplo inteiro**.
3. A ampliação local roda na máquina do jogador, com um ampliador próprio para *pixel art* (família xBRZ/ScaleFX),
   sem serviço externo. Ferramentas que usam APIs ou modelos externos ficam em `remake/packs/tools/`, para quem
   **cria** pacotes; o que elas geram nunca entra no git.

### Pacote de arte

```
pacote/
  pack.json                 nome, versão, autor, licença, lista de espécies
  species/<id>/albedo.png   atlas da espécie
  species/<id>/anim.json    quadros (o mesmo formato do extrator)
  species/<id>/normal.png   opcional: mapa de normais (luz no sprite)
  species/<id>/emissive.png opcional: partes que brilham
```

O `<id>` é o ID em texto da espécie (seção 10). Um pacote pode cobrir só algumas espécies.

### Sprite no mundo 3D

- `AnimatedSprite3D` com billboard só no eixo Y, filtro *nearest*, sem *mipmap*, recorte por alfa.
- Escala fixa: um texel do sprite ocupa sempre o mesmo número de *pixels* na câmera de referência, para não tremer.
- Sombra projetada pelo próprio sprite; se ela deformar com a câmera, uma silhueta de sombra separada virada para
  a luz. Decidido no M2.
- Normais e emissivo opcionais, vindos do pacote.

### Cenários

Arte 3D **original** do remake, no estilo HD-2D: geometria simples com texturas em *pixel art*. Para começar,
blocos e kits CC0; os fundos da ROM servem só de referência, na máquina de quem desenvolve.

### Fim do toque

| Toque no DS | No remake |
|---|---|
| Laçar desenhando um círculo | Mira e tensão da corda (seção 5) |
| Tocar num Digimon | Cursor com troca de alvo nos botões de ombro; clique com o mouse |
| Arrastar listas | Direcional e analógico; roda do mouse |
| Girar o cubo do menu | Abas com L/R |
| Puxar o Digimon laçado | Analógico na direção contrária, com vibração |
| Itens da caça (armadilha, tiro, bomba, fio) | Menu radial |

## 10. Mais Digimon e tabelas externas

- **Camadas de dados**, cada uma sobrepondo a anterior:
  1. `base`: extraída da ROM no primeiro uso (espécies, golpes, requisitos de evolução, textos), na pasta de dados;
  2. `remake`: no repositório, em JSON: espécies novas, linhas de evolução, golpes, balanceamento;
  3. pacotes de arte.
- **IDs em texto** (`agumon`), com o índice original guardado só para o extrator e os testes. O save guarda IDs em
  texto: o limite de 224 deixa de existir.
- **Esquemas** com validação: `species`, `moves`, `evolutions` (requisitos numa linguagem pequena: lutas contra um
  tipo, voltas a ovo, atributo mínimo, idade, personalidade), `titles`, `gates`.
- **Testes do grafo**: toda espécie alcançável, nenhum beco sem saída involuntário, nenhum requisito impossível.
- "Mover as tabelas do `arm9.bin`" vira **extrair**: o original fica intocado, e quem lê as tabelas é o núcleo.

## 11. Efeitos HD-2D obrigatórios

| Efeito | Como |
|---|---|
| Luz direcional de sol e lua, dia e noite | `DirectionalLight3D` cuja direção e cor seguem a hora do calendário do núcleo; céu e luz ambiente por curvas |
| Sombras | Sombras direcionais suaves; sombras dos sprites (seção 9) |
| *Tilt-shift* | Shader de tela próprio, no Forward+: desfoque por faixa vertical da tela combinado com a profundidade, ajustável por cena |
| Bloom | *Glow* do `WorldEnvironment`, com limiar em HDR |
| Partículas | `GPUParticles3D` com partículas em *pixel art*: folhas, poeira, vaga-lumes à noite, chuva e neve |
| Luzes pontuais | Lâmpadas da fazenda à noite; partes emissivas dos sprites |
| Cor por hora do dia | Ajuste de cor (LUT) por faixa de horário, vinheta leve |
| Nitidez | Sprites em escala inteira, sem TAA sobre eles |

**Metas de desempenho**: 1080p a 60 quadros por segundo em placa de vídeo integrada; 800p a 60 no Steam Deck.

## 12. Fatia vertical

O plano com marcos verificáveis está na seção 15. O que a fatia contém:

- **Uma área**: a fazenda (base), porque o cuidado e o relógio são a alma e porque é a cena mais fácil de manter
  rodando no jogo recompilado por baixo.
- **Um Digimon** com sprite HD (ampliação local da ROM de quem desenvolve).
- Dia e noite, sombras, *tilt-shift*, bloom e partículas.
- **Um menu modernizado**: a ficha do Digimon (atributos, fome, saúde, idade).
- Tela única 16:9, controle, teclado e mouse.
- O estado vem do **jogo recompilado** (`OracleBridge`): espécie, atributos, fome e relógio são os da memória do
  original, que corre por baixo sem tela. Ele chega à base pelo roteiro que já existe
  (`tests/scenarios/boot_to_hub.txt`), e o Digimon da fatia é o que estiver lá.
- Na fatia, o menu só **mostra**: dar ordens ao original exigiria dirigir os menus dele. Comandos de verdade chegam
  quando o cuidado passar para o núcleo, logo depois da fatia.
- Só nativo, em Linux, no Forward+. O navegador é provado à parte, no M0.
- Por isso a fatia é **build de desenvolvimento**: leva o `libydie_game.so` de quem desenvolve e nunca é publicada.
- O port atual (`dwc-native` e o site) continua como está; o remake vive em `remake/`, ao lado.

## 13. Riscos

| Risco | Efeito | Resposta |
|---|---|---|
| Extensão nativa no navegador | Sem versão web | Provado no M0 (docs/notes/remake-web.md); falta fixar o Emscripten 6.0.12 |
| Volume de arte (cenários 3D, sprites das espécies novas) | Remake parado esperando arte | Começar com blocos e kits CC0; pacotes da comunidade |
| Engenharia reversa da batalha e da evolução | Regras diferentes do original | Gabarito executável e testes por sistema |
| Pedido de remoção pela Bandai | Repositório fora do ar | Nada da Bandai no repositório; risco já aceito |
| Fidelidade do tocador de SSEQ | Música soando diferente | Comparar com a gravação do melonDS (`--audio-out`) |
| Escopo crescendo | Nada fica pronto | Fatia primeiro; P2 e P3 só depois dela |

## 14. Decisões

- **Suas:** publicar para todos; jogo novo com a alma do DWC; a fatia com a lógica recompilada controlando o estado.
- **Minhas** (corrija se discordar): Godot 4.8 com núcleo C++; nada do recompilado na versão publicada; a fazenda como
  área da fatia; as prioridades da seção 5; som gravado no primeiro uso; sprites HD por ampliação local ou pacotes.
- **Para quem constrói:** detalhes dos shaders, formato interno do save, organização das cenas Godot, escolha
  do ampliador de *pixel art*.

## 15. Plano da fatia vertical

> **Para quem executa:** use superpowers:executing-plans (ou superpowers:subagent-driven-development), tarefa a
> tarefa. Os passos usam caixas (`- [ ]`).

**Meta:** a fazenda em HD-2D, tela única 16:9, com o Botamon do save em sprite HD, dia e noite, sombras, *tilt-shift*,
bloom, partículas e a ficha do Digimon num menu moderno, tudo comandado pelo jogo recompilado rodando por baixo.

**Arquitetura:** o `dwc-native` roda sem tela num processo à parte, dirigido pelo protocolo `--control`
(`src/app/control.hpp`); um cliente C++ lê dele o estado da fazenda e uma extensão (`OracleBridge`) o entrega à Godot.
Um extrator C++ tira da ROM o sprite e o amplia. A Godot desenha a cena no Forward+.

**Tecnologia:** Godot 4.8-stable, godot-cpp 10.0.1-stable, C++20, CMake, xBRZ (GPL-3.0), Python 3 (só biblioteca padrão) nos testes.

**Desenho:** seções 1 a 14 deste documento.

### Restrições globais

- Godot **4.8-stable** (editor `Godot_v4.8-stable_linux.x86_64.zip`, 67 MB) e godot-cpp **10.0.1-stable** com
  `GODOTCPP_API_VERSION=4.8`. Renderizador **Forward+**; janela 1920×1080; conteúdo sempre em 16:9 (barras quando a
  janela tiver outra proporção).
- C++20 no CMake atual. Testes C++ como executáveis com `CHECK` (o padrão de `engine/ntr/tests/`), registrados no
  `ctest` com nomes `remake_*`. Os que precisam da ROM, do `dwc-native` ou do save da fatia são **pulados** sem eles,
  como os `dwc_native_*`. Os que precisam de tela têm o rótulo `display`.
- Nada derivado da ROM no git. Saídas do extrator vão para `build/` ou para `user://rom_cache/` da Godot.
  `.gitignore` ganha `/remake/game/bin/` e `/remake/game/.godot/`. `python3 -I tools/check_no_game_data.py --staged`
  antes de cada commit.
- **Downloads pedem permissão ao usuário na hora**, com nome, origem e tamanho: o editor da Godot (67 MB), os modelos
  de exportação (1,35 GB, só na tarefa 3), o godot-cpp (código, via FetchContent) e o xBRZ (código).
- Commits: um por marco, só quando o usuário pedir, mensagem em inglês com a linha `Co-Authored-By`.
- A fatia é build de desenvolvimento: nada dela é publicado. Mudança em `engine/ntr/` exige entrada no `UPSTREAM.md`
  (a fatia não deve precisar).

**Fatos usados** (confirmados em 2026-12-21 com `dwc-native --control`; entram em `docs/rom-facts.md` na tarefa 4):

| O quê | Onde |
|---|---|
| Cena atual (3 = base) | `arm9:0x0210CEB0` |
| Minutos desde o começo do ano; minuto do dia = minutos % 1440; ~12,5 quadros por minuto do jogo | `arm9:0x02112518` |
| Estado global: `+0x08` ano, `+0x1574` dinheiro, `+0x1B98` dias | `*arm9:0x02103468` |
| Lista de Digimon: `+0x04` quantidade, `+0x0C` ponteiro para a primeira ficha (o passo entre fichas, com mais de um Digimon, não foi confirmado) | `*arm9:0x0211247C` |
| Ficha (`0x1D4` bytes): `+0x00` espécie, `+0x08` saciedade, `+0x58`…`+0x74` HP, TP, HP máx., TP máx., ataque, defesa, sabedoria, velocidade; `+0x13C` ferido, `+0x140` doente, `+0x144` à beira da morte | |
| Tabela de espécies, `0x84` bytes cada: `+0x00` ponteiro para o nome (`"BOTAMON"`), `+0x04` ponteiro para o nome-base do sprite (`"m007_botamon"`), `+0x0C` estágio (0 Digitama, 1 Baby I, 2 Baby II, 3 Rookie, 4 Champion, 5 Ultimate, 6 Mega) | `arm9:0x020C1978` (estática, no `arm9.bin`) |
| Sprites de uma espécie: `digimon/<base>_main.{nclr,ncbr,ncer,nanr}` e `digimon/<base>_sub.{nclr,ncgr,ncer,nanr}` | NitroFS |
| Save da fatia no quadro 1951 (relógio de teste): espécie 14, `BOTAMON`, `m007_botamon`, estágio 1, saciedade 4, HP 320/320, TP 11/11, ataque 10, defesa 11, sabedoria 11, velocidade 11, minutos 530 | |

### Onde pode falhar sem que as tarefas peçam (Review Focus)

1. **ROM ausente, de outra revisão ou alterada**: o extrator recusa com a mensagem do `check_rom`, sem cair. Teste na tarefa 9.
2. **Clone limpo, sem `dwc-native`, `libydie_game.so` ou save da fatia**: a ponte diz o que falta, e a cena abre
   mesmo assim, com o aviso no HUD. Testes nas tarefas 5, 6 e 11.
3. **Lista com 0 ou com mais de 1 Digimon**: fazenda vazia sem erro; com mais de um, só o primeiro, até o passo entre
   fichas ser confirmado. Testes nas tarefas 4 e 11.
4. **O processo do jogo recompilado morre no meio**: a ponte percebe, mantém o último estado e avisa. Teste na tarefa 5.
5. **Janela que não é 16:9** (ultrawide, 4K): conteúdo em 16:9 com barras, menu inteiro dentro dele. Teste na tarefa 14.

---

### Marco M0 — Godot, godot-cpp e a prova da web

#### Task 1: Godot 4.8 no ambiente

**Arquivos:** criar `tools/setup_godot.sh`; mudar `tools/check_env.sh`, `.gitignore`.
**Produz:** `build/godot/godot` (link para o editor); a variável `GODOT`, se definida, tem precedência.

- [ ] Rodar `bash tools/check_env.sh`: hoje não há linha da Godot.
- [ ] `setup_godot.sh` baixa da release `4.8-stable` do GitHub o zip do editor e o `SHA512-SUMS.txt` para
  `build/godot/`, confere o SHA-512, descompacta e cria o link. **Pedir permissão antes de baixar.**
- [ ] `check_env.sh` imprime `godot: <versão>` a partir de `godot --version`.
- [ ] Rodar `bash tools/check_env.sh`. Esperado: uma linha que começa com `godot: 4.8.stable`.

#### Task 2: Projeto Godot e extensão mínima

**Arquivos:** criar `remake/CMakeLists.txt`, `remake/gdext/{register_types.cpp,remake_info.hpp,remake_info.cpp}`,
`remake/game/project.godot`, `remake/game/dwc_remake.gdextension`, `remake/game/tests/run_tests.gd`,
`remake/game/tests/test_smoke.gd`; mudar `CMakeLists.txt` (opção `YDIE_BUILD_REMAKE`, ligada no preset `dev`) e `.gitignore`.
**Produz:**
- biblioteca `libdwc_remake.so`, copiada depois do build para `remake/game/bin/`;
- classe `RemakeInfo` (`RefCounted`) com `String version() const`, que devolve `"0.1.0"`;
- executor de testes: `godot --headless --path remake/game -s res://tests/run_tests.gd` roda todo
  `res://tests/test_*.gd` (cada um estende `RefCounted`; cada método `test_*` devolve `bool`) e sai com o número de falhas;
- `ctest` `remake_godot`, que roda o executor;
- `project.godot`: `rendering/renderer/rendering_method="forward_plus"`, janela 1920×1080,
  `display/window/stretch/mode="canvas_items"`, `aspect="keep"`, nome `DWC Remake`.

- [ ] Escrever `test_smoke.gd::test_version`: `RemakeInfo.new().version() == "0.1.0"`.
- [ ] Rodar `ctest --preset dev -R remake_godot`. Esperado: FALHA (classe inexistente).
- [ ] godot-cpp por `FetchContent` na tag `10.0.1-stable`, `GODOTCPP_API_VERSION=4.8`; registrar `RemakeInfo`.
- [ ] Rodar de novo. Esperado: PASSA.

#### Task 3: Prova da web (até um dia; não bloqueia as outras)

**Arquivos:** criar `remake/game/export_presets.cfg` (preset Web: *Extensions Support* ligado, *Thread Support*
desligado, PWA ligado com o contorno de isolamento), `remake/web/build_gdext_web.sh`, `docs/notes/remake-web.md`.

- [ ] Baixar os modelos de exportação da 4.8 (**1,35 GB; pedir permissão**). Anotar qual Emscripten eles usam e
  compilar a extensão com essa versão (versões diferentes são a falha mais comum).
- [ ] Exportar uma cena vazia que imprime `RemakeInfo 0.1.0` no console, servir `build/remake-web/` e abrir no
  Chromium e no Firefox com Playwright, como em `web/tests/browser.py`.
- [ ] Esperado para aprovar: a linha `RemakeInfo 0.1.0` no console dos dois navegadores.
- [ ] Registrar o resultado e a decisão em `docs/notes/remake-web.md` e na seção 7: extensão com PWA, núcleo como
  módulo do motor, ou só nativo por enquanto.

**Commit do M0** (quando o usuário pedir).

### Marco M1 — A ponte com o jogo recompilado

#### Task 4: Save da fatia e leitura do estado da fazenda

**Arquivos:** criar `tests/scenarios/continue_to_base.txt` (os três eventos iniciais de `continue_and_save.txt`:
`640 6 START`, `1040 6 TOUCH 128 90`, `1240 6 TOUCH 128 109`), `remake/tools/make_slice_save.sh`,
`remake/oracle/{farm_snapshot.hpp,farm_snapshot.cpp}`, `remake/oracle/tests/test_farm_snapshot.cpp`; mudar
`docs/rom-facts.md` (lista de Digimon e ponteiros da tabela de espécies).
**Produz:**

```cpp
namespace remake::oracle {
struct RamReader {
    virtual ~RamReader() = default;
    virtual std::vector<uint8_t> read(uint32_t address, uint32_t size) = 0;   // main RAM, 0x02000000-0x023FFFFF
};
class DumpReader : public RamReader { public: explicit DumpReader(std::vector<uint8_t> main_ram); /* 4 MB */ };
struct DigimonState {
    uint32_t species, stage, satiety, hp, tp, max_hp, max_tp, attack, defense, wisdom, speed;
    bool injured, sick, near_death;
    std::string name, sprite_base;
};
struct FarmSnapshot { uint64_t frame; uint32_t scene, minutes, year, money, days; std::vector<DigimonState> digimon; };
FarmSnapshot read_farm(RamReader& ram, uint64_t frame);
}
```

`make_slice_save.sh` roda `dwc-native rom/YDIE.nds --headless --input tests/scenarios/new_game_and_save.txt
--exit-after-frames 9400 --save build/dev/remake/slice.sav`.

- [ ] Testes com RAM sintética: quantidade 0 → `digimon` vazio; quantidade 1 com valores plantados → todos os
  campos lidos; quantidade 2 → `digimon.size() == 1` (só o primeiro, por enquanto).
- [ ] Teste contra o original (pulado sem ROM): copiar o save para um arquivo temporário; `dwc-native … --save <cópia>
  --input tests/scenarios/continue_to_base.txt --ram-dump 1951 <dump> --exit-after-frames 1952`; `read_farm` dá os
  valores da tabela de fatos (cena 3, minutos 530, `BOTAMON`, `m007_botamon`, estágio 1, saciedade 4, HP 320/320,
  TP 11/11, 10/11/11/11, sem ferimento nem doença). Os 530 minutos vieram do `--control` "no quadro 1951"; se o
  despejo do quadro 1951 mostrar 529 ou 531, a contagem difere em um quadro: anotar no teste e usar o valor do despejo.
- [ ] Rodar `ctest --preset dev -R remake_farm_snapshot`. Esperado: FALHA.
- [ ] Implementar `read_farm` e `DumpReader`.
- [ ] Rodar de novo. Esperado: PASSA.

#### Task 5: `OracleClient`, o jogo recompilado como processo

**Arquivos:** criar `remake/oracle/{oracle_client.hpp,oracle_client.cpp}`, `remake/oracle/tests/test_oracle_client.cpp`.
**Usa:** `read_farm`, `RamReader` (tarefa 4). **Produz:**

```cpp
struct OracleConfig { std::filesystem::path dwc_native, rom, save, input_script; int speed = 1; };
class OracleClient {
public:
    bool start(const OracleConfig& config, std::string& error);  // dwc-native <rom> --headless --control --save <cópia temporária> --input <script>
    std::optional<FarmSnapshot> latest() const;                   // último estado; seguro entre threads
    void set_speed(int frames_per_tick);                          // 1 a 16
    bool running() const;
    std::string error() const;
    pid_t pid() const;                                            // para os testes
    void stop();                                                  // fecha a entrada, espera o processo; o destrutor chama
};
```

Uma thread de fundo manda `run <speed>` a cada 1/60 s e lê o estado com um `RamReader` sobre o protocolo (`read`).
Processo com `posix_spawn` e pipes. O save original nunca é aberto para escrita.

- [ ] Testes (pulados sem ROM, `dwc-native` ou save): chega à cena 3 em até 10 s, com espécie 14 e nome `BOTAMON`;
  com velocidade 8, os minutos avançam pelo menos 20 em 3 s; o SHA-1 do save original é o mesmo antes e depois.
- [ ] Caminho inexistente para o `dwc-native` → `start` devolve `false`, e o erro cita o caminho.
- [ ] Processo morto com `kill(pid(), SIGKILL)` → `running()` falso em até 1 s, `latest()` mantém o último estado,
  `error()` contém `dwc-native stopped`.
- [ ] Rodar `ctest --preset dev -R remake_oracle_client`. Esperado: FALHA. Implementar. Rodar de novo. Esperado: PASSA.

#### Task 6: `OracleBridge` na Godot

**Arquivos:** criar `remake/gdext/{oracle_bridge.hpp,oracle_bridge.cpp}`, `remake/game/tests/test_oracle_bridge.gd`;
mudar `remake/gdext/register_types.cpp`.
**Usa:** `OracleClient`. **Produz** a classe `OracleBridge` (`Node`):
- propriedades `dwc_native_path`, `rom_path`, `save_path`, `input_script` (`String`) e `speed` (`int`, 1 a 16).
  Os padrões são relativos à raiz do repositório (`build/dev/dwc-native`, `rom/YDIE.nds`,
  `build/dev/remake/slice.sav`, `tests/scenarios/continue_to_base.txt`) e podem ser trocados pelas variáveis
  `DWC_NATIVE`, `DWC_ROM` e `DWC_SLICE_SAVE`;
- métodos `bool start()`, `void stop()`, `Dictionary snapshot()` e `String last_error()`;
- o `snapshot()` devolve as chaves `frame`, `scene`, `minutes`, `minute_of_day`, `year`, `money`, `days` e
  `digimon`, uma `Array` de `Dictionary` com os campos de `DigimonState`. Devolve um dicionário vazio enquanto não
  houver estado;
- sinal `snapshot_updated(Dictionary)`, emitido no `_process` quando o quadro muda.

- [ ] `test_oracle_bridge.gd` (pulado se faltar arquivo): `start()` e, em até 10 s,
  `snapshot()["digimon"][0]["name"] == "BOTAMON"`; com `dwc_native_path` inválido, `start()` falso e
  `last_error()` não vazio.
- [ ] Rodar `ctest --preset dev -R remake_godot`. Esperado: FALHA. Implementar. Rodar de novo. Esperado: PASSA.

**Commit do M1.**

### Marco M2 — O sprite HD de um Digimon

#### Task 7: Tabela de espécies

**Arquivos:** criar `remake/rom/{species_table.hpp,species_table.cpp}`, `remake/rom/tests/test_species_table.cpp`.
**Usa:** `ntr::Rom` (`engine/ntr/common`: `open`, `load_arm9`, `find_file`) e `ydie::check_rom` (`src/game/known_rom.hpp`).
**Produz:**

```cpp
namespace remake::rom {
struct SpeciesEntry { uint32_t index; std::string name, sprite_base; uint32_t stage; };
std::vector<SpeciesEntry> read_species(const ntr::Rom& rom);  // até o ponteiro de nome sair da imagem do ARM9
}
```

- [ ] Testes (precisam da ROM): entrada 0 = `DIGITAMA_0`, `e000_digitama`, estágio 0; entrada 14 = `BOTAMON`,
  `m007_botamon`, 1; entrada 27 = `PYOKOMON`, `m108_pyokomon`, 2; todo `sprite_base` tem
  `digimon/<base>_main.nanr` no NitroFS; são 228 entradas, das quais 224 espécies e 4 `OREMON` (conferido na execução). Se a contagem for outra, parar, anotar o fim real em
  `docs/rom-facts.md` e só então ajustar o teste.
- [ ] Rodar `ctest --preset dev -R remake_species_table`. Esperado: FALHA. Implementar. Rodar de novo. Esperado: PASSA.

#### Task 8: Decodificadores de sprite

**Arquivos:** criar `remake/rom/{nitro_sprite.hpp,nitro_sprite.cpp,png.hpp,png.cpp}`, `remake/rom/extract_main.cpp`
(CLI `remake-extract`, aqui só o comando `cells`), `remake/rom/tests/test_nitro_sprite.cpp`,
`remake/rom/tests/sprite_in_screens.py`, `remake/rom/tests/png_rgb.py` (leitor de PNG só com a biblioteca padrão).
**Produz:**

```cpp
struct Rgba8Image { int width = 0, height = 0; std::vector<uint8_t> rgba; };
struct SpriteFrame { int cell; int duration_frames; };
struct SpriteAnimation { std::vector<SpriteFrame> frames; };
struct SpriteSet { std::vector<Rgba8Image> cells; std::vector<std::array<int, 2>> origins; std::vector<SpriteAnimation> animations; };
SpriteSet decode_sprite(std::span<const uint8_t> nclr, std::span<const uint8_t> chars,  // NCGR ou NCBR
                        std::span<const uint8_t> ncer, std::span<const uint8_t> nanr);
bool write_png_rgba(const std::filesystem::path& path, const Rgba8Image& image, std::string& error);
```

`remake-extract cells <rom> <sprite_base> <dir>` grava cada célula (`main` e `sub`) como PNG. Formatos pelo GBATEK:
- paleta RLCN em BGR555;
- caracteres em 4 ou 8 bpp, em blocos ou em mapa de bits conforme o cabeçalho;
- células RECN: objetos OAM com forma, tamanho, x e y com sinal, bloco, paleta e espelhamento;
- animações RNAN: quadros com índice de célula e duração. Os tipos de quadro que não forem só índice ou índice com
  deslocamento dão erro com o número do tipo.

A cor 0 é transparente. O gravador RGBA é novo, porque o `write_png` do `src/app` só grava RGB.

- [ ] Teste unitário: um bloco 4 bpp sintético com paleta e uma célula de um objeto produz uma imagem 8×8 com as
  cores esperadas; magia errada lança erro com o nome do formato.
- [ ] Teste contra o original (não precisa de tela; pulado sem ROM): 60 `shot` seguidos da base (quadros 1951 a
  2010, pelo `--control`). Pelo menos uma célula do `m007_botamon` aparece **idêntica** numa das telas, comparando
  cores em 5 bits por canal e aceitando espelhamento.
- [ ] Rodar `ctest --preset dev -R remake_nitro_sprite`. Esperado: FALHA. Implementar. Rodar de novo. Esperado: PASSA.

#### Task 9: Ampliação HD e a saída do extrator

**Arquivos:** criar `third_party/xbrz/` (xBRZ, GPL-3.0, com a licença; **pedir permissão para baixar**),
`remake/rom/{upscale.hpp,upscale.cpp}`, `remake/rom/tests/test_extract.py`; mudar `remake/rom/extract_main.cpp`.
**Produz** `Rgba8Image upscale_xbrz(const Rgba8Image& image, int factor)` e
`remake-extract <rom> <dir> [--species <base>...]`, que grava:
- `<dir>/species.json`: lista de `{index, name, sprite_base, stage}`;
- `<dir>/sprites/<base>/sheet.png`: as células em grade, em 1×;
- `<dir>/sprites/<base>/sheet_hd.png`: xBRZ 4×, com o alfa cortado em 128;
- `<dir>/sprites/<base>/anim.json`: `{"scale_hd": 4, "cells": [{"x","y","w","h","origin_x","origin_y"}],
  "animations": [{"frames": [{"cell","duration"}]}]}`.

Uma ROM recusada sai com código 2 e a mensagem do `check_rom`.

- [ ] `test_extract.py` (pulado sem ROM), com `--species m007_botamon` em `build/dev/remake/extract-test`:
  - os arquivos existem;
  - `sheet_hd` tem 4× a largura e a altura de `sheet`;
  - o alfa de `sheet_hd` só tem 0 e 255;
  - duas execuções dão arquivos idênticos byte a byte;
  - uma cópia da ROM com um byte do ARM9 trocado sai com código 2 e uma mensagem que contém `ARM9`.
- [ ] Rodar `ctest --preset dev -R remake_extract`. Esperado: FALHA. Implementar. Rodar de novo. Esperado: PASSA.

**Commit do M2.**

### Marco M3 — A fazenda em HD-2D

#### Task 10: Cena da fazenda e o Digimon em billboard

**Arquivos:** criar `remake/tools/make_tiles.py` (blocos 32×32 em *pixel art* gerados por código, com semente
fixa: grama, terra, cerca, telhado; arte original, versionada em `remake/game/art/tiles/`),
`remake/game/scenes/farm.tscn`, `remake/game/scripts/{rom_cache.gd,digimon_sprite.gd}`,
`remake/game/tests/test_digimon_sprite.gd`, `remake/tests/shots.py` (captura com `--write-movie` e as medidas das imagens).
**Usa:** a saída da tarefa 9. **Produz:**
- `RomCache.ensure(bases: PackedStringArray) -> bool`: roda o `remake-extract` para `user://rom_cache/` quando falta;
- `DigimonSprite` (estende `AnimatedSprite3D`) com `func load_species(sprite_base: String, hd: bool = true) -> bool`;
  ele monta o `SpriteFrames` a partir de `sheet(_hd).png` e `anim.json`, com:
  - `billboard = BILLBOARD_FIXED_Y`, `texture_filter = TEXTURE_FILTER_NEAREST`;
  - `alpha_cut = ALPHA_CUT_DISCARD` e `shaded = true`;
  - um texel original = 1/32 m: `pixel_size = 1.0 / 32.0 / scale`;
- câmera em perspectiva com FOV de 30°, inclinada −35°, a 14 m; área cercada de 24 × 16 m.

- [ ] Teste sem tela: `load_species("m007_botamon")` dá tantas animações e quadros quanto o `anim.json`, filtro
  *nearest* e billboard no eixo Y.
- [ ] Teste de imagem (rótulo `display`): `godot --path remake/game --write-movie <png> --fixed-fps 60
  --quit-after 120 res://scenes/farm.tscn`, com o sprite visível e escondido. As imagens têm 1920×1080, e a diferença
  entre as duas fica toda no terço central.
- [ ] Rodar os dois. Esperado: FALHA. Implementar. Rodar de novo. Esperado: PASSA.

#### Task 11: A fazenda segue o jogo recompilado

**Arquivos:** criar `remake/game/scripts/farm_director.gd`, `remake/game/tests/test_farm_director.gd`; mudar
`farm.tscn` (nós `OracleBridge` e `FarmDirector`, aviso no HUD).
**Usa:** `OracleBridge.snapshot_updated`, `DigimonSprite.load_species`. **Produz** `FarmDirector`:
- `func apply_snapshot(s: Dictionary) -> void`, que carrega o sprite quando a espécie muda e passeia o Digimon pela
  cerca com semente pelo índice da espécie;
- sinal `time_changed(minute_of_day: int)`;
- `var current_species: String`;
- `var force_minute: int = -1`, para os testes de luz.

- [ ] Teste sem ponte: `apply_snapshot` de um dicionário falso deixa `current_species == "m007_botamon"` e emite
  `time_changed(530)`; com `digimon` vazio, o sprite some sem erro.
- [ ] Com a ponte faltando arquivos, a cena abre e o HUD mostra `last_error()`.
- [ ] Teste ao vivo (pulado sem os arquivos): em 10 s, `current_species == "m007_botamon"`.
- [ ] Rodar `ctest --preset dev -R remake_godot`. Esperado: FALHA. Implementar. Rodar de novo. Esperado: PASSA.

**Commit do M3.**

### Marco M4 — Luz, dia e noite, sombras

#### Task 12: Céu e sol pelo relógio do jogo

**Arquivos:** criar `remake/game/scripts/sky.gd`, `remake/game/tests/test_sky.gd`; mudar `farm.tscn`
(`DirectionalLight3D` com sombras PSSM de 2 divisões e suavização; `WorldEnvironment`).
**Produz** `Sky.sky_at(minute_of_day: int) -> Dictionary`, com as chaves `sun_elevation` e `sun_azimuth` (graus),
`sun_color`, `sun_energy`, `ambient_color`, `ambient_energy` e `lamps_on`.

Pontos-chave (escolha minha), com interpolação linear entre eles:

| Hora | Elevação do sol | Cor | Energia |
|---|---|---|---|
| 07:00 | 10° | quente | 0,6 |
| 12:00 | 60° | branca | 1,0 |
| 18:00 | 8° | laranja | 0,5 |
| 20:00 e 22:00 | lua | azulada | 0,25 |

Antes das 07:00 vale o mesmo que às 22:00. As lâmpadas acendem às 19:00 (`lamps_on`).

- [ ] Teste sem tela: valores exatos em 420, 720, 1080 e 1200; a energia varia no máximo 0,01 por minuto entre
  420 e 1320; `lamps_on` é falso em 1139 e verdadeiro em 1140.
- [ ] Teste de imagem (`display`) com `force_minute` em 420, 720, 1080 e 1290: a luminância média segue a ordem
  720 > 420 > 1080 > 1290. Ao meio-dia, o chão sob o sprite fica pelo menos 15% mais escuro com sombras do que sem.
- [ ] Rodar. Esperado: FALHA. Implementar. Rodar de novo. Esperado: PASSA.

### Marco M5 — Pós-processamento e partículas

#### Task 13: *Tilt-shift*, bloom, lâmpadas e partículas

**Arquivos:** criar `remake/game/shaders/tilt_shift.gdshader`, `remake/game/scenes/post_fx.tscn` (quadro diante da
câmera, lendo a tela e a profundidade), `remake/game/scenes/particles/{leaves.tscn,fireflies.tscn}` (texturas em
*pixel art* geradas pelo `make_tiles.py`), `remake/game/tests/perf.gd`; mudar `farm.tscn` (*glow*, `OmniLight3D`
nas lâmpadas, material emissivo).
**Produz:**
- uniformes do shader: `focus_center` (0 a 1, padrão 0,55), `focus_band` (0,18), `max_blur_px` (6,0 em 1080p) e
  `depth_weight` (0,5);
- *glow*: `glow_enabled`, `glow_hdr_threshold` 1,0, intensidade 0,8 e *bloom* 0,1;
- folhas de dia, vaga-lumes com `lamps_on`.

- [ ] Testes de imagem (`display`):
  - **nitidez:** a variância do laplaciano da faixa em foco é pelo menos 2× a dos 15% de cima com o *tilt-shift*
    ligado, e a razão fica abaixo de 1,3 com ele desligado;
  - **bloom:** às 21:30, um anel de 40 px em volta de uma lâmpada fica pelo menos 10% mais claro com o *glow* ligado;
  - **vaga-lumes:** às 21:30, dois quadros com 10 de distância diferem em pelo menos 20 pontos pequenos dentro da
    cerca; às 12:00, não há vaga-lumes.
- [ ] `perf.gd`: 600 quadros da fazenda em 1920×1080, com média e percentil 99 do tempo de quadro. Esperado nesta
  máquina: média ≤ 16,6 ms. O Steam Deck não pode ser medido aqui; anotar isso.
- [ ] Rodar. Esperado: FALHA. Implementar. Rodar de novo. Esperado: PASSA.

**Commit do M4 e do M5** (um cada).

### Marco M6 — O menu da ficha

#### Task 14: Ficha do Digimon com interface moderna

**Arquivos:** criar `remake/game/ui/{theme.tres,status_menu.tscn,status_menu.gd,hud.tscn}`,
`remake/game/i18n/ui.csv` (pt e en), `remake/game/tests/test_status_menu.gd`; mudar `project.godot` (ações de entrada).
**Usa:** o dicionário do `snapshot()`. **Produz:**
- `StatusMenu` com `func show_digimon(d: Dictionary, minute_of_day: int, days: int) -> void` e o sinal `closed`;
- a ação `open_status`, ligada ao botão 3 do controle (Y/Triângulo), ao Tab e ao clique no Digimon (raio contra o
  sprite) ou no botão "Ficha" do HUD;
- `ui_cancel` fecha: B/Círculo, Esc ou botão direito.

A ficha mostra:
- nome com a primeira letra maiúscula (`Botamon`);
- estágio pelo nome (tabela de fatos);
- saciedade em número (o máximo ainda não é conhecido);
- barras de HP e TP com `valor / máximo`;
- ataque, defesa, sabedoria e velocidade;
- estado: `Saudável`, `Ferido`, `Doente` ou `À beira da morte`;
- `Dia N, HH:MM`.

O foco começa no botão Fechar.

- [ ] Testes sem tela:
  - `show_digimon` de um dicionário falso mostra `Botamon`, `Baby I`, `320 / 320`, ataque `10` e `Saudável`;
    com `sick = true`, mostra `Doente`;
  - abre com `InputEventJoypadButton` 3, com `InputEventKey` Tab e com o clique no botão do HUD;
  - `ui_cancel` emite `closed`;
  - `ui_down` move o foco.
- [ ] Testes de imagem (`display`) em 1920×1080, 2560×1080 e 3840×2160: o menu fica inteiro dentro da área 16:9.
- [ ] Rodar. Esperado: FALHA. Implementar. Rodar de novo. Esperado: PASSA.

**Commit do M6.**

### Marco M7 — Aceite da fatia

#### Task 15: Teste de aceite e notas

**Arquivos:** criar `remake/tests/slice_acceptance.py`, `docs/notes/fatia-vertical.md`; mudar `farm_director.gd`
(registro por quadro em `build/dev/remake/acceptance/log.jsonl`: quadro, minuto e a ficha mostrada).

- [ ] O script abre a Godot com janela e `--write-movie`, com a ponte em velocidade 16, das 08:50 até as 21:30 do
  jogo: cerca de 9 500 quadros do original, ~600 da Godot. Captura imagens às 12:00, 18:00 e 21:00 e abre a ficha às
  12:00 com um botão de controle simulado.
- [ ] O script confere:
  - todas as imagens têm 1920×1080;
  - a luminância segue a ordem da tarefa 12;
  - a ficha mostrada é igual ao `snapshot` do mesmo quadro;
  - a média é de pelo menos 60 quadros por segundo;
  - nenhum erro no log da Godot.
- [ ] Esperado: `slice: all checks passed`.
- [ ] `docs/notes/fatia-vertical.md`: os números, a lista das imagens (que ficam em `build/`) e a lista para olhar
  a olho:
  - sprite nítido;
  - sombra;
  - *tilt-shift*;
  - bloom;
  - partículas;
  - a ficha abrindo pelo controle, pelo teclado e pelo mouse.

**Commit do M7.**

### Depois da fatia: a ordem da fila

1. **Tempo e cuidado básico no `remake/core/`** (feito: docs/notes/cuidado.md): o primeiro sistema a migrar, para o
   jogador já interagir com o Digimon.
   - O que entrou: calendário (1 440 min por dia, 8 dias por estação, 4 estações por ano, dia jogado das 7:00 às
     22:00), fome, a noite, alimentar e limpar. As regras achadas estão em docs/rom-facts.md, "Cuidado na base"; o
     plano é docs/plano-remake-cuidado.md. A idade ficou de fora: o original não a guarda na ficha.
   - Cada regra é testada contra o original: estado escrito com `write`, avanço com `run` e comparação.
   - A fazenda troca o `OracleBridge` pelo núcleo, e a ficha ganha **Alimentar** e **Limpar**. Tem plano próprio.
2. **Esquema JSON de espécies e evoluções e formato de save v1** (feito: docs/notes/especies-save.md), logo em
   seguida, porque destravam os pacotes de arte e os Digimon novos.
   - Esquemas em `remake/data/schema/{species,evolutions,moves}.schema.json`.
   - Camada `base` extraída da ROM: `species.json` com atributos e evoluções.
   - IDs em texto e save versionado (JSON com soma de verificação) com migração prevista.
3. Carregador de pacotes (`pack.json`) e a ordem pacote → ampliação local → original (feito: docs/notes/pacotes.md).
4. Depois:
   - treino e guia de evolução (feito: docs/notes/ciclo-treino.md). O que entrou: treino com prévia, evolução por
     requisitos e prazo com a tabela da ROM, volta a ovo e nascimento, a volta do HP, o guia de evolução e o save v2.
     O desenho é docs/desenho-remake-ciclo-treino.md e o plano, docs/plano-remake-ciclo-treino.md;
   - batalha automática com ordens (gabarito: `ov019`), em três partes:
     - b1, a luta e os títulos (feito: docs/notes/batalha.md). O que entrou: a luta automática com os números do
       original (dano, especiais, estados, natureza, estratégias) e um espaço e um ritmo próprios, calibrados contra o
       port; recompensas, títulos, luta livre e rank; HP e TP entre lutas com a enfermaria e o descanso; a cena 3D da
       luta, o menu e o resultado; o save v3. O desenho é docs/desenho-remake-batalha.md e o plano,
       docs/plano-remake-batalha.md;
     - b2, as ordens (feito: docs/notes/ordens.md). O que entrou: o medidor do time, as quatro ordens (focar, golpe
       forte, recuar, animar) com o menu que pausa a luta, a obediência pela natureza, o balão e a linha no registro,
       e rever a luta (do resultado e do menu de lutas), igual evento por evento. As regras são todas do remake; sem
       ordens, a luta é a do b1. O desenho é docs/desenho-remake-ordens.md e o plano, docs/plano-remake-ordens.md;
     - b3, eliminatórias, campeonato e o final (feito: docs/notes/campeonato.md). O que entrou: a classificação na
       fazenda e no save v4, os dois eventos no dia 5 do outono, as rodadas com o adversário sorteado e a volta de
       `3 × (máximo / 10)` entre elas, a tela entre as rodadas, o resultado do evento, o final (parabéns e créditos
       do remake), o rank 8 e o rank 9. A sonda no port mostrou que toda luta começa com o HP cheio, e o núcleo do b1
       foi corrigido. A luta de treino entre os seus foi para a caça; o desafio do "President", para cartas e desafios.
       O desenho é docs/desenho-remake-campeonato.md e o plano, docs/plano-remake-campeonato.md;
   - a caça, em três partes:
     - c1, a caça (feito: docs/notes/caca.md). O que entrou: os portões com taxa, rank e títulos, e o parceiro; o
       sorteio do original por estação e noite; o campo 3D de cada terreno; a mira; a luta com o selvagem na cena de
       luta e o scan de quem cai (a corda com tensão saiu: você não quis a mecânica "estilo pesca"); o cartão; o fim
       da caça com soltar até caber; a volta com o relógio; e a fazenda com vários Digimon (ficha, troca e toque). O
       desenho é docs/desenho-remake-caca.md e o plano, docs/plano-remake-caca.md;
     - c2, a luta de treino entre os seus (feito: docs/notes/treino.md). O que entrou: a linha do treino no menu de
       lutas; a página com os times Azul e Vermelho (de 1 a 3 cada), a estratégia e o campo com ▲ e ▼; a luta em que
       você comanda o Azul; a recompensa do tipo 5 do original para os dois times, sem dinheiro nem fama; e o
       resultado "Azul venceu!" ou "Vermelho venceu!". O desenho é docs/desenho-remake-treino.md e o plano,
       docs/plano-remake-treino.md;
     - c3, a loja (`ov017`) e os itens da caça, em duas partes:
       - c3a (feito: docs/notes/loja.md). O que entrou: a loja com três abas (comida; tiros, bombas e cartões;
         analisadores e radares), com o preço, o máximo e o destravamento do original; o kit de 5 itens; os tiros e as
         bombas, que derrubam um selvagem sem luta ou o põem para dormir, paralisado ou cego; os cartões de 64 e 96 G;
         as linhas dos analisadores; e o mapa do radar. O desenho é docs/desenho-remake-loja.md e o plano,
         docs/plano-remake-loja.md;
       - c3b, os itens de chão (fios, iscas, chamarizes, luzes, minas e armadilhas de captura; feito: docs/notes/loja.md). O
         plano é docs/plano-remake-itens-chao.md;
   - cartas e desafios (feito: docs/notes/cartas.md). O que entrou: a caixa de cartas com prazo; as dicas, a carta da
     estação, os avisos de título e as da primeira vez; as ofertas de compra de um Digimon; os desafios dos cinco
     rivais; o President depois do campeonato e a cada estação; e o save v6. O desenho é
     docs/desenho-remake-cartas.md e o plano, docs/plano-remake-cartas.md;
   - cuidado completo (feito: docs/notes/cuidado.md, "Saúde"). O que entrou: estresse, cansaço e vínculo com as regras do
     original; doença, ferimento e beira da morte com o prazo na ficha; o painel Cuidar (curativo, remédio, proteína e
     carinho); comida que estraga; os três itens na loja; a carta da doença; e o save v7. O desenho é
     docs/desenho-remake-cuidado-completo.md e o plano, docs/plano-remake-cuidado-completo.md;
   - fazenda que cresce (feito: docs/notes/fazenda.md). O que entrou: os cercados comprados e melhorados na loja; o
     terreno que cresce com o rank; a casa de cada Digimon; lotação, aperto, solidão, companhia, contágio e reações da
     natureza; os cercados desenhados no campo; e o save v8. O desenho é docs/desenho-remake-fazenda.md e o plano,
     docs/plano-remake-fazenda.md;
   - som e música (feito: docs/notes/som.md). O que entrou: o tocador das sequências do original, conferido contra o som
     do port; a música de cada tela, arena e portão; os efeitos dos menus, do cuidado, dos golpes e da caça; as Opções,
     com volumes e sem som; e os pacotes de músicas. O desenho é docs/desenho-remake-som.md e o plano,
     docs/plano-remake-som.md;
   - conforto (feito: docs/notes/conforto.md). O que entrou: a velocidade do relógio da fazenda, parar e pular até acontecer
     algo; as Opções na fazenda, com a volta ao título; os controles trocáveis; três saves, que se copiam, apagam e recuperam; o texto em três tamanhos;
     as cores para daltônicos; o idioma; a revanche; e os menus que lembram a posição. O desenho é docs/desenho-remake-conforto.md e o plano, docs/plano-remake-conforto.md;
   - herança no renascimento (feito: docs/notes/heranca.md). O que entrou: o ovo herda um quarto da posição de cada atributo
     na faixa e um golpe de apoio, que fica a vida toda; a linha na ficha; e o save v9. O desenho e o plano são
     docs/desenho-remake-heranca.md;
   - personalidade que puxa a evolução (feito: docs/notes/personalidade.md). O que entrou: bravo e manso, movidos pelas lutas,
     pelo treino cansado, pelo carinho e pelo tratamento; os caminhos do atributo que combina ficam mais fáceis;
     a linha na ficha e o aviso no guia; e o save v10. O desenho e o plano são docs/desenho-remake-personalidade.md;
   - rotina de cuidado (feito: docs/notes/rotina.md). O que entrou: o alimentador e a limpeza da fazenda, comprados e
     melhorados na loja, com uma a três rondas por dia; e o save v11. O desenho é docs/desenho-remake-rotina.md;
   - códigos de time em texto (feito: docs/notes/codigos.md). O que entrou: a luta com amigo, com o time dele colado como
     texto, sem servidor; e a lista de Digimon do menu de lutas, que rola. O desenho é docs/desenho-remake-codigos.md;
   - treinador da rotina (feito: docs/notes/treinador.md). O que entrou: a máquina que treina, de uma a três vezes por dia, cada
     Digimon no cercado escolhido na ficha, também enquanto você caça; e o save v12. O desenho é
     docs/desenho-remake-treinador.md;
   - escolher o analógico (feito: docs/desenho-remake-analogico.md). O que entrou: qual analógico anda (esquerdo, direito ou
     os dois) e a folga dele, na página Controles; e uma inclinação vale um passo nas linhas de escolha;
   - evolução por fusão (feito: docs/notes/fusao.md). O que entrou: 15 duplas que viram um só Digimon do estágio seguinte,
     com o melhor dos dois, pelo guia de evolução. O desenho é docs/desenho-remake-fusao.md;
   - Database (feito: docs/notes/database.md). O que entrou: o álbum das espécies que uma fazenda pode ter, uma página por
     estágio, pelo guia de evolução. O desenho é docs/desenho-remake-database.md;
   - o jogo empacotado para Linux (feito: docs/notes/pacote-linux.md). O que entrou: a pasta que se abre sem o editor, feita por
     `tools/package_remake.sh`, e a tela que pede a ROM no primeiro uso. O desenho é docs/desenho-remake-pacote-linux.md;
   - o menu dos pacotes de arte (feito: docs/notes/pacotes.md): instalar um `.zip`, ligar, desligar e ordenar, nas opções do título. O
     desenho é docs/desenho-remake-menu-pacotes.md;
   - achar uma espécie no Database (feito: docs/notes/database.md): buscar pelo nome, e mostrar só as vistas ou as que têm caminhos
     por percorrer;
   - o Database diz em que portões da caça cada espécie vista vive (feito: docs/notes/database.md);
   - pausar cada máquina da fazenda (feito: docs/notes/rotina.md);
   - relevo e brilho na arte dos pacotes (feito: docs/notes/pacotes.md);
   - um verificador para quem faz pacotes, `--check-pack` (feito: docs/notes/pacotes.md);
   - ver a arte de um pacote antes de ligá-lo, e removê-lo pelo jogo (feito: docs/notes/pacotes.md);
   - prêmios do Database pelas espécies vistas (feito: docs/notes/database.md);
   - os times de amigos já colados ficam guardados (feito: docs/notes/codigos.md);
   - o foco do controle não sai do painel aberto (feito: docs/desenho-remake-cursor.md);
   - receitas de fusão em pacotes (feito: docs/desenho-remake-fusao.md);
   - nome e remoção dos times de amigos guardados (feito: docs/notes/codigos.md);
   - as máquinas da rotina no campo (feito: docs/notes/rotina.md);
   - montar a arte de um pacote a partir de imagens soltas (feito: docs/notes/pacotes.md);
   - a comida e a sujeira no chão da fazenda (feito: docs/desenho-remake-fazenda.md);
   - quem come vai até a comida (feito: docs/desenho-remake-fazenda.md);
   - os Digimon olham para onde andam e para quem enfrentam, na fazenda, na luta e na caça: as folhas do original olham para a
     esquerda, e o remake supunha a direita (feito: `DigimonSprite.look`);
   - um clique na sujeira, ou o Limpar do menu dos cercados, limpa o cercado (feito: docs/desenho-remake-fazenda.md);
   - as máquinas se mexem na hora da ronda (feito: docs/desenho-remake-rotina.md, "No campo");
   - uma luz sobre quem evolui, se funde ou nasce (feito: docs/desenho-remake-fazenda.md);
   - a última luta vai no save, para rever depois de fechar o jogo (feito: docs/desenho-remake-ordens.md, "Rever depois de fechar");
   - voltar no tempo dentro do rever (feito: docs/desenho-remake-ordens.md, "Voltar no tempo");
   - despedir-se de um Digimon pela ficha, para abrir lugar na fazenda (feito: docs/desenho-remake-fazenda.md, "Despedir-se");
   - vencer um time famoso numa luta com amigo traz um Digimon por carta, como nas senhas do original (feito:
     docs/desenho-remake-cartas.md);
   - quem come chega à comida antes da primeira mordida, em qualquer velocidade do relógio (feito: docs/desenho-remake-fazenda.md);
   - as estações e o clima na fazenda, na caça e na luta (feito: docs/desenho-remake-clima.md);
   - a opção de lutar sem ordens, como no original (feito: docs/desenho-remake-ordens.md);
   - os ícones dos itens, da ROM do jogador, na loja, no kit, na caça e no cuidado (feito: docs/desenho-remake-icones.md);
   - o som da chuva (feito: docs/desenho-remake-clima.md);
   - a luta da caça no terreno do portão (feito: docs/desenho-remake-clima.md);
   - um efeito próprio para cada ordem da luta (feito: docs/desenho-remake-ordens.md, "Os efeitos de cada ordem");
   - o domador da caça, com desenho próprio (feito: docs/desenho-remake-caca.md, "O domador");
   - os itens da caça com o desenho do original no campo (feito: docs/desenho-remake-icones.md, "No campo da caça");
   - a neve que se acumula e derrete (feito: docs/desenho-remake-clima.md);
   - chão e peças em pixel art no campo da caça (feito: docs/desenho-remake-caca.md, "O chão e as peças");
   - a arena das lutas, com bandeiras e plateia (feito: docs/desenho-remake-batalha.md, "A arena");
   - o cenário atrás do título (feito: docs/desenho-remake-especies-save.md, "Tela de título");
   - as árvores em volta da fazenda, e a neve no telhado (feito: docs/desenho-remake-fazenda.md, "O entorno");
   - o pódio dos campeões no fim do campeonato (feito: docs/desenho-remake-campeonato.md, "O final");
   - os pés dos Digimon no chão, pela âncora das células (feito: docs/rom-facts.md, "Sprites dos Digimon");
   - os textos da caça sobre fundo escuro, a barra de vida do alvo nas cores da luta, e o campo de dia sem estourar de luz
     (feito: `test_the_texts_have_a_ground`; os itens da caça assentam pela borda do desenho, e não pela âncora, que neles é o meio);
   - na caça, a árvore, a pedra ou o pilar na frente do domador, do parceiro ou de um selvagem perto fica ralo
     (feito: `field_veil.gd`, "O que fica na frente" em docs/desenho-remake-caca.md);
   - Windows, e a web se o M0 aprovar.
