# Compressão de Dados — Algoritmo LZW (`lzw_tool`)

**Universidade Federal da Bahia (UFBA)**  
**Instituto de Computação (IC) — Departamento de Ciência da Computação (DCC)**  
**MATA54 — Algoritmos e Estruturas de Dados II (2026.2)**  
**Docente:** Prof. George Lima

---

## 1. Identificação da Equipe

| Nome do Componente | Matrícula | E-mail |
| :--- | :--- | :--- |
| Thales de Carvalho | 224116490 | thalesc@ufba.br |
| Vitor Renato       | 222217109 | vitorrenato@ufba.br |

---

## 2. Visão Geral e Arquitetura

Neste trabalho, projetamos e implementamos em **C11 puro (`-std=c11`)** o utilitário de linha de comando **`lzw_tool`**, capaz de comprimir e descomprimir arquivos binários e de texto sem perdas usando o algoritmo **LZW (Lempel-Ziv-Welch)**, utilizando apenas a biblioteca padrão da linguagem (`libc`).

Organizamos o código de forma modular para separar claramente responsabilidades críticas de desempenho, E/S bit a bit e interface de usuário:

```text
eda2-projeto-lzw/
├── Makefile                  # Build C11 (-O3 -Wall -Wextra) e alvo automatizado de testes
├── README.md                 # Relatório técnico do projeto
├── docs/
│   └── ARCHITECTURE.md       # Detalhamento arquitetural dos módulos
├── src/
│   ├── common.h              # Constantes globais, LzwHeader (LE), LzwStrategy, LzwConfig
│   ├── main.c                # Parsing e validação da interface CLI
│   ├── bitio.h / bitio.c     # Empacotamento e leitura de bits (MSB-first)
│   ├── fileutil.h / .c       # Detecção portável de entrada == saída (POSIX / Windows)
│   ├── lzw_debug.h / .c      # Formatação legível do rastro --debug
│   ├── lzw_hash.h / .c       # Tabela Hash O(1) do codificador
│   ├── lzw_dict.h / .c       # Vetor direto O(1) do decodificador
│   ├── lzw_compress.h / .c   # Motor de compressão e tratamento de erros de leitura
│   └── lzw_decompress.h / .c # Motor de descompressão, KwKwK e validação de cabeçalho
└── tests/
    ├── run_tests.sh          # Suíte automatizada (Linux / Ubuntu 24.04)
    └── run_tests.ps1         # Suíte automatizada (Windows PowerShell)
```

---

## 3. Instruções de Compilação e Execução

### 3.1. Compilação no Ambiente de Referência
O projeto foi estruturado para compilar sem dependências externas no ambiente de referência (**Ubuntu 24.04 LTS**, **GCC 13**, padrão `-std=c11`), além de compilar também no Windows via MinGW/GCC.

Na raiz do projeto (`eda2-projeto-lzw/`), execute:

```bash
# Compila todos os módulos e gera o executável ./lzw_tool na raiz
make

# Executa a suíte completa de testes (bordas, categorias, aliases, --debug e erros)
make test

# Opcional: executa os testes salvando toda a saída em arquivo texto
bash tests/run_tests.sh -o resultado_testes.txt
# ou via Makefile:
make test OUT=resultado_testes.txt

# Remove objetos, dependências (.d), arquivos temporários e o executável
make clean
```

O `Makefile` utiliza `-Wall -Wextra -O3 -std=c11 -I./src -MMD -MP`, garantindo rastreamento automático de dependências de cabeçalhos e ausência de *warnings*.

### 3.2. Sintaxe e Parâmetros da CLI
```bash
./lzw_tool [--debug] <MODO> <arquivo_entrada> <arquivo_saida>
```

| Parâmetro | Aliases Suportados | Descrição |
| :--- | :--- | :--- |
| `--com` | `-c`, `--c` | Comprime `arquivo_entrada` e grava em `arquivo_saida` de forma silenciosa. |
| `--desc` | `-d`, `--d` | Descomprime `arquivo_entrada` (`.lzw`) restaurando exatamente `arquivo_saida`. |
| `--debug` | — | Opcional; **deve preceder `<MODO>`**. Gera o arquivo de saída e imprime o rastro lógico em `stdout`. |

