param(
    [ValidateSet('Debug', 'Release')][string]$Configuration = 'Release',
    [switch]$Rebuild,
    [switch]$Test,
    [switch]$Benchmark,
    [string]$MSBuild
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (-not $MSBuild) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path -LiteralPath $vswhere) {
        $MSBuild = & $vswhere -latest -products '*' -version '[18.0,19.0)' -requires Microsoft.Component.MSBuild -find 'MSBuild\Current\Bin\amd64\MSBuild.exe' | Select-Object -First 1
    }
    if (-not $MSBuild) { $MSBuild = (Get-Command 'MSBuild.exe').Source }
}
$target = if ($Rebuild) { 'Rebuild' } else { 'Build' }
& $MSBuild "$root\BJUT-Trace.slnx" /nologo /m:3 /v:minimal /t:$target /p:Platform=x64 /p:Configuration=$Configuration
if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
$bin = Join-Path $root "out\x64\$Configuration"
if (-not ($Test -or $Benchmark)) { return }
$previousTemp = $env:TEMP
$previousTmp = $env:TMP
$folder = Join-Path $root "out\checks\$Configuration"
New-Item -ItemType Directory -Path $folder -Force | Out-Null
function Invoke-TraceVerification([string]$Mode, [string]$Report) {
    $process = Start-Process -FilePath "$bin\BJUT-Trace.exe" -ArgumentList $Mode -WindowStyle Hidden -PassThru -Wait
    $file = Join-Path $folder "BJUT-Trace-Review\$Report"
    if (Test-Path -LiteralPath $file) { Get-Content -LiteralPath $file -Encoding UTF8 }
    if ($process.ExitCode -ne 0 -or !(Test-Path -LiteralPath $file)) { throw "$Mode failed" }
}
Push-Location -LiteralPath $folder
try {
    $env:TEMP = $folder
    $env:TMP = $folder
    if ($Test) {
        & "$bin\TraceTests.exe"
        if ($LASTEXITCODE -ne 0) { throw 'Core or render test failed' }
        Invoke-TraceVerification '--verify' 'checks.txt'
    }
    if ($Benchmark) { Invoke-TraceVerification '--benchmark' 'frames.csv' }
} finally {
    $env:TEMP = $previousTemp
    $env:TMP = $previousTmp
    Pop-Location
}
