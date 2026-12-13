param(
    [ValidateSet('Debug', 'Release')][string]$Configuration = 'Release',
    [switch]$Rebuild,
    [switch]$Test,
    [switch]$Benchmark,
    [switch]$Software,
    [switch]$LongIdle,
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
if (-not ($Test -or $Benchmark -or $Software -or $LongIdle)) { return }
$previousTemp = $env:TEMP
$previousTmp = $env:TMP
$folder = Join-Path $root "out\checks\$Configuration"
New-Item -ItemType Directory -Path $folder -Force | Out-Null
function Invoke-TraceVerification([string]$Mode, [string[]]$Reports, [string]$Directory = 'BJUT-Trace-Review') {
    $paths = foreach ($report in $Reports) { Join-Path $folder "$Directory\$report" }
    foreach ($file in $paths) {
        if (Test-Path -LiteralPath $file) { Remove-Item -LiteralPath $file }
    }
    $process = Start-Process -FilePath "$bin\BJUT-Trace.exe" -ArgumentList $Mode -WindowStyle Hidden -PassThru -Wait
    foreach ($file in $paths) {
        if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "$Mode did not produce $file" }
        Get-Content -LiteralPath $file -Encoding UTF8
    }
    if ($process.ExitCode -ne 0) { throw "$Mode failed" }
}
Push-Location -LiteralPath $folder
try {
    $env:TEMP = $folder
    $env:TMP = $folder
    if ($Test) {
        & "$bin\TraceTests.exe"
        if ($LASTEXITCODE -ne 0) { throw 'Core or render test failed' }
        Invoke-TraceVerification '--smoke' 'startup.txt'
        Invoke-TraceVerification '--verify' @('checks.txt', 'business.txt')
    }
    if ($LongIdle) {
        & "$bin\TraceTests.exe" --long-idle
        if ($LASTEXITCODE -ne 0) { throw 'LAN idle check failed' }
    }
    if ($Software) { Invoke-TraceVerification '--verify-software' @('checks.txt', 'business.txt') 'BJUT-Trace-CPU' }
    if ($Benchmark) {
        & "$bin\TraceTests.exe" --measure
        if ($LASTEXITCODE -ne 0) { throw 'Data benchmark failed' }
        Get-Content -LiteralPath (Join-Path $folder 'data.csv')
        Invoke-TraceVerification '--benchmark' @('frames.csv','timers.csv')
    }
} finally {
    $env:TEMP = $previousTemp
    $env:TMP = $previousTmp
    Pop-Location
}
