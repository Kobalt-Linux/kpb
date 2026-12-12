# Arquitetura do KPB

Status: **revisada** (2026-11-28). As referências Dn apontam para [decisões](decisoes.md).

## 1. Visão geral

Existem dois caminhos para obter um pacote, e os dois terminam no mesmo instalador:

```
            KPBUILD + fontes                      repositório remoto
                   │                                      │
             ┌─────▼─────┐                          ┌─────▼─────┐
             │  Fetcher  │ baixa e verifica fontes  │  Fetcher  │ baixa .kpkg.tar.zst
             └─────┬─────┘                          └─────┬─────┘
             ┌─────▼─────┐                                │
             │  Builder  │ prepare/build/check/package    │
             └─────┬─────┘                                │
             ┌─────▼─────┐                                │
             │ Packager  │ gera .kpkg.tar.zst             │
             └─────┬─────┘                                │
                   └──────────────┬───────────────────────┘
                            ┌─────▼──────┐
                            │ Transação  │ conflitos, instala, atualiza, remove
                            └─────┬──────┘
                            ┌─────▼──────┐
                            │ Banco local│ /var/lib/kpb/kpb.db
                            └────────────┘
```

Regra central: **o instalador só conhece o pacote `.kpkg.tar.zst`**. Ele nunca executa
um KPBUILD. Por isso, um pacote compilado localmente e um baixado de um repositório
se comportam da mesma forma.

## 2. Componentes

Uma biblioteca, `libkpb`, e um executável fino, `kpb`, por cima dela (D9).
Separar os dois permite testar a lógica sem a CLI e, no futuro, criar outros frontends.

| Módulo | Responsabilidade | Depende de |
|---|---|---|
| `recipe` | Lê os metadados de um KPBUILD e valida os campos | bash (processo externo) |
| `fetch` | Baixa fontes e pacotes, verifica hashes, guarda em cache | libcurl, OpenSSL |
| `build` | Prepara o `<builddir>`, rebaixa privilégios e executa as fases do KPBUILD | `recipe`, `fetch` |
| `package` | Lê e escreve `.kpkg.tar.zst`; pós-processamento (strip, `attrs`, `so:` automáticos) | `version` (D80), libarchive, libcap |
| `version` | Compara versões e avalia restrições de dependência | — |
| `db` | Banco de pacotes instalados (leitura, escrita, lock, migrações) | SQLite |
| `transaction` | Planeja e executa instalação, atualização e remoção | `package`, `db`, `version`, `accounts`, `hooks` |
| `hooks` | Carrega `*.hook`, casa gatilhos e executa ações | `config` |
| `accounts` | Lê `sysusers.d` e `login.defs`, resolve donos e cria contas na raiz de destino (D15, D31) | — |
| `repo` | Índices de repositórios remotos *(fora do 1º marco)* | `fetch`, `package` |
| `config` | Lê `/etc/kpb/kpb.conf` e `/etc/kpb/build.conf` | — |
| `i18n` | Camada de tradução: toda mensagem ao usuário passa por aqui (D58, D59) | gettext (libc) |
| `verify` | Confere pacotes instalados contra o disco e as contas (D169) | `db`, `accounts`, `package` |
| `cli` | Comandos, saída e códigos de retorno | todos |

Módulos de infraestrutura (D62), usados pelos módulos acima:

| Módulo | Responsabilidade | Depende de |
|---|---|---|
| `core` | Tipo de erro (`kpb::core::Error`), `expected`, tipos básicos | — |
| `fs` | Caminhos relativos ao `--root`, escrita atômica, arquivos `.kpb-tmp` | `core` |
| `process` | Execução de processos, rebaixamento de privilégios, `chroot` | `core` |
| `crypto` | Camada sobre o SHA-256 do OpenSSL | OpenSSL |

Não existe um módulo `util` genérico. As regras de organização e de fronteira entre módulos estão em [convenções](convencoes.md).

### 2.1 Como o KPBUILD é lido

O KPBUILD é um script bash. O KPB **não interpreta bash em C++**. Em vez disso, ele roda um
script auxiliar (`libexec/kpb/kpbuild-dump`) que faz `source` do KPBUILD num ambiente
limpo e imprime os campos num formato estruturado e fácil de analisar (itens
terminados em NUL, D119). O C++ lê essa saída e valida os campos.

As fases (`prepare`, `build`, `check`, `package`) rodam pelo auxiliar
`libexec/kpb/kpbuild-run`, que recebe o nome da fase e as variáveis de ambiente.

Por que fazer assim: o bash fica sendo a única referência de semântica, então
expansões, arrays e funções se comportam exatamente como o autor da receita espera.

