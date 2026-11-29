# Hooks globais

Status: **rascunho**. A direção "algo próximo dos hooks do pacman" está decidida (D27).
Os detalhes abaixo são proposta.

Um hook é uma ação genérica, como `ldconfig` ou a atualização do cache de fontes, que
roda **uma vez por transação** quando a transação toca caminhos ou pacotes que
interessam ao hook. Tarefas genéricas viram hooks. O `.INSTALL` de um pacote fica só
para lógica que é exclusiva daquele pacote.

## Onde ficam

| Diretório | Origem |
|---|---|
| `/usr/share/kpb/hooks/` | Instalados por pacotes |
| `/etc/kpb/hooks/` | Do administrador. Um arquivo com o mesmo nome **substitui** o de `/usr/share`, e um symlink para `/dev/null` **desativa** o hook. |

Só são lidos arquivos `*.hook`. Os hooks rodam em ordem alfabética do nome do arquivo,
independentemente do diretório. A convenção é usar prefixo numérico (`30-ldconfig.hook`).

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

### `[Trigger]`

| Chave | Valores | Descrição |
|---|---|---|
| `Type` | `Path` \| `Package` | `Path` compara `Target` com os arquivos tocados. `Package` compara `Target` com os nomes dos pacotes. |
| `Operation` | `Install` \| `Upgrade` \| `Remove` | Pode se repetir. |
| `Target` | glob (`fnmatch`) | Pode se repetir. Os caminhos são relativos, sem `/` inicial. Um `!` no início exclui o padrão. |

Um hook dispara se **qualquer** `[Trigger]` casar. Num `[Trigger]`, é preciso que uma
das `Operation` e um dos `Target` casem.

### `[Action]`

| Chave | Obrigatória | Descrição |
|---|---|---|
| `Description` | não | Mensagem mostrada ao rodar |
| `When` | sim | `PreTransaction` ou `PostTransaction` |
| `Exec` | sim | Comando com argumentos. Roda direto, **sem** shell. |
| `Depends` | não | Pacotes que precisam estar instalados para o hook rodar (pode se repetir) |
| `AbortOnFail` | não | Só em `PreTransaction`: uma falha aborta a transação |
| `NeedsTargets` | não | Passa os alvos que casaram pela entrada padrão, um por linha |

## Execução

- Os hooks rodam como root, com ambiente limpo. Com `--root`, rodam em `chroot` nessa
  raiz. Se o executável de `Exec` não existir na raiz, o hook é pulado com aviso.
- **`PreTransaction`**: usa os hooks que já estavam instalados antes da transação.
- **`PostTransaction`**: o KPB lê os diretórios de novo depois da extração. Assim, hooks
  instalados na própria transação já rodam. Isso é essencial para o bootstrap, por
  exemplo quando a glibc é instalada junto com o hook do `ldconfig`. Hooks removidos
  na transação não rodam.
- Uma falha em `PostTransaction` gera aviso e não desfaz nada, seguindo a mesma regra da D17.
- Limitação conhecida: se a máquina cair durante os hooks `PostTransaction`, eles não
  são reexecutados depois, porque a transação já tinha sido gravada como `done`. O KPB
  registra no banco os hooks pendentes e avisa no próximo comando (D30).

## O que não é hook

- A **criação de usuários** (`sysusers.d`, D15) é embutida na transação, porque precisa
  acontecer antes da extração e da resolução de donos. Um hook genérico não garantiria essa ordem.
