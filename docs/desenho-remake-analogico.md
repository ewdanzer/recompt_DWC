# Escolher o analógico no remake

Completa a página Controles (docs/desenho-remake-conforto.md). Serve a quem joga com uma mão só, prefere o analógico direito
ou tem um controle gasto, que anda sozinho.

## O que muda

- Na página Controles, no fim da lista, um grupo **Analógico** com duas linhas:
  - **Quem anda:** esquerdo (padrão), direito ou os dois. Vale na caça e nos menus.
  - **Folga:** normal (20 %), grande (35 %) ou máxima (50 %). É quanto ele se move sem nada acontecer, na caça. Nos menus a
    folga já é 50 %.
- Confirmar passa à próxima escolha; esquerda e direita também mudam.
- Uma inclinação do analógico é um passo só, aqui e no tamanho do texto (que pulava tamanhos).
- O analógico passa a mudar a quantidade na loja (só o direcional e o teclado mudavam).
- O direcional e o teclado andam sempre, seja qual for a escolha: ninguém fica preso.
- Tentar dar um botão ao andar continua recusado, e o aviso agora aponta para estas linhas.
- "Restaurar o padrão" também desfaz as duas.
- Ficam em `settings.cfg`, seção `controls`: `stick` e `stick_slack`. O que falta ou é estranho vale o padrão.

## Caminhos considerados

- **Trocar cada direção em separado**, como os botões: permite combinações sem uso, como andar só para um lado, e pede que a
  página escute um eixo que pode estar com defeito. Não.
- **Um controle deslizante de folga:** três níveis resolvem, e se escolhem sem medir nada.
- **Escolhido:** duas linhas de escolha.

## Fora

Inverter eixos; curva de velocidade; giroscópio.
