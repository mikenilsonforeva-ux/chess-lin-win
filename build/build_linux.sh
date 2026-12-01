#!/usr/bin/env bash
# ============================================================================
#  build_linux.sh — сборка ChessQt на Ubuntu 24.04 (GCC 13 + Qt 6 + CMake + Ninja).
#
#  Использование:
#     build/build_linux.sh [release|debug|asan]     (по умолчанию release)
#
#  Qt берётся из apt (6.4.2) или из установщика Qt: export QT_ROOT=$HOME/Qt/6.7.2/gcc_64
# ============================================================================
set -euo pipefail

MODE="${1:-release}"
case "$MODE" in
    release|debug|asan) PRESET="linux-gcc-$MODE" ;;
    *) echo "Неизвестный режим: $MODE (release|debug|asan)" >&2; exit 2 ;;
esac

cd "$(dirname "${BASH_SOURCE[0]}")/.."

need() { command -v "$1" >/dev/null 2>&1 || MISSING+=("$1"); }
MISSING=()
need cmake; need ninja; need g++
if [ ${#MISSING[@]} -gt 0 ]; then
    echo "Не найдено: ${MISSING[*]}" >&2
    echo "Установите зависимости:" >&2
    echo "  sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-svg-dev \\" >&2
    echo "       qt6-tools-dev qt6-tools-dev-tools qt6-l10n-tools libgl1-mesa-dev libxkbcommon-dev" >&2
    exit 1
fi

echo "=== Configure ($PRESET) ==="
cmake --preset "$PRESET"

echo "=== Build ==="
cmake --build --preset "$PRESET" -j "$(nproc)"

echo "=== Tests ==="
# Тесты не требуют дисплея: подключаем Qt-платформу offscreen.
QT_QPA_PLATFORM=offscreen ctest --preset "$PRESET"

echo "Готово: build/$PRESET/chess_app"
