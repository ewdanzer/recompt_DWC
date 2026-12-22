# Fatia vertical do remake HD-2D

O que a fatia prova (docs/plano-remake-hd2d.md, seção 15): a fazenda do jogo original, em 3D com sprites HD,
acompanha o jogo recompilado quadro a quadro pela ponte `OracleBridge`. O relógio do jogo comanda a luz do dia e da
noite, e a ficha do Digimon mostra o estado que o jogo tem naquele quadro. Nenhuma regra do jogo foi reescrita: a
verdade continua no `dwc-native`.

## Como rodar

Primeiro: `cmake --preset dev && cmake --build --preset dev`, com `rom/YDIE.nds` presente. O build copia a
extensão para `remake/game/bin/`. Depois, uma vez por clone (e de novo quando mudar um recurso):
`build/godot/godot --headless --path remake/game --import`. A importação registra a extensão e compila as
traduções; o `ctest` faz isso sozinho. O save da fatia sai em `build/dev/remake/slice.sav`, gerado pelo `ctest`
(fixture `remake_slice_save`) ou por `remake/tools/make_slice_save.sh`.

- Com o jogo por trás (precisa de `build/dev/dwc-native`, da ROM e do save da fatia):
  `build/godot/godot --path remake/game`
- Sem o jogo (o Botamon da fatia, parado às 08:50): `build/godot/godot --path remake/game -- --offline`
- Outras opções da cena, todas depois de `--`:
  - `--minute N` fixa a hora;
  - `--hide-digimon`, `--no-shadows`, `--no-tilt-shift`, `--no-glow` e `--no-fireflies` desligam uma coisa;
  - `--open-status` abre a ficha.
- Variáveis de ambiente: `DWC_NATIVE`, `DWC_ROM`, `DWC_SLICE_SAVE` e `DWC_INPUT_SCRIPT` escolhem outros arquivos.
  `DWC_REMAKE_EXTRACT` aponta o extrator dos sprites. Os sprites ampliados ficam em `user://rom_cache`, gerados
  da ROM de quem joga.

## Aceite: `ctest --preset dev -R remake_slice_acceptance`

O `remake/tests/slice_acceptance.py` abre a Godot com janela (`res://tests/acceptance.gd`). A ponte roda na
velocidade 16. O roteiro tira fotos às 12:00, 18:00 e 21:00 do jogo e abre a ficha às 12:00 com o botão Y de um
controle simulado; Esc fecha a ficha 60 quadros depois. A execução segue até as 21:30. Resultado em 2026-12-22,
na RTX 4050 desta máquina:

| Verificação | Medido |
|---|---|
| Fotos | 3, todas 1920×1080 |
| Luminância média 12:00 > 18:00 > 21:00 | 180,8 > 81,8 > 73,0 |
| Ficha igual ao `snapshot` do mesmo quadro | 14 quadros com a ficha aberta, 0 diferentes |
| Botão Y abriu a ficha | sim, às 12:00 |
| Jogo chegou às 21:30 | sim (minuto 1291) |
| Quadros por segundo da Godot | 152,2 de média (mínimo exigido: 60) |
| Erros no log da Godot | nenhum |
| Fazenda percorrida | quadros 1801 a 11 465 do jogo (9 664), das 08:38 às 21:31 |
| Execução | 2 478 quadros da Godot em 16,3 s; 588 `snapshots` aplicados |
| Resultado | `slice: all checks passed` |

Sobre a velocidade: o plano previa cerca de 600 quadros da Godot, contando 16 quadros do jogo por quadro da Godot.
Na prática, as duas coisas andam separadas. O `dwc-native` faz uns 590 quadros por segundo nesta máquina (perto de
10× o DS, abaixo dos 16× pedidos), e a Godot desenha à parte, a uns 150 por segundo.

Os outros números da fatia:

