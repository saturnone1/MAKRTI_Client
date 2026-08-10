[CmdletBinding()]
param(
    [ValidateSet('Windows')]
    [string] $Target = 'Windows',
    [ValidateSet('Debug', 'Release')]
    [string] $Configuration = 'Debug',
    [string] $MakRtiHome,
    [switch] $Doctor,
    [switch] $Generate,
    [switch] $Test,
    [switch] $Package,
    [switch] $Clean
)

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
$artifacts = Join-Path $repoRoot 'artifacts'

function Find-Tool {
    param([Parameter(Mandatory)] [string] $Name)
    $tool = Get-Command $Name -ErrorAction SilentlyContinue
    if ($tool) { return $tool.Source }
    if ($Name -eq 'cmake') {
        $vswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
        if (Test-Path -LiteralPath $vswhere) {
            $installations = & $vswhere -all -products '*' -property installationPath
            foreach ($installation in $installations) {
                $candidate = Join-Path $installation 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
                if (Test-Path -LiteralPath $candidate) { return $candidate }
            }
        }
    }
    return $null
}

function Resolve-ProductHome {
    param([string] $Requested, [string] $EnvironmentName)
    if ($Requested) { return [System.IO.Path]::GetFullPath($Requested) }
    $value = [Environment]::GetEnvironmentVariable($EnvironmentName)
    if ($value) { return [System.IO.Path]::GetFullPath($value) }
    return $null
}

function Invoke-Checked {
    param([Parameter(Mandatory)] [string] $FilePath,
          [Parameter(Mandatory)] [string[]] $Arguments)
    Write-Host "> $FilePath $($Arguments -join ' ')"
    & $FilePath @Arguments
    if ($LASTEXITCODE -ne 0) { throw "Command failed with exit code ${LASTEXITCODE}: $FilePath" }
}

$python = Find-Tool 'python'
$cmake = Find-Tool 'cmake'
$dotnet = Find-Tool 'dotnet'
$resolvedMakRti = Resolve-ProductHome $MakRtiHome 'MAKRTI_HOME'

