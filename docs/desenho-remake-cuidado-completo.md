# Cuidado completo no remake — desenho

Doença, ferimento, estresse e beira da morte, com o que cura cada um. Fatos do original: `docs/rom-facts.md`, "Saúde e
estresse". Base: `docs/notes/cuidado.md` (fome, sujeira, enfermaria) e `docs/notes/loja.md`.

## Por quê

A sujeira hoje não tem consequência, o ferimento some numa noite de enfermaria (regra inventada para tapar o buraco), a
loja só vende comida e o estoque de proteína, curativo e remédio não serve para nada. O original tem as regras; elas
agora são conhecidas.

**Metas:** as regras do original no núcleo, visíveis na ficha antes de doerem; os quatro itens de cuidado úteis e à
venda. **Fora:** contágio, lotação, solidão e reações de natureza, que dependem dos cercados (próxima frente); o Digimon
que some para sempre. **O que seria um fracasso:** perder um Digimon sem aviso e sem tempo de reagir.

## Abordagens

1. Só curativo e remédio sobre as marcas atuais: pequeno, mas nada faria adoecer.
2. **As regras do original no tique do núcleo, com os itens num painel da ficha (escolhida).** A mesma unidade de
   contagem já existe; cabe num arquivo novo, `core/health.cpp`.
3. Refazer o cuidado com cercados e contágio juntos: grande demais para uma frente.

## Regras

| Regra | Origem |
|---|---|
| Os nomes: `stress` é a ficha `+0x1C`, `fatigue` a `+0x48` (era `stress`), `bond` a `+0x20` (era `renown`) | "Saúde e estresse" |
| Estresse sobe a cada 61 tiques o número de sujeiras do próprio Digimon e de porções estragadas; +100 por ponto de comida estragada (4 mordidas de 50); na volta de uma luta, as sujeiras | original; "do próprio" é inventado: não há cercados |
| Encher a barriga: −10. A enfermaria: o efeito com tempo do cercado | original |
| Estresse 100: doente, vínculo −5, erros de cuidado +2 (até 7) | original |
| Sem tratar 1 200 tiques, com fome 1 200, ou HP ≤ máximo / 10: beira da morte; sai quando nenhuma vale | original |
| Mais de 1 440 tiques à beira da morte: volta a ovo, sempre | original no prazo; o ovo sempre é a decisão do ciclo de treino |
| Curativo e remédio: chance por estágio, o item se gasta, +1 de estresse na falha | original |
| Sem ferimento ou doença, o item é recusado e não se gasta | inventado |
| Proteína: 4 pontos como a comida; a porção inteira dá cansaço +1 e força +1 (até 5); na luta, reforço 1 por 60 quadros cada; a luta e a noite as gastam | original |
| Comida estraga em 2 dias; Limpar tira sujeira e comida estragada; não se põe comida sobre comida estragada | original; a recusa é inventada |
| A sobra e a comida nova contam juntas, com a idade da mais nova (a sobra é comida primeiro; com a da mais velha, quem come uma porção por dia adoecia); a proteína do chão é comida primeiro | inventado |
| Carinho: um pedido são 60 minutos (−5 de estresse, +5 de vínculo), um de cada vez | ritmo do original (−1 a cada 12 minutos); o pedido é inventado: segurar o ponteiro não serve ao controle |
| A noite na enfermaria não cura mais o ferimento; descansar também vale para baixar o estresse, e quem descansa sai com HP e TP cheios e estresse 0 (se a enfermaria o baixa) | original; a saída sozinha é da batalha |
| A digivolução zera tudo isto, menos o vínculo | original (`+0x13C` e `+0x48` vistos); o resto pela ficha nova |

## Dados e save

- O extrator passa a ler os efeitos 2 (`stress`) e 3 (`bond`); o 5 vira `fatigue`. Camada 9.
- Save 7: `renown` → `bond`, `stress` → `fatigue`, e os campos novos em 0.
- `items.json`: proteína, curativo e remédio na estante de cuidado, com preço e máximo da ROM.
- Cartas: 82 (fome, saciedade abaixo de 3), 83 (estresse 90), 84 (doente, nova), 85 e 86 com textos que dizem a cura; as
  dicas 4, 5, 24, 31, 41 e 58 passam a valer.

## Tela

- A ficha ganha **Cuidar**, que abre um painel sobre ela: Curativo (N), Remédio (N), Proteína (N) e Carinho. Cada linha
  diz o que faz, a chance de dar certo e, quando não dá, por quê.

```
┌ Cuidar de Botamon ────────────────────────┐
│ Doente · Estresse 62 · Cansaço 10          │
│ [Curativo (9)]   Não está ferido           │
│ [Remédio  (7)]   Cura a doença: 50 %       │
│ [Proteína (10)]  4 pontos; mais força...   │
│ [Carinho]        60 min: estresse −5       │
│ O remédio não fez efeito.        [Voltar]  │
└────────────────────────────────────────────┘
```

- Coluna direita da ficha: Estresse, Cansaço, Vínculo e Força (proteínas). A linha de estado diz há quanto tempo falta
  tratar: "Doente · 34 h até piorar"; "À beira da morte · 20 h".
- Avisos na fazenda: adoeceu, à beira da morte, melhorou, e o de ovo com o motivo.
- O resultado da luta mostra Vínculo e Cansaço nos lugares de Fama e Estresse.
