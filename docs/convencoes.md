# Convenções de código

Status: **decidido** (D61, D62, D65, D66, D70, D91). As referências Dn apontam para [decisões](decisoes.md).
Estas convenções complementam as regras do [AGENTS.md](../AGENTS.md).

## 1. Estrutura de diretórios

```
KPB/
├── CMakeLists.txt
├── cmake/                     # módulos auxiliares do CMake
├── src/
│   ├── libkpb/
│   │   ├── version/           # um diretório por módulo da arquitetura
│   │   │   ├── version.hpp
│   │   │   ├── version.cpp
│   │   │   ├── version_comparison.hpp
│   │   │   └── version_comparison.cpp
│   │   ├── db/
│   │   └── ...
│   └── kpb/                   # CLI
│       ├── main.cpp
│       └── commands/          # um arquivo por comando: install_command.cpp, ...
├── libexec/                   # kpbuild-dump, kpbuild-run (bash)
├── po/                        # kpb.pot e traduções (pt_BR.po)
├── tests/
│   ├── unit/<módulo>/         # espelha src/libkpb
│   └── integration/
└── docs/
```

- Os headers ficam **junto dos `.cpp`**, dentro de cada módulo. Um diretório `include/`
  público só será criado quando existir um segundo frontend além do `kpb`.
- Os módulos são os da [arquitetura](arquitetura.md#2-componentes), incluindo os módulos
  de infraestrutura `core`, `fs`, `process` e `crypto` (D62). Não existe um módulo `util`
  genérico.

## 2. Arquivos

- Uma classe por par `.hpp`/`.cpp`. O nome do arquivo é o da classe em `snake_case`:
  `Version` fica em `version.hpp` e `version.cpp`, e `ConstraintOperator` em
  `constraint_operator.hpp` e `constraint_operator.cpp`.
- **Exceção (D70):** uma classe auxiliar privada, usada só pela implementação de um único
  arquivo, pode ficar no próprio `.cpp`, dentro de um namespace anônimo. Exemplo: o
  `SegmentReader` em `version/pkgver_comparison.cpp`.
- Funções livres relacionadas ficam juntas num arquivo com o nome do tema
  (ex.: `version/pkgver_rules.hpp`).
- Headers usam `#pragma once`.
- Todo arquivo de código (C++, CMake, bash) começa com um cabeçalho SPDX (D65):

  ```cpp
  // SPDX-License-Identifier: GPL-3.0-or-later
  ```

  Em CMake e bash, o mesmo texto vai com `#`. Num script com shebang, o cabeçalho vem
  logo depois do shebang.

## 3. Nomes

Todos os identificadores são em inglês (D58).

| Elemento | Estilo | Exemplo |
|---|---|---|
| Tipos, classes, `enum class`, concepts | `PascalCase` | `PackageManifest` |
| Valores de `enum class` | `PascalCase` | `Reason::Explicit` |
| Funções, variáveis, parâmetros | `snake_case` | `resolve_owner()` |
| Membros privados | `snake_case_` | `db_path_` |
| Constantes (`constexpr`) | `snake_case` | `default_zstd_level` |
| Namespaces, arquivos | `snake_case` | `kpb::transaction` |
| Macros (evitar) | `KPB_UPPER_CASE` | `KPB_STATIC` |

- Cada módulo tem seu namespace: `kpb::version`, `kpb::db` etc. A CLI usa `kpb::cli`.
- Não há `using namespace` em headers.

## 4. Fronteiras entre componentes

- **Erros:** toda função que pode falhar e cruza um módulo retorna
  `std::expected<T, kpb::core::Error>` (D7). Exceções não atravessam fronteiras de módulo.
- **Só a CLI fala com o terminal.** A `libkpb` nunca imprime nada. Ela informa progresso,
  avisos e pedidos de confirmação por uma interface de eventos, e o frontend decide como
  mostrar.
- **Avisos** (D91): um aviso é um `core::Warning`, com o mesmo formato do `core::Error`
  (código e parâmetros, sem texto). Uma operação que pode gerar avisos os devolve junto com
  o resultado, e o frontend os traduz e mostra.
- **Tradução na borda.** Um `Error` carrega um código e parâmetros, não um texto pronto.
  Quem exibe a mensagem traduz, pela camada `kpb::i18n` (D58, D59).
- **Bibliotecas C encapsuladas.** libarchive, SQLite, libcurl, OpenSSL e libcap só
  aparecem dentro dos arquivos que as encapsulam, com RAII (`std::unique_ptr` com
  deleter). Nenhum ponteiro C cru circula fora desses arquivos.

## 5. Formatação e análise

- **Formatação:** [`.clang-format`](../.clang-format), baseado no estilo LLVM, com
  indentação de 4 espaços, 100 colunas e includes agrupados nesta ordem: header próprio,
  biblioteca padrão, terceiros, `kpb`.
- **Análise estática:** [`.clang-tidy`](../.clang-tidy), com os grupos `bugprone-*`,
  `modernize-*`, `readability-*` e `performance-*`.
- **Avisos do compilador:** `-Wall -Wextra -Wpedantic`. O `-Werror` vale só na CI.
- **Comentários** em inglês (D60). Eles explicam o **porquê**, não o quê. A API pública dos
  módulos é documentada com `///`.

## 6. Testes

- Os testes usam Catch2. `tests/unit/<módulo>/<arquivo>_test.cpp` espelha `src/libkpb`.
- Os testes de integração rodam sempre com `--root` num diretório temporário.
  **Nenhum teste toca o `/` da máquina.**

## 7. Scripts bash (`libexec/`)

- `set -euo pipefail` no início.
- Nenhum aviso do `shellcheck`.

## 8. Commits

Mensagens no estilo Conventional Commits: `feat:`, `fix:`, `docs:`, `test:`, `refactor:`,
`build:`, `chore:`.

Todo commit leva a linha **`Signed-off-by: Nome <email>`** (`git commit -s`), conforme o
[Developer Certificate of Origin](https://developercertificate.org/) (D66). Com ela, o
autor declara que tem o direito de contribuir aquele código sob a licença do projeto. A
assinatura é sempre de um humano: um commit preparado por um agente de IA é assinado pelo
humano que o revisou e o aceita.
