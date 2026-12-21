# Port para o navegador

Um site estático (GitHub Pages) em que a pessoa escolhe a própria ROM e joga. Tudo roda na máquina dela.
Desenho aprovado em 2026-12-21.

## Objetivo e limites

- **Nada do jogo no site.** O código recompilado é derivado da ROM. O site publica só o motor; a recompilação acontece
  no navegador, a partir da ROM escolhida, e o resultado fica guardado nele.
- **A ROM não sai da máquina.** Nenhum pedido de rede leva dados dela.
- **Portabilidade:** Chrome, Firefox e Safari, no computador e no celular. Por isso não usamos `SharedArrayBuffer`
  (exige cabeçalhos que o GitHub Pages não envia), *stack switching* nem *tail calls* do WebAssembly.
- **Fora da primeira versão:** alta resolução (WebGL), Wi-Fi e luta entre dois consoles.

## Caminhos avaliados

| Caminho | Por que não / por que sim |
|---|---|
| Publicar o jogo já recompilado em `.wasm` | Distribuiria código derivado da ROM. Descartado |
| Interpretar o ARM9 (melonDS puro) | Simples, mas lento: no nativo, 254 quadros/s contra 601 do port. Fica como rede de segurança |
| Recompilar em C no navegador | Exigiria um compilador C na página; só a compilação leva 51 s com 16 processos |
| **Emitir WebAssembly direto do recompilador** | Escolhido. A análise da ROM inteira leva 0,5 s no nativo |

## Arquitetura

```
página (web/)            worker
  escolhe a ROM  ──────►  engine.wasm: melonDS + ntr-runtime + ntr-recomp
  tela, som, toque ◄────  │  recompila a ROM ─► código do jogo (gerado aqui, guardado no navegador)
  save (exportar)         └─ mesma memória e mesma tabela de funções
```

**Código gerado sem pilha do hospedeiro.** No nativo, cada thread do jogo tem uma pilha própria (*fiber*). O navegador
não oferece isso de forma portátil. No WebAssembly, cada função do jogo é `fn(ponto) -> próximo endereço`:

- os registradores do DS ficam em `NtrCpu`; as variáveis locais só os guardam entre dois pontos de sincronização;
- depois de uma chamada, quem chamou compara o endereço devolvido com o seu endereço de retorno: igual, segue; diferente,
  devolve o valor adiante, até o despachante;
- o despachante continua em qualquer endereço de retorno ou ponto de espera. Trocar de thread é voltar até ele e
  continuar em outro endereço. A corrotina da medalha (`ov008:0x0211681C`) funciona sem caso especial.

**Mesmos ciclos do nativo.** O emissor cobra os ciclos e consulta o agendador nos mesmos lugares que o emissor de C.
Assim, `--frame-hash` (imagem e memória) tem de ser igual ao do `dwc-native`, frame a frame.

## Etapas e verificação

| Etapa | Pronto quando |
|---|---|
| W1. Núcleo do melonDS em WebAssembly | roda a rota de boot no Node; velocidade medida |
| W2. Emissor de WebAssembly | o difftest do recompilador passa também contra ele |
| W3. Runtime sem *fibers* | `--frame-hash` igual ao do `dwc-native` nos 38 400 frames da rota do M6, com 0 instruções interpretadas |
| W4. Página | escolher a ROM, jogar com som, toque e teclado, salvar, recarregar e continuar, no Chrome e no Firefox |
| W5. Publicação | GitHub Actions monta o site sem ROM; a guarda contra dados do jogo passa no que será publicado |

### Resultados (2026-12-21)

| Etapa | Verificação | Resultado |
|---|---|---|
| W1 | `ydie-capture` em WebAssembly, no Node | 130 a 138 frames/s, tudo interpretado |
| W2 | `difftest.py --wasm` | todas as categorias passam contra o Unicorn |
| W3 | `ctest --preset web -R as_native` | 38 400 frames iguais (imagem e memória), 0 instruções interpretadas, ~300 frames/s no Node |
| W4 | `web/tests/browser.py` | Chromium 145 e Firefox 146 do Playwright: ROM em `.nds` e `.zip`, recusas, som, menu, save, segunda visita, duas abas, celular em pé e deitado, navegador que não guarda nada |
| W4 | `web/tests/speed.py` | 1,6 a 3,1 ms por frame no Chrome 159 e no Firefox 158 instalados (PC); abre em ~1 s |
| W5 | cópia limpa sem ROM, mesmos comandos do fluxo | site idêntico byte a byte ao montado aqui; a guarda não acha nenhum trecho da ROM nele |

Não testado: Safari, celulares de verdade e a publicação em si.

### Decisões da página

- **Ritmo:** quem marca é a tela. Perto de um número inteiro de atualizações por frame (60, 120, 240 Hz), o jogo segue a tela e nenhuma imagem dura mais que a outra; nas outras taxas, segue o relógio (`web/pace.mjs`).
- **Som:** a mesma reserva do port nativo, tocando até 2 % mais rápido ou devagar para mantê-la (`web/sound.mjs`).
- **Nada sai da página:** a política de segurança em `index.html` só deixa buscar arquivos do próprio site.
- **Código guardado:** vale só para o mesmo `engine.wasm` (SHA-256), porque os endereços do motor estão nele. Outro motor, ou um código estragado, e ele é refeito.
- **Uma aba por vez:** duas gravariam o save uma por cima da outra.

## O que precisa ser conferido em cada etapa

1. ROM errada, cortada ou alterada: recusa com mensagem clara, ou aceita pelas mesmas regras do nativo.
2. Aba em segundo plano, computador lento, som bloqueado até o primeiro toque: o jogo pausa ou atrasa, sem quebrar.
3. Save: gravado a cada vez que o jogo salva; sobrevive a recarregar; pode ser exportado e importado.
4. Motor atualizado no site: o jogo guardado de uma versão antiga é refeito.
5. Navegador sem espaço ou em janela anônima: joga mesmo assim e avisa que o save não ficará guardado.
