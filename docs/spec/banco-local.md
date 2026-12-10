# Banco de dados local

Status: **revisada** (2026-11-28). Motor SQLite em modo WAL (D11). As referências Dn
apontam para [decisões](../decisoes.md).

## Arquivos

| Caminho | Conteúdo |
|---|---|
| `/var/lib/kpb/kpb.db` | Banco SQLite (mais `kpb.db-wal` e `kpb.db-shm`) |
| `/var/lib/kpb/db.lck` | Lock de transação (`flock`) |

Com `--root <dir>`, os dois caminhos ficam dentro de `<dir>`.

## Configuração da conexão

```sql
PRAGMA journal_mode = WAL;     -- leitores não bloqueiam o escritor
PRAGMA synchronous  = FULL;    -- commit sobrevive a queda de energia
PRAGMA foreign_keys = ON;
```

O modo `synchronous = FULL` é deliberado. Com `NORMAL`, o WAL não corrompe o banco, mas
pode perder o último commit numa queda de energia. Para um gerenciador de pacotes, isso
deixaria arquivos instalados sem registro.

**Leitura sem root**: `kpb query` e similares abrem o banco em modo somente leitura.
Para isso funcionar em WAL, os arquivos `-wal` e `-shm` precisam existir e ser legíveis.
O KPB mantém o WAL persistente (`SQLITE_FCNTL_PERSIST_WAL`) e grava os três arquivos com
modo `0644` (D12), comportamento validado por teste (D76). O `db.lck` é a exceção: tem
modo `0600` e só o root o abre (D182). O diretório `var/lib/kpb` precisa pertencer a quem
executa o KPB e não ter escrita para grupo ou outros (D181).

## Esquema (versão 1)

A versão do esquema fica em `PRAGMA user_version`.

