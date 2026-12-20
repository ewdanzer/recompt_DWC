# Ghidra no projeto — decisão do M1

## Resumo

- **Banco de dados:** Ghidra **11.2.1** + dsd-ghidra 0.7.0, em `ghidra/DWC` (fora do git). Só o ARM9: estático, ITCM, DTCM e os 22 overlays, cada overlay no seu próprio espaço de endereços (`arm9_ovNNN::`).
- **Fonte da verdade dos nomes:** `config/ydie/dsd/**/symbols.txt`. O Ghidra recebe os nomes por `tools/ghidra/sync.sh`; renomes feitos na GUI precisam voltar para o `symbols.txt` à mão.
- **Uso pelo Claude Code:** `tools/ghidra/decomp.sh <módulo:endereço>...`, só leitura, cerca de 3 s por chamada.
- **pyghidra-mcp: descartado por enquanto.** Ele exige o módulo PyGhidra, que só existe a partir do Ghidra 11.3 (`Ghidra/Features/PyGhidra/lib/PyGhidra.jar does not exist`). O dsd-ghidra 0.7.0 exige exatamente o 11.2.1.

## Como foi montado

1. **Import, feito uma vez e com tela.** O loader do dsd-ghidra pergunta "ARM7 ou ARM9" numa janela, mesmo no modo headless. A resposta é **ARM9**.
   ```bash
   ~/.local/opt/ghidra_11.2.1_PUBLIC/support/analyzeHeadless ghidra DWC -import rom/YDIE.nds -loader DsRomLoader -noanalysis
   ```
   Não rode a autoanálise do Ghidra antes de sincronizar: ela cria funções erradas.
2. **Sincronização com o dsd, a cada mudança nos `symbols.txt`:** `tools/ghidra/sync.sh`. Usa `tools/ghidra/SyncDsdHeadless.java`, uma cópia do `SyncDsd.java` do dsd-ghidra (MIT) em que a janela de escolha da config foi trocada por um argumento.
3. **Decompilação:** `tools/ghidra/decomp.sh arm9:0x02043118 ov009:0x021131e4 itcm:0x01ff8000`. `tools/ghidra/decomp.sh --blocks` lista os blocos de memória.

## Problema encontrado e corrigido

O dsd embutido no dsd-ghidra (0.12.0) abortava a sincronização em oito entradas de 4 bytes da ITCM (`b .L_01ffd4a0`), porque decodificava as tabelas de salto seguintes como código. Essas entradas viraram `label` em `config/ydie/dsd/arm9/itcm/symbols.txt`. O dsd 0.12.1 da linha de comando aceita a mudança (`dsd dis` sem erros). Detalhes em [rom-facts.md](../rom-facts.md#código-escrito-à-mão-na-itcm).

## Se quisermos um MCP depois

Instalar um Ghidra ≥ 11.3 separado (por exemplo, o 12.x) só para o MCP, abrindo uma **cópia** de `ghidra/DWC`. O Ghidra mais novo converte o projeto, e ele não volta a abrir no 11.2.1. A cópia teria de ser refeita após cada `sync.sh`. Hoje o `decomp.sh` cobre o que o MCP daria (decompilação por endereço) sem esse custo.
