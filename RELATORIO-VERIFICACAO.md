# Relatório de verificação adversarial do KPB

Commit verificado: `c4ef8e2` (branch `main`). Data: 2026-12-09.

## 1. Escopo e cobertura

### Mapeamento

| Área | Arquivos | Linhas (aprox.) |
|---|---|---|
| Documentação normativa | `docs/decisoes.md` (175 decisões, D1–D176 sem D75; 2 questões abertas), `docs/arquitetura.md`, `docs/convencoes.md`, `docs/spec/{kpbuild,pacote,banco-local,hooks,versoes}.md` | 1 650 |
| `libkpb` | 13 módulos (`accounts`, `build`, `config`, `core`, `crypto`, `db`, `fetch`, `fs`, `hooks`, `i18n`, `package`, `process`, `recipe`, `transaction`, `verify`, `version`) | ~16 000 |
| `kpb` (CLI) | `src/kpb/**` | ~1 900 |
| Auxiliares bash | `libexec/kpbuild-dump`, `libexec/kpbuild-run` | 84 |
| Testes | 68 arquivos de unidade, 6 de integração, 7 de suporte | ~7 900 |
| Tradução | `po/kpb.pot`, `po/pt_BR.po` | 1 700 |

### Examinado, por área (leitura de spec → código → teste)

- **Build e privilégios** (lido por completo): `process/user_switch.cpp`, `process/process_runner.cpp`, `process/command.cpp`, `build/*.cpp`, `libexec/*`. Ataques executados: E1, E2, E3.
- **Download e cache** (por completo): `fetch/*.cpp`, `build/source_preparation.cpp`, `build/source_archive.cpp`.
- **Formato do pacote e extração** (por completo): `package/package_file.cpp`, `archive_reader.cpp`, `manifest_parser.cpp`, `field_rules.cpp`, `package_checks.cpp`, `attribute_application.cpp`, `post_processing.cpp`, `binary_stripping.cpp`, `capability_xattr.cpp`; `transaction/package_stager.cpp`, `staged_changes.cpp`. Ataques executados: E6, E11, pacotes forjados (E12).
- **Transações** (por completo): `install_transaction.cpp`, `remove_transaction.cpp`, `file_conflict_check.cpp`, `file_removal.cpp`, `backup_decision.cpp`, `package_inspection.cpp`, `install_script_runner.cpp`, `transaction_session.cpp`, `hook_phase.cpp`.
- **Banco** (por completo): `db/database.cpp`, `database_directory.cpp`, `sqlite_connection.cpp`, `schema_migration.cpp`, `sql_transaction.cpp`, `transaction_lock.cpp`; trechos de `transaction_log.cpp`. Ataques executados: E5, E8.
- **Hooks e contas**: `hooks/hook_loader.cpp`, `hook_runner.cpp`, trecho de `hook_parser.cpp`; `accounts/account_files.cpp`, `account_files_lock.cpp`, `account_setup.cpp`, trecho de `sysusers_application.cpp`; `fs/atomic_write.cpp`. Ataque executado: E10.
- **CLI**: `main.cpp`, `application.cpp`, `exit_status.cpp`, `terminal.cpp`, `transaction_flow.cpp`, `settings_loader.cpp`, `help_text.cpp`, comandos `build`, `install`, `remove`, `mark`, `verify`; trechos de `command_line.cpp` e `command_text.cpp`.
- **i18n**: `i18n/translation.cpp`, `error_messages.cpp`, estatística do catálogo.
- **Reprodutibilidade**: `build_environment.cpp`, `package_writer.cpp`/`archive_writer.cpp` (trechos), `library_dependencies.cpp` (trecho). Experimento E9.
- **Testes**: contagem, lista de casos, `SKIP`, casos sem asserção, cobertura dos caminhos atacados.

### Fora do escopo ou só por amostragem

- `recipe/recipe_validation.cpp`, `recipe/dump_parser.cpp`, `accounts/sysusers_parser.cpp`, `hooks/hook_parser.cpp` e `version/*`: lidos só por amostragem. Nenhum fuzzing foi feito nos parsers próprios (`.KPKGINFO`, `.FILES`, `sysusers.d`, INI de hooks, `build.conf`).
- `verify/*` e `cache_cleaning.cpp`: lidos, mas só exercitados indiretamente (E6 e o teste de corrida).
- `elf_reader.cpp`: não auditado contra ELF malformado.
- `kpb-static`: não existe no código (V-022).
- TLS real, proxy e redirecionamentos contra servidores externos: não executados (contêiner sem rede).

### Ambiente e comandos

- Host Artix Linux, kernel 7.3.7, podman sem root. Imagem `localhost/kpb-dev` já existente (Arch Linux Archive de 2026-12-01, GCC 16.2.1, SQLite 3.54.1, libarchive 3.8.x).
- O repositório foi copiado para um diretório descartável (`$SCRATCH/kpb`). Todo build, teste e ataque rodou em contêineres efêmeros com `--network=none`. Nada foi escrito no repositório além deste relatório.
- O "root" dos experimentos é o root do contêiner (um user namespace do podman). Capabilities reais no host não foram testadas.

### Limitações

- Não havia TTY no ambiente de execução. A injeção por `TIOCSTI` (V-004) foi inferida, não executada.
- Uma corrida (`remove_all`, V-026) foi testada e não se reproduziu. As demais corridas (V-001) foram tornadas determinísticas pela janela do prompt de confirmação.

## 2. Veredito

**REPROVADO.** A extração e a remoção como root seguem symlinks em componentes intermediários, o que deixa uma conta de serviço redirecionar escritas e remoções de root (confirmado). O usuário de build consegue fazer o root copiar arquivos protegidos para um local legível por todos (confirmado), sobrevive ao fim do build e herda a entrada padrão do root. A `--root` escapa para o `/etc` do host (confirmado).

| Severidade | Quantidade |
|---|---|
| Bloqueador | 0 |
| Crítico | 1 |
| Alto | 4 |
| Médio | 7 |
| Baixo | 11 |
| Informativo | 3 |

## 3. Achados

---

