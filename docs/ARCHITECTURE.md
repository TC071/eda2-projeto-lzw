# Arquitetura e Plano de Módulos - `lzw_tool`

## 1. Visão Geral e Filosofia de Projeto

O projeto `lzw_tool` foi concebido para atender à especificação do trabalho prático de **MATA54 - Algoritmos e Estruturas de Dados II (UFBA 2026.2)**.

### Filosofia: Performance em C vs. Abstração em C++
O algoritmo LZW manipula fluxos contínuos de bytes, bitwise packing e constantes buscas em dicionário. Para garantir a meta de processar arquivos de até **20 MB em menos de 60 segundos**:
1. **Núcleo em C puro (C11)**:
   - Utilizado em todos os caminhos críticos: manipulação de bits (`bitio`), tabela hash com sondagem linear (`lzw_hash`), vetor de indexação direta (`lzw_dict`) e os laços de compressão/descompressão.
   - **Vantagens**: zero indireção desnecessária de ponteiros, alocação estática ou única na inicialização (zero chamadas de `malloc` por byte), aproveitamento total das linhas de cache L1/L2 da CPU e ausência de overhead de runtimes (como vtables ou RTTI).
2. **Interoperabilidade com C++ (C++17)**:
   - Todos os cabeçalhos exportam guardas `extern "C"`, permitindo que módulos mais extensos, frameworks de teste ou utilitários futuros de benchmarking/análise possam ser escritos em C++ moderno (`std::vector`, `std::chrono`, `std::filesystem`) sem afetar a performance do motor C.

---

## 2. Diagrama de Arquitetura do Sistema

```mermaid
flowchart TD
    CLI["CLI / main.c<br/>(Parsing de flags, --debug, --com, --desc)"] --> COMP["Compressor<br/>lzw_compress.c"]
    CLI --> DECOMP["Descompressor<br/>lzw_decompress.c"]

    subgraph "Compressão"
        COMP --> HASH["Tabela Hash<br/>lzw_hash.c<br/>Chave: (prefix, suffix) O(1)"]
        COMP --> BWRITE["BitWriter<br/>bitio.c<br/>MSB-First Bit Packing"]
    end

    subgraph "Descompressão"
        DECOMP --> BREAD["BitReader<br/>bitio.c<br/>MSB-First Bit Unpacking"]
        DECOMP --> DICT["Vetor Direto<br/>lzw_dict.c<br/>Indexação O(1) + Cache first_char"]
    end

    subgraph "Compartilhado"
        DEBUG["Formatador Debug<br/>lzw_debug.c"]
        FUTIL["Identidade de Arquivos<br/>fileutil.c"]
        HDR["Serialização Header LE<br/>common.h"]
    end

    COMP --> DEBUG
    DECOMP --> DEBUG
    COMP --> FUTIL
    DECOMP --> FUTIL
    COMP --> HDR
    DECOMP --> HDR
    COMP --> OUT_LZW[("Arquivo .lzw<br/>(Header + Bitstream)")]
    OUT_LZW --> DECOMP
```

---

## 3. Especificação dos Módulos

### 3.1. Módulo Comum (`src/common.h`)
- **Responsabilidade**: Centraliza constantes globais, tipos de dados, enums e a definição do cabeçalho binário do arquivo.
- **Definições-chave**:
  - `LZW_MAGIC`: Identificador de 4 bytes `"LZW1"`.
  - `LZW_HEADER_SIZE`: 16 bytes (`lzw_header_write` / `lzw_header_read` serializam explicitamente em little-endian, com `_Static_assert` em C11).
  - `LZW_IO_BUFFER_SIZE`: Buffer de E/S de 64 KB aplicado via `setvbuf` para acelerar operações em arquivos de até 20 MB.
  - `LZW_DEFAULT_BITS`: Largura fixa de 12 bits.
  - `LZW_MAX_CODES`: $2^{12} = 4096$ códigos máximos.
  - `LZW_ROOT_CODES`: 256 códigos base (bytes isolados `0x00` a `0xFF`).
  - `LzwHeader`: Estrutura empacotada de 16 bytes:
    ```c
    #pragma pack(push, 1)
    typedef struct {
        char magic[4];           // "LZW1"
        uint8_t bit_width;       // 12
        uint8_t strategy;        // 0 = Freeze (1 = reservado)
        uint16_t reserved;       // 0
        uint64_t original_size;  // Tamanho original em bytes
    } LzwHeader;
    #pragma pack(pop)
    ```

