# Arquitetura e Plano de Módulos - `lzw_tool`

## 1. Visão Geral e Filosofia de Projeto

O projeto `lzw_tool` foi concebido para atender integralmente à especificação do trabalho prático de **MATA54 - Algoritmos e Estruturas de Dados II (UFBA 2026.2)**.

### Filosofia: Performance em C11 Estrito e Interoperabilidade
O algoritmo LZW manipula fluxos contínuos de bytes, empacotamento *bitwise* e constantes buscas em dicionário. Para processar arquivos de até **20 MB muito abaixo do limite de 60 segundos**:
1. **Núcleo em C puro (C11 estrito, apenas `libc`)**:
   - Utilizado em todos os caminhos críticos: manipulação de bits (`bitio`), tabela hash com sondagem linear (`lzw_hash`), vetor de indexação direta (`lzw_dict`), formatação de depuração (`lzw_debug`) e laços de compressão/descompressão.
   - **Vantagens**: zero indireção desnecessária de ponteiros, alocação estática ou única na inicialização (zero chamadas de `malloc` por byte), aproveitamento das linhas de cache L1/L2 da CPU, *buffering* de E/S de 64 KB (`setvbuf`) e zero dependências externas.
2. **Interoperabilidade com C++ (C++17)**:
   - Todos os cabeçalhos exportam guardas `extern "C"`, permitindo integração direta com utilitários futuros em C++ sem afetar a performance do motor C11.

---

## 2. Diagrama de Arquitetura do Sistema

```mermaid
flowchart TD
    CLI["CLI / main.c<br/>(Parsing estrito: --debug, --com, --desc)"] --> COMP["Compressor<br/>lzw_compress.c"]
    CLI --> DECOMP["Descompressor<br/>lzw_decompress.c"]

    subgraph "Compressão"
        COMP --> HASH["Tabela Hash<br/>lzw_hash.c<br/>Chave: (prefix, suffix) O(1)"]
        COMP --> BWRITE["BitWriter<br/>bitio.c<br/>MSB-First Bit Packing"]
    end

    subgraph "Descompressão"
        DECOMP --> BREAD["BitReader<br/>bitio.c<br/>MSB-First Unpacking + Validação Padding"]
        DECOMP --> DICT["Vetor Direto<br/>lzw_dict.c<br/>Indexação O(1) + Cache first_char"]
    end

    subgraph "Compartilhado"
        DEBUG["Formatador Debug<br/>lzw_debug.c"]
        HDR["Header LE + Helpers 64-bit / Inode<br/>common.h"]
    end

    COMP --> DEBUG
    DECOMP --> DEBUG
    COMP --> HDR
    DECOMP --> HDR
    COMP --> OUT_LZW[("Arquivo .lzw<br/>(Header 16B + Bitstream)")]
    OUT_LZW --> DECOMP
```

---

## 3. Especificação dos Módulos

### 3.1. Módulo Comum (`src/common.h`)
- **Responsabilidade**: Centraliza constantes globais, tipos, serialização little-endian do cabeçalho e utilitários portáveis de sistema de arquivos.
- **Definições-chave**:
  - `LZW_MAGIC`: Identificador de 4 bytes `"LZW1"` (`0x4C 0x5A 0x57 0x31`).
  - `LZW_HEADER_SIZE`: 16 bytes (`lzw_header_write` / `lzw_header_read` serializam byte a byte em little-endian, com `_Static_assert(sizeof(LzwHeader) == 16, ...)` em C11 puro, sem pragmas não-padrão).
  - `LZW_IO_BUFFER_SIZE`: Buffer de E/S de 64 KB aplicado via `setvbuf`.
  - `lzw_paths_are_same`: Detecta se `input_path` e `output_path` referenciam o mesmo arquivo físico (`strcmp`, `stat` com `st_dev`/`st_ino` em sistemas POSIX, ou `_fullpath` no Windows) antes de abrir a saída com `"wb"`.
  - `lzw_get_file_size`: Obtém o tamanho do arquivo em 64 bits (`fseeko`/`ftello` em POSIX, `_fseeki64`/`_ftelli64` no Windows, fallback padrão C).
  - `LzwHeader`: Estrutura naturalmente alinhada de 16 bytes:
    ```c
    typedef struct {
        char magic[4];           /* "LZW1" (offset 0..3) */
        uint8_t bit_width;       /* 12 (offset 4) */
        uint8_t strategy;        /* 0 = Freeze (offset 5) */
        uint16_t reserved;       /* 0 (offset 6..7) */
        uint64_t original_size;  /* Tamanho original em bytes (offset 8..15) */
    } LzwHeader;
    ```

### 3.2. Módulo de Debug (`src/lzw_debug.h` / `src/lzw_debug.c`)
- **Responsabilidade**: Centralizar a formatação legível de bytes (`'\n'`, `'\t'`, `'\r'`, imprimíveis e `\xHH`) e de sequências com indicação explícita de truncamento (`..."`) quando excedem o buffer de exibição do modo `--debug`.