#### Exemplos de Execução:
```bash
# Compressão e descompressão padrão (conforme especificação)
./lzw_tool --com dados.txt dados.lzw
./lzw_tool --desc dados.lzw dados_restaurado.txt

# Usando os atalhos curtos (-c / --c e -d / --d)
./lzw_tool -c dados.txt dados.lzw
./lzw_tool -d dados.lzw dados_restaurado.txt
./lzw_tool --c dados.txt dados.lzw
./lzw_tool --d dados.lzw dados_restaurado.txt

# Execução com rastreamento passo a passo (--debug)
./lzw_tool --debug --com teste.txt teste.lzw
./lzw_tool --debug --desc teste.lzw teste_restaurado.txt
```

> **Tratamento de Erros e Robustez:** Qualquer invocação com quantidade incorreta de argumentos, `--debug` fora de posição, modo desconhecido, arquivo inexistente, diretório passado como arquivo de entrada, caminhos de entrada e saída que apontem para o mesmo arquivo físico ou arquivo `.lzw` corrompido/truncado imprime mensagem diagnóstica em `stderr`, remove eventuais saídas parciais e retorna código de saída `1`.
>
> A verificação de entrada == saída (`src/fileutil.c`) compara a **identidade física** do arquivo, e não apenas o texto dos caminhos: em Linux usa `stat()` e compara `(st_dev, st_ino)`; no Windows usa `GetFileInformationByHandle()` e compara `(volume, file index)`. Assim, variações como `a.txt` / `./a.txt` / `dir/../a.txt`, links simbólicos, *hard links* e diferenças de maiúsculas no Windows são rejeitadas antes que a saída seja aberta com `"wb"` (o que truncaria a entrada e destruiria os dados).

---

## 4. Versão Implementada e Manipulação de Bits

- **Versão adotada:** **Versão básica com códigos de largura fixa de 12 bits**.
- **Espaço de códigos (`0` a `4095`):**
  - `0` a `255` (`LZW_ROOT_CODES`): todas as 256 raízes de 1 byte (`0x00` a `0xFF`) já presentes inicialmente;
  - `256` a `4095`: `3.840` novas entradas compostas aprendidas dinamicamente, totalizando $2^{12} = 4096$ códigos.
- **Ordem dos bits (`MSB-first`):** Implementamos `BitWriter` e `BitReader` em `src/bitio.c` sobre um acumulador de 64 bits (`uint64_t bit_buffer`), escrevendo e lendo sempre a partir do **bit mais significativo (MSB-first)** através de deslocamentos lógicos (`<<`, `>>`) e máscaras (`&`, `|`).

```text
Empacotamento de dois códigos de 12 bits (C1 e C2) em 3 bytes (MSB-first):

C1 = [ b11 b10 b9 b8 b7 b6 b5 b4 | b3 b2 b1 b0 ]
C2 =                             [ a11 a10 a9 a8 | a7 a6 a5 a4 a3 a2 a1 a0 ]
     └────────── Byte 0 ─────────┴─── Byte 1 ────┴───────── Byte 2 ────────┘
```

Quando a quantidade total de códigos emitidos é ímpar, os 4 bits residuais do último código são alinhados à esquerda (`bit_buffer << (8 - num_bits)`) e preenchidos com zeros nos 4 bits menos significativos.

---

## 5. Estruturas de Dados e Justificativa Técnica

| Componente | Estrutura Escolhida | Chave / Indexação | Complexidade de Busca | Memória do Dicionário |
| :--- | :--- | :--- | :---: | :---: |
| **Codificador** (`lzw_hash.c`) | Tabela Hash (Endereçamento Aberto + Sondagem Linear) | `(prefix << 8) \| suffix` (`uint32_t`) | $O(1)$ esperado | $\approx 128\text{ KB}$ (`16.381 × 8 B`) |
| **Decodificador** (`lzw_dict.c`) | Vetor Estático Contíguo (`LzwDictEntry[4096]`) | Índice direto `code` (`0..4095`) | $O(1)$ estrito | `16 KB` (`4.096 × 4 B`) |