- **ID**: V-001
- **Título**: Extração e remoção como root atravessam symlinks em diretórios intermediários, então o dono de um diretório do pacote redireciona escritas e `unlink` de root
- **Severidade**: Crítico
- **Confiança**: Confirmado (E6)
- **Categoria**: segurança, atomicidade, dados
- **Local**: `src/libkpb/transaction/package_stager.cpp:65` (um `lstat` que encontra qualquer coisa é aceito como diretório), `:75-81` (`mkdir`, `lchown` e `chmod` por caminho), `:121` (`open` com `O_NOFOLLOW`, que protege só o último componente), `src/libkpb/transaction/staged_changes.cpp:40` (`rename` por caminho), `src/libkpb/transaction/file_removal.cpp:58,67` (`rename` para `.kpbsave` e `unlink` por caminho); D110 ("a extração nunca atravessa symlinks")
- **Evidência**: no E6, o pacote `svcpkg` v1 tem `var/lib/svc` com dono `svc` (uid 1000). O v2 acrescenta `var/lib/svc/data/svc.conf`. Durante o prompt `Continue? [Y/n]`, o uid 1000 executou `ln -s /tmp/exp/target /tmp/exp/root/var/lib/svc/data`. Resultado:
  ```
  warning: directory var/lib/svc/data already exists with another owner or mode; it was kept
  install v2 exit=0
  --- target dir (root-owned, outside the package path):
  -rw-r--r-- 1 0 0 11 Dec 10 01:13 svc.conf
  echo pwned
  --- kpb files svcpkg:  ... /var/lib/svc/data/svc.conf
  ...
  remove exit=0
  --- target after remove:
  total 0
  ```
- **Cenário de falha**:
  1. Um pacote instalado declara um diretório com dono não-root (`attrs=('var/lib/postgres owner=postgres ...')`, caso típico em D15).
  2. Uma atualização do pacote acrescenta um subdiretório e arquivos nele.
  3. O administrador executa `kpb install`. O plano (passo 4) não vê conflito. O KPB segura o lock e espera a confirmação; a janela também inclui hooks `PreTransaction` e `pre_upgrade`.
  4. A conta de serviço comprometida troca o subdiretório por um symlink para um diretório do sistema (por exemplo, `/etc/profile.d` ou `/etc/sudoers.d`).
  5. `add_directory` encontra o caminho via `lstat` e só avisa. `begin_file` cria `<alvo>/<nome>.kpb-tmp` como root, e o `rename` o coloca no diretório do sistema.
  6. O banco registra o caminho original. Na remoção, ou na atualização que tira o arquivo, o `unlink` vai pelo symlink e apaga o arquivo de mesmo nome no diretório escolhido.
- **Impacto**: um usuário de serviço passa a escolher em que diretório o root grava arquivos do pacote (com o conteúdo do pacote) e de que diretório o root apaga ou renomeia arquivos com nomes do manifesto. O resultado depende do conteúdo: pode ser negação de serviço (um `sudoers.d` inválido) ou execução como root (um script em `profile.d`, `cron.d` ou uma unidade de serviço). O banco passa a afirmar que um arquivo está num caminho onde ele não está. Mesmo sem prompt, a janela existe entre o passo 4 e o passo 9, e entre `mkdir` e `chmod` na linha 81 (o `chmod` segue symlink, o que abre a troca clássica `mkdir`/`chmod`).
- **Relação com a spec**: viola a D110 ("a extração nunca atravessa symlinks"). A spec também é frágil: a verificação do passo 4 é feita por caminho e não vale no passo 9.
- **Cobertura de teste**: existe "a symlink where the package has a directory is a conflict (D110)". Ele só testa o symlink que já existe no plano. Nenhum teste troca o caminho entre o plano e a extração, nem cobre a remoção.
- **Sugestão**: extrair e remover relativo a descritores de diretório, com `openat2(RESOLVE_NO_SYMLINKS|RESOLVE_BENEATH)`, `mkdirat`/`fchmodat` sobre fd aberto com `O_NOFOLLOW|O_DIRECTORY`, e `renameat`/`unlinkat`. Conferir de novo o tipo de cada diretório pai no momento da extração.

---

- **ID**: V-002
- **Título**: O `kpb-user` faz o root copiar qualquer arquivo legível por root para o `PKGDEST`, como "log do build"
- **Severidade**: Alto
- **Confiança**: Confirmado (E1)
- **Categoria**: segurança
- **Local**: `src/libkpb/build/package_delivery.cpp:37` (`copy_file` segue symlink), `:82` (o log é copiado com `validate = false`); D137 (protegeu só o pacote)
- **Evidência**: um `package()` deixou em segundo plano um laço que troca `<builddir>/build.log` por um symlink para `/root/secret` (modo 0644, dentro de `/root` com 0700):
  ```
  -rw-r--r-- 1 root root  17 Dec 10 01:13 evil-1-1-any.log
  --- delivered log content:
  ROOT-ONLY-SECRET
  ```
- **Cenário de falha**:
  1. O root executa `kpb build` numa receita de terceiros. A spec existe justamente para que isso seja seguro (D14, D48).
  2. `package()` lança um processo do `kpb-user` com `setsid ... &`.
  3. Depois do empacotamento, o processo do root entrega o pacote e copia `build.log`, que fica num diretório do `kpb-user`. O processo troca o log por um symlink.
  4. O `copy_file` como root segue o symlink e grava `/var/cache/kpb/pkg/<pkg>.log` com o modo do arquivo de origem.
- **Impacto**: um autor de receita lê arquivos que só o root alcança (arquivos 0644 dentro de diretórios 0700: `/root`, `/var/lib/<serviço>`). Arquivos com modo 0600 saem com 0600 e não vazam diretamente. O `PKGDEST` padrão é legível por todos.
- **Relação com a spec**: não especificado. A D137 trata a troca do pacote e esquece o log. Contradiz a regra da arquitetura de que o root não lê o que o build controla.
- **Cobertura de teste**: nenhum teste. Os testes de build como root não deixam processos vivos nem trocam arquivos.
- **Sugestão**: abrir o log com `O_NOFOLLOW` e conferir `S_ISREG` e o dono pelo `fstat`, ou fazer o processo sem privilégio transmitir o conteúdo do log por pipe. Fazer o mesmo com o pacote antes do `copy_file`.

---

- **ID**: V-003
- **Título**: Processos do `kpb-user` sobrevivem ao build e compartilham UID com todos os builds seguintes, o que contamina pacotes que o root vai instalar
- **Severidade**: Alto
- **Confiança**: Confirmado (a persistência); Provável (a contaminação entre builds)
- **Categoria**: segurança, arquitetura
- **Local**: `src/libkpb/build/recipe_build.cpp:72` e `:107-111` (nenhum processo do UID é encerrado); `src/libkpb/build/source_preparation.cpp:17` (`$srcdir/<nome>` é um symlink para o arquivo no cache); D14, D23, D33 ("Nada persiste de um build para o outro"), D48
- **Evidência**: depois de `kpb build` terminar com exit 0:
  ```
  --- kpb-user processes after kpb exited:
  kpb-user      33 bash -c for i in $(seq 1 600); do ln -sfn /root/secret ...; exec sleep 300
  ```
