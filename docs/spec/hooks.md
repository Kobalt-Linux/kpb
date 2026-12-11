# Hooks globais

Status: **revisada** (2026-11-28). Inspirados nos hooks do pacman (D27). As referências Dn
apontam para [decisões](../decisoes.md).

Um hook é uma ação genérica, como `ldconfig` ou a atualização do cache de fontes, que
roda **uma vez por transação** quando a transação toca caminhos ou pacotes que
interessam ao hook. Tarefas genéricas viram hooks. O `.INSTALL` de um pacote fica só
para lógica que é exclusiva daquele pacote.

## Onde ficam

| Diretório | Origem |
|---|---|
| `/usr/share/kpb/hooks/` | Instalados por pacotes |
| `/etc/kpb/hooks/` | Do administrador |

- Só são lidos arquivos `*.hook`.
- O **nome do arquivo** identifica o hook (ex.: `30-ldconfig.hook`). Um arquivo com o
  mesmo nome em `/etc/kpb/hooks/` **substitui** o de `/usr/share/kpb/hooks/`, e um
  symlink para `/dev/null` **desativa** o hook (D56). Fora isso, um hook que é symlink
  é ignorado com aviso (D183).
- Os hooks rodam em ordem alfabética do nome do arquivo, independentemente do
  diretório. A convenção é usar prefixo numérico.
- **Permissões (D56):** um arquivo de hook que não pertence ao root, ou que pode ser
  escrito por grupo ou por outros, é ignorado com aviso. A mesma regra vale para os
  dois diretórios e para todos os diretórios acima deles, até a raiz (D183). Um hook
  roda como root, então um arquivo gravável por outros seria uma escalada de
  privilégio. O arquivo é aberto sem seguir symlink, e a checagem vale para o arquivo
  aberto, que é o mesmo que é lido. Os diretórios são abertos da raiz para baixo, cada
  um a partir do anterior e sem seguir symlinks: um diretório de hooks alcançado por um
  symlink não é confiável (D203).

## Formato

Um arquivo INI com uma ou mais seções `[Trigger]` e exatamente uma seção `[Action]`:

```ini
[Trigger]
Type = Path
Operation = Install
Operation = Upgrade
Operation = Remove
Target = usr/lib/*.so*

[Action]
Description = Atualizando o cache de bibliotecas...
When = PostTransaction
Exec = /usr/bin/ldconfig
```

### Sintaxe (D100)

- Linhas vazias e linhas que começam com `#` são ignoradas. Os espaços em volta do `=` são
  removidos. Nomes de seção e de chave diferenciam maiúsculas.
- Chaves que se repetem (`Operation`, `Target`, `Depends`) aparecem uma vez por linha.
- `AbortOnFail` e `NeedsTargets` são escritas sozinhas na linha, sem `=`.
- **O hook é inválido** se tiver seção ou chave desconhecida, se faltar `[Trigger]`, se um
  `[Trigger]` não tiver `Type`, ao menos uma `Operation` e ao menos um `Target`, se a
  `[Action]` não tiver `When` e `Exec`, ou se tiver `AbortOnFail` com `When = PostTransaction`.

### `[Trigger]`

| Chave | Valores | Descrição |
|---|---|---|
| `Type` | `Path` \| `Package` | `Path` compara `Target` com os caminhos tocados. `Package` compara `Target` com os nomes dos pacotes. |
| `Operation` | `Install` \| `Upgrade` \| `Remove` | Pode se repetir. |
| `Target` | glob (`fnmatch`) | Pode se repetir. Os caminhos são relativos, sem `/` inicial. Um `!` no início exclui o padrão. |

Um hook dispara se **qualquer** `[Trigger]` casar. Num `[Trigger]`, é preciso que uma
das `Operation` e um dos `Target` casem.

**Como os `Target` casam** (D102): os padrões usam `fnmatch(3)` **sem** `FNM_PATHNAME`, então
`*` também atravessa `/` (`usr/lib/*.so*` casa com `usr/lib/x86_64/libfoo.so.1`). Eles são
avaliados em ordem, e **o último que casar decide**: um padrão normal inclui, um com `!`
exclui. Assim, `Target = usr/lib/*` seguido de `Target = !usr/lib/debug/*` casa com tudo
em `usr/lib` menos `debug`.

**Caminhos tocados** (`Type = Path`, D56). Só arquivos e symlinks entram, nunca diretórios:

| Operação | Caminhos comparados |
|---|---|
| `Install` | Os da versão instalada |
| `Upgrade` | A união dos caminhos da versão antiga e da nova |
| `Remove` | Os do pacote removido |

### `[Action]`

| Chave | Obrigatória | Descrição |
|---|---|---|
| `Description` | não | Mensagem mostrada ao rodar |
| `When` | sim | `PreTransaction` ou `PostTransaction` |
| `Exec` | sim | Caminho **absoluto** do comando, com argumentos. Roda direto, **sem** shell. |
| `Depends` | não | Pacotes que precisam estar instalados para o hook rodar (pode se repetir) |
| `AbortOnFail` | não | Só em `PreTransaction`: uma falha aborta a transação |
| `NeedsTargets` | não | Passa os alvos que casaram pela entrada padrão, um por linha, sem repetições e ordenados. Com `Type = Path` são caminhos; com `Type = Package`, nomes de pacote. |

## Execução

- **Argumentos do `Exec`** (D101): a linha é dividida nos espaços. Aspas simples e duplas
  agrupam um argumento. Não há nenhuma expansão (variáveis, `*`, `~`). Exemplo:
  `Exec = /usr/bin/fc-cache -s "/usr/share/fonts"`.
- **`Depends`** (D103): quem chama (o módulo `transaction`) informa os pacotes instalados.
  Assim o módulo `hooks` não depende do banco.
- Os hooks rodam como root, com ambiente limpo, diretório atual `/` e
  `PATH=/usr/bin:/usr/sbin` (D56). Com `--root`, rodam em `chroot` nessa raiz. Se o
  executável de `Exec` não existir na raiz, o hook é pulado com aviso.
- Um hook cujo `Depends` não está satisfeito é pulado sem aviso (D178).
- **`PreTransaction`**: usa os hooks que já estavam instalados antes da transação. Uma
  falha gera aviso e a transação continua, a menos que o hook tenha `AbortOnFail`.
- **`PostTransaction`**: o KPB lê os diretórios de novo depois da extração. Assim, hooks
  instalados na própria transação já rodam. Isso é essencial para o bootstrap, por
  exemplo quando a glibc é instalada junto com o hook do `ldconfig`. Hooks removidos
  na transação não rodam.
- Uma falha em `PostTransaction` gera aviso e não desfaz nada, seguindo a mesma regra da D17.
- Limitação conhecida: se a máquina cair durante os hooks `PostTransaction`, eles não
  são reexecutados depois, porque a transação já tinha sido gravada como `done`. O KPB
  registra no banco os hooks pendentes e avisa no próximo comando (D30).

### Hooks inválidos (D56)

- Um `.hook` com erro de sintaxe que **já estava instalado** aborta a transação antes de
  qualquer mudança. É melhor não fazer nada do que pular uma ação esperada.
- Um `.hook` inválido que **chegou na própria transação** só gera aviso, porque nesse
  ponto o sistema já mudou.

## O que não é hook

- A **criação de usuários** (`sysusers.d`, D15) é embutida na transação, porque precisa
  acontecer antes da extração e da resolução de donos. Um hook genérico não garantiria essa ordem.
