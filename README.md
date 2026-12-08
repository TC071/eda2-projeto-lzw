# Compressão de Dados - Algoritmo LZW (`lzw_tool`)

**Universidade Federal da Bahia (UFBA)**  
**Instituto de Computação (IC) - Departamento de Ciência da Computação (DCC)**  
**MATA54 - Algoritmos e Estruturas de Dados II – 2026.2**  
**Docente:** Prof. George Lima

---

## 1. Identificação da Equipe

| Nome do Componente | Matrícula | E-mail |
| :--- | :--- | :--- |
| Thales de Carvalho | 224116490 | thalesc@ufba.br |
| Vitor Renato | 222217109 | vitorrenato@ufba.br |

---

## 2. Instruções de Compilação e Execução

### 2.1. Ambiente de Referência
O projeto foi implementado em **C11** (`-std=c11`) utilizando **apenas a biblioteca padrão da linguagem (`libc`)**, sem bibliotecas externas ou módulos de compressão prontos. O código compila e executa no ambiente de referência **Ubuntu 24.04 LTS** com **GCC 13**, além de possuir suporte a Windows via MinGW/GCC.

### 2.2. Compilação e Testes
Na raiz do projeto (`eda2-projeto-lzw/`), execute:

```bash
# Compila o executável lzw_tool na raiz do projeto
make

# Executa a bateria automatizada de testes (integridade, casos de borda, erros e desempenho)
make test

# Remove objetos, dependências, temporários e o executável
make clean
```

O `Makefile` compila com as flags `-Wall -Wextra -O3 -std=c11 -I./src -MMD -MP`, gerando o executável **`lzw_tool`** diretamente na raiz do repositório.

### 2.3. Sintaxe e Opções de Linha de Comando (CLI)
```bash
./lzw_tool [--debug] <MODO> <arquivo_entrada> <arquivo_saida>
```

#### Modos Suportados:
| Modo | Aliases de Conveniência | Descrição |
| :--- | :--- | :--- |
| `--com` | `-c`, `--c` | Executa a **compressão** silenciosa de `arquivo_entrada` para `arquivo_saida`. |
| `--desc` | `-d`, `--d` | Executa a **descompressão** de `arquivo_entrada` (`.lzw`) restaurando `arquivo_saida`. |

#### Opção de Rastreamento:
- `--debug`: Parâmetro opcional que, quando utilizado, **deve preceder `<MODO>`**. Executa a operação normalmente (gravando `arquivo_saida`) e imprime o rastro passo a passo do algoritmo na saída padrão (`stdout`).

#### Exemplos de Uso:
```bash
# Compressão e descompressão com os parâmetros da especificação
./lzw_tool --com dados.txt dados.lzw
./lzw_tool --desc dados.lzw dados_restaurado.txt

# Usando os aliases curtos (-c / --c e -d / --d)
./lzw_tool -c dados.txt dados.lzw
./lzw_tool -d dados.lzw dados_restaurado.txt
./lzw_tool --c dados.txt dados.lzw
./lzw_tool --d dados.lzw dados_restaurado.txt

# Execução em modo debug (rastro passo a passo)
./lzw_tool --debug --com teste.txt teste.lzw
./lzw_tool --debug --desc teste.lzw teste_restaurado.txt
./lzw_tool --debug -c teste.txt teste.lzw
./lzw_tool --debug -d teste.lzw teste_restaurado.txt
```

> **Tratamento de Erros:** Parâmetros inválidos, ordem incorreta de `--debug`, arquivos de entrada inexistentes, diretórios passados como entrada, caminhos de entrada/saída idênticos ou arquivos `.lzw` malformados/truncados produzem mensagem explicativa em `stderr`, removem qualquer saída parcial gerada e encerram com código de retorno `1`.

---

## 3. Versão Implementada e Largura dos Códigos

- **Versão:** Básica com códigos de **largura fixa de 12 bits**.
- **Espaço de Códigos (`0` a `4095`):**
  - `0` a `255` (`LZW_ROOT_CODES`): Raízes pré-carregadas correspondentes a todos os valores possíveis de 1 byte (`0x00` a `0xFF`).
  - `256` a `4095`: Sequências aprendidas dinamicamente durante a execução (total máximo de $2^{12} = 4096$ entradas).
- **Ordem dos Bits (Bit Packing):** **MSB-first** (*Most Significant Bit first*), implementada via operações *bitwise* (`<<`, `>>`, `&`, `|`) em um acumulador de 64 bits (`BitWriter` / `BitReader` em `src/bitio.c`).

---

## 4. Estruturas de Dados e Justificativa Técnica

