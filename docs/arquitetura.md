# Arquitetura do KPB

Status: **rascunho**. Itens marcados *(proposta)* ainda dependem do aval do mantenedor.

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
                            │ Banco local│ /var/lib/kpb/local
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
| `fetch` | Baixa fontes e pacotes, verifica hashes, guarda em cache | libcurl, hash |
| `build` | Prepara `srcdir`/`pkgdir` e executa as fases do KPBUILD | `recipe`, `fetch` |
| `package` | Lê e escreve `.kpkg.tar.zst` e gera os metadados | libarchive |
| `version` | Compara versões e avalia restrições de dependência | — |
| `db` | Banco de pacotes instalados (leitura, escrita, lock, migrações) | SQLite |
| `transaction` | Planeja e executa instalação, atualização e remoção | `package`, `db`, `version` |
| `hooks` | Carrega `*.hook`, casa gatilhos e executa ações por transação | `transaction` |
| `repo` | Índices de repositórios remotos *(fora do 1º marco)* | `fetch`, `package` |
| `config` | Lê `/etc/kpb/kpb.conf` e `/etc/kpb/build.conf` | — |
| `cli` | Comandos, saída e códigos de retorno | todos |

### 2.1 Como o KPBUILD é lido

O KPBUILD é um script bash. O KPB **não interpreta bash em C++**. Em vez disso, ele roda um
script auxiliar (`libexec/kpb/kpbuild-dump`) que faz `source` do KPBUILD num ambiente
limpo e imprime os campos num formato estruturado e fácil de analisar (um campo por
linha, com valores separados por NUL). O C++ lê essa saída e valida os campos.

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
  1. Cria `<builddir>` com dono `kpb-user` e **copia** o diretório da receita para dentro
     dele. Assim, receitas em diretórios que o `kpb-user` não consegue ler (ex.: `/root`)
     continuam funcionando, e o build não escreve no diretório original.
  2. No processo filho: `setgroups(0, NULL)`, `setresgid` e `setresuid` para o `kpb-user`,
     e `prctl(PR_SET_NO_NEW_PRIVS)`. Se qualquer passo falhar, o build aborta.
  3. `HOME` aponta para `<builddir>`. O `kpb-user` não tem home real nem shell de login
     (`/usr/bin/nologin`).
  4. O pacote gerado é copiado do `<builddir>` para `/var/cache/kpb/pkg/` pelo processo
     root, que valida o pacote antes de aceitá-lo.
- O `kpb-user` é criado na instalação do próprio KPB, como usuário de sistema (UID abaixo
  de 1000), sem grupos extras. Se ele não existir, um build chamado como root aborta
  com uma mensagem dizendo como criá-lo.
- Só a transação (instalar e remover) precisa de root.
- Os arquivos do pacote saem com dono `root:root` por padrão, gravado direto no tar. Assim
  não é preciso usar fakeroot. Donos diferentes são declarados em `attrs` no KPBUILD (D15).
- Sandbox de build (namespaces, bubblewrap, sem rede nas fases `build`/`check`):
  desejável, mas fica **para o futuro** (D23).

### 2.3 Raiz alternativa

Todas as operações aceitam `--root <dir>`: banco, configuração e arquivos são
resolvidos relativos a essa raiz. Isso é essencial para criar o sistema do Kobalt
Linux do zero (instalar num chroot ou numa imagem).

## 3. Layout no sistema *(proposta)*

