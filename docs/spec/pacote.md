# Formato do pacote `.kpkg.tar.zst`

Status: **revisada** (2026-11-28). O contêiner tar + zstd foi decidido na D4. As
referências Dn apontam para [decisões](../decisoes.md).

## Nome do arquivo

```
<pkgname>-<pkgver>-<pkgrel>-<arch>.kpkg.tar.zst
zlib-1.3.1-1-x86_64.kpkg.tar.zst
```

O nome é só conveniência. A fonte da verdade é o `.KPKGINFO` dentro do pacote.

O **epoch não entra no nome do arquivo** (D51), porque o `:` não sobrevive em releases
do GitHub. Não há risco de colisão: o epoch só serve para ordenar valores diferentes
de `pkgver`. Todos os componentes do nome usam apenas `[A-Za-z0-9._-]`.

## Contêiner

- Tar no formato **pax**, comprimido com **zstd**. O nível é configurável no `build.conf`
  (padrão 19, multithread). O **checksum do frame** zstd fica sempre ativado, para
  detectar corrupção no download (D53).
- As entradas de metadados vêm **primeiro**, nesta ordem, para que possam ser lidas sem
  descomprimir o pacote inteiro:

| Entrada | Obrigatória | Conteúdo |
|---|---|---|
| `.KPKGINFO` | sim | Metadados do pacote |
| `.FILES` | sim | Manifesto de arquivos com hashes |
| `.INSTALL` | não | Script de instalação |

- Em seguida vem a carga. Os caminhos são relativos à raiz (`usr/lib/libz.so.1`), sem `/`
  inicial, sem `..`, sem entradas absolutas, em UTF-8 válido e **sem caracteres de
  controle** (TAB, quebra de linha etc.), inclusive nos alvos de symlinks. As entradas
  estão **ordenadas por caminho, byte a byte**, e cada diretório aparece antes do seu
  conteúdo (D53).
- Nos cabeçalhos do tar, UID e GID numéricos são `0` e o instalador os ignora. Valem os
  nomes (`uname`/`gname`) e o `.FILES`. Os mtimes têm como teto o `SOURCE_DATE_EPOCH` (D50).

O instalador rejeita o pacote inteiro se qualquer uma dessas regras for violada.

Regras de leitura do contêiner:

- **Variantes de tar aceitas** (D83): ustar, pax interchange e pax restricted. O pax só
  grava um cabeçalho estendido quando precisa, então um pacote pax sem nenhum aparece
  como ustar. O formato GNU tar, o v7 e os demais são recusados.
- **Barra final em diretórios** (D84): numa entrada de diretório do tar, uma única `/`
  final é aceita e removida antes da comparação com o `.FILES`. Em arquivos e symlinks, a
  barra final é erro.
- **Tamanho máximo dos metadados** (D85): `.KPKGINFO` até 1 MiB, `.INSTALL` até 1 MiB e
  `.FILES` até 64 MiB. Acima disso, o pacote é recusado antes de qualquer outra leitura.
- **Compressão** (D87): só o descompressor zstd é ativado. Um pacote com outra compressão
  falha já na abertura, sem que nenhum outro descompressor rode sobre dados não confiáveis.

## `.KPKGINFO`

Texto UTF-8, uma linha `chave = valor` por entrada. **Não há comentários.** A primeira
linha é obrigatoriamente `format = <n>`, e o instalador recusa um formato que não
conhece antes de ler o resto. Chaves de lista se repetem e são sempre **no singular** (D44).

```
format = 1
pkgname = zlib
pkgver = 1.3.1-1
pkgdesc = Biblioteca de compressão
url = https://zlib.net
arch = x86_64
license = Zlib
builddate = 1764280800
packager = Nome <email>
size = 412672
depend = glibc
depend = so:libc.so.6
provide = so:libz.so.1
backup = etc/exemplo.conf
```