### 4.1. Codificador (Compressão): Tabela Hash Própria $O(1)$ (`src/lzw_hash.c`)
Na compressão LZW, cada byte lido exige verificar se o par `(código_prefixo, byte_sufixo)` já pertence ao dicionário. Para atender à restrição de eficiência sem usar a string completa como chave:

- **Identificação da Chave:** Cada entrada é representada unicamente pelo par numérico `(prefix, suffix)` empacotado em 32 bits:
  $$\text{key} = (\text{prefix} \ll 8) \mid \text{suffix}$$
  Como `prefix` ocupa no máximo 12 bits (`0..4095`) e `suffix` ocupa 8 bits (`0..255`), a chave cabe em 20 bits e nunca colide com a sentinela de slot vazio `LZW_HASH_EMPTY_KEY = 0xFFFFFFFF`. A busca custa **$O(1)$ esperado**, independente do comprimento da sequência representada.
- **Organização dos Nós (`LzwHashEntry`):** Vetor contíguo de `16.381` entradas de 8 bytes cada (`key`, `code`, `pad`), evitando alocação dinâmica por nó e maximizando acertos na cache L1 da CPU.
- **Fator de Carga:** Como o dicionário cresce até no máximo `4.096` códigos (dos quais `3.840` compostos são inseridos na tabela hash), com tamanho primo $M = 16381$:
  $$\alpha \le \frac{3840}{16381} \approx 0,234 < 0,25$$
  Com fator de carga abaixo de 25%, cadeias de colisão são curtíssimas (tipicamente 1 a 2 sondagens).
- **Função de Dispersão (Hash):** Multiplicação de Knuth (*Fibonacci Hashing*) seguida de módulo primo:
  $$h(\text{key}) = (\text{key} \times 2654435761) \bmod 16381$$
- **Tratamento de Colisões:** Endereçamento aberto com **Sondagem Linear** ($\text{idx} = (\text{idx} + 1) \bmod 16381$). Como não há remoção de entradas (dicionário apenas cresce até congelar), a sondagem linear não sofre degradação por *tombstones*.

### 4.2. Decodificador (Descompressão): Vetor Direto $O(1)$ (`src/lzw_dict.c`)
No descompressor, os códigos são criados sequencialmente de `256` a `4095`, permitindo indexação direta:

- **Estrutura Escolhida:** Vetor estático contíguo `entries[4096]` do tipo `LzwDictEntry`:
  ```c
  typedef struct {
      uint16_t prefix;    /* Código pai ou LZW_INVALID_CODE (0xFFFF) nas raízes */
      uint8_t suffix;     /* Byte sufixo adicionado ao prefixo */
      uint8_t first_char; /* Cache O(1) do primeiro byte da sequência */
  } LzwDictEntry;
  ```
- **Acesso $O(1)$ Estrito:** A consulta `dict.entries[codigo]` é direta por índice numérico.
- **Tratamento Explícito do Caso `KwKwK`:** Quando o compressor emite um código recém-criado que ainda não foi inserido pelo descompressor (`new_code == dict.size`), o descompressor obtém o primeiro caractere de `old_code` em **$O(1)$** através de `lzw_dict_get_first_char(&dict, old_code)`, reconstrói a cadeia de `old_code` e concatena esse caractere ao final.
- **Reconstrução da String:** Feita com pilha local de 4.096 bytes (`stack[LZW_MAX_CODES]`), pois o maior comprimento possível de uma entrada em um dicionário de 4.096 códigos é $1 + 3840 = 3841 < 4096$, garantindo zero alocação dinâmica no laço principal.

---

## 5. Estratégia de Tratamento do Dicionário Cheio

Foi adotada a estratégia de **Congelamento (`LZW_STRATEGY_FREEZE`)**:

1. Os códigos `256` a `4095` são preenchidos conforme novas sequências aparecem.
2. Quando a última posição (`4095`) é ocupada (`next_code == 4096` no codificador; `dict.size == 4096` no decodificador), o dicionário **congela**: nenhuma nova entrada é adicionada a partir desse ponto.
3. Ambos os lados continuam comprimindo e descomprimindo normalmente utilizando os 4.096 códigos já aprendidos.
4. **Sincronismo Exato:** Embora o decodificador insira novas entradas um passo atrás do codificador, ambos atingem o limite de 4.096 entradas exatamente após o par correspondente ao código `4095` ser emitido/processado — incluindo o caso extremo em que `4095` é emitido imediatamente via `KwKwK`.

---

## 6. Formato do Arquivo Comprimido (`.lzw`)

Todo arquivo gerado pelo `lzw_tool` possui um **cabeçalho binário fixo de 16 bytes** (serializado explicitamente em ordem **little-endian**), seguido pelo fluxo contínuo de códigos de 12 bits:

