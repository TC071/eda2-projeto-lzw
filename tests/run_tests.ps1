# Script de testes automatizados em PowerShell para lzw_tool
$ErrorActionPreference = "Stop"

$TOOL = ".\lzw_tool.exe"
$TMP_DIR = "tests\tmp"

if (-not (Test-Path $TOOL)) {
    Write-Host "Executável $TOOL não encontrado. Compilando..."
    make
}

if (-not (Test-Path $TMP_DIR)) {
    New-Item -ItemType Directory -Path $TMP_DIR | Out-Null
}

Write-Host "=================================================="
Write-Host "    Iniciando Bateria de Testes (PowerShell)     "
Write-Host "=================================================="

function Run-LzwTest($name, $inputFile) {
    $base = [System.IO.Path]::GetFileName($inputFile)
    $compFile = Join-Path $TMP_DIR "$base.lzw"
    $decompFile = Join-Path $TMP_DIR "$base.restaurado"

    Write-Host -NoNewline "Testando: $name ... "

    # Comprime
    & $TOOL --com $inputFile $compFile
    if ($LASTEXITCODE -ne 0) {
        Write-Host "FALHA na compressão!" -ForegroundColor Red
        exit 1
    }

    # Descomprime
    & $TOOL --desc $compFile $decompFile
    if ($LASTEXITCODE -ne 0) {
        Write-Host "FALHA na descompressão!" -ForegroundColor Red
        exit 1
    }

    # Compara Hash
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

# 1. Arquivo vazio
$emptyPath = Join-Path $TMP_DIR "vazio.txt"
New-Item -ItemType File -Force -Path $emptyPath | Out-Null
Run-LzwTest "Arquivo Vazio (0 bytes)" $emptyPath

# 2. Arquivo de 1 byte
$oneByte = Join-Path $TMP_DIR "um_byte.txt"
Set-Content -NoNewline -Path $oneByte -Value "A"
Run-LzwTest "Arquivo de 1 Byte" $oneByte

# 3. Sequência ABABABA (caso KwKwK)
$abaPath = Join-Path $TMP_DIR "abababa.txt"
Set-Content -NoNewline -Path $abaPath -Value "ABABABA"
Run-LzwTest "Sequência ABABABA (KwKwK)" $abaPath

# 4. Byte repetido 60.000 vezes (preenche dicionário e congela)
$repPath = Join-Path $TMP_DIR "repetido_60k.bin"
$repBytes = [byte[]]::new(60000)
for ($i = 0; $i -lt 60000; $i++) { $repBytes[$i] = 65 }
[System.IO.File]::WriteAllBytes($repPath, $repBytes)
Run-LzwTest "Byte Repetido (60 KB - ativa congelamento)" $repPath

# 5. Modo Debug
Write-Host "--------------------------------------------------"
Write-Host "Testando Modo Debug (--debug)..."
$debugLzw = Join-Path $TMP_DIR "debug.lzw"
$debugRest = Join-Path $TMP_DIR "debug.restaurado"
& $TOOL --debug --com $abaPath $debugLzw | Out-Null
& $TOOL --debug --desc $debugLzw $debugRest | Out-Null
$hAba = (Get-FileHash $abaPath -Algorithm SHA256).Hash
$hRest = (Get-FileHash $debugRest -Algorithm SHA256).Hash
if ($hAba -eq $hRest) {
    Write-Host "Modo Debug: OK!" -ForegroundColor Green
} else {
    Write-Host "FALHA no modo debug!" -ForegroundColor Red
    exit 1
}

# Limpeza
Remove-Item -Recurse -Force $TMP_DIR

Write-Host "=================================================="
Write-Host "    TODOS OS TESTES CONCLUÍDOS COM SUCESSO!       "
Write-Host "=================================================="

