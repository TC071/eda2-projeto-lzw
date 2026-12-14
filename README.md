# Compressão de Dados — Algoritmo LZW (`lzw_tool`)

**Universidade Federal da Bahia (UFBA)**  
**Instituto de Computação (IC) — Bacharelado de Ciência da Computação (BCC)**  
**MATA54 — Algoritmos e Estruturas de Dados II (2026.2)**  
**Docente:** Prof. George Lima  
**Repositório:** https://github.com/TC071/eda2-projeto-lzw

---

## 1. Identificação da Equipe

| Nome do Componente | Matrícula | E-mail |
| :--- | :--- | :--- |
| Thales de Carvalho | 224116490 | thalesc@ufba.br |
| Vitor Renato       | 222217109 | vitorrenato@ufba.br |

---

## 2. Visão Geral e Arquitetura

Neste trabalho, projetamos e implementamos em **C11 puro (`-std=c11`)** o utilitário de linha de comando **`lzw_tool`**, capaz de comprimir e descomprimir arquivos binários e de texto sem perdas usando o algoritmo **LZW (Lempel-Ziv-Welch)**, utilizando **exclusivamente a biblioteca padrão da linguagem (`libc`)**.

Organizamos o repositório de forma modular para separar claramente responsabilidades críticas de desempenho, E/S bit a bit, validação de integridade e interface de linha de comando:

```text
eda2-projeto-lzw/
├── .gitignore                              # Exclusão de binários, objetos (.o/.d) e temporários
├── Makefile                                # Build C11 (-O3 -Wall -Wextra) e alvo automatizado de testes
├── README.md                               # Relatório técnico do projeto
├── docs/
│   ├── ARCHITECTURE.md                     # Detalhamento arquitetural dos módulos
│   └── mata54-lzw-especificacao.pdf        # Especificação oficial do trabalho (MATA54)
├── src/
│   ├── common.h                            # Constantes, LzwHeader (LE), helpers 64-bit e proteção de inode
│   ├── main.c                              # Parsing estrito e validação da interface CLI
│   ├── bitio.h / bitio.c                   # Empacotamento/leitura de bits MSB-first e validação de padding
│   ├── lzw_debug.h / lzw_debug.c           # Formatação legível do rastro --debug (escapes e truncamento)
│   ├── lzw_hash.h / lzw_hash.c             # Tabela Hash O(1) do codificador
│   ├── lzw_dict.h / lzw_dict.c             # Vetor direto O(1) do decodificador
│   ├── lzw_compress.h / lzw_compress.c     # Motor de compressão e verificação de integridade de leitura
│   └── lzw_decompress.h / lzw_decompress.c # Motor de descompressão, KwKwK e validação estrita do .lzw
└── tests/
    ├── resultado_testes.txt                # Relatório textual gerado pela bateria automatizada
    ├── run_tests.sh                        # Suíte automatizada completa (Linux / Ubuntu 24.04)
    └── run_tests.ps1                       # Suíte automatizada (Windows PowerShell)
```

---

## 3. Instruções de Compilação e Execução

### 3.1. Compilação no Ambiente de Referência
O projeto compila e executa nativamente no ambiente de referência (**Ubuntu 24.04 LTS**, **GCC 13**, padrão `-std=c11`), além de suportar Windows via MinGW/GCC.

> **Independência de Ambiente:** Tanto a compilação (`make`) quanto o executável `./lzw_tool` utilizam **exclusivamente C11 e a biblioteca padrão (`libc`)**, sem qualquer biblioteca externa e **sem depender de Python** (`python3` é utilizado apenas pelo script auxiliar opcional `make test` para geração sintética de arquivos de teste e medição de tempos).

Passo a passo completo a partir do clone do repositório:

