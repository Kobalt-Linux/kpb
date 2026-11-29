# AGENTS.md

Regras para quem contribui com o KPB, incluindo agentes de IA.

## Fonte da verdade

- `docs/decisoes.md` registra o que já foi **decidido** e o que está **em aberto**.
  Não trate uma proposta como decisão.
- `docs/spec/` define os formatos (KPBUILD, pacote, banco local, versões, hooks). O código
  segue a especificação. Mudou um formato? Atualize a especificação no mesmo commit.
- `docs/arquitetura.md` descreve os componentes e as fronteiras entre eles.

## Fase atual

Arquitetura e especificação. Não escreva código de implementação antes de o
mantenedor dar a fase por encerrada.

## Convenções

- Documentação em português.
- Implementação em C++23 com CMake, dividida em `libkpb` + `kpb` (decidido).
