# Especificação do KPBUILD

Status: **revisada** (2026-11-28). Estilo PKGBUILD tradicional (D3). As referências Dn
apontam para [decisões](../decisoes.md).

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
| `pkgname` | string | sim | `[a-z0-9][a-z0-9._-]*`, sem `+` (D51). Ex.: `libsigc++` vira `libsigcxx` |
| `pkgver` | string | sim | Versão upstream. Caracteres permitidos em [versoes.md](versoes.md#formato-da-versão) (D49) |
| `pkgrel` | inteiro ≥ 1 | sim | Revisão da receita; volta a 1 quando `pkgver` muda |
| `epoch` | inteiro ≥ 0 | não | Força ordenação quando o esquema de versões upstream muda |
| `pkgdesc` | string | sim | Descrição em uma linha |
| `url` | string | não | Página do projeto |
| `license` | array | sim | Identificadores SPDX, ou `LicenseRef-<nome>` para licenças sem identificador |
| `arch` | array | sim | Arquiteturas suportadas, ou `any`. Um pacote `any` com ELF é erro de build |
| `depends` | array | não | Dependências de execução ([sintaxe](versoes.md#restrições)) |
| `makedepends` | array | não | Dependências só de build |
| `checkdepends` | array | não | Dependências só de `check()` |
| `optdepends` | array | não | `"nome: motivo"` |
| `provides` | array | não | Nomes virtuais, com versão opcional (`sh`, `editor`). Os `so:` são gerados automaticamente (D37) |
| `conflicts` | array | não | Pacotes que não podem coexistir |
| `replaces` | array | não | Pacotes que este substitui (usado na atualização via repositório) |
| `backup` | array | não | Arquivos de configuração preservados (caminhos relativos, sem `/` inicial). Cada um precisa existir no `$pkgdir` como arquivo comum |
| `source` | array | não | URLs ou arquivos do diretório da receita; aceita `nome::url` para renomear |
| `noextract` | array | não | Nomes de fontes que não devem ser extraídas automaticamente |
| `sha256sums` | array | se houver `source` | Um por fonte, **inclusive arquivos locais**. Sem `SKIP` no 1º marco |
| `options` | array | não | `strip`/`!strip`, `check`/`!check`, `docs`/`!docs`, `staticlibs`/`!staticlibs`, `autodeps`/`!autodeps` |
| `install` | string | não | Nome de um arquivo do diretório da receita (ex.: `zlib.install`), empacotado como `.INSTALL` ([formato](pacote.md#scripts-de-instalação-install)) |
| `attrs` | array | não | Dono, modo e capabilities de caminhos ([abaixo](#donos-modos-e-capabilities)) |

Uma variável do tipo errado (string no lugar de array ou o contrário) é erro (D121). O
`arch` gravado no pacote é `any`, que não pode vir junto de outra arquitetura, ou a
máquina que constrói, que precisa estar na lista (D122).

## Fluxo do build

1. **Como root** (ou como o usuário que chamou): cria o `<builddir>` (arquitetura, 2.4),
   copia a receita para `<builddir>/recipe` e rebaixa os privilégios para o `kpb-user`
   quando chamado como root (D14).
2. **Sem privilégios**, daqui em diante (D48):
   1. Lê os metadados do KPBUILD.
   2. Verifica se `depends` e `makedepends` estão instalados, e também `checkdepends` se
      `check()` for rodar. Se faltar algo, aborta e lista o que falta. O build não instala
      dependências.
   3. Baixa as fontes para o `SRCDEST` (ou as reaproveita do cache), verifica os
      `sha256sums` e extrai em `$srcdir` tudo que não está em `noextract`.
   4. Executa as fases (abaixo).
   5. Faz o pós-processamento e gera o pacote dentro do `<builddir>`.
3. **De volta ao processo que chamou:** valida o pacote gerado e copia o pacote e o log
   para o `PKGDEST` (D35).

Como root, o `SRCDEST` padrão (`/var/cache/kpb/src/`) pertence ao `kpb-user`. Assim, nenhum
dado baixado da internet é lido ou extraído com privilégios de root.

## Funções

Todas são opcionais, com exceção de `package()`. Elas rodam nesta ordem, cada uma num
subshell, a partir de `$srcdir`, com `set -e` e **`umask 0022`**:

1. `prepare()` — patches e ajustes nas fontes.
2. `build()` — compilação.
3. `check()` — testes; pulada com `!check` ou `kpb build --nocheck`.
4. `package()` — instala em `$pkgdir`. É a única fase que escreve em `$pkgdir`; as outras escrevem só em `$srcdir` e `$HOME`.

## Ambiente das fases

| Variável | Valor |
|---|---|
| `srcdir` | `<builddir>/src` — fontes extraídas |
| `pkgdir` | `<builddir>/pkg` — raiz do pacote |
| `HOME` | `<builddir>/home`, descartável (D33) |
| `startdir` | `<builddir>/recipe`, a cópia do diretório da receita (D14) |
| `CFLAGS`, `CXXFLAGS`, `LDFLAGS`, `MAKEFLAGS` | Vindos de `build.conf` |
| `CARCH` | Arquitetura alvo |
| `SOURCE_DATE_EPOCH` | O de quem chamou, se definido; senão, o instante de início do build (D129). Também vira o `builddate` e o teto dos mtimes do tar |

O ambiente começa limpo. Somente `PATH`, `LANG`/`LC_*` e as variáveis acima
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
  separados por espaço. Um mesmo caminho só pode aparecer uma vez (D93).
- As chaves do 1º marco são `owner`, `group`, `mode` (octal) e `caps` (notação do
  `cap_from_text(3)`). Uma chave desconhecida é erro, para que um erro de digitação não
  passe despercebido. Chaves novas (xattrs, rótulos de segurança) entram em versões
  futuras do formato.
- Só caminhos exatos no 1º marco. Globs (`usr/lib/foo/*`) ficam para o futuro (D34).
- Um caminho em `attrs` que não exista no `$pkgdir` é erro.
- `owner`/`group` são nomes. Eles precisam existir na raiz de destino na hora da
  instalação, normalmente declarados por um arquivo `sysusers.d`
  ([spec](pacote.md#usuários-e-grupos)).

**Donos sem origem conhecida (D32):** o build **avisa** quando um `owner` ou `group` de
`attrs` não é uma conta do núcleo (`root` ou uma conta declarada nos `usr/lib/sysusers.d/`
do sistema de build, como as do `kobalt-filesystem`) nem aparece num `sysusers.d` do
próprio pacote ou de uma dependência direta (em geral, um `acct-user-*` ou
`acct-group-*`). É só um aviso: a verificação definitiva acontece na instalação (D15).

**Bits sensíveis só com declaração (D16):** se um setuid, setgid ou capability (xattr
`security.capability`) aparecer no `$pkgdir` sem estar em `attrs`, o build falha. Assim,
cada binário privilegiado da distribuição fica visível numa linha de receita. Um arquivo
privilegiado também só pode ficar em diretórios de dono root e sem escrita para grupo ou
outros, em todos os níveis; o build e o instalador recusam o pacote caso contrário (D205).

## Pós-processamento (feito pelo KPB depois de `package()`)

- `strip` de binários ELF (salvo com `!strip`), com as opções do makepkg (D89): `--strip-all`
  em executáveis, `--strip-unneeded` em bibliotecas compartilhadas e `--strip-debug` em
  bibliotecas estáticas (`.a`). Arquivos objeto e módulos do kernel (ELF relocável, como
  `.o` e `.ko`) não passam pelo `strip` (D94). As opções poderão vir do `build.conf` no futuro.
- Remoção de `usr/share/doc` e `usr/share/info` com `!docs`. Com `!staticlibs`, um `libfoo.a`
  só é removido quando existe um `libfoo.so` no mesmo diretório, como no makepkg: bibliotecas
  que só existem na versão estática são mantidas (D90).
- Páginas de manual **não** são comprimidas; o zstd do pacote já cuida do tamanho (D22).
- **Hardlinks** são convertidos em symlinks relativos para o primeiro caminho do
  grupo, em ordem alfabética, com aviso no log (D24).
- **Dependências de bibliotecas automáticas (D37):** o KPB lê os ELF do `$pkgdir`. Cada
  `SONAME` de biblioteca compartilhada vira `provide = so:<soname>` (ex.: `so:libz.so.1`).
  Cada `NEEDED` que não é satisfeito pelo próprio pacote vira `depend = so:<soname>`.
  Um `NEEDED` que nenhum pacote instalado no sistema de build fornece gera aviso. As
  entradas geradas vão para o `.KPKGINFO` junto com as declaradas na receita.
  Um `NEEDED` com `/` (caminho fixo, em vez de soname) fica fora da geração e gera aviso
  (D92). Um soname com caracteres fora da regra de nomes (D69) é erro de build (D95).
  `!autodeps` desliga a geração (ex.: firmware, binários pré-compilados com bibliotecas embutidas).
- **Nós de dispositivo, FIFOs e sockets** no `$pkgdir` são erro de build (D25).
- **Xattrs, ACLs e rótulos de segurança** que não foram declarados em `attrs` são descartados,
  com aviso no log (D26). Os de `attrs` (hoje só `caps`) são aplicados pelo empacotador.
- **Caminhos proibidos** (erro, D88): qualquer entrada **dentro** de `usr/local`, `tmp`,
  `var/tmp`, `run`, `var/run` ou `home` (criados em tempo de execução ou reservados ao
  administrador, D47). O próprio diretório pode estar no pacote, porque o `kobalt-filesystem`
  precisa criá-los (ex.: `attrs=('tmp mode=1777')`).
- **Referências ao `<builddir>`** embutidas em arquivos do pacote geram aviso.
- **Caminhos ou alvos de symlink** que não são UTF-8 válido ou que contêm caracteres de controle são erro (D53).

## Fontes

- A extração automática cobre `.tar.*`, `.tgz` e `.zip`, exceto o que estiver em
  `noextract`. Patches são aplicados em `prepare()` pelo autor; não há aplicação automática.
- Fontes VCS (`git+https://...#tag=v1.0`) ficam para o futuro (D19).
- Fontes ficam em cache no `SRCDEST` (D35), indexadas pelo hash: `SRCDEST/<sha256>/<nome>` (D124).
- O nome de uma fonte é o dado em `nome::url`, o último componente do caminho da URL ou o
  nome do arquivo local, que precisa ser um nome simples, sem `/` (D123). Downloads usam
  `https`, `http` ou `ftp` (D125), seguem até 10 redirecionamentos para esses mesmos
  protocolos e sempre verificam o certificado TLS (D138–D146).
- Cada fonte é copiada para `$srcdir/<nome>`, além da extração (D126, D193). Uma entrada
  do cache com hash errado é baixada de novo.

## Fora do 1º marco

- Pacotes divididos (vários `pkgname` num KPBUILD, `package_<nome>()`).
- `pkgver()` dinâmico para fontes VCS.
- Assinatura de fontes (`validpgpkeys`).