```bash
# 1. Clona o repositório e acessa o diretório raiz do projeto
git clone https://github.com/TC071/eda2-projeto-lzw.git
cd eda2-projeto-lzw

# 2. Compila todos os módulos e gera o executável ./lzw_tool na raiz
make

# 3. (Opcional) Executa a suíte completa de testes automatizados
make test

# 4. (Opcional) Executa os testes salvando o relatório completo em texto
make test OUT=tests/resultado_testes.txt

# 5. Remove objetos (.o), dependências (.d), temporários e o executável
make clean
```

O `Makefile` utiliza `-Wall -Wextra -O3 -std=c11 -I./src -MMD -MP`, garantindo rastreamento automático de cabeçalhos e compilação limpa com zero *warnings* (inclusive sob `-Wpedantic -Wshadow`).

### 3.2. Sintaxe e Parâmetros da CLI
O executável segue estritamente a sintaxe definida na Seção 2 da especificação:

```bash
./lzw_tool [--debug] <MODO> <arquivo_entrada> <arquivo_saida>
```

| Parâmetro | Obrigatoriedade | Descrição |
| :--- | :---: | :--- |
| `--com` | `<MODO>` obrigatório (um dos dois) | Comprime `arquivo_entrada` e grava em `arquivo_saida` de forma silenciosa. |
| `--desc` | `<MODO>` obrigatório (um dos dois) | Descomprime `arquivo_entrada` (`.lzw`) restaurando exatamente `arquivo_saida`. |
| `--debug` | Opcional (deve preceder `<MODO>`) | Executa a operação normalmente e imprime o rastro passo a passo em `stdout`. |

#### Exemplos de Execução:
```bash
# Compressão e descompressão silenciosas
./lzw_tool --com dados.txt dados.lzw
./lzw_tool --desc dados.lzw dados_restaurado.txt

# Compressão e descompressão com rastreamento passo a passo (--debug)
./lzw_tool --debug --com teste.txt teste.lzw
./lzw_tool --debug --desc teste.lzw teste_restaurado.txt
```

> **Tratamento de Erros e Robustez:** Qualquer invocação com quantidade inválida de argumentos, `--debug` após o modo, flag desconhecida, arquivo de entrada inexistente, diretório passado como entrada, caminhos de entrada e saída apontando para o mesmo arquivo físico (`st_dev`/`st_ino`, links ou caminhos equivalentes como `./arquivo`) ou arquivo `.lzw` malformado/adulterado imprime mensagem diagnóstica em `stderr`, remove eventuais saídas parciais e encerra com código de retorno `1`.

---

## 4. Versão Implementada e Manipulação de Bits

- **Versão adotada:** **Versão básica com códigos de largura fixa de 12 bits**.
- **Espaço de códigos (`0` a `4095`):**
  - `0` a `255` (`LZW_ROOT_CODES`): todas as 256 raízes de 1 byte (`0x00` a `0xFF`) pré-carregadas inicialmente;
  - `256` a `4095`: `3.840` entradas compostas aprendidas dinamicamente, totalizando $2^{12} = 4096$ códigos.
- **Ordem dos bits (`MSB-first`):** Implementamos `BitWriter` e `BitReader` em `src/bitio.c` sobre um acumulador de 64 bits (`uint64_t bit_buffer`), escrevendo e lendo sempre a partir do **bit mais significativo (MSB-first)** por meio de deslocamentos lógicos (`<<`, `>>`) e máscaras (`&`, `|`).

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