if ($Doctor) {
    $checks = [System.Collections.Generic.List[object]]::new()
    function Add-Check([string] $Name, [bool] $Ok, [string] $Detail, [bool] $Required = $true) {
        $status = if ($Ok) { 'OK' } elseif ($Required) { 'FAIL' } else { 'WARN' }
        $checks.Add([pscustomobject]@{ status = $status; name = $Name; detail = $Detail; required = $Required })
        $color = if ($status -eq 'OK') { 'Green' } elseif ($status -eq 'WARN') { 'Yellow' } else { 'Red' }
        Write-Host "[$status] ${Name}: $Detail" -ForegroundColor $color
    }
    Add-Check 'Python' ([bool]$python) $(if ($python) { $python } else { 'python was not found' })
    Add-Check 'CMake' ([bool]$cmake) $(if ($cmake) { $cmake } else { 'cmake was not found' })
    Add-Check '.NET SDK' ([bool]$dotnet) $(if ($dotnet) { $dotnet } else { '.NET SDK was not found' })
    $vswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
    $visualStudio = if (Test-Path -LiteralPath $vswhere) {
        & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    }
    Add-Check 'MSVC x64 toolset' ([bool]$visualStudio) `
        $(if ($visualStudio) { $visualStudio } else { 'Visual Studio C++ x64 tools were not found' })
    Add-Check 'MAK RTI 4.6.1' ([bool]($resolvedMakRti -and (Test-Path -LiteralPath $resolvedMakRti))) `
        $(if ($resolvedMakRti) { $resolvedMakRti } else { 'Set MAKRTI_HOME or pass -MakRtiHome' }) $false
    $rtiExec = $null
    if ($resolvedMakRti -and (Test-Path -LiteralPath $resolvedMakRti)) {
        $rtiExec = Get-ChildItem -LiteralPath $resolvedMakRti -Filter 'rtiexec.exe' -File -Recurse -ErrorAction SilentlyContinue | Select-Object -First 1
    }
    Add-Check 'rtiexec' ([bool]$rtiExec) `
        $(if ($rtiExec) { $rtiExec.FullName } else { 'Checked only when MAKRTI_HOME is available' }) $false
    $license = [Environment]::GetEnvironmentVariable('MAKRTI_LICENSE_FILE')
    Add-Check 'MAK license setting' ([bool]$license) `
        $(if ($license) { 'MAKRTI_LICENSE_FILE is set' } else { 'Inject the license for integration tests; never commit it' }) $false
    Add-Check 'RID template' (Test-Path -LiteralPath (Join-Path $repoRoot 'config\rid\rid.mtl.template')) `
        'config/rid/rid.mtl.template'
    if ($python) {
        try {
            Invoke-Checked $python @(
                (Join-Path $repoRoot 'tools\validate-fom.py'),
                '--fdd', (Join-Path $repoRoot 'definitions\fom\Simulation.xml'),
                '--bindings', (Join-Path $repoRoot 'definitions\bindings\client-bindings.xml'),
                '--generated', (Join-Path $repoRoot 'generated'))
            Add-Check 'FOM contract' $true 'FDD, bindings and generated hash are valid'
        } catch { Add-Check 'FOM contract' $false $_.Exception.Message }
    }
    New-Item -ItemType Directory -Force -Path $artifacts | Out-Null
    $report = [pscustomobject]@{
        checked_at = [DateTimeOffset]::Now.ToString('o')
        ready_for_mock = -not ($checks | Where-Object { $_.required -and $_.status -eq 'FAIL' })
        checks = $checks
    }
    $report | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $artifacts 'BUILD-DOCTOR.json') -Encoding utf8
    if (-not $report.ready_for_mock) {
        throw 'Doctor found one or more required failures. See artifacts/BUILD-DOCTOR.json.'
    }
    return
}

if (-not $python) { throw 'Python is required. Run .\build.ps1 -Doctor for details.' }

if ($Generate) {
    Invoke-Checked $python @(
        (Join-Path $repoRoot 'tools\validate-fom.py'),
        '--fdd', (Join-Path $repoRoot 'definitions\fom\Simulation.xml'),
        '--bindings', (Join-Path $repoRoot 'definitions\bindings\client-bindings.xml'))
    Invoke-Checked $python @(
        (Join-Path $repoRoot 'tools\generate-bindings.py'),
        '--fdd', (Join-Path $repoRoot 'definitions\fom\Simulation.xml'),
        '--bindings', (Join-Path $repoRoot 'definitions\bindings\client-bindings.xml'),
        '--output', (Join-Path $repoRoot 'generated'))
    if ($PSBoundParameters.Count -eq 1) { return }
}

if (-not $cmake) { throw 'CMake is required. Run .\build.ps1 -Doctor for details.' }
$buildDirectory = Join-Path $repoRoot 'build\windows'
if ($Clean -and (Test-Path -LiteralPath $buildDirectory)) {
    $resolvedBuild = [System.IO.Path]::GetFullPath($buildDirectory)
    $expectedPrefix = [System.IO.Path]::GetFullPath($repoRoot).TrimEnd('\') + '\'
    if (-not $resolvedBuild.StartsWith($expectedPrefix, [StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to clean outside repository: $resolvedBuild"
    }
    Remove-Item -LiteralPath $resolvedBuild -Recurse -Force
}

$configure = @('-S', $repoRoot, '-B', $buildDirectory, '-A', 'x64')
Invoke-Checked $cmake $configure
Invoke-Checked $cmake @('--build', $buildDirectory, '--config', $Configuration)
if ($Test) {
    $ctest = Join-Path (Split-Path -Parent $cmake) 'ctest.exe'
    if (-not (Test-Path -LiteralPath $ctest)) { $ctest = Find-Tool 'ctest' }
    if (-not $ctest) { throw 'ctest was not found.' }
    Invoke-Checked $ctest @('--test-dir', $buildDirectory, '-C', $Configuration, '--output-on-failure')
    if (-not $dotnet) { throw '.NET SDK is required for the managed P/Invoke test.' }
    $nativeDirectory = Join-Path $buildDirectory $Configuration
    $oldPath = $env:PATH
    try {
        $env:PATH = "$nativeDirectory;$oldPath"
        Invoke-Checked $dotnet @(
            'run', '--project', (Join-Path $repoRoot 'tests\dotnet\MAKRTI.Client.Tests.csproj'),
            '--configuration', $Configuration, '--framework', 'net10.0', '--',
            (Join-Path $repoRoot 'config\makrti_client.mock.xml'))
    } finally {
        $env:PATH = $oldPath
    }
}
if ($Package) {
    $packageScript = Join-Path $repoRoot 'tools\package.ps1'
    & $packageScript -Configuration $Configuration -BuildDirectory $buildDirectory
}
