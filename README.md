# rea_digimon

Port nativo para Linux de *Digimon World Championship* (Nintendo DS, USA, `YDIE`) por recompilação estática: o código ARM9 do jogo é traduzido para C e compilado para x86-64. O resto do hardware do DS vem do melonDS.

**Estado:** base do projeto, ainda sem código. Veja os marcos em [docs/plano-base.md](docs/plano-base.md).

- Decisão de arquitetura e marcos: [docs/plano-base.md](docs/plano-base.md)
- Pesquisa técnica (projetos, bibliotecas, ferramentas, MCPs): [docs/RESEARCH.md](docs/RESEARCH.md)
- Regras para o Claude Code: [CLAUDE.md](CLAUDE.md)

## Sua ROM

Este repositório não contém nenhum dado do jogo. Você precisa da sua própria cópia, colocada em `rom/YDIE.nds`:

| Campo | Valor |
|---|---|
| Jogo | Digimon World Championship (USA) |
| Código | `YDIE`, revisão 0 |
| SHA-1 | `6fe9ab535b0b4fdf1ed93998f808b0a04c6c0931` (64 MiB) |

Não compartilhe `rom/`, `extract/`, `build/` nem `golden/`: eles contêm o jogo ou material derivado dele.

## Licença

GPL-3.0-or-later (o arquivo `LICENSE` entra no marco M3, junto com o melonDS). *Digimon* é marca da Bandai Namco e Toei Animation; este projeto não é afiliado a elas nem à Nintendo.
