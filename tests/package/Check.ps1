param([string]$Root = (Split-Path -Parent (Split-Path -Parent $PSScriptRoot)))
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$dist = Join-Path $Root 'dist'
function Test-TraceZip([string]$Archive, [string[]]$Expected) {
    $zip = [IO.Compression.ZipFile]::OpenRead((Join-Path $dist $Archive))
    try {
        $names = @($zip.Entries | ForEach-Object { $_.FullName.Replace('\','/') })
        foreach ($item in $Expected) {
            if ($names -cnotcontains "BJUT-Trace/$item") { throw "$Archive missing $item" }
        }
        foreach ($item in $names) {
            if ($item -notlike 'BJUT-Trace/*' -or $item -match '(^|/)(\.git|\.vs|out|dist|__pycache__|\.\.)(/|$)|\.db(-\w+)?$|\.pdb$|IMPLEMENTATION_PLAN\.md$') {
                throw "Unexpected item in $Archive ($item)"
            }
        }
        if ($Archive -like '*source*' -and ($names -match '\.(exe|obj|lib|dll)$')) { throw 'Build outputs in source archive' }
    } finally { $zip.Dispose() }
}
Test-TraceZip 'BJUT-Trace-source.zip' @('BJUT-Trace.slnx','LICENSE','.gitignore','src/desktop/Trace.vcxproj','src/core/TraceCore.vcxproj','tests/TraceTests.vcxproj','assets/models/Pingleyuan.blend','scripts/package.ps1','docs/verification.md')
Test-TraceZip 'BJUT-Trace-x64.zip' @('BJUT-Trace.exe','Demo.cmd','Quickstart.txt','LICENSE','BJUT-Trace-source.zip')
$exe = Get-Item -LiteralPath (Join-Path $dist 'BJUT-Trace\BJUT-Trace.exe')
if ($exe.VersionInfo.ProductName -ne 'BJUT-Trace') { throw 'Missing version metadata' }
if ((Get-FileHash -LiteralPath $exe.FullName).Hash -ne (Get-FileHash -LiteralPath (Join-Path $Root 'out\x64\Release\BJUT-Trace.exe')).Hash) {
    throw 'Portable executable does not match tested Release output'
}
Write-Output 'PASS  package contents, release identity and source layout'