```
+-------------------------------------------------------------------------------+
|                        CABEÇALHO BINÁRIO (16 BYTES)                           |
+-------------------+------------------+------------------+---------------------+
| magic (4 bytes)   | bit_width (1 B)  | strategy (1 B)   | reserved (2 bytes)  |
| "LZW1"            | 12 (0x0C)        | 0 = Freeze       | 0x0000 (LE)         |
+-------------------+------------------+------------------+---------------------+
| original_size (8 bytes, uint64_t little-endian)                               |
+-------------------------------------------------------------------------------+
|                     FLUXO DE BITS (CÓDIGOS DE 12 BITS, MSB-FIRST)             |
| [ Código 0 (12b) ] [ Código 1 (12b) ] ... [ Padding com zeros no último byte ]|
+-------------------------------------------------------------------------------+
```

### Regras de Empacotamento, Validação e Término:
- **Ordem dos Bits (MSB-first):** Dois códigos consecutivos de 12 bits ($C_1$ e $C_2$) ocupam exatamente 3 bytes:
  - `Byte 0` = $(C_1 \gg 4) \ \& \ \text{0xFF}$ (8 bits mais significativos de $C_1$)
  - `Byte 1` = $((C_1 \ \& \ \text{0xF}) \ll 4) \mid ((C_2 \gg 8) \ \& \ \text{0xF})$
  - `Byte 2` = $C_2 \ \& \ \text{0xFF}$ (8 bits menos significativos de $C_2$)
- **Término Inequívoco e Descarte de Padding:** Se a quantidade total de códigos for ímpar, `bit_writer_flush` alinha os 4 bits finais à esquerda completando os 4 bits menos significativos com zero. Na descompressão, o contador `remaining_bytes` (inicializado com `header.original_size`) garante que a escrita pare exatamente ao restaurar todos os bytes originais, descartando qualquer bit de preenchimento.
- **Arquivo Vazio (`0` bytes):** Gera um `.lzw` válido de 16 bytes com `original_size = 0`; na descompressão, cria um arquivo de saída vazio imediatamente.
- **Validações do Cabeçalho:** O decodificador rejeita arquivos com menos de 16 bytes, `magic != "LZW1"`, `bit_width != 12`, `strategy != 0`, `reserved != 0`, primeiro código $\ge 256$, código fora do dicionário (`code > dict.size`) ou fluxo de bits truncado.

---

## 7. Modo Debug (`--debug`)

Quando `--debug` precede o modo, o programa exibe o rastro lógico em `stdout` e grava normalmente o arquivo de saída. Exemplo para `ABABABA`:

```text
$ ./lzw_tool --debug --com abababa.txt abababa.lzw
passo    string           emite    nova entrada
1        "A"              65       256 = (65, 'B') "AB"
2        "B"              66       257 = (66, 'A') "BA"
3        "AB"             256      258 = (256, 'A') "ABA"
4        "ABA"            258      -

$ ./lzw_tool --debug --desc abababa.lzw abababa_restaurado.txt
passo    lido     string           nova entrada
1        65       "A"              -
2        66       "B"              256 = (65, 'B') "AB"
3        256      "AB"             257 = (66, 'A') "BA"
4        258      "ABA"            258 = (256, 'A') "ABA"
```

Quando o dicionário atinge 4.096 entradas em entradas maiores, tanto a compressão quanto a descompressão registram o evento:
```text
[DEBUG] Dicionario atingiu capacidade maxima (4096 entradas). Estrategia ativada: CONGELAMENTO.
```

---

## 8. Tabela de Taxas de Compressão e Desempenho (Seção 4)

A taxa de compressão é definida na especificação como:
$$\text{Taxa de Compressão} = \frac{\text{Tamanho Comprimido}}{\text{Tamanho Original}}$$