### 3.2. Módulo de Debug (`src/lzw_debug.h` / `src/lzw_debug.c`)
- **Responsabilidade**: Centralizar a formatação legível de bytes e sequências escapadas utilizadas pelo modo `--debug` tanto na compressão quanto na descompressão, evitando duplicação de código.

### 3.3. Módulo de E/S de Bits (`src/bitio.h` / `src/bitio.c`)
- **Responsabilidade**: Empacotar e desempacotar códigos arbitrários de $N$ bits (12 bits) em pacotes de bytes (8 bits), seguindo a convenção **MSB-first** (Most Significant Bit first).
- **BitWriter**:
  - Mantém um acumulador `uint64_t bit_buffer` e contador `num_bits`.
  - A cada inserção: `bit_buffer = (bit_buffer << width) | code`.
  - Descarrega bytes de 8 em 8 bits (`shift = num_bits - 8`).
  - `bit_writer_flush`: Caso sobrem bits residuais no encerramento, alinha à esquerda (padding com zeros) e emite o byte final.
- **BitReader**:
  - Lê bytes do arquivo conforme necessário para garantir ao menos `bit_width` no buffer.
  - Extrai os bits mais significativos e avança o contador.

### 3.4. Tabela Hash do Codificador (`src/lzw_hash.h` / `src/lzw_hash.c`)
- **Responsabilidade**: Permitir que o codificador consulte se a sequência $(prefixo, sufixo)$ já existe no dicionário em tempo $O(1)$ esperado.
- **Design de Alta Performance**:
  - **Chave combinada**: `uint32_t key = ((uint32_t)prefix << 8) | (uint8_t)suffix;`
  - **Capacidade**: 16.381 entradas (número primo).
  - **Fator de carga**: Para 4.096 códigos, $\alpha = 4096 / 16381 \approx 0.25$. Com $\alpha \le 0.25$, quase não ocorrem colisões.
  - **Função Hash**: Fibonacci Hashing (multiplicador de Knuth $2654435761$).
  - **Tratamento de Colisão**: Sondagem Linear (Linear Probing), maximizando o reuso da linha de cache da CPU.
  - **Identificação de Vazio**: `LZW_HASH_EMPTY_KEY = 0xFFFFFFFFU` (elimina campos extras de status).

### 3.5. Dicionário do Decodificador (`src/lzw_dict.h` / `src/lzw_dict.c`)
- **Responsabilidade**: Mapear códigos numéricos sequenciais para as sequências de bytes originais em tempo $O(1)$ estrito.
- **Design Estruturado**:
  - Vetor estático contíguo de 4.096 entradas:
    ```c
    typedef struct {
        uint16_t prefix;    // Código pai ou LZW_INVALID_CODE
        uint8_t suffix;     // Byte sufixo
        uint8_t first_char; // Cache O(1) do primeiro caractere da string
    } LzwDictEntry;
    ```
  - **Cache de `first_char`**: Cada nó armazena o primeiro caractere da sua sequência (`dict[new].first_char = dict[prefix].first_char`). Isso permite resolver o caso especial **KwKwK** instantaneamente em $O(1)$.
  - **Reconstrução de Strings**: Utiliza uma pilha local de 4.096 bytes para reconstruir a cadeia de prefixos em ordem direta sem alocação dinâmica.

### 3.6. Motor de Compressão (`src/lzw_compress.h` / `src/lzw_compress.c`)
- **Responsabilidade**: Coordenar a leitura do arquivo, emissão do cabeçalho, execução do algoritmo LZW e geração da saída bit a bit.
- **Tratamento de Casos de Borda**:
  - Arquivo vazio (0 bytes): grava o cabeçalho com `original_size = 0` e encerra sem erros.
- **Estratégia de Dicionário Cheio (Congelamento)**:
  - Quando `next_code == LZW_MAX_CODES` (4096), novas entradas deixam de ser adicionadas. O codificador continua comprimindo usando apenas os códigos já mapeados.
