# KPB — Kobalt Package Builder

Gerenciador de pacotes misto planejado para o futuro **Kobalt Linux**. Ele gerencia
pacotes de duas formas:

- **Binários**: instala pacotes `.kpkg.tar.zst` vindos de repositórios.
- **Fontes**: constrói pacotes a partir de receitas `KPBUILD`, no estilo tradicional do PKGBUILD.

As duas formas geram o mesmo formato de pacote e passam pelo mesmo instalador.

## Estado

Fase de **implementação do 1º marco**: receita → build → pacote → instalar/remover, com
banco local. A arquitetura e as especificações estão revisadas (veja abaixo).

## Documentação

- [Arquitetura](docs/arquitetura.md)
- [Especificação do KPBUILD](docs/spec/kpbuild.md)
- [Formato do pacote](docs/spec/pacote.md)
- [Banco de dados local](docs/spec/banco-local.md)
- [Versões e dependências](docs/spec/versoes.md)
- [Hooks globais](docs/spec/hooks.md)
- [Convenções de código](docs/convencoes.md)
- [Decisões e questões em aberto](docs/decisoes.md)

## Licença

- Código: [GPL-3.0-or-later](LICENSE).
- Documentação (`docs/`): [CC-BY-SA-4.0](docs/LICENSE).