### 2.2 Privilégios

- **O build nunca roda como root** (D14).
  - Chamado por um usuário comum, o build roda como esse usuário.
  - Chamado como root, o KPB prepara o diretório de build e depois rebaixa os privilégios,
    de forma irreversível, para o usuário de sistema `kpb-user`, antes de executar qualquer
    parte do KPBUILD (inclusive a leitura de metadados).
- Como o rebaixamento funciona:
  1. Cria o `<builddir>` (ver 2.4) com dono `kpb-user` e **copia** o diretório da receita para dentro
     dele. Assim, receitas em diretórios que o `kpb-user` não consegue ler (ex.: `/root`)
     continuam funcionando, e o build não escreve no diretório original.
  2. No processo filho: `setgroups(0, NULL)`, `setresgid` e `setresuid` para o `kpb-user`,
     e `prctl(PR_SET_NO_NEW_PRIVS)`. Se qualquer passo falhar, o build aborta.
  3. `HOME` aponta para `<builddir>/home` (D33). No `passwd`, a home do `kpb-user` é `/dev/null`, e ele não tem shell de login
     (`/usr/bin/nologin`).
  4. O pacote gerado é copiado do `<builddir>` para o `PKGDEST` (D35) pelo processo
     root, que valida o pacote antes de aceitá-lo. O pacote e o log só são entregues se
     forem arquivos comuns, abertos sem seguir symlink (D185).
  5. Cada fase roda em sessão própria, com a entrada padrão em `/dev/null`, e num PID
     namespace próprio quando possível. Nenhum processo do build sobrevive a ele (D184).
- O `kpb-user` tem UID/GID **fixo**, definido na política de contas do Kobalt Linux
  (D31), e vem do `kobalt-filesystem`. Não tem grupos extras. Se ele não existir, um build chamado como root aborta
  com uma mensagem dizendo como criá-lo.
- Só a transação (instalar e remover) precisa de root.
- Os arquivos do pacote saem com dono `root:root` por padrão, gravado direto no tar. Assim
  não é preciso usar fakeroot. Donos diferentes são declarados em `attrs` no KPBUILD (D15).
- Sandbox de build (namespaces, bubblewrap, sem rede nas fases `build`/`check`):
  desejável, mas fica **para o futuro** (D23).

### 2.3 Raiz alternativa

Todas as operações aceitam `--root <dir>`: banco, hooks e arquivos são
resolvidos relativos a essa raiz. A configuração vem sempre do sistema que executa (D150). Isso é essencial para criar o sistema do Kobalt
Linux do zero (instalar num chroot ou numa imagem).

### 2.4 Diretório de build

`BUILDDIR`, definido em `build.conf`, é onde os builds acontecem. O padrão é **`/var/tmp`**,
que fica em disco (builds grandes ocupam muitos GB) e sobrevive a reboot. Quem quiser
velocidade pode apontar para um tmpfs (D33).

Cada build cria um diretório próprio com `mkdtemp`, seguro mesmo em diretório
compartilhado. Isso funciona tanto para o `kpb-user` quanto para um usuário comum:

```
/var/tmp/kpb-zlib.a8Xk2q/      # <builddir>
├── recipe/   # cópia do diretório da receita (D14)
├── src/      # $srcdir
├── pkg/      # $pkgdir
└── home/     # $HOME do build
```

- **Sucesso:** o `<builddir>` é apagado depois de o pacote ser copiado para o `PKGDEST`.
- **Falha:** o `<builddir>` é mantido para depuração, e o caminho aparece na mensagem de erro.
- `--keep` mantém o `<builddir>` mesmo no sucesso. `--clean` apaga mesmo na falha.
- Nada persiste de um build para o outro. Caches entre builds (ccache, registros de
  linguagens) terão de ser **explícitos**, configurados no `build.conf` *(futuro)*.

## 3. Layout no sistema

