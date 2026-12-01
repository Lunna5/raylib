#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITPPC="${DEVKITPPC:-${DEVKITPRO}/devkitPPC}"

TARGET="${1:-all}"
JOBS="$(nproc 2>/dev/null || echo 4)"

build_preset() {
    local preset="$1"
    local label="$2"
    echo "============================================================"
    echo " [OGC Tests] Configuring & building preset: ${label} (${preset})"
    echo "============================================================"
    cmake --preset "${preset}" -DBUILD_TESTS=ON
    cmake --build --preset "${preset}" -j"${JOBS}"
}

cd "${REPO_ROOT}"

case "${TARGET}" in
    wii)
        build_preset "wii" "Nintendo Wii"
        cp -f "${REPO_ROOT}/build-wii/compile_commands.json" "${REPO_ROOT}/compile_commands.json"
        ;;
    gc|gamecube)
        build_preset "gamecube" "Nintendo GameCube"
        cp -f "${REPO_ROOT}/build-gc/compile_commands.json" "${REPO_ROOT}/compile_commands.json"
        ;;
    all)
        build_preset "wii" "Nintendo Wii"
        build_preset "gamecube" "Nintendo GameCube"
        cp -f "${REPO_ROOT}/build-wii/compile_commands.json" "${REPO_ROOT}/compile_commands.json"
        ;;
    clean)
        echo "Cleaning build-wii, build-gc, and tests/bin..."
        rm -rf "${REPO_ROOT}/build-wii" "${REPO_ROOT}/build-gc" "${SCRIPT_DIR}/bin"
        exit 0
        ;;
    *)
        echo "Usage: $0 [all|wii|gc|clean]"
        exit 1
        ;;
esac

echo ""
echo "============================================================"
echo " Generated .dol test binaries:"
echo "============================================================"
if [ -d "${SCRIPT_DIR}/bin" ]; then
    find "${SCRIPT_DIR}/bin" -name "*.dol" -exec ls -lh {} + | sort -k9
fi
