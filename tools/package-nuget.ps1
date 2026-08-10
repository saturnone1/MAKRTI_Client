[CmdletBinding()]
param(
    [string] $WindowsNativePath,
    [string] $LinuxNativePath,
    [switch] $SkipLinuxConsumer
)

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$artifacts = Join-Path $repoRoot 'artifacts'
$packageOutput = Join-Path $artifacts 'nuget'
$nativeRoot = Join-Path $artifacts 'nuget-native'
$windowsNative = if ($WindowsNativePath) {
    [System.IO.Path]::GetFullPath($WindowsNativePath)
} else {
    Join-Path $repoRoot 'build\windows\Release\makrti_c.dll'
}
$linuxNative = if ($LinuxNativePath) {
    [System.IO.Path]::GetFullPath($LinuxNativePath)
} else {
    Join-Path $artifacts 'makrti-client-rocky9-x64\lib64\libmakrti_c.so'
}

foreach ($required in @($windowsNative, $linuxNative)) {
    if (-not (Test-Path -LiteralPath $required -PathType Leaf)) {
        throw "Required native runtime was not found: $required"
    }
}

$repoPrefix = [System.IO.Path]::GetFullPath($repoRoot).TrimEnd('\') + '\'
foreach ($target in @($packageOutput, $nativeRoot, (Join-Path $artifacts 'nuget-packages-windows'))) {
    $resolved = [System.IO.Path]::GetFullPath($target)
    if (-not $resolved.StartsWith($repoPrefix, [StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to modify a path outside the repository: $resolved"
    }
    if (Test-Path -LiteralPath $resolved) { Remove-Item -LiteralPath $resolved -Recurse -Force }
}

$winRid = Join-Path $nativeRoot 'win-x64'
$linuxRid = Join-Path $nativeRoot 'linux-x64'
New-Item -ItemType Directory -Force -Path $winRid, $linuxRid, $packageOutput | Out-Null
Copy-Item -LiteralPath $windowsNative -Destination (Join-Path $winRid 'makrti_c.dll')
Copy-Item -LiteralPath $linuxNative -Destination (Join-Path $linuxRid 'libmakrti_c.so')

$project = Join-Path $repoRoot 'dotnet\src\MAKRTI.Client\MAKRTI.Client.csproj'
dotnet pack $project --configuration Release --output $packageOutput `
    "-p:NativeAssetsRoot=$nativeRoot"
if ($LASTEXITCODE -ne 0) { throw "dotnet pack failed: $LASTEXITCODE" }

$packagesFound = @(Get-ChildItem -LiteralPath $packageOutput -Filter 'MAKRTI.Client.0.2.0.nupkg')
if ($packagesFound.Count -ne 1) {
    throw "Expected exactly one MAKRTI.Client.0.2.0.nupkg, found $($packagesFound.Count)"
}
$package = $packagesFound[0]
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [System.IO.Compression.ZipFile]::OpenRead($package.FullName)
try {
    $entries = @($archive.Entries | ForEach-Object { $_.FullName })
    $requiredEntries = @(
        'lib/net8.0/MAKRTI.Client.dll',
        'lib/net10.0/MAKRTI.Client.dll',
        'runtimes/win-x64/native/makrti_c.dll',
        'runtimes/linux-x64/native/libmakrti_c.so'
    )
    foreach ($entry in $requiredEntries) {
        if ($entry -notin $entries) { throw "NuGet package is missing required entry: $entry" }
    }
} finally {
    $archive.Dispose()
}

$oldPackages = $env:NUGET_PACKAGES
try {
    $env:NUGET_PACKAGES = Join-Path $artifacts 'nuget-packages-windows'
    $consumer = Join-Path $repoRoot 'tests\nuget-consumer\MAKRTI.NuGet.Consumer.csproj'
    dotnet restore $consumer --configfile `
        (Join-Path $repoRoot 'tests\nuget-consumer\NuGet.Config') --runtime win-x64 --force
    if ($LASTEXITCODE -ne 0) { throw "Windows NuGet consumer restore failed: $LASTEXITCODE" }
    dotnet run --project $consumer --configuration Release --runtime win-x64 `
        --no-restore -- (Join-Path $repoRoot 'config\makrti_client.mock.xml')
    if ($LASTEXITCODE -ne 0) { throw "Windows NuGet consumer failed: $LASTEXITCODE" }
} finally {
    $env:NUGET_PACKAGES = $oldPackages
}

if (-not $SkipLinuxConsumer) {
    $docker = Get-Command docker -ErrorAction SilentlyContinue
    if (-not $docker) { throw 'Docker is required for the Rocky Linux NuGet consumer test.' }
    $mount = "$($repoRoot.Replace('\', '/')):/workspace"
    docker run --rm --volume $mount --workdir /workspace makrti-client-build:rocky9 `
        bash ./tools/test-nuget.sh /workspace/artifacts/nuget
    if ($LASTEXITCODE -ne 0) { throw "Rocky Linux NuGet consumer failed: $LASTEXITCODE" }
}

Write-Host "NuGet package created and verified: $($package.FullName)"