| Chave | Conteúdo | Origem no KPBUILD | Repete |
|---|---|---|---|
| `format` | Versão do formato (hoje `1`) | — | não |
| `pkgname` | Nome do pacote | `pkgname` | não |
| `pkgver` | Versão completa `[epoch:]pkgver-pkgrel` | `epoch`, `pkgver`, `pkgrel` | não |
| `pkgdesc` | Descrição | `pkgdesc` | não |
| `url` | Página do projeto | `url` | não |
| `arch` | Arquitetura ou `any` | `arch` | não |
| `builddate` | `SOURCE_DATE_EPOCH` do build (D50) | — | não |
| `packager` | Quem construiu, `Nome <email>` | `build.conf` | não |
| `size` | Bytes instalados | — | não |
| `license` | Licença | `license` | sim |
| `depend` | Dependência | `depends` + `so:` automáticos (D37) | sim |
| `optdepend` | `nome: motivo` | `optdepends` | sim |
| `provide` | Nome fornecido | `provides` + `so:` automáticos (D37) | sim |
| `conflict` | Conflito | `conflicts` | sim |
| `replace` | Pacote substituído | `replaces` | sim |
| `backup` | Arquivo de configuração preservado | `backup` | sim |

Regras de leitura (D81):

- **Obrigatórias:** `format`, `pkgname`, `pkgver`, `pkgdesc`, `arch`, `builddate`, `size` e
  pelo menos um `license`. **Opcionais:** `url`, `packager` e as listas `depend`,
  `optdepend`, `provide`, `conflict`, `replace` e `backup`. Uma chave que não se repete
  não pode aparecer duas vezes.
- **Chave desconhecida é erro** dentro do `format = 1`. Chaves novas só entram junto com
  um `format` novo.
- Cada linha é exatamente `chave = valor`, separada no **primeiro** ` = `. O valor pode
  conter `=` (`provide = sh=5.2`). Não há linhas vazias; a quebra de linha final é opcional.
- `arch` aceita `[a-z0-9_]+` (ex.: `x86_64`, `aarch64`, `any`), porque entra no nome do
  arquivo (D51).
- `license` traz um identificador por linha, com os caracteres de um identificador SPDX
  (`[A-Za-z0-9.+-]`), inclusive `LicenseRef-*`. Expressões como `MIT OR Apache-2.0` não
  são aceitas.
- `optdepend` é sempre `nome: motivo`, com motivo não vazio.
- `builddate` e `size` são inteiros decimais.
- Versões e restrições seguem [versoes.md](versoes.md).

A origem do pacote (local ou de um repositório) **não** fica no `.KPKGINFO`: o mesmo
arquivo pode ser construído localmente e publicado depois. A origem é gravada pelo KPB
no banco, na instalação (D43).

## `.FILES`

Uma linha por entrada, campos separados por TAB, na mesma ordem das entradas do tar:

```
<tipo>	<modo octal>	<dono>	<grupo>	<tamanho>	<sha256 | alvo do link | ->	<caps | ->	<caminho>
d	0755	root	root	0	-	-	usr
d	0755	root	root	0	-	-	usr/bin
f	0755	root	root	72104	41ab…	cap_net_raw+ep	usr/bin/ping
d	0755	root	root	0	-	-	usr/lib
l	0777	root	root	0	libz.so.1.3.1	-	usr/lib/libz.so.1
f	0644	root	root	108632	9f2c…	-	usr/lib/libz.so.1.3.1
d	0755	root	root	0	-	-	var
d	0755	root	root	0	-	-	var/lib
d	0700	postgres	postgres	0	-	-	var/lib/postgres
```

Regras de leitura (D82):

- São exatamente 8 campos separados por TAB, uma entrada por linha, sem linhas vazias.
- **Modo:** exatamente 4 dígitos octais (`0644`, `4755`).
- **Dono e grupo:** a regra de nomes do `sysusers.d`, `[a-z_][a-z0-9_-]*` (`root`,
  `postgres`, `kpb-user`).
- **Hash:** 64 dígitos hexadecimais minúsculos, só para `f`. Em `d` o campo é `-`; em `l`,
  é o alvo do symlink.
- **Capabilities:** só em `f`. Em diretórios e symlinks, o campo é `-`.
- **Manifesto vazio** é válido: um metapacote pode não ter arquivos.

