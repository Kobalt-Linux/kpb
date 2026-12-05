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

## Desenvolvimento

O ambiente de desenvolvimento é um contêiner ([`container/Containerfile`](container/Containerfile)).
Os pacotes da imagem vêm de um único dia do Arch Linux Archive, então todas as máquinas
compilam com as mesmas versões. O único requisito no host é o **podman**:

```sh
container/dev.sh check    # build, testes, formatação e shellcheck
container/dev.sh test     # build e testes
container/dev.sh tidy     # clang-tidy nos .cpp alterados
container/dev.sh shell    # shell dentro do contêiner
```

A imagem é criada no primeiro uso. Os testes de unidade rodam como usuário comum, e os de
integração rodam como root do contêiner, porque mudam donos de arquivos e usam `chroot`.
Nenhum teste toca o `/` do host.

## Licença

- Código: [GPL-3.0-or-later](LICENSE).
- Documentação (`docs/`): [CC-BY-SA-4.0](docs/LICENSE).
