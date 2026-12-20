# melonDS de referência (M2)

## Onde fica

- Código: `~/.local/src/melonDS`, no commit `906e9ebb27da` (`1.1-75-g906e9eb`), o mesmo que o FFCC fixa e que entra como submódulo no M3.
- Frontend com janela e stub GDB: `~/.local/src/melonDS/build/melonDS`.
  ```bash
  cmake -S ~/.local/src/melonDS -B ~/.local/src/melonDS/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DENABLE_GDBSTUB=ON -DBUILD_QT_SDL=ON
  ninja -C ~/.local/src/melonDS/build
  ```
- A configuração fica em modo portátil, `~/.local/src/melonDS/build/portable/melonDS.toml`, sem tocar em `~/.config`. O stub GDB está ligado nesse arquivo (ARM9 na porta 3333, ARM7 na 3334).

## Executor headless (`tools/capture`)

O executor liga o núcleo do melonDS a um `main` próprio, sem janela. Ele grava capturas em frames exatos, hashes por frame, dumps do slot de overlay e lê input roteirizado. As opções e o formato do roteiro estão no topo de [tools/capture/capture.cpp](../../tools/capture/capture.cpp).

```bash
tools/golden.sh                                        # gera golden/ (compila o executor se faltar)
python3 -I tools/ovl_check.py extract/ golden/dumps/   # confere os overlays
```

Para descobrir coordenadas de toque, rode com várias `--shot` e olhe as imagens: a tela de baixo começa em y = 192 na imagem empilhada.

## Stub GDB

```bash
~/.local/src/melonDS/build/melonDS rom/YDIE.nds &      # abre a janela, o stub escuta em :3333/:3334
gdb-multiarch -batch -x tools/gdb/dump_slot.gdb        # dump do slot para build/gdb/
python3 -I tools/ovl_check.py extract/ build/gdb/
```

O stub escuta em **todas as interfaces** (`0.0.0.0`), não só em localhost. Enquanto a janela estiver aberta, qualquer máquina da rede local consegue ler e escrever a memória emulada. Feche o melonDS quando terminar.

## Armadilhas encontradas

- **`GDBSTUB_ENABLED` muda o layout das classes `NDS` e `ARM`**, e o melonDS o define com `add_definitions()`, que não passa para quem inclui o núcleo como subdiretório. Um programa que liga o `core` precisa ter essa definição igual à do núcleo, senão os objetos ficam com tamanhos diferentes. O `tools/capture` compila o núcleo com o stub desligado. **Atenção para o M3:** confira como o FFCC trata isso.
- **TOML escrito à mão derruba o frontend** (`toml::serialization_error: an implicit table cannot have non-table value`) quando `[Instance0]` só existe implicitamente, via `[Instance0.Gdb]`. Deixe o melonDS gerar o arquivo e só acrescente seções depois.
- Sem BIOS real, `NeedsDirectBoot()` é verdadeiro: o jogo sempre começa por boot direto, sem o menu do firmware.
