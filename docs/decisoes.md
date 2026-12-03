# Decisões e questões em aberto

## Decidido

| # | Data | Decisão |
|---|---|---|
| D1 | 2026-11-27 | Projeto recomeçado do zero. |
| D2 | 2026-11-27 | Implementação em **C++**. |
| D3 | 2026-11-27 | Receitas no estilo **PKGBUILD** tradicional (script bash: `KPBUILD`). |
| D4 | 2026-11-27 | Pacotes em **tar + zstd** (`.kpkg.tar.zst`). |
| D5 | 2026-11-27 | O 1º marco é o núcleo local: receita → build → pacote → instalar/remover, com banco local. Repositórios ficam depois. |
| D6 | 2026-11-27 | A fase atual é só de arquitetura e especificação, sem código. (Encerrada pela D67.) |
| D7 | 2026-11-27 | Padrão **C++23** (`std::expected` para erros nas fronteiras). |
| D8 | 2026-11-27 | Sistema de build **CMake**. |
| D9 | 2026-11-27 | Divisão em biblioteca **`libkpb`** + executável fino **`kpb`**. |
| D10 | 2026-11-27 | Banco local em **banco de dados desde o início**, não em arquivos texto, para escalar em instalações grandes. Motor definido na D11. |
| D11 | 2026-11-27 | Motor do banco: **SQLite em modo WAL**, com `synchronous = FULL`. Foi escolhido por ser embutido, transacional e em domínio público, e é o caminho que RPM e Nix seguiram. ([spec](spec/banco-local.md)) |
| D12 | 2026-11-27 | Leitura do banco sem root: WAL persistente (`SQLITE_FCNTL_PERSIST_WAL`) e arquivos do banco com modo `0644`. Validada pela D76. |
| D13 | 2026-11-27 | Extensão dos pacotes: **`.kpkg.tar.zst`**. |
| D14 | 2026-11-27 | Quando o build é chamado como root, o KPB **rebaixa os privilégios** para um usuário de sistema próprio, sem privilégios (`kpb-user`). Chamado por um usuário comum, o build roda como esse usuário. ([arquitetura](arquitetura.md#22-privilégios)) |
| D15 | 2026-11-27 | Donos fora de `root:root` são declarados em **`attrs=('caminho chave=valor ...')`** no KPBUILD, sem fakeroot. O pacote guarda donos **por nome**, e o instalador resolve os nomes na raiz de destino (`<root>/etc/passwd`, nunca o NSS do host). Usuários e grupos vêm do formato **`sysusers.d`**, com implementação própria do KPB, e nunca são removidos. ([kpbuild](spec/kpbuild.md#donos-modos-e-capabilities), [pacote](spec/pacote.md#usuários-e-grupos)) |
| D16 | 2026-11-27 | Setuid, setgid ou capability no `$pkgdir` sem declaração em `attrs` é **erro de build**. |
| D17 | 2026-11-27 | Falha numa função `pre_*` do `.INSTALL` **aborta** a transação; falha em `post_*` só gera aviso. |
| D18 | 2026-11-27 | Transação interrompida: no 1º marco o KPB só **detecta e avisa**. Journal e recuperação automática ficam para o futuro. |
| D19 | 2026-11-27 | Fontes VCS (git etc.) ficam **para o futuro**, fora do 1º marco. |
| D20 | 2026-11-27 | Pacotes divididos (vários pacotes por KPBUILD) ficam **para o futuro**, fora do 1º marco. |
| D21 | 2026-11-27 | Hash: **OpenSSL libcrypto** (SHA-256). |
| D22 | 2026-11-27 | Páginas de manual **não** são comprimidas. |
| D23 | 2026-11-27 | Sandbox de build fica **para o futuro**. |
| D24 | 2026-11-27 | **Hardlinks** no `$pkgdir` são convertidos em symlinks relativos pelo empacotador, com aviso. O instalador rejeita qualquer entrada de hardlink no tar. O tipo `h` do `.FILES` fica reservado para um eventual suporte nativo. |
| D25 | 2026-11-27 | **Nós de dispositivo, FIFOs e sockets** são sempre rejeitados, no build e na instalação. Nós mínimos de `/dev` para imagens são tarefa da ferramenta de imagem, não de pacotes. |
| D26 | 2026-11-27 | **Xattrs, ACLs e rótulos de segurança não declarados** em `attrs` são descartados pelo empacotador, com aviso. |
| D27 | 2026-11-27 | **Hooks globais** inspirados nos hooks do pacman: arquivos `*.hook` (INI) em `/usr/share/kpb/hooks/` e `/etc/kpb/hooks/`, disparados por caminho ou por pacote, executados uma vez por transação. Tarefas genéricas (`ldconfig`, caches) são hooks, não `.INSTALL`. ([spec](spec/hooks.md)) |
| D28 | 2026-11-27 | Contexto do Kobalt Linux: o sistema de init é o **OpenRC**. |
| D29 | 2026-11-27 | (Kobalt K14.) **Diretórios de runtime** dos serviços do Kobalt Linux são criados com `checkpath` no `start_pre()` do script OpenRC. `tmpfiles.d` vindos do upstream são aplicados por uma ferramenta `tmpfiles` independente (ainda a escolher), executada por um serviço de boot do OpenRC e por um hook `PostTransaction` do KPB. O KPB não implementa `tmpfiles`. |
| D30 | 2026-11-27 | Hooks `PostTransaction` pendentes ficam registrados no banco. Se a execução for interrompida, o próximo comando do KPB avisa (complementa a D18). |
| D31 | 2026-11-27 | **Contas de sistema** seguem a política do Kobalt Linux (`~/Projetos/KobaltLinux/docs/contas.md`, K2/K3). O KPB aloca IDs dinâmicos de cima para baixo dentro de `SYS_UID_MIN`–`SYS_UID_MAX` do `<root>/etc/login.defs` (padrão 100–999), resolve `root:root` sem consulta e trata o `kpb-user` como conta fixa vinda do `kobalt-filesystem`. |
| D32 | 2026-11-27 | **Sem dependências automáticas `user:`/`group:`.** A ordem vem da dependência explícita nos pacotes `acct-user-*`/`acct-group-*` (Kobalt K8/K11). O build **avisa** quando um `owner`/`group` de `attrs` não é do núcleo nem declarado num `sysusers.d` do próprio pacote ou de uma dependência direta. |
| D33 | 2026-11-27 | **Diretório de build:** `BUILDDIR` vem do `build.conf` (padrão `/var/tmp`), com um `<builddir>` criado por `mkdtemp` a cada build (`recipe/`, `src/`, `pkg/`, `home/`). Ele é apagado no sucesso e mantido na falha (`--keep`/`--clean` mudam isso). `HOME=<builddir>/home`, e o `kpb-user` tem home `/dev/null` no `passwd`. Nenhum estado persiste entre builds. ([arquitetura](arquitetura.md#24-diretório-de-build)) |
| D34 | 2026-11-27 | `attrs` aceita só **caminhos exatos** no 1º marco. Globs ficam para o futuro. |
| D35 | 2026-11-27 | **Layout revisado.** `PKGDEST` e `SRCDEST` são configuráveis no `build.conf`. Como root, os padrões são `/var/cache/kpb/{pkg,src}/`. Como usuário comum, o diretório atual e `$XDG_CACHE_HOME/kpb/src/`. O log do build vai para junto do pacote. |
| D36 | 2026-11-28 | **Coerência verificada pelo cliente.** O Kobalt é rolling release (K13), e o repositório é só um índice. Atualização parcial é proibida no fluxo padrão: instalar pelo repositório exige o sistema atualizado. Toda transação verifica se algum pacote instalado deixaria de ter as dependências satisfeitas. |
| D37 | 2026-11-28 | **Dependências de bibliotecas automáticas:** o build gera `provide = so:<soname>` a partir dos `SONAME` e `depend = so:<soname>` a partir dos `NEEDED` externos. |
| D38 | 2026-11-28 | **Porta de escape `--break-deps`:** desliga as verificações de dependência e de quebra, pede confirmação mesmo com `--yes` e marca a transação no histórico (`transactions.break_deps`). |
| D39 | 2026-11-28 | **Comandos revisados** (seção 4 da arquitetura): `install` instala ou atualiza arquivos (`--reinstall`, `--downgrade`); `remove` recusa quando há dependentes; `query` com `--explicit`/`--deps`/`--orphans`; novos `info`, `history`, `clean` e `build --install`; opções globais `--root`/`--config`/`--yes`; códigos de saída 0–4. `upgrade` fica reservado para o sistema inteiro pelos repositórios. |
| D40 | 2026-11-28 | **Compilador mínimo GCC 14 / Clang 18.** As bibliotecas de runtime são só libarchive, libcurl, SQLite, libcap e OpenSSL libcrypto. Os parsers são escritos no KPB, e o Catch2 entra só para testes. Uma dependência nova exige decisão registrada. |
| D41 | 2026-11-28 | **Binário estático de resgate:** opção de CMake `KPB_STATIC`. O Kobalt oferece o pacote `kpb-static` (`/usr/bin/kpb-static`), documentado no manual. |
| D42 | 2026-11-28 | **Motivo da instalação editável:** `kpb install --asdeps` e `kpb mark <nome> --explicit|--deps`, para que `--orphans` funcione sem repositórios (inclusive com os `acct-*`). |
| D43 | 2026-11-28 | **`origin` sai do `.KPKGINFO`.** A origem (`local` ou `repo:<nome>`) é gravada pelo KPB no banco, na instalação. |
| D44 | 2026-11-28 | **Chaves repetidas do `.KPKGINFO` sempre no singular:** `license`, `depend`, `optdepend`, `provide`, `conflict`, `replace`, `backup`. |
| D45 | 2026-11-28 | **Fluxo de remoção** definido (seção 5.2 da arquitetura): verifica dependentes, hooks e `pre_remove`, apaga os arquivos (backups modificados viram `.kpbsave`), limpa diretórios vazios não compartilhados, atualiza o banco, `post_remove` e hooks. |
| D46 | 2026-11-28 | A transação só é gravada como **`running` depois das verificações**, imediatamente antes da primeira mudança no sistema. |
| D47 | 2026-11-28 | **`run/` é caminho proibido** em pacotes, porque é criado em tempo de execução (Kobalt K14). |
| D48 | 2026-11-28 | **O build roda inteiro sem privilégios** depois de criar o `<builddir>`: leitura de metadados, verificação de `depends`/`makedepends`/`checkdepends` (aborta se faltar, sem instalar nada), download, verificação de hashes, extração, fases e empacotamento. O `SRCDEST` de root pertence ao `kpb-user`. O processo que chamou só valida o pacote e o copia para o `PKGDEST`. |
| D49 | 2026-11-28 | **O primeiro repositório de binários será um release do GitHub.** Por isso o `pkgver` aceita só `[A-Za-z0-9._]`, começando e terminando com letra ou dígito, e a regra do `~` sai da comparação de versões. |
| D50 | 2026-11-28 | **KPBUILD revisado:** `umask 0022` nas fases; `sha256sums` obrigatório para todas as fontes, inclusive locais, sem `SKIP`; `any` com ELF é erro; `backup` precisa existir como arquivo comum; `LicenseRef-*` aceito; `noextract`; `!autodeps`; `SOURCE_DATE_EPOCH` (também `builddate` e teto dos mtimes); caminhos proibidos são erro (inclusive `var/run`), e referências ao `<builddir>` geram aviso. |
| D51 | 2026-11-28 | **Nomes de arquivo compatíveis com o GitHub:** o epoch não entra no nome do arquivo do pacote (continua no `.KPKGINFO`), e o `pkgname` não aceita `+` (`[a-z0-9][a-z0-9._-]*`). |
| D52 | 2026-11-28 | **Conflitos e manifesto verificado:** um caminho que existe no disco sem dono é conflito (exceto `backup`, que vira `.kpbnew`). As entradas do tar precisam ser idênticas às do `.FILES`, e o SHA-256 de cada arquivo é conferido durante a extração. |
| D53 | 2026-11-28 | **Pacote revisado:** zstd com nível configurável (padrão 19) e checksum de frame; carga ordenada byte a byte, com diretórios antes do conteúdo; UID/GID numéricos do tar são `0` e ignorados; caminhos sem caracteres de controle; `.KPKGINFO` sem comentários, com `format` na primeira linha; contas também em `gshadow`, com o lock `.pwd.lock` da raiz de destino; tabela de `backup` completa. |
| D54 | 2026-11-28 | **Banco revisado:** cópia `kpb.db.bak-v<n>` antes de migrar; `reason` mantido em atualizações (muda só com `--asdeps`, `--asexplicit` ou `kpb mark`); todo comando que escreve no banco pega o lock e registra transação (`action = mark`, com `old_reason`/`new_reason`); `backups.sha256` guarda o hash do arquivo do pacote, mesmo quando gravado como `.kpbnew`; todo diretório pai precisa constar no `.FILES`; colunas `pkgver`/`pkgrel`; atualização preserva o `id`; `wal_checkpoint(TRUNCATE)` ao fim de cada transação. |
| D55 | 2026-11-28 | **Versões revisadas:** algoritmo do rpmvercmp adotado, sem `~`; sem separadores consecutivos no `pkgver`; `.` e `_` equivalentes; segmentos numéricos comparados sem limite de tamanho; letras comparadas em ASCII, diferenciando maiúsculas; restrição sem epoch vale como epoch `0`; `provides` só com `=`; `optdepends` sem versão; `conflicts` não se aplica ao próprio pacote; `pkgrel` só inteiro. |
| D56 | 2026-11-28 | **Hooks revisados:** caminhos tocados definidos por operação (`Upgrade` usa a união de antiga e nova; só arquivos e symlinks); `.hook` inválido já instalado aborta a transação, e um que chegou na transação só avisa; arquivos e diretórios de hook precisam pertencer ao root e não ser graváveis por outros; `Exec` absoluto, com cwd `/` e `PATH` fixo; `NeedsTargets` sem repetições e ordenado; `PreTransaction` sem `AbortOnFail` que falha só avisa; o nome do arquivo identifica o hook. |
| D57 | 2026-11-28 | **Exceções locais do administrador** para dono e modo (como `dpkg-statoverride`) ficam para **depois do 1º marco**, numa tabela própria no banco, respeitada pelo `verify` e pelas atualizações. |
| D58 | 2026-11-28 | **Suporte a traduções futuras:** identificadores internos em inglês, e nenhuma mensagem para o usuário fixa no código. Toda mensagem passa por uma camada de tradução. O mecanismo é definido na D59. |
| D59 | 2026-11-28 | **Mecanismo de tradução: gettext.** As mensagens-fonte são em inglês, e a primeira tradução é `pt_BR`. Os catálogos ficam em `/usr/share/locale/<idioma>/LC_MESSAGES/kpb.mo`. O runtime vem da libc, e `xgettext`/`msgfmt` só são usados no build. As mensagens usam placeholders posicionais (`{0}`) no `std::format`, e uma camada fina (`kpb::i18n`) isola o gettext do resto do código. |
| D60 | 2026-11-28 | **Comentários do código em inglês.** A documentação continua em português e terá uma cópia traduzida no futuro. |
| D61 | 2026-11-28 | **Convenções de código** ([convenções](convencoes.md)): headers junto dos `.cpp`, sem `include/` público por enquanto; uma classe por par `.hpp`/`.cpp` em `snake_case`; tipos em `PascalCase`, o resto em `snake_case`, membros privados com sufixo `_`; um namespace por módulo; `std::expected` nas fronteiras; só a CLI fala com o terminal; erros com código e parâmetros, traduzidos na borda; bibliotecas C encapsuladas com RAII; `.clang-format`/`.clang-tidy`; Catch2, com testes de integração sempre em `--root` temporário; Conventional Commits. |
| D62 | 2026-11-28 | **Módulos de infraestrutura** `core`, `fs`, `process` e `crypto` entram na arquitetura. Não haverá módulo `util` genérico. |
| D63 | 2026-11-28 | **Licença do código: GPL-3.0-or-later.** Combina com o ecossistema GNU/Linux, é compatível com todas as dependências (inclusive o OpenSSL 3, Apache-2.0) e impede reaproveitamento fechado. O texto está em `LICENSE`. O `kpb-static` distribui também os avisos de licença das bibliotecas embutidas. |
| D64 | 2026-11-28 | **Licença da documentação: CC-BY-SA-4.0.** O texto está em `docs/LICENSE`. |
| D65 | 2026-11-28 | **Cabeçalho SPDX** em todo arquivo de código (`SPDX-License-Identifier: GPL-3.0-or-later`). ([convenções](convencoes.md)) |
| D66 | 2026-11-28 | **Contribuições sob o DCO:** todo commit leva `Signed-off-by` (`git commit -s`), sempre de um humano. Não há CLA. |
| D67 | 2026-11-29 | **Fase de arquitetura e especificação encerrada.** Começa a implementação do 1º marco (D5). Ficam em aberto Q12 (assinaturas, adiada até os repositórios) e a validação da D12 num protótipo, feita depois pela D76. |
| D68 | 2026-11-29 | **Separador contra ausência de separador** na comparação de `pkgver`: a versão com separador é maior (`1a < 1.a`), como no pacman. |
| D69 | 2026-11-29 | **Nomes em restrições e `provides`:** nome de pacote ou nome virtual com a regra do `pkgname` (`[a-z0-9][a-z0-9._-]*`), ou `so:` seguido de um soname não vazio em `[A-Za-z0-9._+-]`. |
| D70 | 2026-11-29 | **Exceção à regra de um arquivo por classe:** uma classe auxiliar privada, usada só pela implementação de um único arquivo, pode ficar no `.cpp`, num namespace anônimo (ex.: `SegmentReader`). |
| D71 | 2026-11-29 | **Sem zeros à esquerda** no epoch e no `pkgrel`, para que cada versão tenha uma única grafia (`1.0-01` e `01:1.0-1` são inválidos). |
| D72 | 2026-11-29 | **CMake mínimo 3.28**, necessário para desligar a varredura de módulos C++20 (`CMAKE_CXX_SCAN_FOR_MODULES`). |
| D73 | 2026-11-29 | **Epoch `0` explícito é inválido** (`0:1.0-1`), inclusive em restrições. O epoch `0` só existe implícito, quando o epoch é omitido. Assim, cada versão tem uma única grafia. |
| D74 | 2026-11-29 | **Direção para os repositórios de binários** (fora do 1º marco): cada repositório é uma release do GitHub, e cada release mantém só a versão atual de cada pacote (rolling release, K13). O download usa a URL direta dos assets, sem a API do GitHub. Limites a respeitar: até 1.000 arquivos por release, cada arquivo com menos de 2 GiB, sem limite de tamanho total nem de banda. Os pontos em aberto estão na Q75. (Kobalt K17) |
| D76 | 2026-11-29 | **D12 validada.** O teste `the database can be read without write permission (D12)` abre o banco em WAL só para leitura, sem permissão de escrita nos arquivos nem no diretório. Ressalva: o teste usa o mesmo usuário com as permissões retiradas, o que reproduz um usuário comum lendo o banco de root sem ser literalmente outro usuário. Ele é pulado quando roda como root. |
| D77 | 2026-11-29 | **Leitura só aceita a versão atual do esquema.** Um banco mais novo é recusado, porque pode ter dados que esta versão não entende. Um mais antigo também, porque precisa de uma migração, que só quem escreve pode fazer. |
| D78 | 2026-11-29 | **`<root>/var/lib/kpb` é criado pela transação** quando não existe, com modo `0755` em cada nível criado, antes de pegar o lock. Isso permite o bootstrap numa raiz vazia. |
| D79 | 2026-11-29 | **Definição de órfão:** pacote com `reason = dependency` que nenhum outro pacote instalado exige, nem pelo nome nem por um `provides` (inclusive `so:`). Só conta a dependência direta, como no `pacman -Qdt`, e restrições de versão são ignoradas. ([banco local](spec/banco-local.md)) |
| D80 | 2026-11-29 | **O `package` depende do `version`**, para validar a versão do `.KPKGINFO` e as restrições das listas (`depend`, `provide`, `conflict` etc.) com as mesmas regras do resto do KPB, sem duplicá-las. |
| D81 | 2026-11-29 | **Leitura do `.KPKGINFO`:** chaves obrigatórias `format`, `pkgname`, `pkgver`, `pkgdesc`, `arch`, `builddate`, `size` e ao menos um `license`; chave desconhecida é erro no `format = 1`; linha `chave = valor` separada no primeiro ` = `, sem linhas vazias; `arch` em `[a-z0-9_]+`; `license` com um identificador SPDX por linha (`[A-Za-z0-9.+-]`); `optdepend` sempre `nome: motivo`; `replace` aceita todos os operadores. |
| D82 | 2026-11-29 | **Leitura do `.FILES`:** 8 campos por TAB; modo com exatamente 4 dígitos octais; dono e grupo em `[a-z_][a-z0-9_-]*`; hash com 64 dígitos hexadecimais minúsculos, só em `f`; capabilities só em `f`; manifesto vazio é válido. |
| D83 | 2026-11-30 | **Variantes de tar aceitas:** ustar, pax interchange e pax restricted, porque o pax só grava cabeçalho estendido quando precisa. GNU tar, v7 e os demais são recusados. |
| D84 | 2026-11-30 | **Barra final em diretórios do tar:** uma única `/` final numa entrada de diretório é aceita e removida antes da comparação com o `.FILES`. Em arquivos e symlinks, é erro. |
| D85 | 2026-11-30 | **Tamanho máximo dos metadados:** `.KPKGINFO` e `.INSTALL` até 1 MiB, `.FILES` até 64 MiB, para que um pacote malicioso não esgote a memória antes das verificações. |
| D86 | 2026-12-01 | **OpenSSL 3 é a versão mínima**, como a D63 já pressupõe ao analisar a licença (Apache-2.0). Para a libarchive não há versão mínima fixada. |
| D87 | 2026-12-01 | **Só o descompressor zstd é ativado** na leitura de pacotes. Um pacote com outra compressão falha já na abertura, e nenhum outro descompressor roda sobre dados não confiáveis. |
| D88 | 2026-12-01 | **Caminhos proibidos valem para o conteúdo:** é erro qualquer entrada dentro de `usr/local`, `tmp`, `var/tmp`, `run`, `var/run` ou `home`, mas o próprio diretório pode estar no pacote, porque o `kobalt-filesystem` precisa criá-los. |
| D89 | 2026-12-01 | **Opções do `strip`**, as do makepkg: `--strip-all` em executáveis, `--strip-unneeded` em bibliotecas compartilhadas e `--strip-debug` em bibliotecas estáticas. |
| D90 | 2026-12-01 | **`!staticlibs` só remove `libfoo.a` quando existe `libfoo.so`** no mesmo diretório, como no makepkg. Bibliotecas que só existem na versão estática são mantidas. |
| D91 | 2026-12-01 | **Avisos como `core::Warning`**, com código e parâmetros como o `core::Error`. A operação devolve os avisos junto com o resultado, e o frontend os traduz e mostra. ([convenções](convencoes.md)) |
| D92 | 2026-12-02 | **`NEEDED` com `/`** (caminho fixo, em vez de soname) fica fora da geração dos `so:` e gera aviso. O build segue. |
| D93 | 2026-12-02 | **Um caminho só pode aparecer uma vez em `attrs`.** Repetir é erro de build, em vez de combinar as entradas. |
| D94 | 2026-12-02 | **ELF relocável não passa pelo `strip`**: arquivos objeto (`.o`) e módulos do kernel (`.ko`), que a D89 não cobre e que um `strip` pode estragar (ex.: módulo assinado). |
| D95 | 2026-12-02 | **Soname fora da regra de nomes (D69) é erro de build**, em vez de a dependência ser descartada em silêncio. |
| D96 | 2026-12-02 | **Formato `sysusers.d`:** IDs `-`, `N` e, em `u`, `N:grupo`; um `u` sem grupo cria o de mesmo nome, com o mesmo número quando os dois são automáticos; `-` vale home `/`, shell `/usr/bin/nologin` e GECOS vazio; outros tipos de linha são ignorados com aviso. |
| D97 | 2026-12-02 | **Contas existentes:** a de mesmo nome fica como está; um ID fixo já usado por outra conta é erro. |
| D98 | 2026-12-02 | **Arquivos de contas:** numa raiz vazia, `/etc` `0755`, `passwd`/`group` `0644`, `shadow`/`gshadow` `0600`; existentes mantêm modo e dono; gravação atômica; `shadow` com `nome:!*:::::::`; lock `.pwd.lock` com espera de até 15 segundos. |
| D99 | 2026-12-02 | **Detalhes do `sysusers.d`:** UID fixo com grupo de mesmo nome inexistente dá ao grupo o mesmo número se livre, senão um automático; `N:grupo` numérico exige um grupo com aquele GID; `m` exige usuário (o `root` conta) e grupo existentes; ordem `g`, depois `u`, depois `m`; GECOS, home e shell recusam `:`, caracteres de controle e texto não UTF-8; `login.defs` com valor inválido ou mínimo maior que o máximo é erro. |
| D100 | 2026-12-02 | **Sintaxe dos hooks:** `#` e linhas vazias ignorados; espaços em volta do `=` removidos; nomes diferenciam maiúsculas; chaves repetíveis uma por linha; `AbortOnFail` e `NeedsTargets` sem `=`; seção ou chave desconhecida, campo obrigatório ausente ou `AbortOnFail` em `PostTransaction` tornam o hook inválido. |
| D101 | 2026-12-02 | **`Exec` dividido nos espaços**, com aspas simples e duplas agrupando argumentos e nenhuma expansão. |
| D102 | 2026-12-02 | **`Target` como no pacman:** `fnmatch` sem `FNM_PATHNAME` (o `*` atravessa `/`), avaliados em ordem, e o último que casa decide (`!` exclui). |
| D103 | 2026-12-02 | **`Depends` com a lista de instalados vinda de quem chama**, para o módulo `hooks` não depender do banco. |

## Em aberto

| # | Questão | Proposta |
|---|---|---|
| Q12 | Assinaturas (pacotes e índices) | **Adiada**: decidir antes dos repositórios. minisign/ed25519 é mais simples que GPG |
| Q75 | Especificação do `repo` (D74) | A resolver antes da fase de repositórios: ordem segura de publicação (pacote novo → índice → apagar o antigo depois de um período de carência); resolução de dependências entre repositórios e prioridade quando o mesmo pacote está em dois; formato do índice por release (`<repo>.db.tar.zst`) e assinatura (Q12); releases num único repositório GitHub ou um por repositório do Kobalt; ausência de versões antigas (downgrade e arquivo histórico) |