| Caminho | Conteúdo |
|---|---|
| `/etc/kpb/kpb.conf` | Configuração geral (repositórios, arquitetura, cache) |
| `/etc/kpb/build.conf` | `CFLAGS`, `CXXFLAGS`, `LDFLAGS`, `MAKEFLAGS`, opções padrão de build |
| `/etc/kpb/hooks/` | Hooks do administrador (substituem ou desativam os de `/usr/share`) |
| `/usr/share/kpb/hooks/` | Hooks globais instalados por pacotes ([spec](spec/hooks.md)) |
| `/var/lib/kpb/kpb.db` | Banco SQLite de pacotes instalados ([spec](spec/banco-local.md)) |
| `/var/lib/kpb/sync/` | Índices dos repositórios *(futuro)* |
| `/var/lib/kpb/db.lck` | Lock global de transação (`flock`) |
| `/var/cache/kpb/pkg/` | Pacotes baixados ou construídos |
| `/var/cache/kpb/src/` | Fontes baixadas |
| `/usr/libexec/kpb/` | Auxiliares bash (`kpbuild-dump`, `kpbuild-run`) |

## 4. Comandos *(proposta)*

```
kpb build   [dir]          # constrói o KPBUILD do diretório e gera o pacote
kpb install <arquivo|nome> # instala um pacote local (nome = repositório, futuro)
kpb remove  <nome>         # remove um pacote
kpb upgrade <arquivo>      # atualiza um pacote instalado
kpb query   [nome]         # lista pacotes instalados ou mostra detalhes
kpb files   <nome>         # lista os arquivos de um pacote instalado
kpb owns    <caminho>      # diz qual pacote é dono de um arquivo
kpb verify  [nome]         # compara arquivos instalados com os hashes registrados
```

## 5. Transação

1. Obtém o lock (`flock` em `db.lck`). Se ele estiver ocupado, aborta com mensagem clara. Grava a transação como `running` no banco.
2. Lê e valida os pacotes (manifesto, arquitetura, hashes).
3. Verifica dependências contra o banco local. *(1º marco: só verifica. Resolver e
   instalar dependências automaticamente fica para quando houver repositórios.)*
4. Verifica conflitos de arquivo: um caminho que já pertence a outro pacote aborta a
   transação (sem opção de forçar no 1º marco).
5. Resolve os donos (D15): todo `owner`/`group` do `.FILES` precisa já existir em
   `<root>/etc/passwd` ou `<root>/etc/group`, ou ser declarado no `usr/lib/sysusers.d/`
   de um pacote da transação. Se faltar algum nome, aborta. O KPB nunca consulta o NSS
   do sistema hospedeiro.
6. Cria os usuários e grupos que faltam, a partir do `sysusers.d`
   ([spec](spec/pacote.md#usuários-e-grupos)).
7. Executa os hooks globais `PreTransaction` ([spec](spec/hooks.md)) e, em seguida, o `pre_*` de cada pacote.
8. Extrai cada arquivo como `caminho.kpb-tmp`, aplica dono, modo e capabilities, e
   depois faz `rename()` para o nome final. Quando um arquivo novo substitui um
   existente, ele não fica pela metade.
9. Trata os arquivos de `backup` ([spec](spec/pacote.md#arquivos-de-backup)).
10. Atualiza o banco numa única transação SQL e marca a transação como `done`.
11. Executa o `post_*` de cada pacote, depois os hooks globais `PostTransaction`, e libera o lock.

Se algo falhar antes do passo 6, nada muda no sistema. Usuários criados no passo 6
continuam existindo mesmo que a transação falhe depois. Isso é inofensivo e segue a
regra de nunca remover usuários. Se falhar durante o passo 8,
o KPB remove os `.kpb-tmp` e restaura o estado anterior quando possível. Um journal de
transação para recuperar depois de um crash fica para o futuro. Por enquanto, o KPB só detecta a interrupção e avisa (D18).

## 6. Dependências de terceiros *(proposta)*

| Biblioteca | Uso |
|---|---|
| libarchive | ler e escrever tar com zstd |
| libcurl | downloads |
| SQLite | banco local (decidido, D11) |
| libcap | converter capabilities de texto para o xattr `security.capability` (D15) |
| OpenSSL libcrypto | SHA-256 para verificar fontes e arquivos (D21) |
| bash | executar KPBUILD |

Assinaturas de pacotes e repositórios ficam fora do 1º marco. A escolha entre
GPG e minisign/ed25519 está em [decisões](decisoes.md).
