#!/usr/bin/env bash
# ============================================================================
#  deploy_linux_appimage.sh — собирает ChessQt-x86_64.AppImage (Ubuntu 24.04).
#
#  Требуется: собранный release (build/build_linux.sh release), linuxdeploy и плагин Qt:
#     https://github.com/linuxdeploy/linuxdeploy/releases          (linuxdeploy-x86_64.AppImage)
#     https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases (linuxdeploy-plugin-qt-x86_64.AppImage)
#  Положите оба файла в PATH (или в ./tools-bin) и сделайте их исполняемыми:  chmod +x ...
#  Если AppImage-файлы не запускаются без FUSE:  export APPIMAGE_EXTRACT_AND_RUN=1
#
#  Использование:  build/deploy_linux_appimage.sh
#  Qt из установщика:  export QT_ROOT=$HOME/Qt/6.7.2/gcc_64   (нужен qmake в $QT_ROOT/bin)
# ============================================================================
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."

PRESET="linux-gcc-release"
APPDIR="$PWD/build/AppDir"
export PATH="$PWD/tools-bin:$PATH"

LD=""
for cand in linuxdeploy linuxdeploy-x86_64.AppImage; do
    command -v "$cand" >/dev/null 2>&1 && { LD="$cand"; break; }
done
if [ -z "$LD" ]; then
    echo "Не найден linuxdeploy (и linuxdeploy-plugin-qt). Скачайте *-x86_64.AppImage (см. шапку скрипта)." >&2
    exit 1
fi
command -v linuxdeploy-plugin-qt >/dev/null 2>&1 || command -v linuxdeploy-plugin-qt-x86_64.AppImage >/dev/null 2>&1 || {
    echo "Не найден linuxdeploy-plugin-qt: положите его рядом с linuxdeploy (в PATH или tools-bin)." >&2; exit 1; }

if [ ! -x "build/$PRESET/chess_app" ]; then
    echo "Нет build/$PRESET/chess_app — сначала: build/build_linux.sh release" >&2
    exit 1
fi

# qmake нужен плагину Qt: из QT_ROOT или из apt (qmake6).
if [ -n "${QT_ROOT:-}" ]; then
    export QMAKE="$QT_ROOT/bin/qmake"
elif command -v qmake6 >/dev/null 2>&1; then
    export QMAKE="$(command -v qmake6)"
fi
export DEPLOY_PLATFORM_THEMES=1
export LINUXDEPLOY_OUTPUT_VERSION="${CHESS_VERSION:-1.0}"

echo "=== Install -> AppDir ==="
rm -rf "$APPDIR"
cmake --install "build/$PRESET" --prefix "$APPDIR/usr"

echo "=== linuxdeploy ==="
"$LD" --appdir "$APPDIR" \
    --executable "$APPDIR/usr/bin/chess_app" \
    --desktop-file "$APPDIR/usr/share/applications/chessqt.desktop" \
    --icon-file "$APPDIR/usr/share/icons/hicolor/scalable/apps/chessqt.svg" \
    --plugin qt --output appimage

echo "Готово: $(ls -1 ChessQt*.AppImage 2>/dev/null | head -1)"
echo "Проверка: ./ChessQt-*.AppImage   (на чистой Ubuntu 24.04 без Qt)."