Donos e grupos aparecem **por nome**, nunca por número (D15). O instalador resolve os
nomes na raiz de destino. As capabilities usam a notação textual do `cap_from_text(3)` e
também ficam gravadas no xattr pax `security.capability` do tar.

Tipos: `f` arquivo, `d` diretório, `l` symlink. O tipo `h` (hardlink) fica **reservado**
para um eventual suporte nativo e hoje é inválido (D24). Nós de dispositivo, FIFOs e
sockets são proibidos (D25). Diretórios e symlinks têm tamanho `0`, e symlinks têm modo `0777`.

**Todo diretório pai** de uma entrada precisa constar no `.FILES` (e no tar). Um pacote
com diretório pai implícito é rejeitado (D54).

### O manifesto é verificado (D52)

- O conjunto de entradas do tar precisa ser **idêntico** ao do `.FILES`: mesmos caminhos,
  mesmos tipos, na mesma ordem. Isso inclui não conter nenhuma entrada de hardlink, o
  que fecha por construção o ataque de "hardlink para um arquivo do sistema seguido de escrita".
- O SHA-256 de cada arquivo é calculado **durante a extração** e comparado com o do `.FILES`.
- Qualquer divergência aborta a transação e apaga os `.kpb-tmp`.

O `.FILES` serve para a verificação de conflitos antes de extrair, para o `kpb verify`
e para a gravação no banco local sem precisar reler o tar.

## Conflitos com o disco (D52)

Antes de extrair qualquer coisa, para cada arquivo ou symlink do pacote:

| Situação do caminho no disco | Resultado |
|---|---|
| Não existe | Instala |
| Pertence à versão antiga do mesmo pacote (atualização) | Substitui |
| Pertence a outro pacote | **Conflito**: aborta |
| Existe e não pertence a nenhum pacote | **Conflito**: aborta. A exceção são os caminhos de `backup` (abaixo) |

Diretórios que já existem são aceitos e compartilhados (o pacote passa a referenciá-los).
Se o tipo no disco for diferente do tipo no pacote (ex.: diretório no lugar de um
arquivo), é conflito.

## Scripts de instalação (`.INSTALL`)

O `.INSTALL` é um script bash com funções opcionais:

```bash
pre_install()  { :; }   # $1 = nova versão
post_install() { :; }
pre_upgrade()  { :; }   # $1 = nova versão, $2 = versão antiga
post_upgrade() { :; }
pre_remove()   { :; }   # $1 = versão atual
post_remove()  { :; }
```

Os scripts rodam como root, com `chroot` em `--root` quando ele é diferente de `/`. Uma
falha numa função `post_*` gera aviso e não desfaz a transação. Uma falha numa função `pre_*`
aborta a transação (D17).

## Usuários e grupos

Um pacote que precisa de usuários ou grupos próprios instala um arquivo
`usr/lib/sysusers.d/<nome>.conf`, no formato `sysusers.d(5)`:

```
g postgres -
u postgres - "PostgreSQL" /var/lib/postgres
```

O KPB tem uma implementação própria desse formato e não depende do systemd. No 1º marco,
ela cobre as linhas `u`, `g` e `m`, com UID/GID automático (`-`) ou fixo.

Regras do formato (D96):

- **IDs aceitos:** `-` (automático), `N` (fixo) e, só em `u`, `N:grupo`, com o grupo primário
  pelo nome ou pelo número. Um caminho de arquivo no lugar do ID é erro.
- **Grupo de um `u`:** sem grupo declarado, o `u` cria também o grupo de mesmo nome, se ele
  não existir. Com UID e GID automáticos, os dois recebem o **mesmo número**: o maior livre
  nas duas listas. Sem número comum livre, cada um é alocado separadamente.
- **Valores de `-`:** home `/`, shell `/usr/bin/nologin` e GECOS vazio.
- **Outros tipos de linha** (como `r` ou `u!`) são ignorados com aviso, porque arquivos do
  upstream costumam tê-los.
