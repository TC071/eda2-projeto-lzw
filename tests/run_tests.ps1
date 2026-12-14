# Script de testes automatizados em PowerShell para lzw_tool
# Uso: powershell -ExecutionPolicy Bypass -File tests/run_tests.ps1 [-o resultado.txt]
param(
    [Alias("o")]
    [string]$OutFile = ""
)

$ErrorActionPreference = "Stop"

if ($OutFile -ne "") {
    $parent = Split-Path -Parent $OutFile
    if ($parent -and -not (Test-Path $parent)) {
        New-Item -ItemType Directory -Path $parent | Out-Null
    }
    Start-Transcript -Path $OutFile -Force | Out-Null
}

$TOOL = ".\lzw_tool.exe"
if (-not (Test-Path $TOOL) -and (Test-Path ".\lzw_tool")) {
    $TOOL = ".\lzw_tool"
}
$TMP_DIR = "tests\tmp"

if (-not (Test-Path $TOOL)) {
    Write-Host "Executavel $TOOL nao encontrado. Compilando..."
    make
}

if (Test-Path $TMP_DIR) {
    Remove-Item -Recurse -Force $TMP_DIR
}
New-Item -ItemType Directory -Path $TMP_DIR | Out-Null

Write-Host "=================================================="
Write-Host "    Iniciando Bateria de Testes (PowerShell)      "
Write-Host "=================================================="

function Run-LzwTest($name, $inputFile) {
    $base = [System.IO.Path]::GetFileName($inputFile)
    $compFile = Join-Path $TMP_DIR "$base.lzw"
    $decompFile = Join-Path $TMP_DIR "$base.restaurado"

    Write-Host -NoNewline "Testando: $name ... "

    & $TOOL --com $inputFile $compFile
    if ($LASTEXITCODE -ne 0) {
        Write-Host "FALHA na compressao!" -ForegroundColor Red
        exit 1
    }

    & $TOOL --desc $compFile $decompFile
    if ($LASTEXITCODE -ne 0) {
        Write-Host "FALHA na descompressao!" -ForegroundColor Red
        exit 1
    }

    $hOrig = (Get-FileHash $inputFile -Algorithm SHA256).Hash
    $hDecomp = (Get-FileHash $decompFile -Algorithm SHA256).Hash

    if ($hOrig -eq $hDecomp) {
        $origSz = (Get-Item $inputFile).Length
        $compSz = (Get-Item $compFile).Length
        $ratio = if ($origSz -gt 0) { [math]::Round(($compSz / $origSz) * 100, 2) } else { 0 }
        Write-Host "OK! (Orig: ${origSz}B, Comp: ${compSz}B, Taxa: $ratio%)" -ForegroundColor Green
    } else {
        Write-Host "ERRO: O arquivo restaurado difere do original!" -ForegroundColor Red
        exit 1
    }
}

function Expect-LzwFail($desc, [string[]]$cliArgs) {
    $errFile = Join-Path $TMP_DIR "err.log"
    $prevPref = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    & $TOOL @cliArgs > $null 2> $errFile
    $rc = $LASTEXITCODE
    $ErrorActionPreference = $prevPref

    if ($rc -eq 0) {
        Write-Host "ERRO: '$desc' deveria falhar (retorno != 0), mas retornou 0!" -ForegroundColor Red
        exit 1
    }
    if (-not (Test-Path $errFile) -or (Get-Item $errFile).Length -eq 0) {
        Write-Host "ERRO: '$desc' falhou sem mensagem em stderr!" -ForegroundColor Red
        exit 1
    }
}

# 1. Arquivo vazio
$emptyPath = Join-Path $TMP_DIR "vazio.txt"
New-Item -ItemType File -Force -Path $emptyPath | Out-Null
Run-LzwTest "Arquivo Vazio (0 bytes)" $emptyPath

# 2. Arquivo de 1 byte
$oneByte = Join-Path $TMP_DIR "um_byte.txt"
[System.IO.File]::WriteAllBytes($oneByte, [byte[]]@(65))
Run-LzwTest "Arquivo de 1 Byte" $oneByte