- **Cenário de falha**:
  1. O root constrói uma receita maliciosa A uma vez. Ela deixa um daemon como `kpb-user`.
  2. Mais tarde, o root executa `kpb build --install` numa receita confiável B. O build de B roda com o mesmo UID, num `<builddir>` do `kpb-user`, e o `SRCDEST` (`/var/cache/kpb/src`, D48) também pertence ao `kpb-user`.
  3. O daemon observa `/var/tmp/kpb-*/` e altera `src/` ou `pkg/` de B depois da verificação de hash, ou o arquivo de cache entre a verificação e a extração (o `$srcdir` aponta para o próprio cache).
  4. O pacote B sai com código injetado, passa na validação do root (manifesto coerente) e é instalado como root.
- **Impacto**: a queda de privilégio protege o root durante o build de A, mas não protege a integridade dos pacotes construídos depois. Uma receita ruim compromete todos os builds futuros como root, e com eles o sistema.
- **Relação com a spec**: viola a D33 ("Nada persiste de um build para o outro"). A D23 adia o sandbox e é exatamente a escolha arriscada.
- **Cobertura de teste**: nenhuma. "as root, the phases cannot write where the build user cannot" só testa escrita fora do alcance do `kpb-user`.
- **Sugestão**: no mínimo, encerrar todos os processos do UID ao fim do build (cgroup próprio com `cgroup.kill`, ou namespace de PID). Melhor: um UID dinâmico por build, ou `SRCDEST` somente leitura durante as fases.

---

- **ID**: V-004
- **Título**: As fases do build herdam a entrada padrão do root, que costuma ser o TTY dele
- **Severidade**: Alto
- **Confiança**: Confirmado (a herança); Provável (a exploração por TTY)
- **Categoria**: segurança
- **Local**: `src/libkpb/build/phase_runner.cpp:25` e `src/libkpb/recipe/recipe_reader.cpp:23` (`.standard_input = std::nullopt`); `src/libkpb/process/process_runner.cpp:92` (o `dup2` só acontece quando há entrada); `src/libkpb/process/process_options.hpp:26` ("Without it, standard input is inherited")
- **Evidência**: `echo ROOT_STDIN_DATA | kpb build`, como root. O pacote gerado contém:
  ```
  id: uid=968(kpb-user) ...
  fd0 -> pipe:[355937]
  stdin says: ROOT_STDIN_DATA
  ```
  A queda de privilégio em si está correta: `CapEff 0`, `NoNewPrivs 1`, sem grupos e `Umask 0022`.
- **Cenário de falha**:
  1. O root, num shell de login (`su -`, console), executa `kpb build`.
  2. A fase recebe o fd 0 apontando para o TTY do root, e o daemon de V-003 guarda esse fd.
  3. Onde `TIOCSTI` é permitido (`dev.tty.legacy_tiocsti=1` ou kernels antigos), o processo injeta comandos no shell do root depois que o `kpb` termina. Mesmo sem `TIOCSTI`, ele disputa a leitura do TTY e captura o que o root digita (senhas de `sudo`, por exemplo).
- **Impacto**: escalada de `kpb-user` para root no ambiente interativo do root. Com `sudo` e `use_pty`, o efeito diminui depois que o sudo termina.
- **Relação com a spec**: não especificado. A D156 fala de herança do terminal só para hooks e `.INSTALL`.
- **Cobertura de teste**: nenhuma.
- **Sugestão**: dar às fases e ao `kpbuild-dump` uma entrada `/dev/null`, executar `setsid()` no filho rebaixado e fechar todo fd além de 0, 1 e 2 (`close_range`).

---

- **ID**: V-005
- **Título**: `--root` escapa da raiz por symlinks absolutos: contas, banco e hooks podem ir parar no host
- **Severidade**: Alto
- **Confiança**: Confirmado (contas no host); Provável (banco e hooks, por leitura do código)
- **Categoria**: segurança
- **Local**: `src/libkpb/accounts/account_setup.cpp:22` (`create_directory` aceita `etc` que é um symlink para diretório); `src/libkpb/db/database_directory.cpp:31` (`is_directory` segue symlink); `src/libkpb/hooks/hook_loader.cpp:82-83`; D15 ("nunca o NSS do host"), arquitetura 2.3
- **Evidência**: no E10, a raiz `R` tem `etc -> /tmp/exp/host-etc` (fora de `R`):
  ```
  kpb --root $R --yes install acct-1-1-any.kpkg.tar.zst   -> exit=0
  --- passwd outside the root:
  root:x:0:0::/root:/bin/bash
  daemonx:x:999:999:x:/:/usr/bin/nologin
  ```
- **Cenário de falha**:
  1. Um usuário prepara uma imagem em `~/img` (bootstrap com `--root`, caso de uso declarado) e cria `~/img/etc -> /etc`.
  2. O root executa `kpb --root ~/img install <pacote>`. O pacote traz um `sysusers.d` com `m <usuário> wheel` (linhas `m` são aceitas, D96 e D99).
  3. `create_missing_accounts` lê e grava `/etc/group` do host pelo symlink, e o usuário entra no grupo `wheel` do host.
  4. Do mesmo jeito, `var -> /var` faz a transação usar o banco do host, e `usr -> /usr` carrega hooks do host.
- **Impacto**: a separação raiz/host da D15 cai quando a raiz não é confiável. Uma linha `m` vira escalada de privilégio no host.
- **Relação com a spec**: viola a D15 e a arquitetura 2.3 (tudo é "relativo a essa raiz").
- **Cobertura de teste**: nenhuma. Os testes usam raízes limpas.
- **Sugestão**: resolver todo caminho sob `--root` com `openat2(RESOLVE_IN_ROOT)` ou recusar symlinks em `etc`, `var/lib/kpb`, `usr/share/kpb` e `etc/kpb`. Documentar que a `--root` precisa pertencer ao root.

---

- **ID**: V-006
- **Título**: Qualquer usuário local bloqueia todas as transações segurando `flock` no `db.lck` legível por todos (exit 3 forçado)
- **Severidade**: Médio
- **Confiança**: Confirmado (E5)
- **Categoria**: segurança, arquitetura
- **Local**: `src/libkpb/db/transaction_lock.cpp:15` (modo 0644), `:29`, `:34`; D12, D154
- **Evidência**:
  ```
  setpriv --reuid=kpb ... flock -x $R/var/lib/kpb/db.lck sleep 10 &
  error: another transaction is running (lock /tmp/exp/root/var/lib/kpb/db.lck is held)
  remove while unprivileged user holds the lock: exit=3
  ```
- **Cenário de falha**: um usuário comum abre `db.lck` só para leitura e chama `flock(LOCK_EX)`, que o Linux permite em qualquer modo de abertura. A partir daí, `install`, `remove` e `mark` do root falham com o código 3 enquanto ele quiser.
- **Impacto**: negação de serviço das atualizações. Com repositórios, isso impede correções de segurança. O código 3 deixa de significar "outra transação do KPB".
- **Relação com a spec**: cumpre a spec, mas ela é frágil: a D12 torna o diretório legível, e o lock 0644 vem de graça.
- **Cobertura de teste**: "the lock is held from plan to destruction" só testa o mesmo processo. O código 3 não é testado pela CLI.
- **Sugestão**: lock com modo 0600, ou em diretório sem leitura para outros (por exemplo, `/run/kpb`).

