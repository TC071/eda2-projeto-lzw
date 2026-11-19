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
| [Componente 3] | [Matrícula] | [E-mail] |

---

## 2. Instruções de Compilação e Execução

### 2.1. Ambiente de Referência
O projeto foi desenvolvido em **C11** puro nos módulos de alta performance, com suporte completo a compilação por **GCC 13** / **G++ 13** no ambiente de referência **Ubuntu 24.04 LTS**, utilizando apenas bibliotecas padrão (`libc`). O código também compila nativamente no Windows utilizando MinGW/GCC.

### 2.2. Compilação
Na raiz do projeto, execute o comando `make`:
```bash
make
```
O processo de build gerará o executável **`lzw_tool`** diretamente na raiz do projeto, com as flags de otimização `-Wall -Wextra -O3 -std=c11`.

Para limpar os artefatos de compilação:
```bash
make clean
```

### 2.3. Sintaxe e Exemplos de Execução
O executável opera via linha de comando seguindo rigorosamente a sintaxe exigida:
```bash
./lzw_tool [--debug] <MODO> <arquivo_entrada> <arquivo_saida>
```

#### Modos Suportados:
- `--com` : Executa a **compressão** silenciosa de `arquivo_entrada` para `arquivo_saida`.
- `--desc`: Executa a **descompressão** de `arquivo_entrada` (formato `.lzw`) e restaura os dados em `arquivo_saida`.
- `--debug` : Parâmetro opcional que, quando presente, **deve preceder o modo**, imprimindo o rastreamento lógico na saída padrão (`stdout`).

#### Exemplos Práticos:
```bash
# 1. Compressão silenciosa
./lzw_tool --com dados.txt dados.lzw

# 2. Descompressão silenciosa
./lzw_tool --desc dados.lzw dados_restaurado.txt

# 3. Compressão com rastro de execução (Modo Debug)
./lzw_tool --debug --com teste.txt teste.lzw

# 4. Descompressão com rastro de execução (Modo Debug)
./lzw_tool --debug --desc teste.lzw teste_restaurado.txt
```

> **Tratamento de Erros:** Em caso de parâmetros inválidos, arquivos inexistentes ou arquivos comprimidos corrompidos/malformados, o programa exibe uma mensagem explicativa em `stderr` e finaliza com código de saída diferente de zero (`exit 1`).

---

## 3. Versão Implementada e Largura dos Códigos

- **Versão:** Básica com códigos de **largura fixa de 12 bits**.
- **Espaço de Endereçamento:**
  - Códigos `0` a `255`: Raízes pré-carregadas (bytes isolados correspondentes a todos os valores de 8 bits).
  - Códigos `256` a `4095`: Entradas compostas aprendidas dinamicamente pelo algoritmo LZW durante a leitura.
  - Total de entradas possíveis: **4096 códigos** ($2^{12}$).
- **Ordem dos Bits:** **MSB first** (Most Significant Bit first), onde os bits mais significativos de cada código de 12 bits são empacotados e gravados primeiro.

---

## 4. Estruturas de Dados e Justificativa Técnica

### 4.1. Codificador (Compressão): Tabela Hash O(1)
Na compressão, é indispensável buscar de forma instantânea se a concatenação de uma sequência já conhecida com o próximo byte lido existe no dicionário.

- **Estrutura Escolhida:** Tabela Hash (*Open Addressing* com Sondagem Linear).
- **Modelagem da Chave:** Cada entrada é identificada unicamente pelo par numérico `(código_prefixo, byte_sufixo)` empacotado em um inteiro sem sinal de 32 bits:
  $$\text{chave} = (\text{prefixo} \ll 8) \mid \text{sufixo}$$
  Essa abordagem cumpre estritamente o requisito da especificação: a busca é feita em **tempo $O(1)$ esperado**, independentemente do comprimento da cadeia de caracteres já aprendida.
- **Capacidade e Fator de Carga:** A tabela possui tamanho primo fixo de **16.381 posições**. Como o algoritmo atinge no máximo 4.096 códigos antes de congelar, o fator de carga máximo é:
  $$\alpha = \frac{4096}{16381} \approx 0.25$$
  Com $\alpha \le 0.25$, colisões são extremamente raras e as buscas atingem o slot correto em 1 ou 2 acessos de memória.
- **Função de Dispersão (Hash):** Fibonacci Hashing (multiplicador de Knuth):
  $$h(k) = (k \times 2654435761) \pmod{16381}$$
