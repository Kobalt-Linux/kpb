# Versões e dependências

Status: **revisada** (2026-11-28). As referências Dn apontam para [decisões](../decisoes.md).

## Formato da versão

```
[epoch:]pkgver-pkgrel
```

- `epoch` é um inteiro ≥ 0. Ausente, equivale a `0`.
- `pkgver` aceita só `[A-Za-z0-9._]`, começa e termina com letra ou dígito e **não tem
  separadores consecutivos** (D49, D55). Esse conjunto sobrevive sem alteração em nomes
  de arquivo de releases do GitHub, que é o primeiro repositório de binários. O GitHub
  troca `~`, `:` e outros caracteres por `.`. Versões upstream com `+` ou `~` são
  reescritas com `.` (ex.: `1.2+git5` vira `1.2.git5`) ou sem separador (ex.: `1.0~rc1`
  vira `1.0rc1`).
- `pkgrel` é um inteiro ≥ 1. Não aceita frações como `1.1` (D55).

## Comparação

A comparação segue a ordem `epoch`, depois `pkgver`, depois `pkgrel`. Para `pkgver`, o
KPB usa o algoritmo do rpmvercmp, o mesmo do pacman, **sem a regra do `~`** (D55):

1. Divide a versão em segmentos alternados: numéricos e alfabéticos. Os separadores
   (`.` e `_`) só marcam a divisão e são **equivalentes** entre si (`1_0 == 1.0`).
2. Compara os segmentos em pares:
   - numérico com numérico, por valor. Os zeros à esquerda são descartados e os
     segmentos são comparados como texto: primeiro pelo comprimento, depois byte a
     byte. Assim não há limite de tamanho (`20241201123045` funciona);
   - alfabético com alfabético, byte a byte em ASCII. A comparação **diferencia
     maiúsculas** (`A < a`);
   - numérico contra alfabético: o numérico é sempre maior.
3. Se uma versão acaba antes, a mais longa é **maior**, **exceto** quando o resto dela
   começa direto com uma letra, sem separador. Nesse caso ela é **menor**. Por isso
   `1.0a < 1.0`, mas `1.0 < 1.0.a`.

Exemplos: `1.0a < 1.0alpha < 1.0b < 1.0rc1 < 1.0 < 1.0.a < 1.0.1`, `1.2 < 1.10`,
`1.2 < 1.2.git5`, `1:0.1 > 2.0`.

## Restrições

```
nome
nome>=1.2
nome<2.0
nome=1.3.1-2
nome>=1:2.0
```

Operadores: `=`, `<`, `<=`, `>`, `>=`. O que cada lista aceita:

| Lista | Operadores |
|---|---|
| `depends`, `makedepends`, `checkdepends`, `conflicts` | Todos |
| `provides` | Só `=` (ex.: `sh=5.2`), ou sem versão |
| `optdepends` | Sem versão (`nome: motivo`) |

- Quando a restrição não tem `pkgrel`, o `pkgrel` não entra na comparação
  (`glibc>=2.40` é satisfeito por `2.40-3`).
- Quando a restrição não tem epoch, ela vale como epoch `0` (D55). Assim, `foo>=2.0` é
  satisfeito por `1:0.5`, porque um epoch maior sempre vence.

## Satisfação

- Uma dependência é satisfeita por um pacote instalado com aquele `pkgname` ou por um
  pacote cujo `provides` contém esse nome.
- Um `provides` com versão (`sh=5.2`) é comparado como se fosse a versão do pacote. Um
  `provides` sem versão só satisfaz restrições sem versão. Os `so:` automáticos (D37)
  não têm versão.
- **Um `conflicts` nunca se aplica ao próprio pacote** (D55). Isso permite alternativas
  como `dash` e `bash`, que podem ambos declarar `provides=('sh')` e `conflicts=('sh')`.