### 5.1. Codificador — Tabela Hash com Chave `(prefixo, sufixo)`
Em vez de armazenar e comparar *strings* inteiras (o que tornaria cada busca $O(|S|)$ e inviabilizaria arquivos grandes), representamos cada sequência pelo par numérico **`(código_prefixo, byte_sufixo)`**:

$$\text{key} = (\text{prefix} \ll 8) \mid \text{suffix}$$

- Como `prefix` cabe em 12 bits (`0..4095`) e `suffix` em 8 bits (`0..255`), a chave ocupa apenas 20 bits dentro de um `uint32_t`, sendo **injetiva** (sem ambiguidade entre pares distintos) e nunca colidindo com a sentinela de posição vazia `LZW_HASH_EMPTY_KEY = 0xFFFFFFFF`.
- **Organização dos nós (`LzwHashEntry`):** Cada posição armazena `{ uint32_t key; uint16_t code; uint16_t pad; }` (8 bytes alinhados) em um vetor contíguo de tamanho primo **`16.381`**.
- **Fator de carga ($\alpha$):** Inserimos no máximo `3.840` entradas compostas (`256..4095`), mantendo:
  $$\alpha \le \frac{3840}{16381} \approx 0,234 < 0,25$$
- **Função de dispersão:** Multiplicação de Knuth (*Fibonacci Hashing*) seguida de módulo primo:
  $$h(\text{key}) = (\text{key} \times 2654435761) \bmod 16381$$
- **Tratamento de colisões:** **Sondagem linear** ($\text{idx} = (\text{idx} + 1) \bmod 16381$). Como nunca há remoções durante o ciclo de compressão, não ocorrem *tombstones*, e a contiguidade em memória proporciona excelente localidade na cache L1 da CPU (superando Tries ou listas encadeadas baseadas em ponteiros e `malloc` por nó).

### 5.2. Decodificador — Vetor Direto e Caso Especial `KwKwK`
Como os códigos compostos são gerados em ordem estritamente sequencial (`256, 257, ...`), o decodificador indexa um vetor estático `entries[4096]`:

```c
typedef struct {
    uint16_t prefix;    /* Código pai ou LZW_INVALID_CODE (0xFFFF) para 0..255 */
    uint8_t suffix;     /* Último byte da sequência */
    uint8_t first_char; /* Cache O(1) do primeiro byte da sequência */
} LzwDictEntry;
```

- **Reconstrução sem alocação dinâmica:** Para decodificar um código, percorremos os ponteiros `prefix` até uma raiz usando uma pilha local de `4.096` bytes (`stack[LZW_MAX_CODES]`). Como a maior sequência possível em um dicionário de 4.096 entradas tem tamanho $1 + 3840 = 3841 < 4096$, a pilha nunca estoura.
- **Tratamento explícito do caso `KwKwK`:** O decodificador insere novas entradas um passo atrás do codificador. Quando o compressor emite imediatamente o código que acabou de criar (como ocorre em `ABABABA` ou `AAAA`), o decodificador recebe `new_code == dict.size`. Nesse caso:
  1. Recuperamos `char_k = lzw_dict_get_first_char(&dict, old_code)` em **$O(1)$** graças ao campo em cache `first_char`;
  2. Reconstruímos a sequência de `old_code` e concatenamos `char_k` ao final (`Kw + K`);
  3. Gravamos a sequência restaurada e inserimos `(old_code, char_k)` na posição `dict.size`.

---

## 6. Estratégia de Tratamento do Dicionário Cheio

Adotamos a estratégia de **Congelamento (`LZW_STRATEGY_FREEZE`)**:

1. Enquanto `next_code < 4096` (codificador) e `dict.size < 4096` (decodificador), novas entradas são adicionadas normalmente.
2. No instante em que o código `4095` é inserido, ambos atingem a capacidade máxima de `4.096` entradas e passam a **congelar** o dicionário.
3. A partir desse momento, nenhuma nova inserção ocorre e todo o restante do arquivo é processado usando apenas os códigos já aprendidos.

**Garantia de sincronismo:** Mesmo no caso limite em que o código `4095` é emitido via `KwKwK` logo após sua criação no codificador, o decodificador possui `dict.size == 4095` ao lê-lo, resolve o `KwKwK`, insere a entrada `4095` e atinge `dict.size == 4096` exatamente no mesmo passo lógico.