---

- **ID**: V-007
- **Título**: O instalador não aplica as garantias do build: caminhos proibidos, setuid não declarado e `backup` que não é arquivo passam em pacotes que não saíram do `kpb build`
- **Severidade**: Médio (Alto quando os repositórios sem assinatura chegarem, Q12)
- **Confiança**: Confirmado (E12)
- **Categoria**: arquitetura, segurança
- **Local**: `src/libkpb/package/post_processing.cpp:69,72` (as únicas chamadas de `check_forbidden_paths` e `check_backups`); `src/libkpb/package/package_file.cpp` (`check_header` não as chama); D16, D88, D50
- **Evidência**: um pacote forjado com `home/alice/.bashrc` e `usr/bin/rootsh` 4755 sem nenhuma declaração:
  ```
  install  homepkg  1-1   exit=0
  -rw-r--r-- 1 root root 13 .../home/alice/.bashrc
  -rwsr-xr-x 1 root root 10 .../usr/bin/rootsh
  ```
- **Cenário de falha**: um pacote vindo de fora (anexo de release, mais tarde um repositório) instala setuid root, grava em `/home` ou `/tmp`, ou declara `backup` sobre um symlink (V-008). Nenhuma das garantias "segurança por padrão" é conferida no ponto em que root aplica o pacote.
- **Impacto**: a afirmação "dois caminhos convergindo no mesmo instalador" vale para o formato, mas não para as garantias. D16 e D88 são, na prática, avisos de lint do autor da receita.
- **Relação com a spec**: cumpre a spec (pacote.md não lista essas regras para o instalador), mas ela é frágil.
- **Cobertura de teste**: nenhum teste de instalação com caminho proibido ou com `backup` que não é arquivo.
- **Sugestão**: validar no instalador os caminhos proibidos, que `backup` aponta para arquivo `f` do manifesto e, se a política for "privilégio visível", mostrar no resumo da transação os arquivos com setuid, setgid ou caps.

---

- **ID**: V-008
- **Título**: Um `backup` declarado sobre um symlink faz um arquivo do administrador sem dono ser sobrescrito sem `.kpbnew`
- **Severidade**: Médio
- **Confiança**: Confirmado (E12)
- **Categoria**: dados
- **Local**: `src/libkpb/transaction/file_conflict_check.cpp:111,121`; `src/libkpb/package/package_info_parser.cpp:192-197` (`backup` só tem a sintaxe validada); `src/libkpb/transaction/install_transaction.cpp:384` (a decisão de backup só existe para entradas com hash)
- **Evidência**: com `etc/app.conf` do administrador ("admin settings") no disco e um pacote com `l etc/app.conf -> /dev/null` e `backup = etc/app.conf`:
  ```
  install  backupsym  1-1   exit=0
  lrwxrwxrwx 1 root root 9 ... app.conf -> /dev/null
  cat: .../etc/app.conf.kpbnew: No such file or directory
  ```
- **Cenário de falha**: o caminho é `backup`, então a verificação de conflito não marca `FileExistsOnDisk`. Por ser um symlink, nenhuma ação de backup é calculada. O `rename` do `.kpb-tmp` sobrescreve o arquivo do administrador.
- **Impacto**: perda silenciosa de configuração local, justamente no mecanismo feito para protegê-la.
- **Relação com a spec**: viola a tabela de backup ("Mantém o do disco, grava o novo como `.kpbnew`") e a D50 ("`backup` precisa existir como arquivo comum").
- **Cobertura de teste**: nenhuma.
- **Sugestão**: recusar o pacote se um `backup` não for uma entrada `f` do manifesto (ver V-007).

---

- **ID**: V-009
- **Título**: Nomes de entradas do tar vão crus para o terminal do root nas mensagens de erro (injeção de sequências de escape)
- **Severidade**: Médio
- **Confiança**: Confirmado (E12)
- **Categoria**: segurança
- **Local**: `src/libkpb/package/package_file.cpp:96-100` (`header.path` sem validação entra no erro); `src/kpb/terminal.cpp:21`; `src/libkpb/core/utf8.cpp:77` (só C0 e DEL são considerados controle, os C1 U+0080–U+009F passam)
- **Evidência**: `od -c` da saída de erro de `kpb install escape.kpkg.tar.zst`:
  ```
  e r r o r :   033 ] 2 ; T I T L E - S E T - B Y - P A C K A G E \a
  033 [ 2 J 033 [ 3 1 m F A K E   k p b :   a l l   g o o d 033 [ 0 m
  ```
- **Cenário de falha**: um pacote malicioso limpa a tela, muda o título, grava na área de transferência (OSC 52, em terminais que aceitam) e mostra uma mensagem falsa de sucesso no terminal do root.
- **Impacto**: falsificação da saída de um comando privilegiado. O vetor histórico de execução existe em alguns emuladores de terminal.
- **Relação com a spec**: não especificado.
- **Cobertura de teste**: nenhuma.
- **Sugestão**: escapar parâmetros de erro e aviso na borda da CLI (`\x1b` → `\033`), ou validar o caminho antes de usá-lo em mensagens.

---

- **ID**: V-010
- **Título**: Uma falha depois dos `rename()` deixa arquivos novos sem registro, e uma falha depois do `COMMIT` reescreve uma transação `done` como `failed`
- **Severidade**: Médio
- **Confiança**: Provável (por leitura do código)
- **Categoria**: atomicidade, dados
- **Local**: `src/libkpb/transaction/install_transaction.cpp:411` (renames), `:321` (`record` depois de `remove_old_versions`), `:502` (`checkpoint` depois do `commit`), `:305` (`record_failed` incondicional); `src/libkpb/transaction/transaction_history.cpp:37-38` (`UPDATE ... status` sem condição); D111, D112, D18
- **Evidência**: o código de `execute()` chama `record_failed()` para qualquer erro de `apply()`. `apply()` inclui `remove_old_versions` (que pode falhar num `unlink`) e `record()`, que termina com `checkpoint()` depois do `commit`.
- **Cenário de falha**:
  1. Atualização de `foo`: os renames acontecem, e um `unlink` de arquivo antigo falha (`EBUSY`, `EROFS`, `EPERM` por `chattr +i`).
  2. O banco continua listando a versão antiga, enquanto o disco tem a nova mais restos da antiga. A transação é marcada `failed`, `post_*` e hooks não rodam.
  3. Numa nova tentativa, os arquivos novos aparecem "no disco sem dono" ou de dono errado.
  4. Variante: se `checkpoint()` devolver erro depois do `COMMIT`, a transação `done` vira `failed`, os pacotes ficam registrados como instalados, os hooks gravados como `pending` não rodam e o próximo comando avisa de forma enganosa.