- **Detalhes** (D99): um UID fixo cujo grupo de mesmo nome ainda não existe dá ao grupo o
  mesmo número, se livre, ou um GID automático. `N:grupo` com número exige um grupo com
  aquele GID. Uma linha `m` exige o usuário (o `root` conta) e o grupo. As linhas são
  aplicadas na ordem `g`, `u`, `m`, qualquer que seja a ordem no arquivo. GECOS, home e
  shell não aceitam `:`, caracteres de controle nem texto que não seja UTF-8. Um
  `login.defs` com valor inválido, ou com mínimo maior que o máximo, é erro.

Contas existentes (D97):

- Uma conta com o mesmo nome **fica como está**, mesmo que o ID declarado seja outro.
- Um ID fixo já usado **por outra conta** é erro e aborta a transação.

Arquivos de contas (D98):

- Numa raiz vazia, o KPB cria `/etc` com modo `0755`, `passwd` e `group` com `0644`, e
  `shadow` e `gshadow` com `0600`. Arquivos existentes mantêm modo e dono.
- Cada arquivo é gravado de forma atômica: temporário, `fsync` e `rename`.
- A linha do `shadow` é `nome:!*:::::::`: conta bloqueada e sem data de troca de senha, para
  não depender do relógio.
- O lock `.pwd.lock` espera até 15 segundos, como o `lckpwdf(3)`.

- Usuários são criados antes da extração, em `<root>/etc/passwd`, `<root>/etc/group`,
  `<root>/etc/shadow` e, se existir, `<root>/etc/gshadow` (D53). A conta fica bloqueada e o
  shell é `/usr/bin/nologin`, a menos que o `sysusers.d` diga outra coisa.
- Enquanto grava esses arquivos, o KPB segura o mesmo lock que as ferramentas do shadow
  usam (`<root>/etc/.pwd.lock`, no protocolo do `lckpwdf(3)`). Assim, um `useradd`
  rodando ao mesmo tempo não corrompe os arquivos (D53). Com `--root`, o lock é o da raiz
  de destino, e por isso o KPB implementa o protocolo em vez de chamar o `lckpwdf`.
- UIDs/GIDs automáticos são alocados **de cima para baixo**, de `SYS_UID_MAX` até
  `SYS_UID_MIN` (o mesmo vale para GIDs), pulando os já usados. Os limites vêm de
  `<root>/etc/login.defs`. Sem esse arquivo, o padrão é 100–999 (D31).
- `root:root` (0:0) é **embutido**: o KPB resolve esse nome sem consultar o `passwd`,
  e assim o primeiro pacote pode ser instalado numa raiz vazia (D31).
- **Usuários e grupos nunca são removidos**, nem quando o pacote sai. Reaproveitar o UID
  depois entregaria arquivos órfãos a um usuário novo.

## Arquivos de backup

Para cada caminho listado em `backup` (o "antigo" é o hash registrado no banco na instalação anterior):

| Situação | Ação |
|---|---|
| Instalação nova, arquivo não existe no disco | Instala |
| Instalação nova, arquivo já existe no disco sem dono | Mantém o do disco, grava o novo como `<caminho>.kpbnew` e avisa (D53) |
| Atualização, disco igual ao antigo | Sobrescreve com o novo |
| Atualização, disco já igual ao novo | Nada a fazer |
| Atualização, disco modificado, novo igual ao antigo | Mantém o do disco |
| Atualização, disco modificado, novo diferente | Mantém o do disco; grava o novo como `<caminho>.kpbnew` e avisa |
| Atualização, arquivo apagado pelo administrador | Instala o novo (D53) |

Na remoção, um arquivo de backup modificado é renomeado para `<caminho>.kpbsave`
em vez de ser apagado.

Detalhes (D113): o hash antigo vem da tabela `backups` ou, se o caminho não era `backup`
na versão antiga, do `files` dela. Um caminho de `backup` que no disco não é arquivo comum
é conflito. `.kpbnew` e `.kpbsave` já existentes são sobrescritos. Um `<caminho>.kpb-tmp` no
disco é conflito, a menos que a última transação tenha falhado e o deixado lá (D192).
