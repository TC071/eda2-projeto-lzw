# Script de testes automatizados em PowerShell para lzw_tool
# Uso: powershell -ExecutionPolicy Bypass -File tests/run_tests.ps1 [-o resultado.txt]
param(
    [Alias("o")]
    [string]$OutFile = ""
)

$ErrorActionPreference = "Stop"

# Quando o Windows PowerShell 5.1 e chamado de dentro de uma sessao do PowerShell 7 (pwsh),
# PSModulePath pode apontar primeiro para os modulos do PS7 e quebrar cmdlets como Get-FileHash.
if ($PSVersionTable.PSEdition -eq "Desktop" -and $PSHOME) {
    $ps5Modules = Join-Path $PSHOME "Modules"
    $env:PSModulePath = "$ps5Modules;$env:PSModulePath"
}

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

# 1. Arquivo vazio
$emptyPath = Join-Path $TMP_DIR "vazio.txt"
New-Item -ItemType File -Force -Path $emptyPath | Out-Null
Run-LzwTest "Arquivo Vazio (0 bytes)" $emptyPath

# 2. Arquivo de 1 byte
$oneByte = Join-Path $TMP_DIR "um_byte.txt"
[System.IO.File]::WriteAllText($oneByte, "A")
Run-LzwTest "Arquivo de 1 Byte" $oneByte

# 3. Sequencia ABABABA (caso KwKwK)
$abaPath = Join-Path $TMP_DIR "abababa.txt"
[System.IO.File]::WriteAllText($abaPath, "ABABABA")
Run-LzwTest "Sequencia ABABABA (KwKwK)" $abaPath

# 4. Byte repetido 8.000.000 vezes (> 7.374.720 B para saturar 4096 entradas)
$repPath = Join-Path $TMP_DIR "repetido_8mb.bin"
$repBytes = [byte[]]::new(8000000)
for ($i = 0; $i -lt 8000000; $i++) { $repBytes[$i] = 65 }
[System.IO.File]::WriteAllBytes($repPath, $repBytes)
Run-LzwTest "Byte Repetido (8 MB - satura e congela)" $repPath

# 5. Aliases CLI (-c, --c, -d, --d)
$aliasLzw = Join-Path $TMP_DIR "alias.lzw"
$aliasOut = Join-Path $TMP_DIR "alias.txt"
& $TOOL -c $abaPath $aliasLzw
& $TOOL -d $aliasLzw $aliasOut
if ((Get-FileHash $abaPath -Algorithm SHA256).Hash -ne (Get-FileHash $aliasOut -Algorithm SHA256).Hash) {
    Write-Host "FALHA nos aliases -c/-d!" -ForegroundColor Red
    exit 1
}
& $TOOL --c $abaPath $aliasLzw
& $TOOL --d $aliasLzw $aliasOut
if ((Get-FileHash $abaPath -Algorithm SHA256).Hash -ne (Get-FileHash $aliasOut -Algorithm SHA256).Hash) {
    Write-Host "FALHA nos aliases --c/--d!" -ForegroundColor Red
    exit 1
}
Write-Host "Aliases CLI (-c, --c, -d, --d): OK!" -ForegroundColor Green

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

# 7. Mesmo arquivo fisico com caminhos diferentes (./, ..\, barras, maiusculas):
#    deve falhar SEM truncar/destruir o arquivo de entrada
Write-Host "--------------------------------------------------"
Write-Host "Testando protecao entrada == saida (caminhos equivalentes)..."
$samePath = Join-Path $TMP_DIR "mesmo.txt"
$sameLzw = Join-Path $TMP_DIR "mesmo.lzw"
Copy-Item $abaPath $samePath
& $TOOL --com $abaPath $sameLzw
$sameCases = @(
    @("--com", $samePath, $samePath),
    @("--com", $samePath, ".\$samePath"),
    @("--com", $samePath, ($samePath -replace '\\', '/')),
    @("--com", $samePath, "src\..\$samePath"),
    @("--com", $samePath, $samePath.ToUpper()),
    @("--desc", $sameLzw, ".\$sameLzw")
)
$prevEap = $ErrorActionPreference
$ErrorActionPreference = "Continue"  # stderr esperado nao deve abortar o script (PowerShell 5.1)
foreach ($case in $sameCases) {
    & $TOOL $case[0] $case[1] $case[2] 2>$null
    if ($LASTEXITCODE -eq 0) {
        Write-Host "FALHA: '$($case -join ' ')' deveria ser rejeitado!" -ForegroundColor Red
        exit 1
    }
}
$ErrorActionPreference = $prevEap
if ((Get-FileHash $abaPath -Algorithm SHA256).Hash -ne (Get-FileHash $samePath -Algorithm SHA256).Hash) {
    Write-Host "FALHA: arquivo de entrada foi alterado!" -ForegroundColor Red
    exit 1
}
$sameCheck = Join-Path $TMP_DIR "mesmo_check.txt"
& $TOOL --desc $sameLzw $sameCheck
if ((Get-FileHash $abaPath -Algorithm SHA256).Hash -ne (Get-FileHash $sameCheck -Algorithm SHA256).Hash) {
    Write-Host "FALHA: arquivo comprimido foi alterado!" -ForegroundColor Red
    exit 1
}
Write-Host "Protecao entrada == saida: OK!" -ForegroundColor Green

# Limpeza
Remove-Item -Recurse -Force $TMP_DIR

Write-Host "=================================================="
Write-Host "    TODOS OS TESTES CONCLUIDOS COM SUCESSO!       "
Write-Host "=================================================="

if ($OutFile -ne "") {
    Stop-Transcript | Out-Null
    Write-Host "Relatorio em texto salvo em: $OutFile"
}