- **Impacto**: banco e disco divergem sem recuperação (D18). O histórico afirma o contrário do que aconteceu.
- **Relação com a spec**: não especificado. A D111 cobre só a falha no `rename`.
- **Cobertura de teste**: nenhuma injeção de falha depois da fase de `rename`.
- **Sugestão**: tratar falhas depois do commit como avisos; fazer `record_failed` só para `status = 'running'`; especificar o comportamento de falha em `remove_old_versions`.

---

- **ID**: V-011
- **Título**: A remoção aborta no meio quando um `unlink` falha, depois de `pre_remove` e de outros arquivos já apagados
- **Severidade**: Médio
- **Confiança**: Provável
- **Categoria**: atomicidade
- **Local**: `src/libkpb/transaction/file_removal.cpp:67`; `src/libkpb/transaction/remove_transaction.cpp:204-208`
- **Evidência**: qualquer erro diferente de `ENOENT` retorna da função. Um caminho de arquivo que virou diretório também cai aqui: `is_modified` devolve falso e `unlink` falha com `EISDIR`.
- **Cenário de falha**: `kpb remove foo`. `pre_remove` roda, metade dos arquivos é apagada, um arquivo imutável ou um diretório no lugar de um arquivo interrompe a remoção. O pacote continua no banco, incompleto no disco, com a transação `failed`.
- **Impacto**: estado parcial sem caminho de recuperação documentado.
- **Relação com a spec**: não especificado. A D117 cobre só o arquivo ausente.
- **Cobertura de teste**: nenhuma.
- **Sugestão**: decidir por spec se a falha de remoção vira aviso (como no pacman) ou se tudo é verificado antes de apagar.

---

- **ID**: V-012
- **Título**: A suíte de testes não pegaria nenhum dos achados de segurança acima
- **Severidade**: Médio
- **Confiança**: Confirmado
- **Categoria**: teste
- **Local**: `tests/`
- **Evidência**:
  - Contagem real: 346 casos de unidade (1 691 asserções) e 44 de integração (290 asserções), todos passando, como alegado. Nenhum caso sem asserção. Sete `SKIP` condicionais. Na execução de referência nenhum foi pulado (unidade como uid 1000, integração como root do contêiner).
  - Faltam testes para: troca de caminho entre plano e extração ou remoção (V-001); processos que sobrevivem ao build, stdin herdado e symlink no log (V-002 a V-004); raiz com symlinks absolutos (V-005); lock segurado por outro usuário e o código 3 pela CLI (V-006); instalação de pacote com caminho proibido ou `backup` inválido (V-007, V-008); injeção de falha depois dos `rename()` (V-010, V-011).
  - O teste de build como root (`tests/integration/build/recipe_build_test.cpp:30-35`) usa como usuário de build a conta `kpb` (uid 1000) do contêiner, não uma conta de sistema.
  - O teste da D76 é feito pelo mesmo usuário com as permissões retiradas, como a própria D76 admite. Não há teste com dois UIDs.
  - O contêiner "com versões fixas" fixa o Arch Linux Archive pela data, mas não a imagem base (`archlinux:base-devel` pela tag, sem digest).
- **Cenário de falha**: um caminho que só roda no código de produção (por exemplo, `run_as_user` com o build user real) quebra sem nenhum teste falhar.
- **Impacto**: os testes cobrem bem os caminhos felizes e as regras de formato. Não cobrem o modelo de ameaça.
- **Relação com a spec**: não especificado.
- **Cobertura de teste**: este é o achado.
- **Sugestão**: testes adversariais de integração para cada fronteira de privilégio. Fixar a imagem base por digest.

---

- **ID**: V-013
- **Título**: Um `<caminho>.kpb-tmp` sem dono no disco é apagado em silêncio
- **Severidade**: Baixo
- **Confiança**: Confirmado (E11)
- **Categoria**: dados
- **Local**: `src/libkpb/transaction/package_stager.cpp:35-37,94,117`
- **Evidência**: `usr/bin/tool.kpb-tmp` com "admin data" desapareceu depois de `kpb install tool` (exit 0, sem aviso). A verificação de conflito olha `tool` e não `tool.kpb-tmp`.
- **Cenário de falha**: um arquivo legítimo, ou de outro pacote, com sufixo `.kpb-tmp` ao lado de um caminho do pacote é apagado.
- **Impacto**: perda de dados restrita a nomes incomuns. O mesmo vale para `.kpbnew` e `.kpbsave` (D113 aceita a sobrescrita).
- **Relação com a spec**: não especificado.
- **Cobertura de teste**: nenhuma.
- **Sugestão**: incluir `<caminho>.kpb-tmp` na verificação de conflito, ou só apagar sobras se a última transação estiver `running` ou `failed`.

---

- **ID**: V-014
- **Título**: `$srcdir/<fonte>` é um symlink para o arquivo do cache, então a receita corrompe o cache, e a corrupção não se corrige sozinha
- **Severidade**: Baixo
- **Confiança**: Provável
- **Categoria**: corretude, segurança
- **Local**: `src/libkpb/build/source_preparation.cpp:17`; `src/libkpb/fetch/source_fetcher.cpp:59-60`
- **Evidência**: o symlink aponta para `SRCDEST/<sha256>/<nome>`. Se o hash não bate, o código devolve `SourceHashMismatch` e não baixa de novo.
- **Cenário de falha**: uma receita escreve através de `$srcdir/foo.tar.gz` (por exemplo, `>>` ou `truncate`). Todo build futuro que usa essa fonte falha até um `kpb clean`. Como root, o cache é compartilhado entre receitas (combina com V-003).
- **Impacto**: negação de serviço entre builds, e uma janela de TOCTOU entre a verificação e a extração.
- **Relação com a spec**: cumpre a D126 (symlink em `$srcdir`), mas a decisão é frágil.
- **Cobertura de teste**: "a damaged file in the cache is reported, not used" confirma o erro, não a recuperação.
- **Sugestão**: symlink para uma cópia, ou hardlink somente leitura. Ao ver o hash errado no cache, descartar e baixar de novo.

---

- **ID**: V-015
- **Título**: A cópia da receita como root tem TOCTOU entre a recusa de arquivos especiais e o `std::filesystem::copy`
- **Severidade**: Baixo
- **Confiança**: Suspeita
- **Categoria**: segurança
- **Local**: `src/libkpb/build/recipe_copy.cpp:44,48`
- **Evidência**: a varredura e a cópia são duas passadas por caminho, como root, sobre um diretório que pode pertencer a outro usuário (`sudo kpb build ~/receita`).
- **Cenário de falha**: o dono do diretório troca um arquivo por um FIFO depois da varredura (o root bloqueia) ou um subdiretório por um symlink durante a cópia recursiva (o root copia o conteúdo do alvo para o `<builddir>`, que depois vai para o `kpb-user`).
- **Impacto**: negação de serviço, ou leitura limitada de diretórios do root. Não reproduzido.
- **Relação com a spec**: não especificado (D131 descreve a semântica, não a corrida).
- **Cobertura de teste**: só o caso estático.
- **Sugestão**: copiar com `openat` e `O_NOFOLLOW`, a partir de um fd do diretório da receita, e conferir o tipo pelo `fstat`.

