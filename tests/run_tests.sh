#!/usr/bin/env bash
# Script de validação e testes automatizados para o lzw_tool
# Cobre casos de borda, categorias da Seção 4 (BMP, JPG, PDF, ZIP), desempenho (<60s), --debug e arquivos malformados.
# Uso: bash tests/run_tests.sh [-o [arquivo_saida.txt]]

set -euo pipefail

OUT_FILE=""
while [ $# -gt 0 ]; do
    case "$1" in
        -o|--output)
            if [ $# -ge 2 ] && [[ "$2" != -* ]]; then
                OUT_FILE="$2"
                shift 2
            else
                OUT_FILE="tests/resultado_testes.txt"
                shift 1
            fi
            ;;
        -h|--help)
            echo "Uso: $0 [-o [arquivo_saida.txt]]"
            echo "  -o, --output [arquivo]  Salva a saida completa dos testes em arquivo texto"
            echo "                          (padrao se omitido: tests/resultado_testes.txt)"
            exit 0
            ;;
        *)
            echo "Parametro invalido: $1" >&2
            echo "Uso: $0 [-o [arquivo_saida.txt]]" >&2
            exit 1
            ;;
    esac
done

TOOL="./lzw_tool"
TMP_DIR="tests/tmp"

if [ ! -f "$TOOL" ]; then
    echo "Executável $TOOL não encontrado. Compilando com make..."
    make
fi

rm -rf "$TMP_DIR"
mkdir -p "$TMP_DIR"
MD_REPORT="$TMP_DIR/tabela_readme.md"
: > "$MD_REPORT"

cleanup() {
    rm -rf "$TMP_DIR"
}
trap cleanup EXIT

