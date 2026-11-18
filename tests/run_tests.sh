#!/usr/bin/env bash
# Script de validação e testes automatizados para o lzw_tool
# Executa testes funcionais, casos de borda e integridade byte a byte (cmp/md5sum)

set -e

TOOL="./lzw_tool"
TMP_DIR="tests/tmp"

if [ ! -f "$TOOL" ]; then
    echo "Executável $TOOL não encontrado. Compilando com make..."
    make
fi

mkdir -p "$TMP_DIR"

echo "=================================================="
echo "    Iniciando Bateria de Testes do LZW Tool      "
echo "=================================================="

# Função auxiliar de teste
run_test() {
    local test_name="$1"
    local input_file="$2"
    local comp_file="$TMP_DIR/$(basename "$input_file").lzw"
    local decomp_file="$TMP_DIR/$(basename "$input_file").restaurado"

    echo -n "Testando: $test_name ... "

    # 1. Comprime
    "$TOOL" --com "$input_file" "$comp_file"
    if [ $? -ne 0 ]; then
        echo "FALHA na compressão!"
        exit 1
    fi

    # 2. Descomprime
    "$TOOL" --desc "$comp_file" "$decomp_file"
    if [ $? -ne 0 ]; then
        echo "FALHA na descompressão!"
        exit 1
    fi

    # 3. Compara integridade byte a byte
    if cmp -s "$input_file" "$decomp_file"; then
        orig_sz=$(wc -c < "$input_file")
        comp_sz=$(wc -c < "$comp_file")
        if [ "$orig_sz" -gt 0 ]; then
            ratio=$(awk "BEGIN { printf \"%.2f%%\", ($comp_sz / $orig_sz) * 100 }")
        else
            ratio="N/A (vazio)"
        fi
        echo "OK! (Orig: ${orig_sz}B, Comp: ${comp_sz}B, Taxa: $ratio)"
    else
        echo "ERRO: O arquivo descomprimido difere do original!"
        exit 1
    fi
}

# 1. Caso de Borda: Arquivo Vazio (0 bytes)
touch "$TMP_DIR/vazio.txt"
run_test "Arquivo Vazio (0 bytes)" "$TMP_DIR/vazio.txt"

# 2. Caso de Borda: Arquivo de 1 Byte
printf "A" > "$TMP_DIR/um_byte.txt"
run_test "Arquivo de 1 Byte" "$TMP_DIR/um_byte.txt"

# 3. Exemplo clássico da especificação: ABABABA (teste KwKwK)
printf "ABABABA" > "$TMP_DIR/abababa.txt"
run_test "Sequência ABABABA (KwKwK)" "$TMP_DIR/abababa.txt"

# 4. Caso de Borda: Byte único repetido (preenchimento do dicionário e congelamento)
python3 -c "import sys; sys.stdout.buffer.write(b'A' * 60000)" > "$TMP_DIR/repetido_60k.bin" 2>/dev/null || \
perl -e 'print "A" x 60000' > "$TMP_DIR/repetido_60k.bin"
run_test "Byte Repetido (60 KB - ativa congelamento)" "$TMP_DIR/repetido_60k.bin"

# 5. Arquivo de Texto Redundante
cat << 'EOF' > "$TMP_DIR/lorem.txt"
O algoritmo LZW (Lempel-Ziv-Welch) e um metodo de compressao de dados sem perdas baseado em dicionario.
O algoritmo le sequencias de simbolos, identifica repeticoes e as substitui por codigos numericos.
O algoritmo LZW e muito eficiente para arquivos de texto com repeticoes frequentes de palavras e frases.
Estruturas de Dados e Algoritmos II - MATA54 - Universidade Federal da Bahia (UFBA).
EOF
run_test "Texto Redundante" "$TMP_DIR/lorem.txt"

echo "--------------------------------------------------"
echo "Testando Modo Debug (--debug)..."
"$TOOL" --debug --com "$TMP_DIR/abababa.txt" "$TMP_DIR/debug_out.lzw" > "$TMP_DIR/debug_com.log"
"$TOOL" --debug --desc "$TMP_DIR/debug_out.lzw" "$TMP_DIR/debug_restaurado.txt" > "$TMP_DIR/debug_desc.log"

if cmp -s "$TMP_DIR/abababa.txt" "$TMP_DIR/debug_restaurado.txt"; then
    echo "Modo Debug: OK!"
else
    echo "FALHA no teste do Modo Debug!"
    exit 1
fi

echo "--------------------------------------------------"
echo "Testando Tratamento de Erros e Argumentos Inválidos..."
set +e
"$TOOL" >/dev/null 2>&1
[ $? -ne 0 ] && echo "Retorno != 0 para sem argumentos: OK!"

"$TOOL" --modo_invalido in out >/dev/null 2>&1
[ $? -ne 0 ] && echo "Retorno != 0 para modo inválido: OK!"

"$TOOL" --com arquivo_fantasma.txt out.lzw >/dev/null 2>&1
[ $? -ne 0 ] && echo "Retorno != 0 para arquivo inexistente: OK!"
set -e

echo "=================================================="
echo "    TODOS OS TESTES FORAM CONCLUÍDOS COM SUCESSO! "
echo "=================================================="

# Limpeza
rm -rf "$TMP_DIR"