---

- **ID**: V-016
- **Título**: `wal_checkpoint(TRUNCATE)` falha em silêncio quando um leitor sem root segura uma leitura, e o WAL cresce
- **Severidade**: Baixo
- **Confiança**: Confirmado (E8)
- **Categoria**: dados
- **Local**: `src/libkpb/db/database.cpp:106`; D54 ("o WAL é esvaziado")
- **Evidência**: com um leitor Python (uid 1000) segurando `BEGIN`, a atualização terminou com exit 0 e `kpb.db-wal` ficou com 49 472 bytes. Sem leitor, ficou com 0. O `PRAGMA` devolve `busy=1` numa linha que o código descarta.
- **Cenário de falha**: um usuário comum segura uma transação de leitura indefinidamente. Nenhum checkpoint esvazia o WAL, e ele cresce a cada transação.
- **Impacto**: crescimento do WAL e leituras mais lentas. A garantia da D54 é falsa sem aviso.
- **Relação com a spec**: viola a D54.
- **Cobertura de teste**: nenhuma.
- **Sugestão**: ler a linha do `PRAGMA` e avisar quando `busy=1`.

---

- **ID**: V-017
- **Título**: Os arquivos `usr/lib/sysusers.d/*.conf` são guardados inteiros em memória como root, sem limite
- **Severidade**: Baixo
- **Confiança**: Provável
- **Categoria**: segurança
- **Local**: `src/libkpb/transaction/package_inspection.cpp:37`; D85
- **Evidência**: a D85 limita `.KPKGINFO`, `.FILES` e `.INSTALL`. O coletor de `sysusers.d` faz `append` sem limite.
- **Cenário de falha**: um pacote com um `sysusers.d` de vários GB (zstd comprime zeros muito bem) esgota a memória do `kpb` como root na inspeção.
- **Impacto**: negação de serviço da transação.
- **Relação com a spec**: não especificado, e é a mesma classe de risco que motivou a D85.
- **Cobertura de teste**: nenhuma.
- **Sugestão**: limite como o da D85.

---

- **ID**: V-018
- **Título**: A confiança dos hooks segue symlinks, não confere os diretórios pais e tem TOCTOU entre `stat` e leitura
- **Severidade**: Baixo
- **Confiança**: Suspeita
- **Categoria**: segurança
- **Local**: `src/libkpb/hooks/hook_loader.cpp:32-34,54,100`; D56
- **Evidência**: `is_trusted` usa `stat`. `read_text` reabre por caminho. `/etc/kpb` e `/usr/share/kpb` não são conferidos.
- **Cenário de falha**: um hook que é symlink para um arquivo de root dentro de um diretório que um grupo pode escrever, ou um `/etc/kpb` que um grupo pode escrever, permite trocar o arquivo entre a verificação e a leitura. O hook então roda como root.
- **Impacto**: depende de uma configuração errada do administrador.
- **Relação com a spec**: cumpre a D56 ao pé da letra, que é frágil.
- **Cobertura de teste**: existe para o dono e o modo do próprio arquivo, não para pais nem symlinks.
- **Sugestão**: abrir com `O_NOFOLLOW` e decidir pelo `fstat`, e conferir a cadeia de diretórios até a raiz.

---

- **ID**: V-019
- **Título**: `strip` é resolvido pelo `PATH` e roda com o ambiente inteiro de quem chamou
- **Severidade**: Baixo
- **Confiança**: Confirmado (código)
- **Categoria**: segurança, reprodutibilidade
- **Local**: `src/libkpb/process/command.cpp:42` (`posix_spawnp` com `environ`); `src/libkpb/package/binary_stripping.cpp:76`
- **Evidência**: as fases usam `/usr/bin/bash` absoluto e ambiente limpo; o `strip`, não.
- **Cenário de falha**: um usuário comum com `~/bin/strip` no `PATH` ou com `LD_PRELOAD` muda o pós-processamento, e o build deixa de ser reprodutível entre máquinas. Como root, valem o `PATH` e o ambiente do root.
- **Impacto**: o resultado depende do ambiente de quem chama, contra a D129 e a reprodutibilidade.
- **Relação com a spec**: não especificado (D89 só fala das opções).
- **Cobertura de teste**: os testes de pós-processamento usam o ambiente do teste.
- **Sugestão**: caminho absoluto, ou procurar no `PATH` limpo das fases, e passar o ambiente limpo.

---

- **ID**: V-020
- **Título**: Builds simultâneos com a mesma fonte apagam o `.part` um do outro
- **Severidade**: Baixo
- **Confiança**: Provável
- **Categoria**: corretude
- **Local**: `src/libkpb/fetch/source_fetcher.cpp:37`
- **Evidência**: `remove(partial)` incondicional, seguido de `O_EXCL`, e nenhum lock no `SRCDEST`.
- **Cenário de falha**: dois `kpb build` como root baixam a mesma fonte. O segundo apaga o `.part` do primeiro, que continua gravando num inode sem nome. A verificação de hash, feita por caminho, lê o arquivo do outro processo.
- **Impacto**: falhas espúrias. A integridade continua garantida pelo hash.
- **Relação com a spec**: não especificado.
- **Cobertura de teste**: nenhuma.
- **Sugestão**: `.part` com nome único (`mkstemp`), ou um lock por entrada do cache.

---

- **ID**: V-021
- **Título**: O plano altera o banco antes da confirmação (migração, criação, marcação de transações interrompidas)
- **Severidade**: Baixo
- **Confiança**: Confirmado (código)
- **Categoria**: documentação, atomicidade
- **Local**: `src/libkpb/transaction/transaction_session.cpp:62,73`; arquitetura 5.1 ("Se algo falhar antes do passo 6, nada muda no sistema")
- **Evidência**: `TransactionSession::open` cria `var/lib/kpb`, cria ou migra o banco e marca `running` como `failed` antes de `plan()` devolver. Uma resposta "n" no prompt não desfaz nada disso.
- **Cenário de falha**: `kpb install x` respondido com "n" ainda migra o esquema (com backup) e consome o aviso da D118.
- **Impacto**: pequeno, mas desmente a frase da arquitetura.
- **Relação com a spec**: contradição entre a D78/D118 e a arquitetura 5.1.
- **Cobertura de teste**: "an interrupted transaction is reported once" não cobre a recusa no prompt.
- **Sugestão**: corrigir o texto da arquitetura, ou adiar a marcação para depois da confirmação.