- **Chave injetiva de 20 bits:** Como `prefix` cabe em 12 bits (`0..4095`) e `suffix` em 8 bits (`0..255`), a chave ocupa apenas 20 bits dentro de um `uint32_t`, sem ambiguidade entre pares distintos e sem jamais colidir com a sentinela de posição vazia `LZW_HASH_EMPTY_KEY = 0xFFFFFFFF`.
- **Organização dos nós (`LzwHashEntry`):** Cada posição armazena `{ uint32_t key; uint16_t code; uint16_t pad; }` (8 bytes naturalmente alinhados) em um vetor contíguo de tamanho primo **`16.381`**.
- **Fator de carga ($\alpha$):** Inserimos no máximo `3.840` entradas compostas (`256..4095`), mantendo $\alpha \le \frac{3840}{16381} \approx 0,234 < 0,25$.
- **Função de dispersão:** Multiplicação de Knuth (*Fibonacci Hashing*) seguida de módulo primo, dada por $h(\text{key}) = (\text{key} \times 2654435761) \bmod 16381$.
- **Tratamento de colisões:** **Sondagem linear** ($\text{idx} = (\text{idx} + 1) \bmod 16381$). Como nunca há remoções durante o ciclo de compressão, não ocorrem *tombstones*, e a contiguidade em memória maximiza acertos na cache L1 da CPU (superando Tries ou listas encadeadas baseadas em ponteiros e `malloc` por nó).

### 5.2. Decodificador — Vetor Direto e Caso Especial `KwKwK`
Como os códigos compostos são gerados em ordem estritamente sequencial (`256, 257, ...`), o decodificador indexa diretamente um vetor estático `entries[4096]`:

```c
typedef struct {
    uint16_t prefix;    /* Código pai ou LZW_INVALID_CODE (0xFFFF) para 0..255 */
    uint8_t suffix;     /* Último byte da sequência */
    uint8_t first_char; /* Cache O(1) do primeiro byte da sequência */
} LzwDictEntry;
```

- **Reconstrução sem alocação dinâmica:** Para decodificar um código, percorremos os ponteiros `prefix` até uma raiz usando uma pilha local de `4.096` bytes (`stack[LZW_MAX_CODES]`). Como a maior sequência possível em um dicionário de 4.096 entradas tem comprimento $1 + 3840 = 3841 < 4096$, a pilha nunca estoura.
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

Cada arquivo `.lzw` começa com um **cabeçalho binário fixo de 16 bytes**, serializado e desserializado byte a byte em ordem **little-endian** (`lzw_header_write` / `lzw_header_read` em `src/common.h`), seguido pelo fluxo contínuo de códigos de 12 bits:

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
| [ Código 0 ] [ Código 1 ] ... [ Código N-1 ] [ 0 ou 4 bits de padding = 0 ]   |
+-------------------------------------------------------------------------------+
```

### 7.1. Especificação de Bytes para Interoperabilidade

| Offset (Bytes) | Campo | Tipo / Codificação | Tamanho | Valor Esperado / Descrição |
| :---: | :--- | :--- | :---: | :--- |
| `0..3` | `magic` | `char[4]` (ASCII bruto, sem `'\0'`) | `4 B` | `"LZW1"` (`0x4C 0x5A 0x57 0x31`) |
| `4` | `bit_width` | `uint8_t` | `1 B` | `12` (`0x0C`) — largura fixa dos códigos |
| `5` | `strategy` | `uint8_t` | `1 B` | `0` (`0x00`) — `LZW_STRATEGY_FREEZE` |
| `6..7` | `reserved` | `uint16_t` little-endian | `2 B` | `0` (`0x00 0x00`) — reservado para alinhamento/extensões |
| `8..15` | `original_size` | `uint64_t` little-endian | `8 B` | Tamanho exato da entrada original em bytes (`0` para arquivo vazio) |
| `16..fim` | `bitstream` | Códigos de 12 bits `MSB-first` | $\lceil N_{\text{códigos}} \times 12 / 8 \rceil\text{ B}$ | Fluxo de $N_{\text{códigos}}$ códigos (`0 B` se `original_size == 0`) |

### 7.2. Tamanho do Payload, Padding e Regras de Validação
- **Fórmula de tamanho e *padding*:** Se o codificador emite $N_{\text{códigos}}$ códigos de 12 bits, o *payload* após o cabeçalho ocupa exatamente $\lceil N_{\text{códigos}} \times 12 / 8 \rceil$ bytes. Quando $N_{\text{códigos}}$ é par, o fluxo fecha em limite exato de byte (`0` bits de *padding*); quando $N_{\text{códigos}}$ é ímpar, os **`4` bits menos significativos do último byte são obrigatoriamente `0`**. Para `original_size == 0`, $N_{\text{códigos}} = 0$ e o arquivo `.lzw` possui exatamente `16` bytes.
- **Condições estritas de rejeição de arquivo malformado (`exit 1` + mensagem em `stderr`):**
  1. Cabeçalho ausente ou truncado (`< 16` bytes), ou com `magic != "LZW1"`, `bit_width != 12`, `strategy != 0` ou `reserved != 0`;
  2. Primeiro código inválido (`first_code >= 256`);
  3. Código fora da faixa ativa do dicionário (`new_code > dict.size`);
  4. Fim prematuro do fluxo comprimido (`EOF`) antes de restaurar `original_size` bytes;
  5. Inconsistência de comprimento em que a sequência decodificada excede os bytes restantes declarados (`seq_len > remaining_bytes`);
  6. Bits residuais de *padding* não-zero no último byte do *bitstream*;
  7. Bytes excedentes (*trailing bytes*) após o fim do *bitstream* (inclusive qualquer byte após o cabeçalho de 16 bytes quando `original_size == 0`).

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

Caracteres de controle comuns (`'\n'`, `'\t'`, `'\r'`) são formatados de modo consistente tanto nos bytes isolados quanto nas *strings*, sequências longas recebem indicação explícita de truncamento (`..."`), e o evento de saturação das `4.096` entradas é registrado nos dois modos:

