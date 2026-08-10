[CmdletBinding()]
param([ValidateSet('Debug', 'Release')] [string] $Configuration = 'Release')

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$image = 'makrti-client-build:rocky9'

docker build --file (Join-Path $repoRoot 'docker\rocky9\Dockerfile') --tag $image $repoRoot
if ($LASTEXITCODE -ne 0) { throw "Rocky Linux 9 build image failed: $LASTEXITCODE" }

$mount = "$($repoRoot.Replace('\', '/')):/workspace"
docker run --rm --volume $mount --workdir /workspace $image `
    bash ./build.sh --doctor --clean --configuration $Configuration --test --package
if ($LASTEXITCODE -ne 0) { throw "Rocky Linux 9 validation failed: $LASTEXITCODE" }
