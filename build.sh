#!/usr/bin/env bash
set -euo pipefail

configuration=Release
run_doctor=false
run_generate=false
run_tests=false
run_package=false
clean=false

while (($#)); do
  case "$1" in
    --configuration) configuration="${2:?missing configuration}"; shift 2 ;;
    --doctor) run_doctor=true; shift ;;
    --generate) run_generate=true; shift ;;
    --test) run_tests=true; shift ;;
    --package) run_package=true; shift ;;
    --clean) clean=true; shift ;;
    *) echo "Unknown argument: $1" >&2; exit 2 ;;
  esac
done

case "$configuration" in Debug|Release) ;; *) echo "Configuration must be Debug or Release" >&2; exit 2 ;; esac

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
build_dir="$repo_root/build/linux"
python="$(command -v python3 || true)"
cmake="$(command -v cmake || true)"

if $run_doctor; then
  [[ -n "$python" ]] && echo "[OK] Python: $python" || { echo "[FAIL] Python 3 not found"; exit 1; }
  [[ -n "$cmake" ]] && echo "[OK] CMake: $cmake" || { echo "[FAIL] CMake not found"; exit 1; }
  command -v c++ >/dev/null && echo "[OK] C++ compiler: $(command -v c++)" || { echo "[FAIL] C++ compiler not found"; exit 1; }
  if [[ -f /etc/os-release ]]; then
    . /etc/os-release
    echo "[INFO] OS: ${PRETTY_NAME:-unknown}"
    if [[ "${ID:-}" == "rocky" && "${VERSION_ID%%.*}" == "9" ]]; then
      echo "[OK] Rocky Linux 9 target"
    else
      echo "[WARN] Validation target is Rocky Linux 9; current OS is ${ID:-unknown} ${VERSION_ID:-unknown}"
    fi
  fi
  "$python" "$repo_root/tools/validate-fom.py" \
    --fdd "$repo_root/definitions/fom/Simulation.xml" \
    --bindings "$repo_root/definitions/bindings/client-bindings.xml" \
    --generated "$repo_root/generated"
  $run_generate || $run_tests || $run_package || exit 0
fi

[[ -n "$python" ]] || { echo "Python 3 is required" >&2; exit 1; }
[[ -n "$cmake" ]] || { echo "CMake is required" >&2; exit 1; }

if $run_generate; then
  "$python" "$repo_root/tools/validate-fom.py" \
    --fdd "$repo_root/definitions/fom/Simulation.xml" \
    --bindings "$repo_root/definitions/bindings/client-bindings.xml"
  "$python" "$repo_root/tools/generate-bindings.py" \
    --fdd "$repo_root/definitions/fom/Simulation.xml" \
    --bindings "$repo_root/definitions/bindings/client-bindings.xml" \
    --output "$repo_root/generated"
  $run_tests || $run_package || exit 0
fi

if $clean && [[ -d "$build_dir" ]]; then
  case "$build_dir" in "$repo_root"/build/linux) "$cmake" -E remove_directory "$build_dir" ;; *) exit 3 ;; esac
fi

generator=()
command -v ninja >/dev/null && generator=(-G Ninja)
"$cmake" -S "$repo_root" -B "$build_dir" "${generator[@]}" \
  -DCMAKE_BUILD_TYPE="$configuration" \
  -DMAKRTI_BUILD_TESTS=ON -DMAKRTI_BUILD_CLI=ON \
  -DMAKRTI_BUILD_SHARED=ON -DMAKRTI_BUILD_C_API=ON
"$cmake" --build "$build_dir" --config "$configuration"

if $run_tests; then
  ctest --test-dir "$build_dir" -C "$configuration" --output-on-failure
  if command -v dotnet >/dev/null; then
    LD_LIBRARY_PATH="$build_dir:${LD_LIBRARY_PATH:-}" dotnet run \
      --project "$repo_root/tests/dotnet/MAKRTI.Client.Tests.csproj" \
      --configuration "$configuration" --framework net10.0 -- \
      "$repo_root/config/makrti_client.mock.xml"
  else
    echo "[WARN] dotnet not found; managed P/Invoke test skipped"
  fi
fi
if $run_package; then
  bash "$repo_root/tools/package-linux.sh" "$configuration" "$build_dir"
fi