| Caminho | Conteúdo |
|---|---|
| `/etc/kpb/kpb.conf` | Configuração geral (repositórios, arquitetura, cache) |
| `/etc/kpb/build.conf` | `CFLAGS`, `CXXFLAGS`, `LDFLAGS`, `MAKEFLAGS`, `BUILDDIR`, `PKGDEST`, `SRCDEST`, `PACKAGER`, nível do zstd, opções padrão de build |
| `$XDG_CONFIG_HOME/kpb/build.conf` | `build.conf` do usuário comum, que sobrepõe o do sistema chave por chave (D150) |
| `/etc/kpb/hooks/` | Hooks do administrador (substituem ou desativam os de `/usr/share`) |
| `/usr/share/kpb/hooks/` | Hooks globais instalados por pacotes ([spec](spec/hooks.md)) |
| `/var/lib/kpb/kpb.db` | Banco SQLite de pacotes instalados ([spec](spec/banco-local.md)) |
| `/var/lib/kpb/sync/` | Índices dos repositórios *(futuro)* |
| `/var/lib/kpb/db.lck` | Lock global de transação (`flock`) |
| `/var/cache/kpb/pkg/` | Pacotes baixados, e pacotes construídos como root (`PKGDEST` padrão, D35) |
| `/var/cache/kpb/src/` | Fontes baixadas em builds como root (`SRCDEST` padrão, D35). Pertence ao `kpb-user` (D48) |
| `/usr/libexec/kpb/` | Auxiliares bash (`kpbuild-dump`, `kpbuild-run`) |

### Destinos de build (D35)

Os destinos são configuráveis no `build.conf`. Os padrões dependem de quem executa:

| Item | Como root (build roda como `kpb-user`) | Como usuário comum |
|---|---|---|
| Pacote gerado (`PKGDEST`) | `/var/cache/kpb/pkg/` | Diretório atual |
| Fontes baixadas (`SRCDEST`) | `/var/cache/kpb/src/` | `$XDG_CACHE_HOME/kpb/src/` (padrão `~/.cache/kpb/src/`) |
| Log do build | `<builddir>/build.log`, copiado para `PKGDEST` ao lado do pacote | Idem |

## 4. Comandos

### Modelo de consistência (D36)

O Kobalt Linux é **rolling release**. O repositório é só um índice e não garante
compatibilidade entre combinações de versões. **A coerência é verificada pelo cliente**:

- **Atualização parcial é proibida no fluxo padrão.** Com repositórios *(futuro)*,
  `kpb install <nome>` primeiro confere se há atualizações pendentes. Se houver, recusa
  e pede a atualização completa do sistema (`kpb upgrade`).
- **Toda instalação, atualização ou remoção verifica o que quebra.** Para cada pacote
  instalado, o KPB confere se todas as dependências (incluindo versões e `so:`, D37)
  continuam satisfeitas depois da transação. Se não continuarem, aborta e lista os
  afetados.
- **A porta de escape é `--break-deps`** (D38). Ela desliga essas verificações e pede
  confirmação mesmo com `--yes`. A transação fica marcada no histórico.

### Comandos (D39)

```
kpb build   [dir]          # constrói o KPBUILD e gera o pacote (--install: instala em seguida, como root)
kpb install <arquivo...>   # instala ou atualiza a partir de arquivos (nome = repositório, futuro); --asdeps / --asexplicit definem o motivo
kpb remove  <nome...>      # remove; recusa se houver dependentes (sem cascata no 1º marco)
kpb upgrade                # atualiza o sistema inteiro pelos repositórios (futuro)
kpb query   [nome]         # lista ou detalha instalados; filtros --explicit, --deps, --orphans
kpb info    <arquivo>      # mostra os metadados de um .kpkg.tar.zst sem instalar
kpb files   <nome>         # lista os arquivos de um pacote instalado
kpb owns    <caminho>      # diz qual pacote é dono de um arquivo
kpb verify  [nome...]      # compara arquivos instalados com o banco
kpb history                # lista as transações
kpb clean                  # limpa o cache de pacotes e fontes (--all: também as versões instaladas)
kpb mark    <nome...>      # muda o motivo da instalação: --explicit ou --deps
```

O `kpb install <arquivo>` decide sozinho o que fazer:

| Situação | Ação |
|---|---|
| Não instalado | Instala |
| Versão mais nova que a instalada | Atualiza |
| Mesma versão | Recusa, a menos que se use `--reinstall` |
| Versão mais antiga | Recusa, a menos que se use `--downgrade` |

Opções do `kpb build`:

| Opção | Efeito |
|---|---|
| `--install` | Instala o pacote gerado (exige root) |
| `--nocheck` | Pula `check()` |
| `--keep` / `--clean` | Mantém ou apaga o `<builddir>`, invertendo o padrão (seção 2.4) |

### Opções globais

| Opção | Efeito |
|---|---|
| `--root <dir>` | Opera numa raiz alternativa (seção 2.3) |
| `--config <arquivo>` | Usa outro `kpb.conf` |
| `--yes` | Não pede confirmação. O resumo da transação é mostrado mesmo assim. |
| `--break-deps` | Desliga a verificação de dependências e de quebra (D38) |

### Códigos de saída

