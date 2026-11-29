# Especificação do KPBUILD

Status: **rascunho**. Estilo PKGBUILD tradicional (decidido); os detalhes abaixo são proposta.

O `KPBUILD` é um script bash que declara variáveis e funções. Ele fica num diretório
junto com patches e arquivos auxiliares. O KPB faz `source` dele num ambiente limpo.

## Exemplo

```bash
pkgname=zlib
pkgver=1.3.1
pkgrel=1
pkgdesc="Biblioteca de compressão"
url="https://zlib.net"
license=('Zlib')
arch=('x86_64')
depends=('glibc')
makedepends=()
source=("https://zlib.net/zlib-$pkgver.tar.xz")
sha256sums=('<sha256 do tarball>')   # ilustrativo

build() {
    cd "zlib-$pkgver"
    ./configure --prefix=/usr
    make
}

check() {
    cd "zlib-$pkgver"
    make check
}

package() {
    cd "zlib-$pkgver"
    make DESTDIR="$pkgdir" install
}
```

## Variáveis

| Variável | Tipo | Obrigatória | Descrição |
|---|---|---|---|
| `pkgname` | string | sim | `[a-z0-9][a-z0-9+._-]*` |
| `pkgver` | string | sim | Versão upstream; não pode conter `-` nem `:` |
| `pkgrel` | inteiro ≥ 1 | sim | Revisão da receita; volta a 1 quando `pkgver` muda |
| `epoch` | inteiro ≥ 0 | não | Força ordenação quando o esquema de versões upstream muda |
| `pkgdesc` | string | sim | Descrição em uma linha |
| `url` | string | não | Página do projeto |
| `license` | array | sim | Identificadores SPDX |
| `arch` | array | sim | Arquiteturas suportadas, ou `any` |
| `depends` | array | não | Dependências de execução ([sintaxe](versoes.md#restrições)) |
| `makedepends` | array | não | Dependências só de build |
| `checkdepends` | array | não | Dependências só de `check()` |
| `optdepends` | array | não | `"nome: motivo"` |
| `provides` | array | não | Nomes virtuais, com versão opcional (`sh`, `libz.so=1`) |
| `conflicts` | array | não | Pacotes que não podem coexistir |
| `replaces` | array | não | Pacotes que este substitui (usado na atualização via repositório) |
| `backup` | array | não | Arquivos de configuração preservados (caminhos relativos, sem `/` inicial) |
| `source` | array | não | URLs ou arquivos locais; aceita `nome::url` para renomear |
| `sha256sums` | array | se houver `source` | Um por fonte; `SKIP` só para fontes VCS |
| `options` | array | não | Flags de build: `strip`/`!strip`, `check`/`!check`, `docs`/`!docs`, `staticlibs`/`!staticlibs` |
| `install` | string | não | Arquivo `.install` com hooks ([formato](pacote.md#hooks)) |
| `attrs` | array | não | Dono, modo e capabilities de caminhos ([abaixo](#donos-modos-e-capabilities)) |

## Funções

Todas são opcionais, com exceção de `package()`. Elas rodam nesta ordem, cada uma num
subshell, a partir de `$srcdir`, com `set -e`:

1. `prepare()` — patches e ajustes nas fontes.
2. `build()` — compilação.
3. `check()` — testes; pulada com `!check` ou `kpb build --nocheck`.
4. `package()` — instala em `$pkgdir`. Deve ser a única fase que escreve fora de `$srcdir`.

## Ambiente das fases

| Variável | Valor |
|---|---|
| `srcdir` | `<builddir>/src` — fontes extraídas |
| `pkgdir` | `<builddir>/pkg` — raiz do pacote |
| `startdir` | Diretório do KPBUILD |
| `CFLAGS`, `CXXFLAGS`, `LDFLAGS`, `MAKEFLAGS` | Vindos de `build.conf` |
| `CARCH` | Arquitetura alvo |

O ambiente começa limpo. Somente `PATH`, `HOME`, `LANG`/`LC_*` e as variáveis acima
são repassadas.

## Donos, modos e capabilities

O `package()` roda sem privilégios e **não faz `chown`** (não há fakeroot). Por padrão,
todo arquivo sai como `root:root`, com o modo que tinha no `$pkgdir` sem os bits
especiais. Tudo o que for diferente disso é declarado em `attrs`:

```bash
attrs=(
  'var/lib/postgres  owner=postgres group=postgres mode=0700'
  'usr/bin/sudo      mode=4755'
  'usr/bin/ping      caps=cap_net_raw+ep'
)
```

- Cada item é um caminho (relativo, sem `/` inicial) seguido de pares `chave=valor`
  separados por espaço.
- As chaves do 1º marco são `owner`, `group`, `mode` (octal) e `caps` (notação do
  `cap_from_text(3)`). Uma chave desconhecida é erro, para que um erro de digitação não
  passe despercebido. Chaves novas (xattrs, rótulos de segurança) entram em versões
  futuras do formato.
- Globs (`usr/lib/foo/*`) estão em aberto. No 1º marco, só caminhos exatos.
- Um caminho em `attrs` que não exista no `$pkgdir` é erro.
- `owner`/`group` são nomes. Eles precisam existir na raiz de destino na hora da
  instalação, normalmente declarados por um arquivo `sysusers.d`
  ([spec](pacote.md#usuários-e-grupos)).

**Bits sensíveis só com declaração (D16):** se um setuid, setgid ou capability (xattr
`security.capability`) aparecer no `$pkgdir` sem estar em `attrs`, o build falha. Assim,
cada binário privilegiado da distribuição fica visível numa linha de receita.

## Pós-processamento (feito pelo KPB depois de `package()`)

- `strip` de binários ELF (salvo com `!strip`).
- Remoção de `usr/share/doc` e `usr/share/info` com `!docs`; remoção de `*.a` com `!staticlibs`.
- Páginas de manual **não** são comprimidas; o zstd do pacote já cuida do tamanho (D22).
- **Hardlinks** são convertidos em symlinks relativos para o primeiro caminho do
  grupo, em ordem alfabética, com aviso no log (D24).
- **Nós de dispositivo, FIFOs e sockets** no `$pkgdir` são erro de build (D25).
- **Xattrs, ACLs e rótulos de segurança** que não foram declarados em `attrs` são descartados,
  com aviso no log (D26). Os de `attrs` (hoje só `caps`) são aplicados pelo empacotador.
- Rejeição de caminhos proibidos no pacote: `usr/local`, `tmp`, `var/tmp`, `home`, `$srcdir`/`$pkgdir` embutidos em scripts *(aviso)*.

## Fontes

- A extração automática cobre `.tar.*`, `.tgz` e `.zip`. Patches são aplicados em `prepare()`
  pelo autor; não há aplicação automática.
- Fontes VCS (`git+https://...#tag=v1.0`) ficam para o futuro (D19).
- Fontes ficam em cache em `/var/cache/kpb/src/`, indexadas pelo hash.

## Fora do 1º marco

- Pacotes divididos (vários `pkgname` num KPBUILD, `package_<nome>()`).
- `pkgver()` dinâmico para fontes VCS.
- Assinatura de fontes (`validpgpkeys`).
