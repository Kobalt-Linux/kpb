# Formato do pacote `.kpkg.tar.zst`

Status: **rascunho**. O contêiner tar + zstd é decidido; o resto é proposta.

## Nome do arquivo

```
<pkgname>-[<epoch>:]<pkgver>-<pkgrel>-<arch>.kpkg.tar.zst
zlib-1.3.1-1-x86_64.kpkg.tar.zst
```

O nome é só conveniência. A fonte da verdade é o `.KPKGINFO` dentro do pacote.

## Conteúdo

Um arquivo tar (formato pax), comprimido com zstd. As entradas de metadados vêm
**primeiro**, nesta ordem, para que possam ser lidas sem descomprimir o pacote inteiro:

| Entrada | Obrigatória | Conteúdo |
|---|---|---|
| `.KPKGINFO` | sim | Metadados do pacote |
| `.FILES` | sim | Manifesto de arquivos com hashes |
| `.INSTALL` | não | Hooks de instalação |

Em seguida vem a carga: os caminhos são relativos à raiz (`usr/lib/libz.so.1`), sem `/`
inicial, sem `..` e sem entradas absolutas. O instalador rejeita pacotes que violem isso.

## `.KPKGINFO`

Texto UTF-8, uma linha `chave = valor` por entrada. Chaves de lista se repetem.

```
format = 1
pkgname = zlib
pkgver = 1:1.3.1-1      # [epoch:]pkgver-pkgrel completo
pkgdesc = Biblioteca de compressão
url = https://zlib.net
arch = x86_64
license = Zlib
builddate = 1764280800  # epoch Unix
packager = Nome <email>
size = 412672           # bytes instalados
depend = glibc
provides = libz.so=1
backup = etc/exemplo.conf
origin = source         # source | repo:<nome>
```

`format` permite que o formato evolua: o instalador recusa versões que não conhece.

## `.FILES`

Uma linha por entrada, campos separados por TAB, ordenadas por caminho:

```
<tipo>	<modo octal>	<dono>	<grupo>	<tamanho>	<sha256 | alvo do link | ->	<caps | ->	<caminho>
f	0644	root	root	108632	9f2c…	-	usr/lib/libz.so.1.3.1
l	0777	root	root	0	libz.so.1.3.1	-	usr/lib/libz.so.1
d	0755	root	root	0	-	-	usr/lib
d	0700	postgres	postgres	0	-	-	var/lib/postgres
f	0755	root	root	72104	41ab…	cap_net_raw+ep	usr/bin/ping
```

Donos e grupos aparecem **por nome**, nunca por número (D15). O instalador resolve os
nomes na raiz de destino. As capabilities usam a notação textual do `cap_from_text(3)`.
O tar guarda os mesmos nomes (`uname`/`gname`) e as capabilities no xattr pax
`security.capability`, mas a fonte da verdade é o `.FILES`.

Tipos: `f` arquivo, `d` diretório, `l` symlink. O tipo `h` (hardlink) fica **reservado**
para um eventual suporte nativo e hoje é inválido (D24). Nós de dispositivo, FIFOs e
sockets são proibidos (D25).

**O instalador rejeita o pacote inteiro** se o tar contiver qualquer entrada que não
seja arquivo comum, diretório ou symlink. Isso inclui entradas de hardlink, o que fecha
por construção o ataque de "hardlink para um arquivo do sistema seguido de escrita".

O `.FILES` serve para três coisas: a verificação de conflitos antes de extrair, o
`kpb verify` e a gravação no banco local sem precisar reler o tar.

## Hooks

O `.INSTALL` é um script bash com funções opcionais:

```bash
pre_install()  { :; }   # $1 = nova versão
post_install() { :; }
pre_upgrade()  { :; }   # $1 = nova versão, $2 = versão antiga
post_upgrade() { :; }
pre_remove()   { :; }   # $1 = versão atual
post_remove()  { :; }
```

Os hooks rodam como root, com `chroot` em `--root` quando ele é diferente de `/`. Uma
falha num hook `post_*` gera aviso e não desfaz a transação. Uma falha num hook `pre_*`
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

- Usuários são criados antes da extração, em `<root>/etc/passwd`, `<root>/etc/group`
  e `<root>/etc/shadow`. A conta fica bloqueada e o shell é `/usr/bin/nologin`, a menos
  que o `sysusers.d` diga outra coisa.
- UIDs/GIDs automáticos vêm da faixa de sistema (ainda a definir, ver Q18).
- **Usuários e grupos nunca são removidos**, nem quando o pacote sai. Reaproveitar o UID
  depois entregaria arquivos órfãos a um usuário novo.

## Arquivos de backup

Para cada caminho listado em `backup`:

| Situação na atualização | Ação |
|---|---|
| Arquivo no disco igual ao do pacote antigo | Sobrescreve com o novo |
| Arquivo no disco modificado, novo igual ao antigo | Mantém o do disco |
| Arquivo no disco modificado, novo diferente | Mantém o do disco; grava o novo como `<caminho>.kpbnew` |

Na remoção, um arquivo de backup modificado é renomeado para `<caminho>.kpbsave`
em vez de ser apagado.
