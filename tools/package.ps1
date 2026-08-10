[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release')]
    [string] $Configuration = 'Release',
    [Parameter(Mandatory)]
    [string] $BuildDirectory
)

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$artifacts = Join-Path $repoRoot 'artifacts'
$stage = Join-Path $artifacts "makrti-client-$Configuration"
$archive = Join-Path $artifacts "makrti-client-$Configuration.zip"
$repoPrefix = [System.IO.Path]::GetFullPath($repoRoot).TrimEnd('\') + '\'

foreach ($target in @($stage, $archive)) {
    $resolved = [System.IO.Path]::GetFullPath($target)
    if (-not $resolved.StartsWith($repoPrefix, [StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to modify a path outside the repository: $resolved"
    }
    if (Test-Path -LiteralPath $resolved) { Remove-Item -LiteralPath $resolved -Recurse -Force }
}

$cmakeCommand = Get-Command cmake -ErrorAction SilentlyContinue
$cmakePath = if ($cmakeCommand) { $cmakeCommand.Source } else { $null }
if (-not $cmakePath) {
    $vswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path -LiteralPath $vswhere) {
        foreach ($installation in (& $vswhere -all -products '*' -property installationPath)) {
            $candidate = Join-Path $installation 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
            if (Test-Path -LiteralPath $candidate) { $cmakePath = $candidate; break }
        }
    }
}
if (-not $cmakePath) { throw 'CMake was not found.' }

New-Item -ItemType Directory -Force -Path $artifacts | Out-Null
& $cmakePath --install ([System.IO.Path]::GetFullPath($BuildDirectory)) `
    --config $Configuration --prefix $stage
if ($LASTEXITCODE -ne 0) { throw "CMake install failed with exit code $LASTEXITCODE" }

$consumerBuild = Join-Path $repoRoot 'build\package-consumer'
$resolvedConsumerBuild = [System.IO.Path]::GetFullPath($consumerBuild)
if (-not $resolvedConsumerBuild.StartsWith($repoPrefix, [StringComparison]::OrdinalIgnoreCase)) {
    throw "Refusing to modify a path outside the repository: $resolvedConsumerBuild"
}
if (Test-Path -LiteralPath $resolvedConsumerBuild) {
    Remove-Item -LiteralPath $resolvedConsumerBuild -Recurse -Force
}
& $cmakePath -S (Join-Path $repoRoot 'tests\consumer') -B $resolvedConsumerBuild -A x64 `
    "-DCMAKE_PREFIX_PATH=$stage"
if ($LASTEXITCODE -ne 0) { throw "Package consumer configure failed with exit code $LASTEXITCODE" }
& $cmakePath --build $resolvedConsumerBuild --config $Configuration
if ($LASTEXITCODE -ne 0) { throw "Package consumer build failed with exit code $LASTEXITCODE" }
$consumerExecutable = Join-Path $resolvedConsumerBuild "$Configuration\makrti_consumer.exe"
& $consumerExecutable
if ($LASTEXITCODE -ne 0) { throw "Package consumer smoke test failed with exit code $LASTEXITCODE" }

$manifest = Get-ChildItem -LiteralPath $stage -Recurse -File | Sort-Object FullName | ForEach-Object {
    [pscustomobject]@{
        path = [System.IO.Path]::GetRelativePath($stage, $_.FullName).Replace('\', '/')
        sha256 = (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
        size = $_.Length
    }
}
$manifest | ConvertTo-Json -Depth 3 | Set-Content -LiteralPath (Join-Path $stage 'manifest.json') -Encoding utf8
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $archive -CompressionLevel Optimal
Write-Host "Package created: $archive"
