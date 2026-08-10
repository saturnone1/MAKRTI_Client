#!/usr/bin/env bash
set -euo pipefail

package_source="${1:?NuGet package source directory is required}"
repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
consumer="$repo_root/tests/nuget-consumer/MAKRTI.NuGet.Consumer.csproj"
packages="$repo_root/artifacts/nuget-packages-linux"

case "$package_source" in "$repo_root"/artifacts/*) ;; *) echo "unsafe package source" >&2; exit 3 ;; esac
case "$packages" in "$repo_root"/artifacts/*) ;; *) echo "unsafe package cache" >&2; exit 3 ;; esac

cmake -E remove_directory "$packages"
mkdir -p "$packages"
export NUGET_PACKAGES="$packages"

dotnet restore "$consumer" \
  --configfile "$repo_root/tests/nuget-consumer/NuGet.Config" \
  --runtime linux-x64 --force
dotnet run --project "$consumer" --configuration Release --runtime linux-x64 \
  --no-restore -- "$repo_root/config/makrti_client.mock.xml"