| Código | Significado |
|---|---|
| 0 | Sucesso |
| 1 | Erro |
| 2 | Uso incorreto |
| 3 | Lock ocupado |
| 4 | Transação abortada por verificação (dependência, quebra, conflito, dono), antes da confirmação; um erro depois dela sai com 1 (D201) |

## 5. Transação

### 5.1 Instalação e atualização

1. Cria `<root>/var/lib/kpb` se ele não existir (D78) e obtém o lock (`flock` em `db.lck`).
   Se ele estiver ocupado, aborta com mensagem clara. Transações `running` interrompidas
   e hooks `pending` geram aviso e são marcados como `failed` (D118).
2. Lê e valida os pacotes (manifesto, arquitetura, hashes). A arquitetura precisa ser `any`
   ou a do `uname -m` (D104). Caminhos proibidos (D16) e `backup` que não seja arquivo
   comum (D50) recusam o pacote, como no build (D186), e também um arquivo com setuid, setgid ou
   capabilities num diretório que não seja só de root (D205). No plano, os diretórios acima de
   um arquivo privilegiado são conferidos no disco e, se ainda não existem, em todos os pacotes
   da transação (D206). Esta leitura percorre o pacote inteiro e guarda os
   `usr/lib/sysusers.d/*.conf` para os passos 5 e 7 (D105). Um nome de pacote repetido
   na transação é erro (D106).
3. Verifica dependências e quebras (D36): as dependências dos pacotes novos precisam
   estar satisfeitas, e todo pacote instalado precisa continuar satisfeito depois da
   transação, incluindo versões e `so:` (D37). Se algo falhar, aborta, a menos que se
   use `--break-deps` (D38). Só bloqueia o que a transação quebra: quebras que já
   existiam não contam (D107). Conflitos declarados em `conflicts` abortam mesmo com
   `--break-deps`, e `replaces` não tem efeito no 1º marco (D108). *(1º marco: só verifica. Buscar dependências nos
   repositórios fica para quando eles existirem.)*
4. Verifica conflitos de arquivo (D52): um caminho que pertence a outro pacote, ou que existe no disco sem dono (exceto caminhos de `backup`), aborta a
   transação (sem opção de forçar no 1º marco). Um caminho que muda de pacote na mesma transação é
   aceito (D109). Diretórios existentes são compartilhados e um symlink no lugar de um
   diretório é conflito (D110). A checagem se repete no instante da escrita: a extração
   e a remoção passam pelo descritor do diretório e nunca atravessam um symlink (D181).
5. Resolve os donos (D15): todo `owner`/`group` do `.FILES` precisa já existir em
   `<root>/etc/passwd` ou `<root>/etc/group`, ou ser declarado no `usr/lib/sysusers.d/`
   de um pacote da transação. Se faltar algum nome, aborta. O KPB nunca consulta o NSS
   do sistema hospedeiro. `root:root` (0:0) é resolvido sem consulta (D31).
6. Grava a transação como `running` no banco (D46). Este é o primeiro passo que muda
   alguma coisa. Uma transação recusada nas verificações não deixa rastro no histórico.