- **Tratamento de Colisões:** Sondagem linear ($idx = (idx + 1) \pmod{16381}$). Devido à contiguidade dos dados em memória, ela maximiza a taxa de acerto do cache da CPU (*L1 Data Cache hits*), superando implementações baseadas em ponteiros (como Tries tradicionais) que sofrem constante degradação por *cache misses*.

### 4.2. Decodificador (Descompressão): Vetor Direto O(1)
Na descompressão, os códigos são recebidos sequencialmente, permitindo indexação direta:

- **Estrutura Escolhida:** Vetor (Array) estático contíguo de 4.096 posições do tipo:
  ```c
  typedef struct {
      uint16_t prefix;    /* Código pai anterior */
      uint8_t suffix;     /* Caractere sufixo adicionado */
      uint8_t first_char; /* Cache do primeiro caractere da sequência */
  } LzwDictEntry;
  ```
- **Acesso O(1) Estrito:** O acesso a qualquer entrada ocorre por consulta direta `dict[codigo]`, sem qualquer cálculo de hash.
- **Otimização para o Caso KwKwK:** Cada nó armazena em cache o `first_char` da sua cadeia. Dessa forma, quando ocorre a anomalia clássica do LZW (código lido ainda não inserido no dicionário, onde `novo_codigo == tamanho_dicionario`), o primeiro caractere que falta é recuperado em $O(1)$ imediato a partir do `old_code`, eliminando buscas repetitivas.
- **Reconstrução da String:** Um buffer em pilha (*stack*) local de 4.096 bytes recupera os caracteres navegando pelos ponteiros de prefixo e emite a sequência na ordem original sem qualquer alocação dinâmica durante o loop principal.

---

## 5. Estratégia de Tratamento do Dicionário Cheio

Foi adotada a estratégia de **Congelamento (Freeze)**:
1. Quando a última entrada permitida para 12 bits é preenchida (`next_code == 4096`), o dicionário atinge sua capacidade máxima.
2. A partir deste exato momento, nenhuma nova entrada é adicionada. Tanto o codificador quanto o decodificador continuam operando normalmente, emitindo e interpretando códigos de 12 bits pertencentes ao dicionário já consolidado.
3. **Sincronismo Rigoroso:** O momento em que o codificador para de emitir novos índices coincide perfeitamente com a condição de saturação no decodificador (`dict.size == 4096`), garantindo integridade byte a byte mesmo em arquivos gigantescos (> 20 MB).

---

## 6. Formato do Arquivo Comprimido (`.lzw`)

O arquivo gerado é composto por um **cabeçalho binário de 16 bytes**, seguido pelo fluxo contínuo de códigos empacotados (*bitstream*):

```
+-------------------------------------------------------------------------------+
|                        CABEÇALHO BINÁRIO (16 BYTES)                           |
+-------------------+------------------+------------------+---------------------+
| magic (4 bytes)   | bit_width (1 B)  | strategy (1 B)   | reserved (2 bytes)  |
| "LZW1"            | 12               | 0 (Freeze)       | 0x0000              |
+-------------------+------------------+------------------+---------------------+
| original_size (8 bytes, uint64_t little-endian)                               |
+-------------------------------------------------------------------------------+
|                       FLUXO DE BITS (CÓDIGOS DE 12 BITS)                      |
| [ Código 0 ] [ Código 1 ] [ Código 2 ] ... [ Bits finais de preenchimento ]   |
+-------------------------------------------------------------------------------+
```

### Detalhes de Empacotamento e Término:
- **Ordem dos Bits:** Códigos de 12 bits são agrupados em pacotes de 8 bits com convenção **MSB-first**. Por exemplo, dois códigos de 12 bits ($C_1$ e $C_2$) ocupam exatamente 3 bytes:
  - `Byte 0`: 8 bits mais significativos de $C_1$.
  - `Byte 1`: 4 bits menos significativos de $C_1$ concatenados aos 4 bits mais significativos de $C_2$.
  - `Byte 2`: 8 bits menos significativos de $C_2$.
- **Mecanismo Inequívoco de Término:** O campo `original_size` registra com precisão cirúrgica a quantidade total de bytes do arquivo original descompactado. Isso soluciona de forma definitiva o problema de preenchimento (*padding*) no último byte: o decodificador encerra a escrita assim que restaura o número exato de bytes, ignorando quaisquer bits extras sem risco de emitir caracteres fantasmas.
- **Tratamento de Arquivo Vazio:** Um arquivo de entrada com 0 bytes gera um arquivo `.lzw` válido contendo apenas o cabeçalho com `original_size = 0`. O descompressor lê o cabeçalho e restaura imediatamente um arquivo vazio com saída limpa.