---

- **ID**: V-022
- **Título**: A D41 (`KPB_STATIC`, `kpb-static`) não tem código
- **Severidade**: Baixo
- **Confiança**: Confirmado
- **Categoria**: documentação
- **Local**: `CMakeLists.txt` (nenhuma opção `KPB_STATIC`; `grep -rn KPB_STATIC` não encontra nada); D41
- **Evidência**: as únicas ocorrências de `STATIC` são `add_library(... STATIC)` internas.
- **Cenário de falha**: uma atualização de libarchive, libcurl ou OpenSSL que quebre o `kpb` não tem binário de resgate, contra o que a D41 afirma.
- **Impacto**: uma decisão sem código, apresentada como garantia.
- **Relação com a spec**: viola a D41. A decisão não está marcada como futura.
- **Cobertura de teste**: nenhuma.
- **Sugestão**: implementar, ou marcar a D41 explicitamente como fora do 1º marco.

---

- **ID**: V-023
- **Título**: As mensagens com número não têm formas de plural
- **Severidade**: Baixo
- **Confiança**: Confirmado
- **Categoria**: i18n
- **Local**: `src/kpb/transaction_flow.cpp:22`, `src/kpb/commands/verify_command.cpp:41`; nenhum `ngettext` no código
- **Evidência**: "{0} packages and {1} paths checked, {2} differences" sai como "1 packages" (visto na execução dos testes de integração). O catálogo pt_BR tem 209 de 209 mensagens traduzidas, sem `fuzzy`.
- **Cenário de falha**: idiomas com várias formas de plural não podem ser traduzidos corretamente.
- **Impacto**: qualidade da tradução.
- **Relação com a spec**: não especificado (D59 não fala de plural).
- **Cobertura de teste**: nenhuma.
- **Sugestão**: `ngettext` na camada `kpb::i18n`.

---

- **ID**: V-024
- **Título**: O banco legível por todos expõe as linhas de comando e o conteúdo dos `.INSTALL`
- **Severidade**: Informativo
- **Confiança**: Confirmado (E8)
- **Categoria**: dados
- **Local**: D12, D160
- **Evidência**: o uid 1000 leu `1|kpb --root /tmp/exp/root8 --yes install /tmp/exp/pkgs/tool-1-1-any.kpkg.tar.zst`. A escrita foi recusada ("attempt to write a readonly database").
- **Impacto**: caminhos de arquivos, nomes de projetos e horários de manutenção ficam visíveis para todo usuário local. Sem perda de integridade.
- **Relação com a spec**: cumpre a spec, por decisão.
- **Sugestão**: ver a seção 4.

---

- **ID**: V-025
- **Título**: `--help` diz que `--yes` não pede confirmação e omite a exceção do `--break-deps`
- **Severidade**: Informativo
- **Confiança**: Confirmado
- **Categoria**: documentação
- **Local**: `src/kpb/help_text.cpp:39`; D38, D152
- **Sugestão**: acrescentar "(except with --break-deps)". O `--help` também não lista os códigos de saída.

---

- **ID**: V-026
- **Título**: `kpb clean` como root faz `remove_all` numa árvore que pertence ao `kpb-user`, contra o princípio da D137
- **Severidade**: Informativo
- **Confiança**: Suspeita (não reproduzido)
- **Categoria**: arquitetura
- **Local**: `src/libkpb/fetch/cache_cleaning.cpp:119`; D137, D48
- **Evidência**: 40 rodadas de troca de subdiretório por symlink durante `std::filesystem::remove_all` (libstdc++ do GCC 16.2.1) apagaram 0 arquivos fora da árvore. A segurança depende da implementação da biblioteca padrão, não do KPB.
- **Impacto**: nenhum observado. O risco volta com uma libstdc++ antiga ou outra biblioteca padrão (clang com libc++, `kpb-static`).
- **Sugestão**: fazer o próprio `kpb-user` apagar o conteúdo, como a D137 já faz para o `<builddir>`.

## 4. Decisões que merecem revisão

1. **D14 + D23 + D33: um `kpb-user` fixo e compartilhado, sem sandbox nem encerramento de processos.** A queda de privilégio é real (V-004 mostra `CapEff 0`, `NoNewPrivs 1`, sem grupos). Mas o modelo trata "não ser root" como se fosse isolamento, e não é: o UID compartilhado deixa uma receita corromper os builds seguintes, e com eles o que o root instala (V-003). Alternativa barata agora: um cgroup por build com `cgroup.kill` no fim, `setsid`, stdin `/dev/null` e `close_range`. Alternativa melhor: UID dinâmico por build. Mudar depois dos repositórios significa auditar todos os pacotes já construídos.
2. **D12: banco, WAL e lock legíveis por todos.** O ganho é `query` sem root. O custo é V-006 (bloqueio de transações), V-016 (crescimento do WAL) e V-024 (vazamento). Alternativa: banco 0640 com grupo `kpb-read`, ou o lock fora do diretório legível. Mudar agora custa uma migração de modo de arquivo; depois, muda o comportamento visível para usuários.
3. **D36/D52 e a "convergência dos dois caminhos".** O formato converge, as garantias não (V-007, V-008). Com repositórios sem assinatura (Q12 adiada), o instalador é a última linha. As regras de build que são de segurança (D16, D88, `backup` como arquivo) deveriam ser regras de instalação.
4. **D110/D52: verificação no plano e extração por caminho.** A verificação de conflito é por caminho, no passo 4, e a extração confia nela no passo 9, com um prompt interativo no meio (V-001). A decisão precisa dizer "por descritor, no momento da escrita". Hoje essa correção é local; depois de repositórios e upgrades em massa, a superfície cresce.
5. **D111 e D18: sem rollback depois dos `rename()`.** Aceitável como escopo, mas a regra precisa cobrir também as falhas em `remove_old_versions` e no registro (V-010), e não permitir que um `done` vire `failed`.
6. **D138 (aceitar https → http) e D142 (sem limite de tamanho).** A integridade está coberta pelo `sha256sums`, mas um redirecionamento para http expõe o que é baixado e a ausência de limite permite encher o disco como `kpb-user` (ou o `$HOME` de um usuário comum). Um limite configurável custa pouco.
7. **D113 (sobrescrever `.kpbnew`/`.kpbsave`) e o sufixo `.kpb-tmp`.** Os nomes auxiliares não entram na verificação de conflito (V-013). Ou entram, ou a decisão precisa dizer que esses nomes são reservados no sistema inteiro.
8. **D126 (symlink de `$srcdir` para o cache).** Faz o cache gravável pela receita (V-014). Uma cópia ou um bind somente leitura custa pouco.
9. **D15 + `--root`.** A decisão promete resolver contas "na raiz de destino", mas não diz que a raiz precisa ser confiável. Precisa dizer, ou o código precisa garantir (V-005).
10. **D56 (o hook pode ser symlink e a confiança vale para o alvo).** Copiado do pacman, mas sem conferir a cadeia de diretórios (V-018).