- **Suporte ao Modo `--debug`**:
  - Reconstrói a representação textual das strings e imprime passo a passo no formato estipulado pela especificação.

### 3.7. Motor de Descompressão (`src/lzw_decompress.h` / `src/lzw_decompress.c`)
- **Responsabilidade**: Validar cabeçalho (`magic`, `bit_width == 12`, `strategy == LZW_STRATEGY_FREEZE`, `reserved == 0`), decodificar códigos do bitstream e restaurar o conteúdo exato do arquivo original.
- **Resolução do Caso KwKwK**:
  - Se o código lido `new_code == dict.size`: obtém `char_k = lzw_dict_get_first_char(&dict, old_code)` em $O(1)$, reconstrói `old_code` e concatena `char_k`.
- **Descarte Preciso de Padding**:
  - Controlado pelo contador `remaining_bytes` derivado de `header.original_size`. Ao atingir 0 bytes restantes, a descompressão é finalizada, descartando automaticamente bits extras do último byte.

### 3.8. Interface CLI (`src/main.c`)
- **Responsabilidade**: Validação estrita dos argumentos via `LzwConfig`, garantia de que `--debug` preceda o modo, suporte aos modos `--com` (aliases `-c`, `--c`) e `--desc` (aliases `-d`, `--d`), e direcionamento de mensagens de erro para `stderr` com retorno `1`.

### 3.9. Identidade de Arquivos e Diretórios (`src/fileutil.h` / `src/fileutil.c`)
- **Responsabilidade**:
  - `lzw_is_directory(path)` detecta diretórios de forma portável (`stat` + `S_ISDIR` em POSIX; `GetFileAttributesA` no Windows), garantindo rejeição imediata em qualquer sistema de arquivos.
  - `lzw_same_file(a, b)` informa se dois caminhos apontam para o **mesmo arquivo físico**, impedindo que a abertura da saída com `"wb"` trunque a entrada antes da leitura.
- **Por que não `strcmp`**: `a.txt`, `./a.txt`, `dir/../a.txt`, `A.TXT` (Windows), links simbólicos e *hard links* referem-se ao mesmo arquivo com textos diferentes.
- **Implementação portável** (selecionada em tempo de compilação por `#if defined(_WIN32)`):
  - **POSIX (Ubuntu)**: `stat()` em ambos os caminhos e comparação de `(st_dev, st_ino)`; `_POSIX_C_SOURCE 200809L` é definido no início do arquivo para expor `stat()` sob `-std=c11`.
  - **Windows (MinGW)**: `CreateFileA` (apenas atributos) + `GetFileInformationByHandle()` e comparação de `(dwVolumeSerialNumber, nFileIndexHigh, nFileIndexLow)`; se algum arquivo não puder ser consultado, recorre à comparação de `GetFullPathNameA` sem distinção de maiúsculas.
  - Se algum caminho não existir (ex.: saída ainda não criada), retorna `false`.

---

## 4. Estratégia de Testes e Validação

O projeto conta com scripts automatizados (`tests/run_tests.sh` para Linux e `tests/run_tests.ps1` para Windows):
1. **Integridade Byte a Byte**: Comparações rigorosas via `cmp -s` e `md5sum` / `SHA-256`.
2. **Cobertura de Categorias e Casos de Borda**:
   - Arquivo vazio (0 bytes) e arquivo de 1 byte.
   - Padrão patológico com caso KwKwK recorrente (`ABABABA`).
   - Byte único repetido com **8 MB** (`> 7.374.720` bytes) para realmente saturar as 4.096 entradas e ativar o congelamento do dicionário.
   - Arquivos redundantes (texto, código-fonte, BMP), comprimidos/alta entropia (ZIP, PDF, binário aleatório) e arquivo de 20 MB com verificação do limite de 60 segundos.
3. **Validação de CLI, `--debug` e Arquivos Malformados**: Parâmetros incorretos, diretórios, entradas iguais às saídas (inclusive via caminhos equivalentes, links simbólicos e *hard links*), arquivos `.lzw` corrompidos e verificação do rastro de `--debug`.

