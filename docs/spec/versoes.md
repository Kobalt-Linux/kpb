# Versões e dependências

Status: **rascunho**.

## Formato da versão

```
[epoch:]pkgver-pkgrel
```

- `epoch` ausente equivale a `0`.
- `pkgver` aceita `[A-Za-z0-9._+~]`.
- `pkgrel` é um inteiro positivo.

## Comparação

A comparação segue a ordem `epoch`, depois `pkgver`, depois `pkgrel`. Para `pkgver`
*(proposta: o algoritmo clássico do rpmvercmp, o mesmo usado pelo pacman)*:

1. Divide a versão em segmentos alternados: numéricos e alfabéticos. Os separadores
   (`.`, `_`, `+`) só marcam a divisão.
2. Compara os segmentos em pares: numérico com numérico, por valor (zeros à esquerda
   ignorados); alfabético com alfabético, em ordem ASCII; numérico é sempre maior que
   alfabético.
3. Se uma versão acaba antes, a mais longa é maior, **exceto** quando o segmento
   seguinte da mais longa é alfabético: aí ela é menor (`1.0alpha < 1.0`).
4. `~` ordena antes de tudo, inclusive do fim da string (`1.0~rc1 < 1.0`).

Exemplos: `1.0 < 1.0.1`, `1.2 < 1.10`, `1.0rc1 < 1.0`, `1:0.1 > 2.0`.

## Restrições

Nas listas `depends`, `makedepends`, `checkdepends`, `conflicts` e `provides`:

```
nome
nome>=1.2
nome<2.0
nome=1.3.1-2
```

Operadores: `=`, `<`, `<=`, `>`, `>=`. Quando a versão da restrição não tem `pkgrel`,
o `pkgrel` não entra na comparação (`glibc>=2.40` é satisfeito por `2.40-3`).

Uma dependência é satisfeita por um pacote instalado com aquele `pkgname` ou por um
pacote cujo `provides` contém esse nome. Se o `provides` não declara versão, ele só
satisfaz restrições sem versão.
