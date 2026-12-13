param([string]$MSBuild)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
& (Join-Path $PSScriptRoot 'build.ps1') -Configuration Release -Rebuild -Test -MSBuild $MSBuild
if ($LASTEXITCODE -ne 0) { throw 'Release validation failed' }
Add-Type -AssemblyName System.IO.Compression.FileSystem
$dist = Join-Path $root 'dist'
$portable = Join-Path $dist 'BJUT-Trace'
New-Item -ItemType Directory -Path $portable -Force | Out-Null

function New-TraceArchive([string]$OutputPath, [string]$Base, [string[]]$Entries) {
    $stream = [IO.File]::Open($OutputPath, [IO.FileMode]::Create)
    try {
        $zip = [IO.Compression.ZipArchive]::new($stream, [IO.Compression.ZipArchiveMode]::Create)
        try {
            foreach ($relative in $Entries) {
                $target = 'BJUT-Trace/' + $relative.Replace('\','/')
                [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, (Join-Path $Base $relative), $target, [IO.Compression.CompressionLevel]::Optimal) | Out-Null
            }
        } finally { $zip.Dispose() }
    } finally { $stream.Dispose() }
}

# Select reproducible input files even when rebuilding from an extracted source archive.
$inputs = @('BJUT-Trace.slnx','README.md','LICENSE','.clang-format','.gitattributes','.gitignore')
foreach ($directory in 'assets','build','src','tests','tools','scripts','docs') {
    $inputs += @(Get-ChildItem -LiteralPath (Join-Path $root $directory) -Recurse -File -Force |
        Where-Object { $_.Extension -in @('.h','.cpp','.inc','.rc','.ico','.jpg','.mesh','.blend','.glb','.md','.csv','.txt','.props','.vcxproj','.filters','.ps1','.cmd','.py') } |
        ForEach-Object { $_.FullName.Substring($root.Length+1) })
}
$source = Join-Path $dist 'BJUT-Trace-source.zip'
New-TraceArchive $source $root ($inputs | Sort-Object -Unique)
Copy-Item -LiteralPath $source,(Join-Path $root 'out\x64\Release\BJUT-Trace.exe'),(Join-Path $root 'LICENSE'),(Join-Path $PSScriptRoot 'Demo.cmd') -Destination $portable -Force
$guide = [IO.File]::ReadAllText((Join-Path $root 'docs\Quickstart.txt'),[Text.Encoding]::UTF8)
[IO.File]::WriteAllText((Join-Path $portable 'Quickstart.txt'),($guide -replace "\r?\n",[Environment]::NewLine),[Text.UTF8Encoding]::new($true))
$bundle = Join-Path $dist 'BJUT-Trace-x64.zip'
New-TraceArchive $bundle $portable @('BJUT-Trace.exe','Demo.cmd','Quickstart.txt','LICENSE','BJUT-Trace-source.zip')
& (Join-Path $root 'tests\package\Check.ps1') -Root $root
$checksums = foreach ($path in $source,$bundle,(Join-Path $portable 'BJUT-Trace.exe')) {
    $digest = (Get-FileHash -Algorithm SHA256 -LiteralPath $path).Hash.ToLowerInvariant()
    $digest + '  ' + $path.Substring($dist.Length+1).Replace('\','/')
}
$checksums | Set-Content -LiteralPath (Join-Path $dist 'SHA256SUMS.txt') -Encoding ascii
Write-Output "Ready: $bundle"