7. Cria os usuários e grupos que faltam, a partir do `sysusers.d`
   ([spec](spec/pacote.md#usuários-e-grupos)).
8. Executa os hooks globais `PreTransaction` ([spec](spec/hooks.md)) e, em seguida, o
   `pre_*` do `.INSTALL` de cada pacote. Os pacotes seguem a ordem de dependência (D116), o
   `.INSTALL` roda como na D115, e reinstalação e downgrade usam as funções `*_upgrade` (D114).
9. Extrai cada arquivo como `caminho.kpb-tmp` e aplica dono e modo. Só
   depois de todos os pacotes da transação conferirem, faz os `rename()` para o nome
   final (D111). Antes do primeiro `rename()`, confere que cada diretório ainda é o mesmo
   da extração; se algum mudou, nada é renomeado e a transação falha. Setuid, setgid e
   capabilities são aplicados a cada arquivo na sua vez, pelo mesmo descritor do diretório que
   o renomeia, só se todos os diretórios até a raiz forem só de root (D206), e retirados se
   algo falhar; o upgrade parcial provocado durante os `rename()` é
   um risco aceito na primeira versão (D200, D204). Quando um arquivo novo substitui um
   existente, ele não fica pela metade. O SHA-256 de cada arquivo é conferido contra o `.FILES` durante a extração (D52). Numa atualização, arquivos da versão antiga
   que não existem na nova são apagados.
10. Trata os arquivos de `backup` ([spec](spec/pacote.md#arquivos-de-backup)).
11. Sincroniza a raiz (`syncfs`, D112), atualiza o banco numa única transação SQL e marca
    a transação como `done`.
12. Executa o `post_*` do `.INSTALL` de cada pacote, depois os hooks globais
    `PostTransaction`, e libera o lock.

Antes do passo 6, só o banco pode mudar: a criação, a migração e a marcação de
transações interrompidas (D197). Usuários criados no passo 7
continuam existindo mesmo que a transação falhe depois. Isso é inofensivo e segue a
regra de nunca remover usuários. Se falhar durante a extração para `.kpb-tmp`, o KPB os
remove, junto com os diretórios que criou, e o sistema fica como antes. Uma falha nos
`rename()` marca a transação como `failed` e avisa, sem restaurar (D111). Depois do
`COMMIT`, nada falha a transação: uma falha nos passos seguintes vira aviso (D190). Um journal de transação para
recuperar depois de um crash fica para o futuro. Por enquanto, o KPB só detecta a
interrupção e avisa (D18).

### 5.2 Remoção (D45)

1. Obtém o lock, com os avisos da D118.
2. Verifica dependentes (D107): se algum pacote que fica instalado depende de um pacote
   removido, inclusive por `provide` ou `so:`, aborta e lista os dependentes. A
   exceção é `--break-deps` (D38). Não há remoção em cascata no 1º marco.
3. Grava a transação como `running` (D46).
4. Executa os hooks globais `PreTransaction` e o `pre_remove` do `.INSTALL` guardado no banco.
5. Apaga os arquivos e symlinks do pacote. Um arquivo de `backup` modificado vira
   `<caminho>.kpbsave` ([spec](spec/pacote.md#arquivos-de-backup)). Um arquivo
   que já não existe no disco é ignorado (D117). Um arquivo que não pode ser apagado
   fica no disco com aviso, e a remoção continua (D191). A ordem é a inversa da de
   dependência (D116).
6. Remove os diretórios do pacote que ficaram vazios e que nenhum outro pacote
   referencia, do mais profundo para o mais raso.
7. Atualiza o banco numa única transação SQL e marca a transação como `done`.
8. Executa o `post_remove` e os hooks globais `PostTransaction`, e libera o lock.

Contas criadas para o pacote continuam existindo (D15).

## 6. Dependências de terceiros

### Compilador (D40)

O mínimo é **GCC 14 ou Clang 18**, por causa de `std::expected` e `std::print` (C++23, D7).
Não há bibliotecas de formatação nem de utilidades além das listadas abaixo.

O **CMake** mínimo é o **3.28**, necessário para desligar a varredura de módulos C++20
(`CMAKE_CXX_SCAN_FOR_MODULES`), que o projeto não usa (D72).

### Bibliotecas de runtime (D40)

| Biblioteca | Uso |
|---|---|
| libarchive | ler e escrever tar com zstd |
| libcurl | downloads |
| SQLite | banco local (D11) |
| libcap | converter capabilities de texto para o xattr `security.capability` (D15) |
| OpenSSL libcrypto ≥ 3 | SHA-256 para verificar fontes e arquivos (D21, D86) |

A lista é fechada. Os parsers de linha de comando, INI (hooks), configuração e
`sysusers.d` são escritos no próprio KPB. Uma dependência nova exige decisão registrada.

A tradução usa o **gettext** da própria libc (D59). Não é uma biblioteca a mais na glibc. No `kpb-static`, ou se um dia o Kobalt usar musl, pode ser preciso ligar a `libintl` à parte.

Só para desenvolvimento: **Catch2** (testes) e as ferramentas do gettext (`xgettext`, `msgfmt`) para gerar os catálogos.

### Ferramentas externas

| Ferramenta | Uso |
|---|---|
| bash ≥ 5 | executar KPBUILD e scripts `.INSTALL` |
| `strip` (binutils) | opção `strip` do build |

A criação de usuários não depende do `useradd`: o KPB grava `passwd`, `group` e
`shadow` diretamente (D15).

### Binário estático de resgate (D41)

O KPB depende de bibliotecas que ele mesmo atualiza. Se uma atualização de libarchive,
libcurl, SQLite, OpenSSL ou libcap der errado, o próprio gerenciador de pacotes para
de funcionar.

- A opção de CMake **`KPB_STATIC`** gera um binário estático.
- O Kobalt mantém o `kpb` dinâmico como padrão e oferece o pacote **`kpb-static`** para
  resgate, que instala `/usr/bin/kpb-static`. O uso é documentado no manual do usuário (K5).

Assinaturas de pacotes e repositórios ficam fora do 1º marco. A escolha entre
GPG e minisign/ed25519 está em [decisões](decisoes.md) (Q12).
