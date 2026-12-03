# Compilador para a Linguagem TONTO

Projeto desenvolvido para a disciplina de **Compiladores** do curso de Ciência da Computação da **UFERSA** (Departamento de Computação — CCEN, Prof. Patrício de Alencar Silva).

O projeto implementa, em **C++20** utilizando **Flex++** e **Bison**, as três fases do *front-end* de um compilador para uma variação da **TONTO (*Textual Ontology Language*)**:

1. **Fase 1 — Analisador Léxico** (`analisador_lexico/`)
2. **Fase 2 — Analisador Sintático, Tabela de Símbolos e AST** (`analisador_sintatico/`)
3. **Fase 3 — Analisador Semântico para Padrões de Projeto de Ontologias (OntoUML)** (`analisador_semantico/`)

---

## Sobre o Projeto

**TONTO** (*Textual Ontology Language*) é uma linguagem declarativa textual para a especificação de ontologias computacionais fundamentadas em **UFO** (*Unified Foundational Ontology*) e **OntoUML**.

O compilador processa arquivos `.tonto` em um *pipeline* de três etapas:

```mermaid
flowchart LR
    A["Arquivo .tonto"] --> B["Analisador Léxico (Flex++)"]
    B -->|Tokens + linha/coluna| C["Analisador Sintático (Bison)"]
    C --> D["Tabela de Símbolos + Relatório Sintático"]
    C -->|AST| E["Analisador Semântico (ODPs OntoUML)"]
    E --> F["Relatório Unificado (Padrões, Coerções e Deduções)"]
```

