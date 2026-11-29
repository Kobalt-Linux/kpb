# Decisões e questões em aberto

## Decidido

| # | Data | Decisão |
|---|---|---|
| D1 | 2026-11-27 | Projeto recomeçado do zero. |
| D2 | 2026-11-27 | Implementação em **C++**. |
| D3 | 2026-11-27 | Receitas no estilo **PKGBUILD** tradicional (script bash: `KPBUILD`). |
| D4 | 2026-11-27 | Pacotes em **tar + zstd** (`.kpkg.tar.zst`). |
| D5 | 2026-11-27 | O 1º marco é o núcleo local: receita → build → pacote → instalar/remover, com banco local. Repositórios ficam depois. |
| D6 | 2026-11-27 | A fase atual é só de arquitetura e especificação, sem código. |
| D7 | 2026-11-27 | Padrão **C++23** (`std::expected` para erros nas fronteiras). |
| D8 | 2026-11-27 | Sistema de build **CMake**. |
| D9 | 2026-11-27 | Divisão em biblioteca **`libkpb`** + executável fino **`kpb`**. |
| D10 | 2026-11-27 | Banco local em **banco de dados desde o início**, não em arquivos texto, para escalar em instalações grandes. Motor ainda a escolher (Q4). |
| D11 | 2026-11-27 | Motor do banco: **SQLite em modo WAL**, com `synchronous = FULL`. Foi escolhido por ser embutido, transacional e em domínio público, e é o caminho que RPM e Nix seguiram. ([spec](spec/banco-local.md)) |
| D12 | 2026-11-27 | Leitura do banco sem root: WAL persistente (`SQLITE_FCNTL_PERSIST_WAL`) e arquivos do banco com modo `0644`. Ainda precisa ser validado num protótipo. |
| D13 | 2026-11-27 | Extensão dos pacotes: **`.kpkg.tar.zst`**. |
| D14 | 2026-11-27 | Quando o build é chamado como root, o KPB **rebaixa os privilégios** para um usuário de sistema próprio, sem privilégios (`kpb-user`). Chamado por um usuário comum, o build roda como esse usuário. ([arquitetura](arquitetura.md#22-privilégios)) |
| D15 | 2026-11-27 | Donos fora de `root:root` são declarados em **`attrs=('caminho chave=valor ...')`** no KPBUILD, sem fakeroot. O pacote guarda donos **por nome**, e o instalador resolve os nomes na raiz de destino (`<root>/etc/passwd`, nunca o NSS do host). Usuários e grupos vêm do formato **`sysusers.d`**, com implementação própria do KPB, e nunca são removidos. ([kpbuild](spec/kpbuild.md#donos-modos-e-capabilities), [pacote](spec/pacote.md#usuários-e-grupos)) |
| D16 | 2026-11-27 | Setuid, setgid ou capability no `$pkgdir` sem declaração em `attrs` é **erro de build**. |
| D17 | 2026-11-27 | Falha em hook `pre_*` **aborta** a transação; falha em `post_*` só gera aviso. |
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
| D29 | 2026-11-27 | **Diretórios de runtime** dos serviços do Kobalt Linux são criados com `checkpath` no `start_pre()` do script OpenRC. `tmpfiles.d` vindos do upstream são aplicados por uma ferramenta `tmpfiles` independente (ainda a escolher), executada por um serviço de boot do OpenRC e por um hook `PostTransaction` do KPB. O KPB não implementa `tmpfiles`. |
| D30 | 2026-11-27 | Hooks `PostTransaction` pendentes ficam registrados no banco. Se a execução for interrompida, o próximo comando do KPB avisa (complementa a D18). |

## Em aberto

| # | Questão | Proposta |
|---|---|---|
| Q12 | Assinaturas (pacotes e índices) | **Adiada**: decidir antes dos repositórios. minisign/ed25519 é mais simples que GPG |
| Q17 | Dependências automáticas `user:`/`group:` (o pacote que declara o usuário fornece `user:nome`; quem tem arquivos dele depende de `user:nome`) | Depois do 1º marco |
| Q18 | Faixa de UID/GID de sistema para alocação automática | A definir junto com a política de usuários do Kobalt Linux |
| Q19 | Exceções locais do administrador para dono e modo (como `dpkg-statoverride`) | Depois do 1º marco, numa tabela própria no banco |
| Q20 | Globs em `attrs` | Só caminhos exatos no 1º marco |