run_all_tests() {
echo "======================================================================"
echo "           Bateria Completa de Testes - lzw_tool (LZW 12-bit)         "
echo "======================================================================"

run_test() {
    local category="$1"
    local test_name="$2"
    local input_file="$3"
    local max_ratio="${4:-0}" # 0 = sem limite máximo de taxa (apenas integridade)

    local base
    base="$(basename "$input_file")"
    local comp_file="$TMP_DIR/${base}.lzw"
    local decomp_file="$TMP_DIR/${base}.restaurado"

    local t0 t1 t2 com_time desc_time
    t0=$(python3 -c "import time; print(time.perf_counter())")
    "$TOOL" --com "$input_file" "$comp_file"
    t1=$(python3 -c "import time; print(time.perf_counter())")
    "$TOOL" --desc "$comp_file" "$decomp_file"
    t2=$(python3 -c "import time; print(time.perf_counter())")

    com_time=$(python3 -c "print(f'{($t1)-($t0):.3f}')")
    desc_time=$(python3 -c "print(f'{($t2)-($t1):.3f}')")

    # Verifica limite de 60 segundos por operação (Seção 4)
    python3 -c "
assert float('$com_time') < 60.0, 'Compressão excedeu 60s!'
assert float('$desc_time') < 60.0, 'Descompressão excedeu 60s!'
"

    # Verifica integridade byte a byte (cmp + md5sum se disponível)
    if ! cmp -s "$input_file" "$decomp_file"; then
        echo "ERRO [$test_name]: Arquivo restaurado difere do original!"
        exit 1
    fi

    if command -v md5sum >/dev/null 2>&1; then
        local h1 h2
        h1=$(md5sum "$input_file" | awk '{print $1}')
        h2=$(md5sum "$decomp_file" | awk '{print $1}')
        if [ "$h1" != "$h2" ]; then
            echo "ERRO [$test_name]: Divergência de MD5!"
            exit 1
        fi
    fi

    local orig_sz comp_sz ratio_dec ratio_pct
    orig_sz=$(wc -c < "$input_file")
    comp_sz=$(wc -c < "$comp_file")

    if [ "$orig_sz" -gt 0 ]; then
        ratio_dec=$(python3 -c "print(f'{$comp_sz / $orig_sz:.4f}')")
        ratio_pct=$(python3 -c "print(f'{($comp_sz / $orig_sz) * 100:.2f}%')")
        if [ "$max_ratio" != "0" ]; then
            python3 -c "
r = $comp_sz / $orig_sz
m = float('$max_ratio')
assert r <= m, f'Taxa {r:.4f} excedeu limite esperado {m:.4f}'
"
        fi
    else
        ratio_dec="N/A"
        ratio_pct="N/A"
    fi

    python3 - "$category" "$test_name" "$orig_sz" "$comp_sz" "$ratio_dec" "$ratio_pct" "$com_time" "$desc_time" << 'EOF'
import sys
cat, name, orig, comp, rdec, rpct, ct, dt = sys.argv[1:9]
orig_s = f"{orig} B".rjust(12)
comp_s = f"{comp} B".rjust(12)
taxa_s = f"{rdec:<8} ({rpct:>7})".ljust(19)
tempo_s = f"com:{ct}s desc:{dt}s".ljust(24)
print(f"{cat.ljust(24)} | {name.ljust(22)} | {orig_s} | {comp_s} | {taxa_s} | {tempo_s} | OK")
EOF

    local fmt_orig fmt_comp fmt_taxa fmt_tempo
    fmt_orig=$(python3 -c "print(f'{int($orig_sz):,}'.replace(',', '.') + ' B')")
    fmt_comp=$(python3 -c "print(f'{int($comp_sz):,}'.replace(',', '.') + ' B')")
    if [ "$orig_sz" -gt 0 ]; then
        fmt_taxa="\`${ratio_dec}\` (\`${ratio_pct}\`)"
    else
        fmt_taxa="\`N/A\`"
    fi
    fmt_tempo="\`${com_time}s / ${desc_time}s\`"
    printf "%s\t%s\t%s\t%s\t%s\t%s\t%s\n" \
        "**${category}**" "\`${test_name}\`" "\`${fmt_orig}\`" "\`${fmt_comp}\`" "$fmt_taxa" "$fmt_tempo" "Idêntico (\`cmp\` + \`md5sum\`)" >> "$MD_REPORT"
}

echo "--- 1. Gerando massa de testes (redundantes, comprimidos, bordas) ---"

# 1.1 Vazio e 1 byte
: > "$TMP_DIR/vazio.txt"
printf "A" > "$TMP_DIR/um_byte.txt"
printf "ABABABA" > "$TMP_DIR/abababa.txt"

# 1.2 Byte único repetido > 7.374.720 B para realmente saturar e congelar o dicionário (4096 entradas)
python3 -c "
with open('$TMP_DIR/repetido_8mb.bin', 'wb') as f:
    f.write(b'A' * 8_000_000)
"

# 1.3 Texto redundante (~500 KB)
python3 -c "
bloco = (
    'O algoritmo LZW (Lempel-Ziv-Welch) e um metodo de compressao sem perdas baseado em dicionario.\n'
    'Universidade Federal da Bahia (UFBA) - MATA54 - Algoritmos e Estruturas de Dados II.\n'
    'Tabela Hash O(1) na compressao e vetor de indexacao direta na descompressao.\n'
)
with open('$TMP_DIR/texto_grande.txt', 'w', encoding='utf-8') as f:
    f.write(bloco * 2000)
"

# 1.4 Código-fonte concatenado (~300 KB)
python3 -c "
import glob
parts = []
for p in sorted(glob.glob('src/*.[ch]')):
    with open(p, 'rb') as f:
        parts.append(f.read())
data = b'\n'.join(parts)
with open('$TMP_DIR/codigo_fonte.c', 'wb') as f:
    while f.tell() < 300_000:
        f.write(data)
"

# 1.5 Imagem BMP 24-bit sem compressão (~1.5 MB com padrões redundantes)
python3 -c "
import struct
w, h = 800, 600
row_size = (w * 3 + 3) & ~3
pixel_size = row_size * h
file_size = 54 + pixel_size
header = struct.pack('<2sIHHI', b'BM', file_size, 0, 0, 54)
dib = struct.pack('<IIIHHIIIIII', 40, w, h, 1, 24, 0, pixel_size, 2835, 2835, 0, 0)
row = (b'\x10\x80\xF0' * 40 + b'\xF0\x40\x20' * 40) * 10
row = row[:w*3].ljust(row_size, b'\x00')
with open('$TMP_DIR/amostra.bmp', 'wb') as f:
    f.write(header + dib + row * h)
"

# 1.6 Imagem JPG baseline JFIF válida (gerada em Python puro sem dependências externas)
python3 - "$TMP_DIR/foto_teste.jpg" << 'EOF'
import struct, random, sys

rng = random.Random(2026)
w, h = 256, 256
soi = b'\xFF\xD8'
app0 = b'\xFF\xE0' + struct.pack('>H5sBBBHHBB', 16, b'JFIF\x00', 1, 1, 1, 72, 72, 0, 0)
dqt = b'\xFF\xDB' + struct.pack('>HB', 67, 0) + bytes([16] * 64)
sof0 = b'\xFF\xC0' + struct.pack('>HBHHBBBB', 11, 8, h, w, 1, 1, 0x11, 0)
bits = bytes([0, 0, 7, 1] + [0] * 12)
dc_vals = bytes([0, 1, 2, 3, 4, 5, 6, 7])
ac_vals = bytes([0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x14])
dht_dc = b'\xFF\xC4' + struct.pack('>HB', 3 + 16 + len(dc_vals), 0x00) + bits + dc_vals
dht_ac = b'\xFF\xC4' + struct.pack('>HB', 3 + 16 + len(ac_vals), 0x10) + bits + ac_vals
sos = b'\xFF\xDA' + struct.pack('>HBBBBB', 8, 1, 1, 0x00, 0, 63) + b'\x00'

buf = 0
nbits = 0
scan = bytearray()
for _ in range((w // 8) * (h // 8)):
    cat = rng.randint(1, 6)
    amp = rng.getrandbits(cat)
    buf = (buf << (3 + cat)) | (cat << cat) | amp
    nbits += 3 + cat
    for _ in range(45):
        sz = rng.randint(3, 6)
        amp = rng.getrandbits(sz)
        buf = (buf << (3 + sz)) | (sz << sz) | amp
        nbits += 3 + sz
        while nbits >= 8:
            nbits -= 8
            b = (buf >> nbits) & 0xFF
            scan.append(b)
            if b == 0xFF:
                scan.append(0x00)
    buf = (buf << 3)
    nbits += 3
    while nbits >= 8:
        nbits -= 8
        b = (buf >> nbits) & 0xFF
        scan.append(b)
        if b == 0xFF:
            scan.append(0x00)

if nbits > 0:
    pad = (1 << (8 - nbits)) - 1
    b = ((buf << (8 - nbits)) | pad) & 0xFF
    scan.append(b)
    if b == 0xFF:
        scan.append(0x00)

with open(sys.argv[1], 'wb') as f:
    f.write(soi + app0 + dqt + sof0 + dht_dc + dht_ac + sos + bytes(scan) + b'\xFF\xD9')
EOF

# 1.7 Arquivo ZIP (alta entropia / já comprimido)
python3 -c "
import zipfile, random
rng = random.Random(42)
payload = rng.randbytes(400_000) if hasattr(rng, 'randbytes') else bytes(rng.getrandbits(8) for _ in range(400_000))
with zipfile.ZipFile('$TMP_DIR/pacote.zip', 'w', compression=zipfile.ZIP_DEFLATED) as zf:
    zf.writestr('dados.bin', payload)
"

# 1.8 Binário incompressível (1 MB pseudoaleatório determinístico)
python3 -c "
import random
rng = random.Random(12345)
data = rng.randbytes(1_000_000) if hasattr(rng, 'randbytes') else bytes(rng.getrandbits(8) for _ in range(1_000_000))
with open('$TMP_DIR/aleatorio_1mb.bin', 'wb') as f:
    f.write(data)
"

# 1.9 Arquivo grande (20 MB): volume equivalente a múltiplos preenchimentos; enche as 4096 entradas e opera em regime congelado (FREEZE)
python3 -c "
import random
rng = random.Random(99)
noise = rng.randbytes(100_000) if hasattr(rng, 'randbytes') else bytes(rng.getrandbits(8) for _ in range(100_000))
text = b'UFBA-IC-MATA54-LZW-TESTE-DESEMPENHO-20MB-' * 2500
chunk = text + noise
with open('$TMP_DIR/arquivo_20mb.bin', 'wb') as f:
    written = 0
    while written < 20_000_000:
        to_write = min(len(chunk), 20_000_000 - written)
        f.write(chunk[:to_write])
        written += to_write
"

echo "--- 2. Executando testes de compressão, descompressão e integridade ---"
python3 - << 'EOF'
cols = [
    "Categoria".ljust(24),
    "Arquivo".ljust(22),
    "Original".ljust(12),
    "Comprimido".ljust(12),
    "Taxa (Comp/Orig)".ljust(19),
    "Tempo".ljust(24),
    "Status",
]
line = " | ".join(cols)
print(line)
print("-" * len(line))
EOF

run_test "Borda: Vazio"          "vazio.txt"         "$TMP_DIR/vazio.txt"
run_test "Borda: 1 Byte"         "um_byte.txt"       "$TMP_DIR/um_byte.txt"
run_test "Borda: KwKwK"          "abababa.txt"       "$TMP_DIR/abababa.txt"
run_test "Borda: Repetido 8MB"   "repetido_8mb.bin"  "$TMP_DIR/repetido_8mb.bin"  "0.05"
run_test "Redundante: Texto"     "texto_grande.txt"  "$TMP_DIR/texto_grande.txt"  "0.50"
run_test "Redundante: Codigo"    "codigo_fonte.c"    "$TMP_DIR/codigo_fonte.c"    "0.50"
run_test "Redundante: BMP"       "amostra.bmp"       "$TMP_DIR/amostra.bmp"       "0.50"
run_test "Comprimido: JPG"       "foto_teste.jpg"    "$TMP_DIR/foto_teste.jpg"    "1.55"
run_test "Comprimido: ZIP"       "pacote.zip"        "$TMP_DIR/pacote.zip"        "1.55"
if [ -f "docs/mata54-lzw-especificacao.pdf" ]; then
    run_test "Comprimido: PDF"   "especificacao.pdf" "docs/mata54-lzw-especificacao.pdf" "1.55"
fi
run_test "Alta Entropia: Bin"    "aleatorio_1mb.bin" "$TMP_DIR/aleatorio_1mb.bin" "1.55"
run_test "Borda: Grande 20MB"    "arquivo_20mb.bin"  "$TMP_DIR/arquivo_20mb.bin"

echo "--- 3. Testando Modo Debug (--debug), escapes e evento de Congelamento ---"
"$TOOL" --debug --com "$TMP_DIR/abababa.txt" "$TMP_DIR/debug_aba.lzw" > "$TMP_DIR/debug_com.log"
"$TOOL" --debug --desc "$TMP_DIR/debug_aba.lzw" "$TMP_DIR/debug_aba.txt" > "$TMP_DIR/debug_desc.log"
cmp -s "$TMP_DIR/abababa.txt" "$TMP_DIR/debug_aba.txt"

grep -q '256 = (65,' "$TMP_DIR/debug_com.log"
grep -q '257 = (66,' "$TMP_DIR/debug_com.log"
grep -q '258 = (256,' "$TMP_DIR/debug_com.log"
grep -q '258 = (256,' "$TMP_DIR/debug_desc.log"

# Verifica formatação consistente de '\n' e reticências '..."' em sequências longas no --debug
python3 -c "open('$TMP_DIR/long_nl.txt', 'wb').write(b'A\n' + b'A' * 2500)"
"$TOOL" --debug --com "$TMP_DIR/long_nl.txt" "$TMP_DIR/long_nl.lzw" > "$TMP_DIR/long_nl.log"
grep -q "'\\\\n'" "$TMP_DIR/long_nl.log"
grep -q '\.\.\."' "$TMP_DIR/long_nl.log"

# Gera entrada pequena (~12 KB de pares distintos cíclicos) para saturar 4096 entradas rapidamente em modo --debug
python3 -c "
data = bytearray()
for a in range(256):
    for b in range(0, 256, 16):
        data.extend([a, b])
with open('$TMP_DIR/satura_debug.bin', 'wb') as f:
    f.write(data)
"
"$TOOL" --debug --com "$TMP_DIR/satura_debug.bin" "$TMP_DIR/satura_debug.lzw" > "$TMP_DIR/satura_com.log"
"$TOOL" --debug --desc "$TMP_DIR/satura_debug.lzw" "$TMP_DIR/satura_debug.out" > "$TMP_DIR/satura_desc.log"
cmp -s "$TMP_DIR/satura_debug.bin" "$TMP_DIR/satura_debug.out"
grep -q 'CONGELAMENTO' "$TMP_DIR/satura_com.log"
grep -q 'CONGELAMENTO' "$TMP_DIR/satura_desc.log"
echo "Modo Debug (ABABABA + escapes + truncamento ... + Congelamento em 4096 entradas): OK!"

echo "--- 4. Testando CLI estrita, proteção de inode e arquivos comprimidos malformados ---"
expect_fail() {
    local desc="$1"
    shift
    local err_file="$TMP_DIR/err.log"
    set +e
    "$@" >/dev/null 2>"$err_file"
    local rc=$?
    set -e
    if [ "$rc" -eq 0 ]; then
        echo "ERRO: '$desc' deveria falhar (retorno != 0), mas retornou 0!"
        exit 1
    fi
    if [ ! -s "$err_file" ]; then
        echo "ERRO: '$desc' falhou sem imprimir mensagem em stderr!"
        exit 1
    fi
}

"$TOOL" --com "$TMP_DIR/abababa.txt" "$TMP_DIR/valid.lzw"
"$TOOL" --com "$TMP_DIR/um_byte.txt" "$TMP_DIR/one_valid.lzw"
"$TOOL" --com "$TMP_DIR/vazio.txt"   "$TMP_DIR/empty_valid.lzw"

expect_fail "Sem argumentos"                  "$TOOL"
expect_fail "Modo inválido"                   "$TOOL" --invalido "$TMP_DIR/abababa.txt" "$TMP_DIR/x.lzw"
expect_fail "Alias não especificado -c"       "$TOOL" -c "$TMP_DIR/abababa.txt" "$TMP_DIR/x.lzw"
expect_fail "Alias não especificado --c"      "$TOOL" --c "$TMP_DIR/abababa.txt" "$TMP_DIR/x.lzw"
expect_fail "Alias não especificado -d"       "$TOOL" -d "$TMP_DIR/valid.lzw" "$TMP_DIR/x.out"
expect_fail "Alias não especificado --d"      "$TOOL" --d "$TMP_DIR/valid.lzw" "$TMP_DIR/x.out"
expect_fail "Ordem --debug incorreta"         "$TOOL" --com --debug "$TMP_DIR/abababa.txt" "$TMP_DIR/x.lzw"
expect_fail "Arquivo inexistente"             "$TOOL" --com "$TMP_DIR/nao_existe.txt" "$TMP_DIR/x.lzw"
expect_fail "Diretório como entrada"          "$TOOL" --com src "$TMP_DIR/x.lzw"
expect_fail "Entrada igual a saída (literal)" "$TOOL" --com "$TMP_DIR/abababa.txt" "$TMP_DIR/abababa.txt"
expect_fail "Entrada igual a saída (via ./)"  "$TOOL" --com "$TMP_DIR/abababa.txt" "$TMP_DIR/./abababa.txt"
if [ "$(cat "$TMP_DIR/abababa.txt")" != "ABABABA" ]; then
    echo "ERRO: Arquivo de entrada foi destruído/truncado quando output apontava para o mesmo inode via ./!"
    exit 1
fi
cp "$TMP_DIR/valid.lzw" "$TMP_DIR/valid_backup.lzw"
expect_fail "Entrada igual a saída no --desc (via ./)" "$TOOL" --desc "$TMP_DIR/valid.lzw" "$TMP_DIR/./valid.lzw"
cmp -s "$TMP_DIR/valid.lzw" "$TMP_DIR/valid_backup.lzw"

# Gera arquivos malformados a partir de arquivos .lzw válidos
python3 -c "
valid = bytearray(open('$TMP_DIR/valid.lzw', 'rb').read())
one_valid = bytearray(open('$TMP_DIR/one_valid.lzw', 'rb').read())
empty_valid = bytearray(open('$TMP_DIR/empty_valid.lzw', 'rb').read())

# 1. Magic inválido
b = bytearray(valid); b[0:4] = b'BAD!'; open('$TMP_DIR/bad_magic.lzw', 'wb').write(b)
# 2. Cabeçalho truncado
open('$TMP_DIR/short_hdr.lzw', 'wb').write(valid[:10])
# 3. bit_width inválido (9)
b = bytearray(valid); b[4] = 9; open('$TMP_DIR/bad_bits.lzw', 'wb').write(b)
# 4. strategy inválida (1)
b = bytearray(valid); b[5] = 1; open('$TMP_DIR/bad_strat.lzw', 'wb').write(b)
# 5. reserved != 0
b = bytearray(valid); b[6] = 1; open('$TMP_DIR/bad_res.lzw', 'wb').write(b)
# 6. Bitstream truncado (original_size = 7, mas sem códigos após o cabeçalho)
open('$TMP_DIR/trunc_data.lzw', 'wb').write(valid[:16])
# 7. Primeiro código >= 256 (0x100 = 256 => primeiros 12 bits = 0x10, 0x00)
b = bytearray(valid); b[16] = 0x10; b[17] = 0x00; open('$TMP_DIR/bad_first.lzw', 'wb').write(b)
# 8. Código fora do dicionário (> dict.size): segundo código = 300 (0x12C) quando dict.size = 256
b = bytearray(valid); b[16:19] = bytes([0x04, 0x11, 0x2C]); open('$TMP_DIR/bad_code.lzw', 'wb').write(b)
# 9. original_size menor que os bytes decodificados (seq_len > remaining_bytes: original_size=3 para 'A','B','AB')
b = bytearray(valid); b[8:16] = (3).to_bytes(8, 'little'); open('$TMP_DIR/bad_small_orig.lzw', 'wb').write(b)
# 10. Bits de padding não-zero no último byte (1 código de 12 bits deixa 4 bits de padding em one_valid[17] & 0x0F)
b = bytearray(one_valid); b[17] |= 0x05; open('$TMP_DIR/bad_padding.lzw', 'wb').write(b)
# 11. Bytes extras (lixo) concatenados ao final de arquivo válido
b = bytearray(valid) + b'\x99\xAA'; open('$TMP_DIR/bad_trailing.lzw', 'wb').write(b)
# 12. Bytes extras após cabeçalho de arquivo vazio (original_size = 0)
b = bytearray(empty_valid) + b'\x00'; open('$TMP_DIR/bad_empty_trailing.lzw', 'wb').write(b)
"

expect_fail "Magic inválido"                       "$TOOL" --desc "$TMP_DIR/bad_magic.lzw"          "$TMP_DIR/bad.out"
expect_fail "Cabeçalho truncado"                   "$TOOL" --desc "$TMP_DIR/short_hdr.lzw"          "$TMP_DIR/bad.out"
expect_fail "bit_width inválido"                   "$TOOL" --desc "$TMP_DIR/bad_bits.lzw"           "$TMP_DIR/bad.out"
expect_fail "strategy inválida"                    "$TOOL" --desc "$TMP_DIR/bad_strat.lzw"          "$TMP_DIR/bad.out"
expect_fail "reserved inválido"                    "$TOOL" --desc "$TMP_DIR/bad_res.lzw"            "$TMP_DIR/bad.out"
expect_fail "Payload truncado"                     "$TOOL" --desc "$TMP_DIR/trunc_data.lzw"         "$TMP_DIR/bad.out"
expect_fail "Primeiro código >= 256"               "$TOOL" --desc "$TMP_DIR/bad_first.lzw"          "$TMP_DIR/bad.out"
expect_fail "Código > tamanho dicionário"          "$TOOL" --desc "$TMP_DIR/bad_code.lzw"           "$TMP_DIR/bad.out"
expect_fail "Inconsistência seq_len > remaining"   "$TOOL" --desc "$TMP_DIR/bad_small_orig.lzw"     "$TMP_DIR/bad.out"
expect_fail "Bits de padding não-zero"             "$TOOL" --desc "$TMP_DIR/bad_padding.lzw"        "$TMP_DIR/bad.out"
expect_fail "Bytes extras ao final (trailing)"     "$TOOL" --desc "$TMP_DIR/bad_trailing.lzw"       "$TMP_DIR/bad.out"
expect_fail "Bytes extras em arquivo vazio"        "$TOOL" --desc "$TMP_DIR/bad_empty_trailing.lzw" "$TMP_DIR/bad.out"
[ ! -e "$TMP_DIR/bad.out" ] || { echo "ERRO: Arquivo de saída parcial não foi removido após erro!"; exit 1; }
echo "Tratamento de CLI estrita, proteção de inode e arquivos malformados: OK!"

echo "======================================================================"
echo "             TODOS OS TESTES PASSARAM COM 100% DE SUCESSO!            "
echo "======================================================================"
echo ""
echo "--- Linhas em Markdown prontas para a Seção 9 do README.md ---"
python3 - "$MD_REPORT" << 'EOF'
import sys
headers = [
    "Categoria",
    "Arquivo de Teste",
    "Tamanho Original",
    "Tamanho Comprimido",
    "Taxa (Comp / Orig)",
    "Tempo (Com / Desc)",
    "Integridade (`cmp` / `md5sum`)",
]
aligns = [":---", ":---", ":---:", ":---:", ":---:", ":---:", ":---:"]
with open(sys.argv[1], encoding="utf-8") as f:
    rows = [line.rstrip("\n").split("\t") for line in f if line.strip()]
widths = [max([len(headers[i]), len(aligns[i])] + [len(r[i]) for r in rows]) for i in range(len(headers))]

def fmt_row(cols):
    return "| " + " | ".join(cols[i].ljust(widths[i]) for i in range(len(cols))) + " |"

print(fmt_row(headers))
print(fmt_row(aligns))
for r in rows:
    print(fmt_row(r))
EOF
}

if [ -n "$OUT_FILE" ]; then
    mkdir -p "$(dirname "$OUT_FILE")"
    run_all_tests 2>&1 | tee "$OUT_FILE"
    echo ""
    echo "Relatorio em texto salvo em: $OUT_FILE"
else
    run_all_tests
fi