- **Analisador Léxico** (C++ com [Flex++](https://github.com/westes/flex)): lê o código-fonte `.tonto` e o converte em uma sequência de tokens tipados, registrando linha e colunas de início e fim.
- **Analisador Sintático** (C++ com [GNU Bison](https://www.gnu.org/software/bison/)): verifica se os tokens obedecem às regras gramaticais do TONTO, gera a **Tabela de Símbolos** dividida por escopos, registra erros sintáticos com sugestões e constrói a **Árvore Sintática Abstrata (AST)**.
- **Analisador Semântico** (C++20): percorre a AST para validar **Padrões de Projeto de Ontologias (*Ontology Design Patterns* — ODPs)** da OntoUML, tratando inconsistências por **coerção** e deduzindo padrões incompletos por **sobrecarregamento**.

---

## Funcionalidades por Fase

### Analisador Léxico
- **Reconhecimento Completo:** identifica estereótipos de classe e de relação, palavras reservadas, tipos primitivos, meta-atributos, cardinalidades, operadores relacionais (`--`, `<>--`, `<o>--`) e símbolos especiais.
- **Identificadores Especializados:** classifica identificadores por expressões regulares (`PACKAGE_NAME`, `CLASS_NAME`, `INSTANCE_NAME`, `RELATION_NAME`, `NEW_TYPE`, `ATTRIBUTE_NAME`).
- **Dupla Visualização de Saída (flag `-flex`):**
  - **Visão Analítica:** lista detalhada de cada token com tipo, categoria, lexema, linha e colunas inicial/final.
  - **Tabela de Síntese:** contagem total de tokens agrupados por categoria.
- **Detecção de Erros Léxicos:** identifica caracteres inválidos (`UNKNOWN`) com linha e intervalo de colunas.

### Analisador Sintático, Tabela de Símbolos e AST
- **Verificação Gramatical:** valida declarações de `import`, `package`, classes (`specializes`, meta-estereótipos `of ...`, atributos e relações internas), `datatype`, `enum`, `genset` (forma curta com `where ... specializes` e forma em bloco `{ general ... specifics ... }`) e relações externas (`relation`).
- **Tabela de Símbolos Encadeada por Escopo:** organiza os símbolos por pacote, classe, `datatype`, `enum` e `genset`.
- **Construção e Visualização da AST:** exibe a árvore sintática contendo importações, pacote, gensets, relações externas, classes, superclasses e relações internas.
- **Relatório de Erros Sintáticos:** reporta categoria do construto, linha, coluna, mensagem detalhada do Bison e sugestão de correção.

### Analisador Semântico (Padrões OntoUML)

O analisador semântico realiza verificação de referências (classes usadas em `genset`s e relações) e valida os **6 Padrões de Projeto de Ontologias (ODPs)** propostos na 3ª unidade:

| Padrão ODP | Estrutura Validada | Correção por Coerção | Dedução por Sobrecarregamento |
|---|---|---|---|
| **Subkind** | `subkind`s especializando `kind`/`subkind` agrupados em `genset` (`disjoint` obrigatório, `complete` opcional). | Adiciona `disjoint` (remove `overlapping`) no `genset`; adiciona `specializes <general>` ausente nas subclasses. | Deduz `genset` faltante a partir de `specializes (subkind, kind/subkind)` ou `specifics` ausentes. |
| **Role** | `role`s especializando `kind`/`subkind` agrupados em `genset` (`disjoint` proibido, `complete` opcional). | Remove `disjoint` do `genset`; adiciona `specializes <general>` ausente nos papéis. | Deduz `genset` faltante a partir de `specializes (role, kind/subkind)` ou `specifics` ausentes. |
| **Phase** | `phase`s especializando `kind`/`subkind` agrupados em `genset` (`disjoint` obrigatório, `complete` opcional). | Adiciona `disjoint` (remove `overlapping`) no `genset`; adiciona `specializes <general>` ausente nas fases. | Deduz `genset` faltante a partir de `specializes (phase, kind/subkind)` ou `specifics` ausentes. |
| **RoleMixin** | `roleMixin` generalizando `role`s em `genset` com modificadores `disjoint` e `complete` obrigatórios. | Adiciona `disjoint` e/ou `complete` (removendo conflitos) no `genset`. | Deduz especializações e `genset` ausentes para `roleMixin` sem `specifics` completos. |
| **Relator** | `relator` com ao menos duas `@mediation` para `role`s e relação externa `@material` entre os papéis mediados. | Coage alvo `kind`/`subkind` de `@mediation` para um `role` derivado (`<Classe>_Role specializes <Classe>`). | Deduz `specializes <Kind>` em `role` sem superclasse, mediações faltantes, `@material` ausente ou `relator` faltante a partir de `@material (role, role)`. |
| **Mode** | `mode` com `@characterization` e `@externalDependence` para classes distintas e cardinalidade de destino `[1]`. | Emite aviso e coage cardinalidade de destino diferente de `[1]` para `[1]`. | Deduz `@characterization` e/ou `@externalDependence` ausentes no corpo do `mode`. |

A saída semântica unificada é organizada em três blocos:
1. **`[1] PADROES ENCONTRADOS`** — padrões válidos identificados com linhas de código e detalhamento dos participantes.
2. **`[2] ERROS / AVISOS - CORRECAO POR COERCAO`** — erros/avisos semânticos, regra de coerção aplicada e código corrigido esperado.
3. **`[3] PADROES INCOMPLETOS - DEDUCAO POR SOBRECARGA`** — resolução do operador sobrecarregado (`genset`, `specializes`, `@mediation`, `@material`, `@characterization`, `@externalDependence`), elementos faltantes e código deduzido.

---

## Tecnologias Utilizadas

- **C++20** (`g++`)
- **Flex++** (*Fast Lexical Analyzer Generator*)
- **GNU Bison**
- **GNU Make**

---

## Estrutura de Pastas

```text
compiladores/
├── analisador_lexico/
│   ├── lexer.l                     # Regras léxicas e expressões regulares (Flex++)
│   ├── AnalisadorLexico.h          # Cabeçalho da classe do analisador léxico
│   ├── AnalisadorLexico.cpp        # Implementação da leitura, visão analítica e tabela de síntese
│   ├── Token.h                     # Definição da estrutura de token e categorias
│   └── Token.cpp                   # Conversão de tokens e categorias para texto
│
├── analisador_sintatico/
│   ├── parser.y                    # Regras gramaticais (Bison), construção da AST e função main()
│   ├── ast.h                       # Nós da Árvore Sintática Abstrata (AST) e exibição showTree()
│   ├── symtable.h                  # Definição de Symbol e SymTable (tabela hash encadeada por escopo)
│   ├── symtable.cpp                # Implementação da tabela de símbolos
│   ├── relatorio.h                 # Definição das estruturas do relatório de erros sintáticos
│   └── relatorio.cpp               # Registro e exibição de erros sintáticos
│
├── analisador_semantico/
│   └── AnalisadorSemantico.h       # Validação dos 6 ODPs OntoUML, coerção, sobrecarga e relatório
│
├── tests/                          # Arquivos .tonto de teste (ODPs, CarExample, Hospital, Pizzaria, TDAH, etc.)
├── makefile                        # Script de automação de build (gera ./compiler)
└── README.md                       # Este arquivo
```

---

## Especificações sobre a Linguagem

O compilador implementa uma variação controlada da linguagem TONTO com as seguintes convenções léxicas:

- **Declaração de pacotes (`PACKAGE_NAME`):** sequência de letras terminando com `"Package"` (ex.: `CarOwnershipPackage`, `SubkindPatternPackage`).
- **Declaração de tipos (`NEW_TYPE`):** sequência de letras terminando com `"DataType"` (ex.: `CPFDataType`).
- **Declaração de instâncias (`INSTANCE_NAME`):** sequência de letras seguida de dígitos (ex.: `planet01`).
- **Declaração de atributos (`ATTRIBUTE_NAME`):** inicia com letra maiúscula seguida de letras, hífen (`-`) e sequência de letras ou hífens.
- **Declaração de classes (`CLASS_NAME`):** inicia com letra maiúscula seguida de letras ou `_` (ex.: `Person`, `Role_NameOne`).
- **Declaração de relações (`RELATION_NAME`):** inicia com letra minúscula seguida de letras ou `_` (ex.: `involvesOwner`).

---

## Como Compilar e Rodar

### 1. Dependências Necessárias

- **Linux (Ubuntu / Debian):**
  ```bash
  sudo apt update && sudo apt install g++ flex bison make
  ```
- **Linux (Fedora / RHEL):**
  ```bash
  sudo dnf install gcc-c++ flex bison make
  ```
- **Windows (MSYS2):**
  ```bash
  pacman -S mingw-w64-ucrt-x86_64-gcc flex bison make
  ```

> **Nota para Windows (MSYS2):** Certifique-se de que as pastas `\msys64\usr\bin` e `\msys64\ucrt64\bin` estejam no `PATH` do sistema e que o cabeçalho `FlexLexer.h` (encontrado em `\msys64\usr\include`) esteja acessível ao compilador.

### 2. Compilação

No diretório **raiz do projeto**, execute:

```bash
make
```

Para remover arquivos gerados e recompilar do zero:

```bash
make clean && make
```

Isso gerará o executável `compiler` (ou `compiler.exe` no Windows) na raiz do projeto.

### 3. Execução

Execute o compilador passando o caminho de um arquivo `.tonto` como argumento:

**No Linux:**
```bash
./compiler tests/CarExample/car.tonto
```

**No Windows:**
```bash
.\compiler.exe tests\CarExample\car.tonto
```

**Exemplos com os 6 Padrões de Projeto de Ontologias (ODPs):**
```bash
./compiler "tests/Ontology Design Patterns em Tonto/Subkind_PatternCorrected.tonto"
./compiler "tests/Ontology Design Patterns em Tonto/Role_PatternCorrected.tonto"
./compiler "tests/Ontology Design Patterns em Tonto/Phase_PatternCorrected.tonto"
./compiler "tests/Ontology Design Patterns em Tonto/Relator_PatternCorrected.tonto"
./compiler "tests/Ontology Design Patterns em Tonto/Mode_PatternCorrected.tonto"
./compiler "tests/Ontology Design Patterns em Tonto/RoleMixin_PatternCorrected.tonto"
```

#### 3.1 Flag Opcional (`-flex`)

Passe a flag `-flex` após o caminho do arquivo para exibir exclusivamente a saída do analisador léxico (visão analítica, tabela de síntese e tokens desconhecidos):

```bash
./compiler tests/CarExample/car.tonto -flex
```

---

## Exemplos de Saída

### Saída do Analisador Léxico (`./compiler tests/CarExample/car.tonto -flex`)

```text
===============
Visão analítica
===============
<Token: PACKAGE, Palavra reservada, "package", line: 1, column start:1, column end: 8>
<Token: Package name, Nome de pacote, "CarOwnershipPackage", line: 1, column start:9, column end: 28>
<Token: KIND, Estereótipo de classe, "kind", line: 3, column start:1, column end: 5>
<Token: CLASS_NAME, Nome de classe, "Organization", line: 3, column start:6, column end: 18>
<Token: SUBKIND, Estereótipo de classe, "subkind", line: 4, column start:1, column end: 8>
...
<Token: CARDINALITY, Cardinalidade, "[1]", line: 12, column start:28, column end: 31>
<Token: CLASS_NAME, Nome de classe, "Car", line: 12, column start:32, column end: 35>
<Token: }, Símbolo especial, "}", line: 13, column start:1, column end: 2>

Fim do arquivo.

=================
Tabela de síntese
=================
Nome de pacote: 1
Palavra reservada: 2
Estereótipo de classe: 4
Nome de classe: 7
Estereótipo de relação: 2
Operador de relação: 4
Nome de relação: 2
Cardinalidade: 2
Símbolo especial: 4
```

### Saída do Analisador Sintático, Tabela de Símbolos e AST (`./compiler tests/CarExample/car.tonto`)

```text
=======================================================
Análise do parser
=======================================================
Declaração de pacote: CarOwnershipPackage, linha: 1
Declaração de classe: Organization, linha: 3
Declaração de classe: CarAgency, linha: 4
Declaração de classe: Car, linha: 5
Declaração de classe: CarOwnership, linha: 7
Declaração de relação interna: involvesOwner, linha: 9
Declaração de relação interna: involvesProperty, linha: 12

=======================================================
TABELAS DE SÍMBOLOS GERADAS (POR ESCOPO)
=======================================================
--- Tabela de Símbolos [Escopo: package CarOwnershipPackage] ---
  Chave ["CarOwnership"] => [Classe] CarOwnership : Classe (linha: 7, coluna inicial: 9, coluna final:21)
  Chave ["CarAgency"] => [Classe] CarAgency : Classe (linha: 4, coluna inicial: 9, coluna final:18)
  Chave ["Car"] => [Classe] Car : Classe (linha: 5, coluna inicial: 6, coluna final:9)
  Chave ["Organization"] => [Classe] Organization : Classe (linha: 3, coluna inicial: 6, coluna final:18)
  Chave ["package CarOwnershipPackage"] => [Pacote] CarOwnershipPackage : Pacote (linha: 1, coluna inicial: 9, coluna final:28)

--- Tabela de Símbolos [Escopo: CarOwnership] ---
  Chave ["involvesProperty"] => [Relação] OmitidoinvolvesProperty[1] Car : Relação interna (linha: 12, coluna inicial: 8, coluna final:24)
  Chave ["involvesOwner"] => [Relação] OmitidoinvolvesOwner[1] CarAgency : Relação interna (linha: 9, coluna inicial: 8, coluna final:21)


========== RELATÓRIO DE ERROS ==========

Nenhum erro encontrado.
=================================================================

ÁRVORE SINTÁTICA

=================================================================


📦 PACOTE: CarOwnershipPackage
  📄 CLASSE: Organization <<kind>>
  📄 CLASSE: CarAgency <<subkind>>
    ➡️  SPECIALIZES: [Organization]
  📄 CLASSE: Car <<kind>>
  📄 CLASSE: CarOwnership <<relator>>
    🧩 RELAÇÃO INTERNA: <<mediation>>
      CarOwnership Omitido [1] CarAgency
    🧩 RELAÇÃO INTERNA: <<mediation>>
      CarOwnership Omitido [1] Car
```

### Saída do Analisador Semântico

**Exemplo 1 — Padrão Completo (`Subkind_PatternCorrected.tonto`):**

```text
========================================================================
 ANALISE SEMANTICA - PADROES DE PROJETO DE ONTOLOGIAS (TONTO)
========================================================================

[1] PADROES ENCONTRADOS (1)
  - Subkind pattern | linhas 8-11
      genset 'Kind_Subkind_Genset_Name': ClassName -> {SubclassNameOne, SubclassNameTwo}

[2] ERROS / AVISOS - CORRECAO POR COERCAO (0)
    (nenhum)

[3] PADROES INCOMPLETOS - DEDUCAO POR SOBRECARGA (0)
    (nenhum)

========================================================================
```

**Exemplo 2 — Coerção e Dedução por Sobrecarregamento (`tests/CarExample/car.tonto`):**

```text
========================================================================
 ANALISE SEMANTICA - PADROES DE PROJETO DE ONTOLOGIAS (TONTO)
========================================================================

[1] PADROES ENCONTRADOS (0)
    (nenhum)

[2] ERROS / AVISOS - CORRECAO POR COERCAO (2)
  - ERRO  | linha 9: mediacao de 'CarOwnership' aponta para 'CarAgency' (subkind); @mediation exige operando do tipo role
      Coercao: subkind 'CarAgency' -> role 'CarAgency_Role'
      Resultado esperado:
        role CarAgency_Role specializes CarAgency
        (em CarOwnership) @mediation [1..*] -- [1..*] CarAgency_Role
  - ERRO  | linha 12: mediacao de 'CarOwnership' aponta para 'Car' (kind); @mediation exige operando do tipo role
      Coercao: kind 'Car' -> role 'Car_Role'
      Resultado esperado:
        role Car_Role specializes Car
        (em CarOwnership) @mediation [1..*] -- [1..*] Car_Role

[3] PADROES INCOMPLETOS - DEDUCAO POR SOBRECARGA (2)
  - Subkind pattern incompleto | linha 3
      Resolucao: 'specializes' com operandos (subkind, kind) resolve para o padrao Subkind
      Faltando:  apenas 'CarAgency' especializa 'Organization'; o padrao requer ao menos duas especializacoes e um genset
      Codigo deduzido:
        subkind <Outro_subkind> specializes Organization
        disjoint complete genset Organization_Subkind_Genset {
            general Organization
            specifics CarAgency, <Outro_subkind>
        }
  - Relator pattern incompleto | linha 7
      Resolucao: 'CarOwnership' media (CarAgency_Role, Car_Role): operandos (role, role) pedem @material
      Faltando:  falta relacao @material entre 'CarAgency_Role' e 'Car_Role'
      Codigo deduzido:
        @material relation CarAgency_Role [1..*] -- carOwnership -- [1..*] Car_Role

========================================================================
```