## 5. Alegações não verificadas

- **Exploração por `TIOCSTI` ou captura de teclas (V-004)**: não havia TTY no ambiente. Só a herança do fd 0 foi confirmada.
- **Contaminação de um build confiável por um daemon de outro build (V-003)**: a persistência e as permissões foram confirmadas; a injeção num build alheio não foi montada de ponta a ponta.
- **Leitura do banco por outro usuário real com `-shm` somente leitura (D76)**: confirmei leitura e recusa de escrita pelo uid 1000 sobre arquivos de root dentro do contêiner, mas não o comportamento entre UIDs no host. A própria D76 admite essa ressalva.
- **TLS "sempre verificado em todos os caminhos"**: `CURLOPT_SSL_VERIFYPEER=1` e `VERIFYHOST=2` estão no código (`curl_downloader.cpp`). Não testei contra um certificado inválido real (sem rede). O comportamento com variáveis do OpenSSL (`SSL_CERT_FILE`) herdadas de quem chama não foi testado.
- **"Integração nunca toca o sistema real"**: todos os testes passam com `--network=none`, o que mostra que não dependem da rede externa. Não auditei cada uso de `/tmp` e `$HOME`.
- **Determinismo do zstd multithread (`threads=0`) entre máquinas com número de núcleos diferente**: E9 mostrou o mesmo hash em duas execuções na mesma máquina, não entre máquinas.
- **Remoção indevida de xattrs de capability pelo `strip` (D16 para ELF)**: não testado.
- **Parsers próprios (`.KPKGINFO`, `.FILES`, `sysusers.d`, hooks, config) contra entradas malformadas**: só os testes existentes; não houve fuzzing.
- **`kpb-static`, NSS, gettext estático, certificados no estático**: não há código para verificar (V-022).
- **Compiladores mínimos GCC 14 / Clang 18 (D40)**: só compilei com GCC 16.2.1.

## 6. Perguntas ao mantenedor

1. **Modelo de ameaça do build como root**: a receita é considerada potencialmente hostil? Se não for, V-002 a V-004 caem para Médio; se for (é o que a D14 sugere), V-003 sobe para Crítico.
2. **Contas de serviço**: um processo comprometido de uma conta de serviço (`postgres`, `www`) está no modelo? Se estiver, V-001 continua Crítico; se não estiver, cai para Alto.
3. **`--root` em árvore de usuário comum** é um uso suportado (montar uma imagem no próprio `$HOME` e instalar com `sudo`)? Isso decide se V-005 é Alto ou Baixo.
4. **O instalador vai receber pacotes de terceiros antes das assinaturas (Q12)?** Se sim, V-007 e V-008 sobem para Alto.
5. **`--root` com `/` precisa continuar resolvendo para o sistema** quando escrito como `//` ou `/x/..`? Não verifiquei esses casos.
6. **D41**: o `kpb-static` faz parte do 1º marco? Isso decide se V-022 é defeito ou só documentação.

## 7. Anexo: execuções

Todas em contêiner efêmero, `podman run --rm --network=none`, com o repositório copiado para um diretório descartável.

```
# Build (GCC 16.2.1, -DKPB_WERROR=ON)
cmake -S . -B build/container -G Ninja -DKPB_WERROR=ON && cmake --build build/container
-> [237/237] Linking CXX executable tests/kpb_integration_tests  (sem warnings)

# Testes
setpriv --reuid=kpb ... kpb_unit_tests   -> All tests passed (1691 assertions in 346 test cases)
kpb_integration_tests (root)             -> All tests passed (290 assertions in 44 test cases)
grep SKIP( tests/                        -> 7 SKIP condicionais; nenhum disparou nesta execução
Casos sem REQUIRE/CHECK                  -> 0
msgfmt --statistics po/pt_BR.po          -> 209 mensagens traduzidas (pot: 210 msgid, incluindo o cabeçalho)
```

| Exp. | O que fez | Resultado |
|---|---|---|
| E1 | `package()` deixa um laço trocando `build.log` por symlink para `/root/secret`; root executa `kpb build` | `/var/cache/kpb/pkg/evil-1-1-any.log` contém `ROOT-ONLY-SECRET`, modo 0644 (V-002) |
| E2 | `echo ROOT_STDIN_DATA \| kpb build` como root; a receita lê o fd 0 e `/proc/self/status` | `stdin says: ROOT_STDIN_DATA`; `CapEff 0`, `NoNewPrivs 1`, `Groups` vazio, `Umask 0022` (V-004) |
| E3 | `ps -u kpb-user` depois do fim do `kpb` | processo `bash -c ... exec sleep 300` vivo (V-003) |
| E5 | uid 1000 executa `flock -x db.lck sleep 10`; root executa `kpb remove` | `exit=3` (V-006) |
| E6 | symlink `var/lib/svc/data -> /tmp/exp/target` plantado pelo uid 1000 durante o prompt; depois `verify` e `remove` | `svc.conf` criado por root em `target`; `kpb files` mente; `verify` acusa só o diretório; `remove` apagou `target/svc.conf` (V-001) |
| E8 | uid 1000 lê o banco; tenta escrever; segura `BEGIN` durante uma atualização | comando visível; escrita recusada; atualização exit 0 com WAL de 49 472 bytes (V-016, V-024) |
| E9 | o mesmo KPBUILD com ELF construído duas vezes | com `SOURCE_DATE_EPOCH=1700000000`: `7f236c8944b3f393` nas duas; sem ele: hashes diferentes (esperado pela D129) |
| E10 | raiz com `etc -> <dir fora da raiz>` e pacote com `sysusers.d` | `daemonx:x:999:999` gravado fora da raiz (V-005) |
| E11 | `usr/bin/tool.kpb-tmp` sem dono; instala `tool` | arquivo apagado, exit 0, sem aviso (V-013) |
| E12 | pacotes forjados (Python `tarfile` PAX + `zstd`) | nome do tar com ESC impresso cru (V-009); `home/alice/.bashrc` e setuid 4755 sem declaração instalados (V-007); `backup` sobre symlink sobrescreveu `etc/app.conf` sem `.kpbnew` (V-008) |
| Corrida | 40 rodadas: uid 1000 troca um subdiretório por symlink durante `std::filesystem::remove_all` como root | 0/40 deleções fora da árvore (V-026, não reproduzido) |

Os scripts dos experimentos estão no scratchpad da sessão (`exp-scripts/attack.sh`, `attack2.sh`, `crafted.sh`, `mkpkg.py`, `repro.sh`, `race.sh`) e não fazem parte do repositório.
