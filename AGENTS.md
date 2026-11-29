# AGENTS.md

Regras para quem contribui com o KPB, incluindo agentes de IA.

## Fonte da verdade

- `docs/decisoes.md` registra o que já foi **decidido** e o que está **em aberto**.
  Não trate uma proposta como decisão.
- `docs/spec/` define os formatos (KPBUILD, pacote, banco local, versões, hooks). O código
  segue a especificação.
- `docs/arquitetura.md` descreve os componentes e as fronteiras entre eles.
- `docs/convencoes.md` define as convenções de código: diretórios, arquivos, nomes,
  fronteiras, formatação, testes e commits. `.clang-format` e `.clang-tidy` as aplicam.

## Alterações nas especificações, decisões e arquitetura

- **Nada** em `docs/decisoes.md`, `docs/spec/`, `docs/arquitetura.md` ou `docs/convencoes.md` pode ser alterado
  sem **consentimento explícito de um humano** mantenedor.
- Sugestões e propostas são bem-vindas, mas a palavra final é sempre de um humano. Uma
  proposta só vira decisão depois de aprovada.
- Se o código precisar de algo que a especificação não permite, ou que ela não cobre,
  pare e proponha a mudança. Não ajuste a especificação por conta própria nem
  implemente algo diferente dela.
- Depois de aprovada, a mudança entra na especificação no mesmo commit do código que
  depende dela, com uma nova entrada em `docs/decisoes.md`.

## Fase atual

**Implementação do 1º marco** (D67): receita → build → pacote → instalar/remover, com
banco local (D5). A fase de arquitetura e especificação foi encerrada em 2026-11-29.

- Implemente o que está especificado em `docs/`, seguindo `docs/convencoes.md`.
- Itens marcados como futuros ou fora do 1º marco ficam de fora.
- Lacunas ou conflitos encontrados na especificação viram propostas ao mantenedor
  (seção anterior), nunca decisões tomadas no código.

## Organização do código

- **Componentes limpos e código organizado.** Cada módulo da arquitetura (seção 2) é um
  componente com fronteira clara.
- **Um arquivo por componente interno e por classe**, sempre que possível. Componentes
  internos diferentes e classes diferentes ficam em arquivos separados.
- **Legibilidade para humanos em primeiro lugar.** O código segue convenções de leitura
  fácil: nomes descritivos, funções curtas e com um só propósito, e organização
  previsível. Prefira o código claro ao código esperto.
- **Identificadores em inglês.** Variáveis, funções, classes, namespaces, arquivos de
  código e demais identificadores internos são escritos em inglês.
- **Preparado para tradução** (D58, D59). Mensagens-fonte em inglês, via gettext, por meio da camada `kpb::i18n`. Nenhuma mensagem exibida ao usuário fica fixa no
  código: toda mensagem passa pela camada de tradução, para que traduções possam ser
  acrescentadas no futuro sem mudar a lógica.

## Convenções

- Documentação em português. Uma cópia traduzida virá no futuro.
- Comentários do código em inglês (D60).
- Implementação em C++23 com CMake, dividida em `libkpb` + `kpb` (decidido).