# 3. Sequencia ABABABA (caso KwKwK)
$abaPath = Join-Path $TMP_DIR "abababa.txt"
[System.IO.File]::WriteAllBytes($abaPath, [System.Text.Encoding]::ASCII.GetBytes("ABABABA"))
Run-LzwTest "Sequencia ABABABA (KwKwK)" $abaPath

# 4. Byte repetido 8.000.000 vezes (> 7.374.720 B para saturar 4096 entradas)
$repPath = Join-Path $TMP_DIR "repetido_8mb.bin"
$repBytes = [byte[]]::new(8000000)
for ($i = 0; $i -lt 8000000; $i++) { $repBytes[$i] = 65 }
[System.IO.File]::WriteAllBytes($repPath, $repBytes)
Run-LzwTest "Byte Repetido (8 MB - satura e congela)" $repPath

# 5. Imagem JPG baseline JFIF minima gerada sem dependencias externas
$jpgPath = Join-Path $TMP_DIR "foto_teste.jpg"
$ms = New-Object System.IO.MemoryStream
$headerBytes = [byte[]]@(
    0xFF,0xD8, 0xFF,0xE0,0x00,0x10, 0x4A,0x46,0x49,0x46,0x00, 0x01,0x01,0x01,0x00,0x48,0x00,0x48,0x00,0x00,
    0xFF,0xDB,0x00,0x43,0x00
)
$ms.Write($headerBytes, 0, $headerBytes.Length)
$qtable = [byte[]]::new(64); for ($i = 0; $i -lt 64; $i++) { $qtable[$i] = 16 }
$ms.Write($qtable, 0, 64)
$sofAndDht = [byte[]]@(
    0xFF,0xC0,0x00,0x0B,0x08, 0x00,0x40, 0x00,0x40, 0x01, 0x01,0x11,0x00,
    0xFF,0xC4,0x00,0x1B,0x00, 0,0,7,1,0,0,0,0,0,0,0,0,0,0,0,0, 0,1,2,3,4,5,6,7,
    0xFF,0xC4,0x00,0x1B,0x10, 0,0,7,1,0,0,0,0,0,0,0,0,0,0,0,0, 0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x14,
    0xFF,0xDA,0x00,0x08,0x01, 0x01,0x00, 0x00,0x3F,0x00
)
$ms.Write($sofAndDht, 0, $sofAndDht.Length)
$rng = New-Object System.Random(2026)
[uint64]$bb = 0; $nb = 0
for ($blk = 0; $blk -lt 64; $blk++) {
    $cat = $rng.Next(1, 7); $amp = $rng.Next(0, (1 -shl $cat))
    $bb = ($bb -shl (3 + $cat)) -bor ($cat -shl $cat) -bor $amp; $nb += 3 + $cat
    for ($k = 0; $k -lt 40; $k++) {
        $sz = $rng.Next(3, 7); $amp = $rng.Next(0, (1 -shl $sz))
        $bb = ($bb -shl (3 + $sz)) -bor ($sz -shl $sz) -bor $amp; $nb += 3 + $sz
        while ($nb -ge 8) {
            $nb -= 8; $b = [byte](($bb -shr $nb) -band 0xFF); $ms.WriteByte($b)
            if ($b -eq 0xFF) { $ms.WriteByte(0x00) }
        }
    }
    $bb = $bb -shl 3; $nb += 3
    while ($nb -ge 8) {
        $nb -= 8; $b = [byte](($bb -shr $nb) -band 0xFF); $ms.WriteByte($b)
        if ($b -eq 0xFF) { $ms.WriteByte(0x00) }
    }
}
if ($nb -gt 0) {
    $pad = (1 -shl (8 - $nb)) - 1
    $b = [byte]((($bb -shl (8 - $nb)) -bor $pad) -band 0xFF); $ms.WriteByte($b)
    if ($b -eq 0xFF) { $ms.WriteByte(0x00) }
}
$ms.WriteByte(0xFF); $ms.WriteByte(0xD9)
[System.IO.File]::WriteAllBytes($jpgPath, $ms.ToArray())
$ms.Dispose()
Run-LzwTest "Arquivo Ja Comprimido (JPG)" $jpgPath