| Teste | Medido |
|---|---|
| `remake_perf`: 600 quadros a 1920×1080, sem vsync | média 1,50 ms, p99 2,71 ms, GPU 1,39 ms |
| `remake_farm_shots`: o Digimon na imagem | 9 810 pixels, todos no terço do meio |
| `remake_sky_shots`: luminância às 07:00, 12:00, 18:00 e 21:30 | 108,0 / 180,5 / 81,5 / 73,1 |
| `remake_sky_shots`: sombra do Digimon ao meio-dia | 685 pixels, 30% mais escuros |
| `remake_post_shots`: *tilt-shift* (detalhe da faixa em foco ÷ detalhe do topo) | 18,8 ligado, 0,28 desligado |
| `remake_post_shots`: brilho em volta da lâmpada às 21:30 | +112% |
| `remake_post_shots`: chão à frente do poste do lampião, contra o chão dos lados | 111,9 contra 114,7 |
| `remake_post_shots`: pontos que piscam (vagalumes) às 21:30 | 86 |
| `remake_menu_shots`: ficha | 980×741 px, no centro, dentro da imagem |
| `remake_nitro_sprite_oracle`: célula 3 do Botamon nas telas do jogo | achada em (52, 265), quadro 1951 |

## Imagens (ficam em `build/`, nunca no git: saem da ROM)

- Aceite: `build/dev/remake/acceptance/shot_1200.png`, `shot_1800.png` e `shot_2100.png`. Na mesma pasta ficam
  `log.jsonl` (um `snapshot` por linha, com a ficha como foi mostrada), `summary.json` e `godot.log`.
- Fazenda com e sem o Digimon: `build/dev/remake/shots/{shown,hidden}/`.
- Céu e sombra: `build/dev/remake/shots-sky/{m420,m720,m1080,m1290,noon_plain,noon_no_shadows,noon_no_shadows_hidden}/`.
- Pós-processamento: `build/dev/remake/shots-post/{noon,noon_flat,night,night_no_glow,noon_no_fireflies}/`.
- Ficha: `build/dev/remake/shots-menu/{open,closed}/`.
- Em cada pasta, o último `frame*.png` é a imagem medida.

## Para olhar a olho

Os testes medem números; isto aqui é o que só uma pessoa julga. Rode a fazenda com o jogo (ou com `--offline`) e
confira:

- [ ] **Sprite nítido**: o Botamon ampliado 4× com xBRZ, sem borrão nem franja nas bordas. Ele se vira para o lado
  em que anda.
- [ ] **Sombra**: ao meio-dia, a sombra do Digimon e a do poste no chão. À noite, a lâmpada faz um círculo de luz
  sem uma cunha escura na frente do poste.
- [ ] ***Tilt-shift***: o canteiro e o Digimon nítidos; a cerca do fundo e a grama da frente desfocadas, como uma
  maquete.
- [ ] **Bloom**: à noite, as lâmpadas do celeiro e do poste com um halo suave, sem estourar a imagem.
- [ ] **Partículas**: folhas caindo de dia; vagalumes piscando à noite e nenhum ao meio-dia.
- [ ] **Ficha pelo controle**: Y (Triângulo) abre; B (Círculo) fecha; para cima e para baixo percorrem as linhas,
  cada uma com a sua dica.
- [ ] **Ficha pelo teclado**: Tab abre; Esc fecha; setas mudam o foco; Enter no Fechar fecha.
- [ ] **Ficha pelo mouse**: clique no Digimon ou no botão Ficha (canto inferior direito) abre; botão direito ou
  Fechar fecha. Clique na grama não abre nada.
- [ ] **Ficha ao vivo**: com o jogo por trás, a hora no canto da ficha anda enquanto ela está aberta.

## Limites conhecidos

- A fazenda só mostra o primeiro Digimon do `snapshot`.
- O "Dia N" da ficha é o contador do jogo + 1 (ainda não foi comparado com a tela do próprio jogo).
- As janelas de 2560×1080 e 3840×2160 são conferidas sem tela (o monitor daqui tem 1920×1080). As fotos dos testes
  saem sempre a 1920×1080 exatos (`--render-1080p`).
- O cache dos sprites (`user://rom_cache`) não percebe quando o extrator muda: apague a pasta depois de mudar o
  `remake-extract`.
- O passo seguinte (a fila depois da fatia, no plano) é levar o tempo e o cuidado básico para o `remake/core/`.