```sql
CREATE TABLE packages (
    id            INTEGER PRIMARY KEY,
    name          TEXT NOT NULL UNIQUE,
    epoch         INTEGER NOT NULL DEFAULT 0,
    pkgver        TEXT NOT NULL,
    pkgrel        INTEGER NOT NULL,
    description   TEXT NOT NULL,
    url           TEXT,
    arch          TEXT NOT NULL,
    installed_size INTEGER NOT NULL,
    build_date    INTEGER NOT NULL,           -- epoch Unix
    install_date  INTEGER NOT NULL,
    packager      TEXT,
    reason        TEXT NOT NULL CHECK (reason IN ('explicit', 'dependency')),   -- --asdeps / kpb mark (D42)
    origin        TEXT NOT NULL,              -- 'local' | 'repo:<nome>', gravado na instalação (D43)
    install_script BLOB                       -- conteúdo do .INSTALL, se houver
);

CREATE TABLE licenses (
    package_id INTEGER NOT NULL REFERENCES packages(id) ON DELETE CASCADE,
    license    TEXT NOT NULL,
    PRIMARY KEY (package_id, license)
);

-- depends, optdepends, provides, conflicts, replaces
CREATE TABLE relations (
    package_id INTEGER NOT NULL REFERENCES packages(id) ON DELETE CASCADE,
    kind       TEXT NOT NULL CHECK (kind IN ('depends','optdepends','provides','conflicts','replaces')),
    name       TEXT NOT NULL,
    op         TEXT CHECK (op IN ('=','<','<=','>','>=')),
    version    TEXT,                          -- NULL quando sem restrição
    note       TEXT                           -- motivo, em optdepends
);
CREATE INDEX relations_by_name ON relations (kind, name);
CREATE INDEX relations_by_pkg  ON relations (package_id);

-- Arquivos e symlinks: cada caminho tem exatamente um dono.
CREATE TABLE files (
    package_id INTEGER NOT NULL REFERENCES packages(id) ON DELETE CASCADE,
    path       TEXT NOT NULL UNIQUE,          -- relativo à raiz, sem '/' inicial
    type       TEXT NOT NULL CHECK (type IN ('f', 'l')),
    mode       INTEGER NOT NULL,
    owner_name TEXT NOT NULL,                 -- intenção do pacote (D15)
    group_name TEXT NOT NULL,
    uid        INTEGER NOT NULL,              -- resolvido na instalação
    gid        INTEGER NOT NULL,
    caps       TEXT,                          -- notação cap_from_text; NULL se nenhuma
    size       INTEGER NOT NULL,
    sha256     BLOB,                          -- 32 bytes; NULL para symlink
    link_target TEXT                          -- só para symlink
);
CREATE INDEX files_by_pkg ON files (package_id);

-- Diretórios podem pertencer a vários pacotes (ex.: usr/lib).
CREATE TABLE dirs (
    package_id INTEGER NOT NULL REFERENCES packages(id) ON DELETE CASCADE,
    path       TEXT NOT NULL,
    mode       INTEGER NOT NULL,
    owner_name TEXT NOT NULL,
    group_name TEXT NOT NULL,
    uid        INTEGER NOT NULL,
    gid        INTEGER NOT NULL,
    PRIMARY KEY (path, package_id)
);
CREATE INDEX dirs_by_pkg ON dirs (package_id);

-- Arquivos de configuração preservados.
CREATE TABLE backups (
    package_id INTEGER NOT NULL REFERENCES packages(id) ON DELETE CASCADE,
    path       TEXT NOT NULL,
    sha256     BLOB NOT NULL,                 -- hash do arquivo que veio no pacote, mesmo se gravado como .kpbnew (D54)
    PRIMARY KEY (package_id, path)
);

-- Histórico e detecção de transações interrompidas.
CREATE TABLE transactions (
    id          INTEGER PRIMARY KEY,
    started_at  INTEGER NOT NULL,
    finished_at INTEGER,
    command     TEXT NOT NULL,                -- linha de comando
    break_deps  INTEGER NOT NULL DEFAULT 0,   -- 1 se usou --break-deps (D38)
    status      TEXT NOT NULL CHECK (status IN ('running', 'done', 'failed'))
);

CREATE TABLE transaction_items (
    transaction_id INTEGER NOT NULL REFERENCES transactions(id) ON DELETE CASCADE,
    action      TEXT NOT NULL CHECK (action IN ('install', 'upgrade', 'reinstall', 'downgrade', 'remove', 'mark')),
    name        TEXT NOT NULL,
    old_version TEXT,                         -- [epoch:]pkgver-pkgrel
    new_version TEXT,
    old_reason  TEXT,                         -- preenchidos quando o motivo muda (mark, --asdeps, --asexplicit)
    new_reason  TEXT
);

-- Hooks PostTransaction de cada transação (D30).
CREATE TABLE transaction_hooks (
    transaction_id INTEGER NOT NULL REFERENCES transactions(id) ON DELETE CASCADE,
    hook        TEXT NOT NULL,                -- nome do arquivo .hook
    status      TEXT NOT NULL CHECK (status IN ('pending', 'done', 'failed')),
    PRIMARY KEY (transaction_id, hook)
);
```

### Notas sobre o esquema

- **`files.path UNIQUE`** coloca a regra "um arquivo, um dono" dentro do próprio banco.
  O KPB checa conflitos antes de extrair qualquer coisa, e a restrição é uma segunda
  linha de defesa.
