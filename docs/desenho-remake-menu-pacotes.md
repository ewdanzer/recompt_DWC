# Desenho: o menu dos pacotes de arte

Com o jogo empacotado, quem joga não tem por que mexer em pastas: hoje instalar é achar `~/.local/share/...`, dar prioridade é
renomear a pasta e desligar é apagá-la.

## O que muda para quem joga

- Opções, no título, ganha **Pacotes de arte**. Na fazenda a linha não aparece: os Digimon dela já estão desenhados.
- A tela lista os pacotes na ordem em que valem, com autor, versão e quantos Digimon e músicas trocam. Um pacote quebrado aparece
  com o motivo.
- Confirmar liga ou desliga; esquerda e direita (ou ▲ ▼, com o mouse) sobem e descem o pacote. O de cima ganha.
- **Instalar .zip** abre o seletor de arquivos; arrastar o `.zip` para a janela também serve. **Abrir a pasta** é
  para quem prefere as pastas.
- Vale na hora para a música do título, e na próxima fazenda para os Digimon.

## Decisões

- A ordem e os desligados ficam em `packs/.packs.json`, junto dos pacotes, e não nas opções: quem copia a pasta leva tudo. Uma pasta
  que o arquivo não conhece entra ligada, no fim, em ordem alfabética; sem o arquivo, tudo é como antes. O que se instala pelo
  menu entra no topo: quem o instala quer vê-lo.
- O jogo não apaga pacotes de vez (remover, que veio depois, manda para a lixeira: docs/notes/pacotes.md) nem troca um já
  instalado: a pasta pode ter o trabalho de alguém. Um `.zip` cuja pasta existe é recusado
  com esse motivo.
- Do `.zip` só saem o `pack.json` e os arquivos que ele lista, para caminhos montados a partir dos IDs que o núcleo já conferiu; os
  nomes de dentro do `.zip` nunca viram caminho. Um pacote a que falta um arquivo, ou com um estragado, é recusado inteiro. Os tamanhos declarados são conferidos antes de descompactar (os limites do
  carregador, e 1 GiB no total). A instalação é feita numa pasta oculta e renomeada no fim: uma interrompida não aparece.
- O `pack.json` pode estar na raiz do `.zip` (a pasta ganha o nome do arquivo) ou dentro de uma única pasta.

## Fora

Baixar e criar pacotes. Remover pelo jogo, ver a arte e relevo e brilho vieram depois.