```text
[DEBUG] Dicionario atingiu capacidade maxima (4096 entradas). Estrategia ativada: CONGELAMENTO.
```

---

## 9. Testes Automatizados e Taxas de Compressão (Seção 4)

A taxa de compressão é calculada conforme a especificação:

$$\text{Taxa de Compressão} = \frac{\text{Tamanho Comprimido}}{\text{Tamanho Original}}$$

Nossa bateria de testes (`tests/run_tests.sh`, acionada por `make test`) gera e valida todas as categorias da Seção 4 com verificação byte a byte (`cmp` e `md5sum`) e limite máximo de 60 segundos por operação. Ao passar `-o [arquivo.txt]` (ou `make test OUT=tests/resultado_testes.txt`), o script grava toda a saída e as linhas formatadas em Markdown em arquivo texto. Abaixo estão as medições reais obtidas na execução completa:

| Categoria               | Arquivo de Teste    | Tamanho Original | Tamanho Comprimido | Taxa (Comp / Orig)     | Tempo (Com / Desc) | Integridade (`cmp` / `md5sum`) |
| :---                    | :---                | :---:            | :---:              | :---:                  | :---:              | :---:                          |
| **Borda: Vazio**        | `vazio.txt`         | `0 B`            | `16 B`             | `N/A`                  | `0.024s / 0.027s`  | Idêntico (`cmp` + `md5sum`)    |
| **Borda: 1 Byte**       | `um_byte.txt`       | `1 B`            | `18 B`             | `18.0000` (`1800.00%`) | `0.032s / 0.030s`  | Idêntico (`cmp` + `md5sum`)    |
| **Borda: KwKwK**        | `abababa.txt`       | `7 B`            | `22 B`             | `3.1429` (`314.29%`)   | `0.025s / 0.025s`  | Idêntico (`cmp` + `md5sum`)    |
| **Borda: Repetido 8MB** | `repetido_8mb.bin`  | `8.000.000 B`    | `6.021 B`          | `0.0008` (`0.08%`)     | `0.183s / 0.062s`  | Idêntico (`cmp` + `md5sum`)    |
| **Redundante: Texto**   | `texto_grande.txt`  | `514.000 B`      | `50.572 B`         | `0.0984` (`9.84%`)     | `0.040s / 0.041s`  | Idêntico (`cmp` + `md5sum`)    |
| **Redundante: Codigo**  | `codigo_fonte.c`    | `334.048 B`      | `145.120 B`        | `0.4344` (`43.44%`)    | `0.035s / 0.031s`  | Idêntico (`cmp` + `md5sum`)    |
| **Redundante: BMP**     | `amostra.bmp`       | `1.440.054 B`    | `19.126 B`         | `0.0133` (`1.33%`)     | `0.054s / 0.034s`  | Idêntico (`cmp` + `md5sum`)    |
| **Comprimido: JPG**     | `foto_teste.jpg`    | `44.587 B`       | `62.121 B`         | `1.3933` (`139.33%`)   | `0.032s / 0.030s`  | Idêntico (`cmp` + `md5sum`)    |
| **Comprimido: ZIP**     | `pacote.zip`        | `400.241 B`      | `568.239 B`        | `1.4197` (`141.97%`)   | `0.046s / 0.053s`  | Idêntico (`cmp` + `md5sum`)    |
| **Comprimido: PDF**     | `especificacao.pdf` | `72.218 B`       | `98.578 B`         | `1.3650` (`136.50%`)   | `0.036s / 0.041s`  | Idêntico (`cmp` + `md5sum`)    |
| **Alta Entropia: Bin**  | `aleatorio_1mb.bin` | `1.000.000 B`    | `1.419.942 B`      | `1.4199` (`141.99%`)   | `0.073s / 0.097s`  | Idêntico (`cmp` + `md5sum`)    |
| **Borda: Grande 20MB**  | `arquivo_20mb.bin`  | `20.000.000 B`   | `14.702.125 B`     | `0.7351` (`73.51%`)    | `0.626s / 0.918s`  | Idêntico (`cmp` + `md5sum`)    |

