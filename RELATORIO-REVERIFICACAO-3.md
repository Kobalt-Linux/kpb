# Relatório de reverificação adversarial do KPB, 3ª rodada

Commit verificado: `545eccd` ("fix: renomeia cada arquivo pelo descritor conferido"), comparado com `05d9259`, a base do `RELATORIO-REVERIFICACAO-2.md`. Data: 2026-12-10.

## 1. Escopo e cobertura

- **O commit `545eccd` inteiro**: 5 arquivos, +224 e −61 linhas.
  - Código: `src/libkpb/transaction/staged_changes.cpp` e `.hpp` foram lidos por completo. São os únicos arquivos de código alterados (`git diff 05d9259 HEAD --stat -- src`).
  - Testes: `tests/unit/transaction/staged_changes_test.cpp`, com 3 casos novos.
  - Documentação: `docs/decisoes.md` (D192, D200 e D202 reescritas, D204 nova) e `docs/arquitetura.md`.
- **Riscos aceitos, considerados fora do veredito**:
  - **D199**: builds simultâneos como root (R-001);
  - **D204**: o upgrade parcial provocado durante os `rename()` (o resíduo de R-002 e V2-001), o `.kpb-tmp` alheio apagado depois de uma transação falha (R-007 e V2-002, D192) e o `\r` na saída do build (D202).

  Esses riscos foram conferidos só para ver se o comportamento observado é o que as decisões descrevem.
- **Ambiente**: o mesmo das rodadas anteriores. A árvore foi exportada com `git archive HEAD` e tudo rodou com `podman --network=none --cap-add=SYS_ADMIN`; o teste de processos que sobram também rodou sem `CAP_SYS_ADMIN`.
- **Limitações**: o código fora de `staged_changes` não mudou, então os experimentos E1–E12 das rodadas anteriores não foram repetidos; a suíte completa foi. `shellcheck` não foi rodado, porque nenhum script mudou.

## 2. Veredito

**APROVADO COM RESSALVAS.** O V2-001 está corrigido: nas 3 de 3 tentativas da janela dos `rename()`, nenhum arquivo setuid sobrou fora do lugar, e o comportamento restante é o que a D204 aceita. A ressalva é um achado novo, de severidade Baixo e confirmado (V3-001): um arquivo setuid instalado num diretório que pertence a uma conta de serviço pode ser guardado por ela. A cópia sobrevive a upgrade e a `remove`, e o `verify` não a vê. Fica também uma divergência pequena entre o texto da D200 e o código (V3-002).

| Severidade | Quantidade |
|---|---|
| Bloqueador | 0 |
| Crítico | 0 |
| Alto | 0 |
| Médio | 0 |
| Baixo | 1 |
| Informativo | 1 |

### Situação dos achados anteriores

| ID | Situação | Evidência |
|---|---|---|
| V2-001 (setuid fora do lugar) | **Corrigido** | Mesmo experimento da 2ª rodada, 3/3: `data` é trocado por symlink quando aparece `opt/many/f00000`. O resultado foi `ELOOP`, exit 1, `svc.bin.kpb-tmp` com `-rwxr-xr-x` em `data.old`, e `find -perm -4000` não encontrou nada. Na 2ª rodada era `-rwsr-xr-x`. |
| V2-001 (upgrade parcial) | **Risco aceito** (D204) | `aaa=v4` no disco com o banco em `1-1`, como a D204 descreve. |
| V2-002 / R-007 | **Risco aceito** (D192, D204) | O texto da D192 agora diz isso explicitamente. |
| D202 `\r` | **Risco aceito** (D202, D204) | O texto da decisão registra o custo. |
| R-001 | **Risco aceito** (D199) | Não houve mudança. |

## 3. Achados

---

- **ID**: V3-001
- **Título**: Um arquivo setuid instalado num diretório de uma conta de serviço pode ser guardado por ela e sobrevive a upgrade e a `remove`, sem que o `verify` o veja
- **Severidade**: Baixo
- **Confiança**: Confirmado
- **Categoria**: segurança, arquitetura
- **Local**:
  - `src/libkpb/transaction/package_inspection.cpp:98-106`: as garantias da D186 conferem caminhos proibidos e `backup`, mas não onde fica um arquivo privilegiado;
  - `src/libkpb/transaction/file_removal.cpp:160-163`: a remoção apaga só o nome registrado;
  - D15, D16, D186.
- **Evidência**: pacote `suidsvc` com `attrs=('srv/app owner=svc group=svc' 'srv/app/helper mode=4755')`.
  ```
  Files with special privileges (1):
    suidsvc  /srv/app/helper  setuid root
  -rwsr-xr-x 1 0 0 25 ... helper
  [uid 1000] moved the installed setuid helper aside
  upgrade exit=0
  echo helper-v1                                  <- conteúdo de srv/app/.kept
  1 package and 3 paths checked, 0 differences    <- verify
  after remove:
    5767197  4 -rwsr-xr-x  1 root root  25 ... /tmp/exp/rootN/srv/app/.kept
  ```
- **Cenário de falha**:
  1. Um pacote instala um binário setuid root (ou com capabilities) num diretório cujo dono é uma conta de serviço. A D15 permite isso, e a D186 só lista o arquivo no resumo.
  2. A conta de serviço, dona do diretório e sem sticky bit, renomeia o binário instalado para outro nome. Não precisa de corrida, basta um `mv`.
  3. Um upgrade instala a versão nova, por exemplo uma correção de segurança desse binário, e a remoção apaga só o nome registrado.
  4. A cópia antiga, setuid root, continua no disco depois do upgrade e do `remove`. O `verify` não acusa nada, porque o arquivo não está no banco.
