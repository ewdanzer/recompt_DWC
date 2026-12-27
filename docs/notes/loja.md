# Notas da loja e dos itens da caça (frente c3)

Desenho: [docs/desenho-remake-loja.md](../desenho-remake-loja.md). Plano:
[docs/plano-remake-loja.md](../plano-remake-loja.md) (c3a) e
[docs/plano-remake-itens-chao.md](../plano-remake-itens-chao.md) (c3b, os itens de chão). A tabela da loja está em docs/rom-facts.md, "Loja (`ov017`)".

## O que o original mostrou

- A tabela em `arm9:0x020E1670` tem 118 registros: preço, máximo, quantidade inicial e como cada um entra à venda (sempre,
  por rank ou por título vencido). O remake lê os números dela.
- Conferido no port por `remake/tools/shop_probe.py` (teste `remake_shop_facts`), com o núcleo dando os mesmos números:
  5 de comida custam 25; ▲ para no que falta para 99 e no que o dinheiro paga (2 com 12 bits); cheio, nada se compra; o
  relógio não anda na loja; à venda no começo, dos itens do remake, só a comida, o primeiro tiro, o cartão de 32 G, o
  primeiro analisador e o primeiro radar.
- **Não visto:** o efeito dos itens na caça do original. Eles servem à caça com a corda, que o remake não tem. A força
  vem dos textos; o alcance, os tempos e o raio são inventados (desenho, "Tiros e bombas").

## Como ficou

- **A loja:** botão Loja na fazenda (L, ou Start no controle). Abas Cuidado, Caça e Melhorias; a linha apagada diz o
  que falta ("Rank 3 necessário"). Esquerda e direita mudam a quantidade, A compra. O relógio fica parado.
- **O kit:** botão Kit nos portões. Até 5 itens de gastar, na ordem escolhida; fica no save (versão 5).
- **Na caça:** X (F) usa o item escolhido, Y (R) passa ao próximo. Um tiro acerta na hora; a bomba explode 1 s depois,
  num raio de 3 m. Com o HP em 0, o selvagem cai e pode ser escaneado sem luta.
- **Os analisadores** põem linhas embaixo do nome do alvo. **Os radares** põem o mapa no canto, com uma cor por estágio.
- **O cartão:** a caça usa o maior que a fazenda tem.
- **Os itens de chão** (c3b): X põe o item 1,5 m à frente, sem precisar de alvo.
  - Fios: barram os selvagens, que dão a volta pela ponta; o Magnet segura 10 s, o Spark tira HP, uma vez por selvagem.
  - Carnes e chamarizes: atraem quem está no alcance; quem come fica 5 s parado, e pode sair envenenado ou paralisado.
  - Luzes: só à noite; chamam selvagens novos, que vêm da borda do campo.
  - Minas: tiram HP de quem pisa. Armadilhas de captura: mandam quem pisa direto para o cartão, com as recusas do scan.
  - Um selvagem forte demais para o rank ignora iscas, minas e armadilhas; o fio o barra sem efeito.

## Decisões tomadas durante a execução

- Usar um item salva a fazenda na hora: fechar o jogo à força não o devolve.
- Na loja, o mouse só escolhe a linha; comprar é no botão. Um clique não gasta dinheiro.
- `FarmCore.can_use_item` diz a recusa sem gastar, para a cena conferir a distância depois das recusas do núcleo.
- O efeito da explosão é desenhado no passo opaco (pontilhado), porque o desfoque de miniatura cobre o que é
  transparente. O acerto pisca em vermelho: a cor de um sprite só escurece.
- O aceite exige que as duas passadas gravem o mesmo save e derrubem o mesmo selvagem com os mesmos tiros. Só o minuto do
  relógio fica de fora: ele variou em 1 entre rodadas (medido), conforme o quadro em que os menus fecham.

- c3b: o núcleo guarda o que foi posto, gasta e decide cada toque; lugares, distâncias e tempos são da cena
  (`remake/game/scripts/hunt_ground.gd`).
- c3b: quem é atraído anda a pelo menos 1,5 m/s, a velocidade do chamariz; um Rookie, a 1 m/s, o perderia de vista.
- c3b: o jogo novo começa com as 10 Normal Meat da tabela. Um save
  da versão 5 não as ganha, mas elas estão à venda; um da versão 4 ou anterior abre com os itens do jogo novo.
- c3b: com uma luz no kit, a entrada da caça já extrai os sprites de quem a luz pode chamar.

## Verificação

- `ctest --preset dev -R "remake_core_(shop|hunt|save)"`: as regras do núcleo, com números inventados.
- `ctest --preset dev -R remake_godot`: a ponte, a loja, o kit e a cena da caça.
- `ctest --preset dev -R remake_shop_acceptance`: do título, compra comida, tiros e carne, atrai um selvagem com
  a carne, derruba-o só com os tiros, escaneia, encerra, confere o save e o reabre; duas passadas.
- `ctest --preset dev -R remake_shop_shots` (com a ROM): as imagens em `build/shop/shots/`.
- `ctest --preset dev -R remake_shop_facts` (com a ROM): a loja do port contra o núcleo.

## O que falta

Proteína, curativo e remédio vieram com o cuidado completo (docs/notes/cuidado.md); as instalações, com a
fazenda que cresce (docs/notes/fazenda.md).
