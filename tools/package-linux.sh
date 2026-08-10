#!/usr/bin/env bash
set -euo pipefail

configuration="${1:-Release}"
build_dir="${2:?build directory is required}"
repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
artifacts="$repo_root/artifacts"
stage="$artifacts/makrti-client-rocky9-x64"
archive="$artifacts/makrti-client-rocky9-x64.tar.gz"
consumer_build="$repo_root/build/package-consumer-linux"

case "$stage" in "$repo_root"/artifacts/*) ;; *) echo "unsafe stage path" >&2; exit 3 ;; esac
case "$consumer_build" in "$repo_root"/build/*) ;; *) echo "unsafe consumer path" >&2; exit 3 ;; esac

cmake -E remove_directory "$stage"
cmake -E remove_directory "$consumer_build"
rm -f -- "$archive"
mkdir -p "$artifacts"

cmake --install "$build_dir" --config "$configuration" --prefix "$stage"
cmake -S "$repo_root/tests/consumer" -B "$consumer_build" \
  -DCMAKE_BUILD_TYPE="$configuration" -DCMAKE_PREFIX_PATH="$stage"
cmake --build "$consumer_build" --config "$configuration"
"$consumer_build/makrti_consumer"

(
  cd "$stage"
  find . -type f -print0 | sort -z | xargs -0 sha256sum > manifest.sha256
)
tar -C "$artifacts" -czf "$archive" "$(basename "$stage")"
echo "Package created: $archive"