- **Impacto**: a conta de serviço guarda, para sempre, uma versão de um binário setuid root que a administração acredita ter corrigido ou removido. Hoje isso exige um pacote com essa combinação de `attrs`, que é incomum mas permitida.
- **Relação com a spec**: não especificado (categoria c). A D186 mostra o privilégio, mas não o dono do diretório que o recebe.
- **Cobertura de teste**: nenhuma.
- **Sugestão**: recusar no build e no instalador, ou pelo menos avisar no resumo, os arquivos com setuid, setgid ou capabilities cujo diretório (ou algum acima dele) pertença a outro usuário que não o root ou tenha escrita para grupo ou outros. É a mesma regra que a D183 aplica aos hooks.

---

- **ID**: V3-002
- **Título**: A D200 diz que, numa falha, o `.kpb-tmp` é apagado "mesmo que o diretório tenha sido movido", mas isso não vale quando o pai já não pode ser aberto
- **Severidade**: Informativo
- **Confiança**: Confirmado
- **Categoria**: documentação, dados
- **Local**: `src/libkpb/transaction/staged_changes.cpp:136-139` (se `open_parent` falha, não há descritor e nada é apagado); `:226-232` (`delete_staged_files`, por caminho, para os arquivos seguintes); D200
- **Evidência**: nas 3 tentativas, `data.old/svc.bin.kpb-tmp` (root, 0755, sem setuid) continuou no disco depois da falha.
- **Impacto**: um arquivo de root sem privilégios, com o conteúdo do pacote, fica num diretório movido pela conta de serviço, junto com os diretórios criados pela transação. Isso não dá ganho de privilégio e entra no upgrade parcial que a D204 aceita. O que fica errado é a frase da decisão.
- **Relação com a spec**: o código diverge do texto da D200 (categoria a), mas o efeito está dentro do risco aceito pela D204.
- **Sugestão**: corrigir o texto da D200 para "quando o arquivo já tem descritor", ou guardar desde a extração o descritor de cada diretório e apagar por ele.

## 4. Decisões que merecem revisão

1. **D204 aceita o upgrade parcial provocado.** Com a correção, o atacante não ganha privilégio, só deixa o estado inconsistente. Isso é coerente com aceitar o risco na primeira versão. Mas o `verify` acusa a diferença (`contents differ`) sem dizer que a causa foi uma transação `failed`. Um aviso no `kpb history` ou no `verify` ajudaria quem administra.
2. **D15 e D186 permitem privilégio em diretório de terceiros** (V3-001). Vale decidir explicitamente se isso é suportado.

## 5. Alegações não verificadas

- **"O caminho é conferido de novo depois do `rename()`" e a retirada dos privilégios nesse caso (D200)**: a janela entre a conferência e o `rename()` de um mesmo arquivo é de poucas chamadas de sistema. Não consegui acertá-la por fora. Ela está coberta só pelo teste "a directory moved right after the check is caught after the rename (D200)", que usa o gancho `on_each_rename`, e pela leitura de `:160-175`.
- **Hardlinks para o arquivo setuid durante a janela**: dependem de `fs.protected_hardlinks=0`. Não testei. Com o valor padrão (1), o kernel impede o link.
- **Consentimento humano para a reescrita de D192, D200 e D202 e para a D204**: o commit tem `Signed-off-by` do mantenedor; a aprovação de cada decisão não foi verificada.

## 6. Perguntas ao mantenedor

1. Um pacote pode pôr um arquivo setuid, setgid ou com capabilities num diretório que pertence a outra conta (V3-001)? Se não puder, isso vira uma regra do build e do instalador.
2. O texto da D200 deve ser ajustado (V3-002), ou a limpeza deve passar a usar os descritores desde a extração?

## 7. Anexo: execuções

```
cmake -S . -B build -G Ninja -DKPB_WERROR=ON && cmake --build build   -> [249/249], sem warnings
setpriv --reuid=kpb ... kpb_unit_tests                                 -> All tests passed (1814 assertions in 382 test cases)
KPB_TEST_EXPECT_PID_NAMESPACE=1 run-in-namespace.sh kpb_integration_tests  (SYS_ADMIN)
                                                                       -> All tests passed (360 assertions in 56 test cases)
KPB_TEST_EXPECT_PID_NAMESPACE=0 capsh --drop=cap_sys_admin ... "[leftovers]"
                                                                       -> All tests passed (4 assertions in 1 test case)
clang-format --dry-run --Werror (src, tests)                           -> 0
```

| Exp. | O que fez | Resultado |
|---|---|---|
| V2-001, 3 tentativas | `data` trocado por symlink durante os `rename()` de 100 000 arquivos | `ELOOP`, exit 1; `.kpb-tmp` sem setuid; nenhum arquivo `-perm -4000` na raiz; upgrade parcial (aceito, D204) |
| V3-001 | uid 1000 renomeia o `helper` setuid do pacote; depois upgrade, `verify` e `remove` | `.kept` setuid root com o conteúdo v1 sobrevive aos três, e o `verify` dá 0 diferenças |

Script: `/tmp/claude-1000/s/698635765725/scratchpad/rv/round4.sh`, fora do repositório.