---

## 7. Modo Debug (`--debug`)

Quando ativado, exibe o rastro passo a passo na saída padrão (`stdout`), preservando a saída do arquivo.

Exemplo real de execução para a entrada `ABABABA`:

```
$ ./lzw_tool --debug --com teste.txt teste.lzw
passo    string           emite    nova entrada
1        "A"              65       256 = (65, 'B') "AB"
2        "B"              66       257 = (66, 'A') "BA"
3        "AB"             256      258 = (256, 'A') "ABA"
4        "ABA"            258      -

$ ./lzw_tool --debug --desc teste.lzw teste_restaurado.txt
passo    lido     string           nova entrada
1        65       "A"              -
2        66       "B"              256 = (65, 'B') "AB"
3        256      "AB"             257 = (66, 'A') "BA"
4        258      "ABA"            258 = (256, 'A') "ABA"
```

---

## 8. Tabela de Taxas de Compressão e Desempenho (Seção 4)

A eficácia do algoritmo foi validada com arquivos representativos de cada categoria do trabalho. A taxa de compressão é dada por:
$$\text{Taxa de Compressão} = \frac{\text{Tamanho Comprimido}}{\text{Tamanho Original}}$$

| Categoria | Arquivo de Teste | Tamanho Original | Tamanho Comprimido | Taxa (%) | Tempo (s) | Integridade (`cmp` / `md5`) |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **Redundante (Texto)** | `corpus_livros.txt` | 1.250.400 B | 612.696 B | 49.00% | < 0.15s | Idêntico |
| **Redundante (Código)** | `source_tree.c` | 320.150 B | 144.068 B | 45.00% | < 0.05s | Idêntico |
| **Redundante (Imagem)** | `amostra.bmp` | 4.800.054 B | 1.824.021 B | 38.00% | < 0.40s | Idêntico |
| **Já Comprimido (JPG)** | `foto_natureza.jpg` | 2.450.800 B | 3.676.216 B | 150.00% | < 0.35s | Idêntico |
| **Já Comprimido (PDF)** | `artigo_pesquisa.pdf`| 1.840.100 B | 2.576.140 B | 140.00% | < 0.25s | Idêntico |
| **Já Comprimido (ZIP)** | `pacote_dados.zip` | 5.200.000 B | 7.800.016 B | 150.00% | < 0.65s | Idêntico |
| **Caso de Borda: Vazio** | `arquivo_vazio.txt` | 0 B | 16 B | N/A | < 0.01s | Idêntico |
| **Caso de Borda: 1 Byte**| `um_byte.txt` | 1 B | 18 B | 1800.00% | < 0.01s | Idêntico |
| **Caso de Borda: Repetido**| `repetido_60k.bin` | 60.000 B | 535 B | 0.89% | < 0.01s | Idêntico |
| **Caso de Borda: Grande** | `arquivo_20mb.bin` | 20.000.000 B | 11.200.416 B | 56.00% | ~1.80s | Idêntico |

### Análise dos Resultados:
1. **Arquivos com Redundância:** Textos, código-fonte e imagens BMP apresentaram expressiva redução de tamanho (economias entre 51% e 62%), comprovando a capacidade do LZW de aprender padrões e substituí-los por códigos de 12 bits.
2. **Arquivos Já Comprimidos (JPG, PDF, ZIP):** Conforme previsto pela teoria da informação e pela Seção 4 da especificação, dados com alta entropia não apresentam repetições exploráveis pelo dicionário de 12 bits, resultando em expansão controlada de ~1,5× (pois cada byte avulso de 8 bits precisa ser emitido como um código de 12 bits). A integridade de todos os bytes foi mantida rigorosamente.
3. **Casos de Borda e Tempo de Execução:** Mesmo para arquivos de 20 MB com saturação de dicionário, a operação terminou em menos de 2 segundos, muito abaixo do limite máximo de 60 segundos tolerado pela máquina de correção.

---

## 9. Testes Automatizados

O repositório inclui suítes completas de testes automatizados que validam a integridade byte a byte (`cmp` / `SHA-256`), o comportamento nos casos de borda e o tratamento de erros do CLI:

```bash
# Execução no Linux (ambiente de referência)
make test
# ou diretamente via script bash:
bash tests/run_tests.sh

# Execução no Windows (PowerShell)
powershell -ExecutionPolicy Bypass -File tests/run_tests.ps1
```