# 6. Modo Debug
Write-Host "--------------------------------------------------"
Write-Host "Testando Modo Debug (--debug)..."
$debugLzw = Join-Path $TMP_DIR "debug.lzw"
$debugRest = Join-Path $TMP_DIR "debug.restaurado"
& $TOOL --debug --com $abaPath $debugLzw | Out-Null
& $TOOL --debug --desc $debugLzw $debugRest | Out-Null
if ((Get-FileHash $abaPath -Algorithm SHA256).Hash -eq (Get-FileHash $debugRest -Algorithm SHA256).Hash) {
    Write-Host "Modo Debug: OK!" -ForegroundColor Green
} else {
    Write-Host "FALHA no modo debug!" -ForegroundColor Red
    exit 1
}

# 7. CLI estrita, protecao de caminho equivalente e arquivos malformados
Write-Host "--------------------------------------------------"
Write-Host "Testando rejeicao de modos invalidos e arquivos malformados..."
$validLzw = Join-Path $TMP_DIR "valid.lzw"
$oneValidLzw = Join-Path $TMP_DIR "one_valid.lzw"
$badOut = Join-Path $TMP_DIR "bad.out"
& $TOOL --com $abaPath $validLzw
& $TOOL --com $oneByte $oneValidLzw

Expect-LzwFail "Alias nao especificado -c"  @("-c", $abaPath, $badOut)
Expect-LzwFail "Alias nao especificado --c" @("--c", $abaPath, $badOut)
Expect-LzwFail "Alias nao especificado -d"  @("-d", $validLzw, $badOut)
Expect-LzwFail "Alias nao especificado --d" @("--d", $validLzw, $badOut)

$sameDotPath = "$TMP_DIR\.\abababa.txt"
Expect-LzwFail "Mesmo arquivo via .\" @("--com", $abaPath, $sameDotPath)
if ([System.IO.File]::ReadAllText($abaPath) -ne "ABABABA") {
    Write-Host "ERRO: Arquivo de entrada foi truncado no teste de caminho equivalente!" -ForegroundColor Red
    exit 1
}

$validBytes = [System.IO.File]::ReadAllBytes($validLzw)
$smallOrig = [byte[]]$validBytes.Clone()
[Array]::Copy([BitConverter]::GetBytes([uint64]3), 0, $smallOrig, 8, 8)
$smallOrigPath = Join-Path $TMP_DIR "bad_small_orig.lzw"
[System.IO.File]::WriteAllBytes($smallOrigPath, $smallOrig)
Expect-LzwFail "Inconsistencia seq_len > remaining_bytes" @("--desc", $smallOrigPath, $badOut)

$oneBytes = [System.IO.File]::ReadAllBytes($oneValidLzw)
$badPad = [byte[]]$oneBytes.Clone()
$badPad[17] = [byte]($badPad[17] -bor 0x05)
$badPadPath = Join-Path $TMP_DIR "bad_padding.lzw"
[System.IO.File]::WriteAllBytes($badPadPath, $badPad)
Expect-LzwFail "Bits de padding nao-zero" @("--desc", $badPadPath, $badOut)

$trailing = New-Object byte[] ($validBytes.Length + 2)
[Array]::Copy($validBytes, $trailing, $validBytes.Length)
$trailing[$validBytes.Length] = 0x99; $trailing[$validBytes.Length + 1] = 0xAA
$trailingPath = Join-Path $TMP_DIR "bad_trailing.lzw"
[System.IO.File]::WriteAllBytes($trailingPath, $trailing)
Expect-LzwFail "Bytes extras no final (trailing)" @("--desc", $trailingPath, $badOut)

Write-Host "CLI estrita e validacao de arquivos malformados: OK!" -ForegroundColor Green

# Limpeza
Remove-Item -Recurse -Force $TMP_DIR

Write-Host "=================================================="
Write-Host "    TODOS OS TESTES CONCLUIDOS COM SUCESSO!       "
Write-Host "=================================================="

if ($OutFile -ne "") {
    Stop-Transcript | Out-Null
    Write-Host "Relatorio em texto salvo em: $OutFile"
}