- **Diretórios ficam numa tabela separada** porque são compartilhados. Na remoção, um
  diretório só é apagado do disco quando nenhum outro pacote o referencia e ele está vazio.
  Para isso funcionar, todo diretório pai de uma entrada precisa constar no `.FILES`
  (D54, [pacote](pacote.md#files)).
- **Uma atualização preserva o `id`** do pacote. Só a linha de `packages` e as tabelas
  filhas são reescritas (D54).
- **O motivo da instalação (`reason`)** é mantido em atualizações e reinstalações. Ele só
  muda com `--asdeps`, `--asexplicit` ou `kpb mark` (D54).
- **Caminhos são TEXT em UTF-8.** O Linux aceita bytes arbitrários em caminhos, mas o
  KPB rejeita, na hora do build, pacotes com caminhos que não sejam UTF-8 válido.
  Assim o banco continua consultável com o `sqlite3`.
- **As consultas comuns usam índice**: `owns` vai por `files.path`, a busca de quem
  fornece um nome vai por `relations_by_name` e `files` vai por `files_by_pkg`.
- **Os donos são gravados de duas formas** (D15): o nome mostra a intenção do pacote, e
  o número resolvido na instalação serve para o `kpb verify` detectar mudanças. Se o
  UID de um nome mudar depois, o `verify` aponta a divergência.
- **Exceções do administrador** (como `dpkg-statoverride`) ficam para depois do 1º marco (D57).
  Elas terão uma tabela própria, que `verify` e as atualizações vão respeitar.
- **Órfão** (`kpb query --orphans`, D79) é um pacote instalado com `reason = dependency`
  que nenhum outro pacote instalado exige, nem pelo nome nem por algo que ele fornece
  (`provides`, inclusive `so:`). Só conta a dependência direta, como no `pacman -Qdt`:
  um órfão exigido apenas por outro órfão não aparece. Restrições de versão não entram
  nessa conta.
- `makedepends` e `checkdepends` não vão para o banco local, porque não importam
  depois da instalação.

## Transação e consistência

O SQLite garante a consistência do banco, mas não a do sistema de arquivos. A ordem é:

1. Se `<root>/var/lib/kpb` não existe, cria cada nível que falta com modo `0755` (D78).
   Depois, `flock(db.lck, LOCK_EX | LOCK_NB)`. Se falhar, existe outra transação e o KPB aborta.
   Com `flock`, o lock é liberado sozinho se o processo morrer, então não sobra lock velho.
2. Depois de todas as verificações, um commit grava a linha em `transactions` com `status = 'running'` e os itens (D46).
3. Operações no disco: extração para `.kpb-tmp` e depois `rename()`, remoções.
4. Uma **única** transação SQL atualiza `packages` e as tabelas filhas e marca
   `status = 'done'`.
5. `PRAGMA wal_checkpoint(TRUNCATE)`: o WAL é esvaziado, mas o arquivo `-wal` continua
   existindo, como a leitura sem root exige (D12, D54).

**Todo comando que escreve no banco** pega o lock e registra uma transação, inclusive
o `kpb mark` (`action = 'mark'`). Assim, qualquer mudança aparece no `kpb history` (D54).

Se um comando encontrar uma transação `running` sem o lock ocupado, a execução anterior
foi interrompida. O KPB avisa e mostra os itens. A recuperação automática fica para o futuro (D18).

Os hooks `PostTransaction` são gravados como `pending` no mesmo commit que marca a
transação como `done`. Cada um passa para `done` ou `failed` ao terminar. Se um comando
encontrar hooks `pending` sem o lock ocupado, ele avisa quais hooks não rodaram (D30).

O aviso aparece uma vez: o comando que escreve no banco avisa e marca essas transações e
esses hooks como `failed`. O histórico continua mostrando o que aconteceu (D118).

## Migrações

Cada versão do esquema tem um script de migração embutido no binário. Ao abrir o
banco com `user_version` menor que a atual, o KPB primeiro copia o banco para
`kpb.db.bak-v<versão antiga>` e depois aplica as migrações em ordem, dentro de uma
transação, com o lock ocupado. A cópia só é apagada na próxima migração bem-sucedida (D54). Se `user_version` for maior que a versão
conhecida, o KPB recusa abrir para escrita.

A **abertura só para leitura** exige exatamente a versão atual do esquema (D77): um banco
mais novo é recusado, porque pode ter dados que esta versão não entende, e um mais
antigo também, porque precisa de uma migração, que só quem escreve pode fazer.