---

## 7. Formato do Arquivo Comprimido (`.lzw`)

Cada arquivo `.lzw` começa com um **cabeçalho binário fixo de 16 bytes** (serializado explicitamente em **little-endian**, independente de alinhamento ou arquitetura), seguido pelo fluxo de códigos de 12 bits:

```text
+-------------------------------------------------------------------------------+
|                     CABEÇALHO BINÁRIO FIXO (16 BYTES, LE)                     |
+-------------------+------------------+------------------+---------------------+
| magic (4 bytes)   | bit_width (1 B)  | strategy (1 B)   | reserved (2 bytes)  |
| "LZW1"            | 12 (0x0C)        | 0 (Freeze)       | 0x0000              |
+-------------------+------------------+------------------+---------------------+
| original_size (8 bytes — uint64_t little-endian)                              |
+-------------------------------------------------------------------------------+
|               FLUXO DE BITS (CÓDIGOS DE 12 BITS — MSB-FIRST)                  |
| [ Código 0 ] [ Código 1 ] ... [ Código N-1 ] [ 0..4 bits de padding com 0 ]   |
+-------------------------------------------------------------------------------+
```

### Mecanismo de Término e Validação:
- **Término inequívoco:** O campo `original_size` registra a quantidade exata de bytes do arquivo original. Durante a descompressão, mantemos `remaining_bytes = header.original_size` e encerramos a leitura assim que `remaining_bytes` chega a zero, descartando automaticamente quaisquer bits de preenchimento do último byte.
- **Arquivo vazio (`0` bytes):** O compressor grava apenas os 16 bytes do cabeçalho com `original_size = 0`; ao ler `original_size == 0`, o descompressor cria um arquivo de saída vazio imediatamente.
- **Integridade do formato:** O descompressor rejeita com erro em `stderr` qualquer arquivo cujo cabeçalho tenha menos de 16 bytes, `magic != "LZW1"`, `bit_width != 12`, `strategy != 0`, `reserved != 0`, primeiro código $\ge 256$, código lido maior que `dict.size` ou fim prematuro do *bitstream*.

---

## 8. Rastro do Modo Debug (`--debug`)

Para a entrada clássica `ABABABA`, a execução com `--debug` exibe o passo a passo completo na saída padrão (`stdout`), preservando a geração do arquivo comprimido/restaurado:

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

Quando uma entrada atinge 4.096 entradas durante a execução com `--debug`, ambos os modos registram o evento de dicionário cheio:
```text
[DEBUG] Dicionario atingiu capacidade maxima (4096 entradas). Estrategia ativada: CONGELAMENTO.
```

---

## 9. Testes Automatizados e Taxas de Compressão (Seção 4)

A taxa de compressão é calculada conforme a especificação:
$$\text{Taxa de Compressão} = \frac{\text{Tamanho Comprimido}}{\text{Tamanho Original}}$$

Nossa bateria de testes ([tests/run_tests.sh](tests/run_tests.sh), acionada por `make test`) gera e valida todas as categorias da Seção 4 com verificação byte a byte (`cmp` e `md5sum`) e limite máximo de 60 segundos por operação. Ao passar a flag `-o [arquivo.txt]` (por padrão `tests/resultado_testes.txt`), o script grava toda a saída e as linhas em Markdown em arquivo texto. Abaixo estão as medições reais obtidas na execução completa (`make test OUT=tests/resultado_testes.txt`):