### 3.3. Módulo de E/S de Bits (`src/bitio.h` / `src/bitio.c`)
- **Responsabilidade**: Empacotar e desempacotar códigos de 12 bits em bytes (8 bits) na convenção **MSB-first**.
- **BitWriter**:
  - Acumulador `uint64_t bit_buffer` e contador `num_bits`.
  - `bit_writer_write`: insere `bit_width` bits no topo lógico e descarrega bytes completos.
  - `bit_writer_flush`: alinha bits residuais à esquerda preenchendo os bits menos significativos com `0`.
- **BitReader**:
  - `bit_reader_read`: alimenta o acumulador sob demanda e extrai códigos de `bit_width` bits.
  - `bit_reader_validate_padding`: verifica ao término da descompressão se todos os `0` ou `4` bits residuais de *padding* no último byte lido são iguais a `0`.

### 3.4. Tabela Hash do Codificador (`src/lzw_hash.h` / `src/lzw_hash.c`)
- **Responsabilidade**: Consultar o par `(prefixo, sufixo)` no dicionário em tempo $O(1)$ esperado.
- **Design**:
  - **Chave combinada**: `uint32_t key = ((uint32_t)prefix << 8) | (uint32_t)suffix;`
  - **Capacidade**: `16.381` entradas (primo), mantendo fator de carga $\alpha \le 3840 / 16381 \approx 0,234 < 0,25$.
  - **Dispersão e Colisão**: Fibonacci Hashing (`2654435761ULL`) com sondagem linear e sentinela `LZW_HASH_EMPTY_KEY = 0xFFFFFFFFU`.

### 3.5. Dicionário do Decodificador (`src/lzw_dict.h` / `src/lzw_dict.c`)
- **Responsabilidade**: Mapear códigos sequenciais (`0..4095`) para sequências de bytes em tempo $O(1)$ estrito.
- **Design**:
  - Vetor estático contíguo `LzwDictEntry entries[4096]` contendo `{ prefix, suffix, first_char }`.
  - Cache `first_char` em cada entrada para resolução $O(1)$ do caso especial **KwKwK**, e pilha local de `4.096` bytes para reconstrução sem alocação dinâmica.

### 3.6. Motor de Compressão (`src/lzw_compress.h` / `src/lzw_compress.c`)
- **Responsabilidade**: Validar caminhos/inodes, medir `original_size` em 64 bits, gravar cabeçalho, executar a codificação LZW com congelamento em `4.096` entradas e verificar `bytes_read == original_size` e `ferror(in)` antes de concluir.

### 3.7. Motor de Descompressão (`src/lzw_decompress.h` / `src/lzw_decompress.c`)
- **Responsabilidade**: Validar cabeçalho (`magic`, `bit_width == 12`, `strategy == LZW_STRATEGY_FREEZE`, `reserved == 0`), resolver códigos normais e o caso `KwKwK`, e rejeitar qualquer inconsistência (`first_code >= 256`, `new_code > dict.size`, EOF prematuro, `seq_len > remaining_bytes`, bits de *padding* não-zero ou *trailing bytes* após o fim do fluxo), removendo `output_path` parcial em caso de falha.

### 3.8. Interface CLI (`src/main.c`)
- **Responsabilidade**: Validação estrita dos argumentos via `LzwConfig` conforme a Seção 2 da especificação: aceita exclusivamente `--com` e `--desc`, exige que `--debug` (quando presente) preceda `<MODO>`, e reporta qualquer erro em `stderr` com código de retorno `1`.

---

## 4. Estratégia de Testes e Validação

Os scripts automatizados (`tests/run_tests.sh` no Linux e `tests/run_tests.ps1` no Windows) cobrem:
1. **Integridade Byte a Byte**: Comparações via `cmp -s` e `md5sum` / `SHA-256`.
2. **Cobertura Completa da Seção 4**:
   - Casos de borda: arquivo vazio (`0 B`), `1 B`, padrão `KwKwK` (`ABABABA`), byte único repetido com **`8 MB`** (`> 7.374.720 B` para saturar todas as `4.096` entradas) e arquivo grande de **`20 MB`** operando em regime congelado muito abaixo do limite de 60 segundos.
   - Arquivos com redundância: texto, código-fonte C e imagem **BMP** sem compressão.
   - Arquivos já comprimidos / alta entropia: **JPG** (gerado sem dependências externas), **PDF**, **ZIP** e binário pseudoaleatório.
3. **Blindagem de CLI, Inode e Arquivos Malformados**: Rejeição de flags não especificadas (`-c`, `-d`, `--com --debug`), proteção contra truncamento do próprio arquivo de entrada via `./`, verificação do rastro `--debug` (escapes, truncamento `..."` e evento `CONGELAMENTO`) e 12 variações de arquivos `.lzw` corrompidos/adulterados.