### Análise dos Resultados Obtidos:
1. **Arquivos com Redundância (Texto, Código-fonte, Imagem BMP):** Apresentaram reduções expressivas — de `56,56%` de economia em código-fonte C (`0.4344`) até `90,16%` em texto repetitivo (`0.0984`) e `98,67%` na imagem BMP sem compressão (`0.0133`) — confirmando a eficiência do aprendizado de padrões em 12 bits.
2. **Arquivos Já Comprimidos / Alta Entropia (JPG, ZIP, PDF, Binário aleatório):** Como dados já comprimidos ou pseudoaleatórios possuem alta entropia e poucas repetições exploráveis, grande parte dos bytes de 8 bits é emitida como códigos de 12 bits, resultando em expansão controlada entre `1,365×` e `1,420×` (abaixo do teto aproximado de $1,5\times$ citado na Seção 4), mantendo 100% da integridade byte a byte.
3. **Casos de Borda e Desempenho:**
   - **Vazio (`0 B`), 1 Byte (`1 B`) e `ABABABA` (`7 B`):** Produzem exatamente `16 B` (somente cabeçalho), `18 B` (cabeçalho + 1 código de 12 bits alinhado em 2 bytes) e `22 B` (cabeçalho + 4 códigos `65, 66, 256, 258` ocupando 6 bytes).
   - **Byte Único Repetido (`8 MB`):** Com `8.000.000` bytes `'A'` (acima dos $\sum_{k=1}^{3840} k = 7.374.720$ bytes necessários para esgotar os 3.840 novos índices com um único símbolo), o dicionário saturou todas as `4.096` entradas e congelou mantendo taxa de apenas **`0.0008`** (`6.021 B`).
   - **Arquivo Grande (`20 MB`):** Possui volume equivalente a múltiplos preenchimentos de um dicionário de 12 bits, validando a estabilidade, a taxa de compressão (`0.7351`) e o tempo de execução (**`0,626s` na compressão** e **`0,918s` na descompressão**, muito abaixo do limite de 60 segundos) operando sob a estratégia de **Congelamento (`FREEZE`)** após a saturação das `4.096` entradas.
