# O Database no remake

Desenho: docs/desenho-remake-database.md. A lista sai de `album` (`remake/core/guide.{hpp,cpp}`); a tela é
`remake/game/ui/album_panel.{gd,tscn}`.

## O que faz

- **Guia de evolução, botão Database:** todas as espécies que uma fazenda pode ter, uma página por estágio, com quantas já foram vistas.
  Com a ROM e as receitas de fusão do repositório são 216.
- **Vista:** imagem, nome, atributo, família e caminhos percorridos; escolher abre os caminhos dela no guia.
- **Não vista:** silhueta e "???". A ponte nem entrega o nome à tela.
- As imagens são lidas uma por quadro, da folha original, para a página abrir na hora.
- O save não muda de versão.

## Como é conferido

- `ctest --preset dev -R remake_core_fusion` (`test_the_album`): quem entra na lista e o que conta como visto e percorrido.
- `remake_godot` (`test_album_panel`): a ponte, as páginas pelo controle, e a ida ao guia e a volta.

## Ficou de fora

As descrições do original; busca por nome; onde cada espécie vive; prêmios por completar.