| Categoria               | Arquivo de Teste    | Tamanho Original | Tamanho Comprimido | Taxa (Comp / Orig)     | Tempo (Com / Desc) | Integridade (`cmp` / `md5sum`) |
| :---                    | :---                | :---:            | :---:              | :---:                  | :---:              | :---:                          |
| **Borda: Vazio**        | `vazio.txt`         | `0 B`            | `16 B`             | `N/A`                  | `0.112s / 0.121s`  | Idêntico (`cmp` + `md5sum`)    |
| **Borda: 1 Byte**       | `um_byte.txt`       | `1 B`            | `18 B`             | `18.0000` (`1800.00%`) | `0.101s / 0.100s`  | Idêntico (`cmp` + `md5sum`)    |
| **Borda: KwKwK**        | `abababa.txt`       | `7 B`            | `22 B`             | `3.1429` (`314.29%`)   | `0.115s / 0.102s`  | Idêntico (`cmp` + `md5sum`)    |
| **Borda: Repetido 8MB** | `repetido_8mb.bin`  | `8.000.000 B`    | `6.021 B`          | `0.0008` (`0.08%`)     | `0.635s / 0.396s`  | Idêntico (`cmp` + `md5sum`)    |
| **Redundante: Texto**   | `texto_grande.txt`  | `514.000 B`      | `50.572 B`         | `0.0984` (`9.84%`)     | `0.148s / 0.122s`  | Idêntico (`cmp` + `md5sum`)    |
| **Redundante: Codigo**  | `codigo_fonte.c`    | `333.621 B`      | `135.529 B`        | `0.4062` (`40.62%`)    | `0.149s / 0.124s`  | Idêntico (`cmp` + `md5sum`)    |
| **Redundante: BMP**     | `amostra.bmp`       | `1.440.054 B`    | `19.126 B`         | `0.0133` (`1.33%`)     | `0.186s / 0.136s`  | Idêntico (`cmp` + `md5sum`)    |
| **Comprimido: ZIP**     | `pacote.zip`        | `400.241 B`      | `568.233 B`        | `1.4197` (`141.97%`)   | `0.184s / 0.218s`  | Idêntico (`cmp` + `md5sum`)    |
| **Comprimido: PDF**     | `especificacao.pdf` | `72.218 B`       | `98.578 B`         | `1.3650` (`136.50%`)   | `0.098s / 0.112s`  | Idêntico (`cmp` + `md5sum`)    |
| **Alta Entropia: Bin**  | `aleatorio_1mb.bin` | `1.000.000 B`    | `1.419.942 B`      | `1.4199` (`141.99%`)   | `0.272s / 0.350s`  | Idêntico (`cmp` + `md5sum`)    |
| **Borda: Grande 20MB**  | `arquivo_20mb.bin`  | `20.000.000 B`   | `14.702.125 B`     | `0.7351` (`73.51%`)    | `3.443s / 4.064s`  | Idêntico (`cmp` + `md5sum`)    |

### Análise dos Resultados Obtidos:
1. **Arquivos com Redundância (Texto, Código-fonte, Imagem BMP):** Apresentaram reduções expressivas — de `59,38%` de economia em código-fonte C (`0.4062`) até `90,16%` em texto repetitivo (`0.0984`) e `98,67%` na imagem BMP sem compressão (`0.0133`) — confirmando a eficiência do aprendizado de padrões em 12 bits.
2. **Arquivos Já Comprimidos / Alta Entropia (ZIP, PDF, Binário aleatório):** Como dados de alta entropia possuem poucas repetições exploráveis, grande parte dos bytes de 8 bits é emitida como códigos de 12 bits, resultando em expansão controlada entre `1,365×` e `1,420×` (abaixo do teto aproximado de $1,5\times$ citado na Seção 4), mantendo 100% da integridade byte a byte.
3. **Casos de Borda e Desempenho:**
   - **Vazio (`0 B`) e 1 Byte (`1 B`):** Produzem `16 B` (apenas cabeçalho) e `18 B` (cabeçalho + 1 código de 12 bits alinhado em 2 bytes); para `ABABABA` (`7 B`), são emitidos 4 códigos (`65, 66, 256, 258`), ocupando $16 + 6 = 22\text{ B}$.
   - **Byte Único Repetido (`8 MB`):** Com `8.000.000` bytes `'A'` (`> 7.374.720 B` necessários para esgotar os 3.840 novos índices), o dicionário saturou todas as `4.096` entradas e congelou mantendo taxa de apenas **`0.0008`** (`6.021 B`).
   - **Arquivo Grande (`20 MB`):** Processado em **`3,443s` na compressão** e **`4,064s` na descompressão** (~15× abaixo do limite de 60 segundos), validando o uso da tabela hash $O(1)$, do vetor direto sem alocações no laço principal e do *buffering* de 64 KB via `setvbuf`.
