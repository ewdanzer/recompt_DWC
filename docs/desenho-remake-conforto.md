# Conforto no remake — desenho

Itens P1 de docs/plano-remake-hd2d.md, seções 5 e 6: velocidade do relógio e pular até o próximo evento, controles
remapeáveis, vários espaços de save, tamanho do texto e cores para daltônicos. Tudo aqui é invenção do remake: o original
não tem nenhum destes. As regras do jogo e o formato do save (v8) não mudam.

## Por que e para quem

Quem joga passa a mandar no ritmo da fazenda, a usar os botões de que gosta, a guardar três jogos e a ler a tela sem
esforço. Falha seria: o relógio rápido estragar um cuidado sem avisar, um controle remapeado prender o jogador, ou um save
sumir.

## Caminhos considerados

- **Relógio:** (a) mudar os minutos por segundo do núcleo; (b) um multiplicador à parte. A caça copia os minutos por
  segundo para contar o seu tempo: com (a), jogar a 4× encurtaria a caça. Fica (b).
- **Pular:** (a) saltar de uma vez para o minuto do evento; (b) correr depressa, parando no minuto exato. Com (b) se vê o
  dia passar e dá para interromper. Fica (b).
- **Saves:** (a) uma pasta por espaço, mudando o save atual de lugar; (b) o espaço 1 é a pasta de hoje e os outros são
  subpastas dela. (b) não mexe no save de ninguém. Fica (b).
- **Texto:** (a) ampliar a interface inteira (`content_scale_factor`), o que corta painéis; (b) ampliar só as letras do
  tema, e encolher o painel que não couber. Fica (b).
- **Cores:** (a) um filtro sobre a imagem; (b) uma paleta segura onde a cor diz algo sozinha. (a) mexe na arte toda e varia
  com o tipo de daltonismo. Fica (b), com uma paleta só (Okabe-Ito), que serve aos três tipos.

## Relógio da fazenda

- `FarmCore.time_scale` multiplica o passo: 0,5×, 1×, 2× e 4×; 0 é a pausa do jogador. A velocidade fica guardada; a pausa
  não. A caça não a usa.
- Com um menu aberto o relógio anda no máximo a 1×: ali se lê, se escolhe e se cuida.
- **Pular** corre a 240 minutos por segundo e para, no minuto exato, em: começo de um dia, fome, sujeira, doença, beira da
  morte, recuperação, evolução ou falta de espaço para ela, prazo estendido, volta a ovo, ovo chocado, treino terminado,
  descanso terminado e carta. Comer e limpar não param. Abrir um menu, pausar ou pedir de novo interrompe.
- Quando para, a tela diz por quê, se nenhum outro aviso já o diz.
- **Barra do relógio**, no alto à direita: dia, hora e velocidade, com botões para o mouse. Teclas: `,` e `.` mudam a
  velocidade, `P` pausa, `N` pula; no controle, o direcional: esquerda, direita, baixo e cima.

## Opções

As Opções abrem também na fazenda (Esc, B ou o botão), com o relógio parado, e ali têm "Sair para o título", que salva
antes. Além do som: tamanho do texto, cores para daltônicos e a página Controles. Tudo em `user://settings.cfg`, ao lado
da seção do som; o que falta ou é estranho no arquivo vale o padrão.

## Controles

- Uma linha por ação, com duas colunas: teclado e controle. Confirmar numa célula espera a próxima tecla ou botão; Esc
  cancela, e 10 s sem nada também.
- A nova entrada substitui as da ação naquela coluna. Se outra ação que vale na mesma tela já a usa, a outra a perde e, se
  ficaria sem nenhuma, fica com a antiga desta (troca).
- Fixos, para ninguém se prender: Enter confirma, Esc e o botão direito voltam, setas, direcional e analógico andam. Uma
  tecla fixa não pode ir para outra ação da mesma tela.
- "Restaurar o padrão" desfaz tudo.
- As dicas que citam botões ("A: comprar") mostram o botão atual do aparelho usado por último.

## Espaços de save

- Três: o 1 é `user://save`; o 2 e o 3, `user://save/slot_2` e `slot_3`. Cada um tem o seu `farm.json` e a sua reserva.
- **Continuar** abre o salvo por último. **Carregar** mostra os três. **Novo jogo** sem nenhum save começa no 1; havendo
  algum, pede o espaço, e num ocupado pergunta antes (o save vira a reserva, como hoje).
- Cada linha mostra o dia, a hora, os Digimon e o dinheiro, ou que está vazio ou estragado.

## Texto e cores

- Texto: normal, grande (115 %) e maior (130 %). Um painel que passaria da tela encolhe até caber.
- Cores: a paleta segura troca as barras de HP e TP, os estados, os elementos dos golpes e os estágios no radar. No radar,
  cada ponto ganha também o número do estágio.

## Apagar, copiar e recuperar

- Em **Carregar**, ao lado de cada espaço: copiar, apagar e recuperar.
- Toda cópia é lida de volta antes de se tirar algo do lugar. Se não der para guardar o save antigo (disco cheio), nada muda e
  o jogo novo não começa.
- **Copiar** vai para o primeiro espaço vazio; nunca escreve sobre um save, nem sobre um estragado.
- **Apagar** pergunta antes. O save apagado, ou aquele sobre o qual começou um jogo novo, vai para `farm.replaced.json` na
  pasta do espaço. A reserva não basta: o primeiro salvamento do jogo novo a substituiria.
- **Recuperar** traz esse save de volta; se há outro no espaço, os dois trocam de lugar. Um mais antigo que perca a vez fica
  em `farm.replaced-<n>.json`: nada some com um só toque.

## Revanche

No resultado de uma luta livre, de título ou de treino: a mesma oferta, a mesma equipe e as mesmas estratégias, com a fazenda
como está agora (HP, dinheiro, hora). Sem ela, a tela diz o motivo. Não vale para eventos nem desafios das cartas, nem quando o
dia virou: as equipes livres são outras.

## Idioma

Nas Opções do título, inglês ou português. Só é guardado quando escolhido; antes disso vale o do sistema. Na fazenda a linha
não aparece, porque as telas dela já estão escritas.

## Fora

Cursor que lembra a posição, remapear o analógico.