> **Como reproduzir e coletar as medições reais no Ubuntu 24.04 LTS:**  
> Execute `make test` na raiz do projeto. O script [tests/run_tests.sh](file:///home/mybot/Documents/UFBA/EDA2LZWProj/eda2-projeto-lzw/tests/run_tests.sh) gera arquivos para todas as categorias abaixo (incluindo texto, código-fonte, imagem BMP, ZIP, PDF, binário incompressível, repetição de 8 MB para saturar o dicionário e arquivo de 20 MB), valida integridade via `cmp` e `md5sum`, verifica o limite de 60 segundos e imprime os valores exatos no terminal para preenchimento desta tabela.

| Categoria | Arquivo de Teste | Tamanho Original | Tamanho Comprimido | Taxa (Comp / Orig) | Tempo Com / Desc (s) | Integridade (`cmp` / `md5sum`) |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: |
| **Redundante (Texto)** | `texto_grande.txt` | *Medir com `make test`* | *Medir com `make test`* | *Medir com `make test`* | *< 60s* | *Verificar* |
| **Redundante (Código)** | `codigo_fonte.c` | *Medir com `make test`* | *Medir com `make test`* | *Medir com `make test`* | *< 60s* | *Verificar* |
| **Redundante (Imagem BMP)** | `amostra.bmp` | *Medir com `make test`* | *Medir com `make test`* | *Medir com `make test`* | *< 60s* | *Verificar* |
| **Já Comprimido (ZIP)** | `pacote.zip` | *Medir com `make test`* | *Medir com `make test`* | *Medir com `make test`* | *< 60s* | *Verificar* |
| **Já Comprimido (PDF)** | `mata54-lzw-especificacao.pdf` | *Medir com `make test`* | *Medir com `make test`* | *Medir com `make test`* | *< 60s* | *Verificar* |
| **Já Comprimido / Alta Entropia** | `aleatorio_1mb.bin` | *Medir com `make test`* | *Medir com `make test`* | *Medir com `make test`* | *< 60s* | *Verificar* |
| **Borda: Vazio** | `vazio.txt` | `0 B` | `16 B` | `N/A` | *Medir* | *Verificar* |
| **Borda: 1 Byte** | `um_byte.txt` | `1 B` | `18 B` | `18.0000` | *Medir* | *Verificar* |
| **Borda: Byte Único Repetido** | `repetido_8mb.bin` (8 MB) | `8.000.000 B` | *Medir com `make test`* | *Medir com `make test`* | *< 60s* | *Verificar* |
| **Borda: Grande (20 MB)** | `arquivo_20mb.bin` | `20.000.000 B` | *Medir com `make test`* | *Medir com `make test`* | *< 60s* | *Verificar* |

### Análise Esperada por Categoria:
1. **Arquivos com Redundância (Texto, Código-fonte, BMP):** Sequências repetidas são rapidamente inseridas no dicionário de 12 bits e substituídas por códigos únicos, gerando taxas bem abaixo de `1,0` (redução expressiva de tamanho).
2. **Arquivos Já Comprimidos / Alta Entropia (ZIP, PDF, JPG, aleatório):** Como dados já comprimidos têm baixa previsibilidade, poucas sequências se repetem; a maioria dos bytes de 8 bits acaba emitida como códigos de 12 bits, levando a uma taxa próxima de $12 / 8 = 1,50$ (expansão esperada e prevista pela Seção 4 da especificação), mantendo 100% da integridade.
3. **Casos de Borda:**
   - **Vazio (`0 B`)** e **1 Byte (`1 B`)**: produzem cabeçalho (`16 B`) e cabeçalho + 1 código de 12 bits alinhado em 2 bytes (`18 B`), respectivamente.
   - **Byte Único Repetido (`8 MB`):** Com um único símbolo repetido `'A'`, são necessários $\sum_{k=1}^{3840} k = 7.374.720$ bytes para preencher todas as `3.840` entradas compostas (`256..4095`), portanto um arquivo de 8 MB garante a saturação real e o congelamento do dicionário com altíssima compressão.
   - **Arquivo Grande (`20 MB`):** Satura o dicionário diversas vezes e valida o desempenho dentro do limite de 60 segundos graças ao buffer de E/S de 64 KB, tabela hash $O(1)$ e vetor direto sem alocações no laço principal.

---

## 9. Estrutura de Arquivos do Projeto

```text
eda2-projeto-lzw/
├── Makefile                # Build GCC (-std=c11 -O3 -Wall -Wextra) e alvo de testes
├── README.md               # Relatório técnico completo
├── docs/
│   └── ARCHITECTURE.md     # Arquitetura detalhada dos módulos
├── src/
│   ├── common.h            # Constantes, LzwHeader (LE), LzwStrategy, LzwConfig
│   ├── main.c              # Interface CLI (--com/-c/--c, --desc/-d/--d, --debug)
│   ├── bitio.h / bitio.c   # Leitor/escritor de bits MSB-first
│   ├── lzw_debug.h / .c    # Formatação compartilhada de rastros --debug
│   ├── lzw_hash.h / .c     # Tabela Hash O(1) do codificador
│   ├── lzw_dict.h / .c     # Dicionário em vetor direto O(1) do decodificador
│   ├── lzw_compress.h / .c # Motor de compressão
│   └── lzw_decompress.h/.c # Motor de descompressão + validações de integridade
└── tests/
    ├── run_tests.sh        # Suíte completa para Linux/Ubuntu 24.04
    └── run_tests.ps1       # Suíte para Windows PowerShell
```
