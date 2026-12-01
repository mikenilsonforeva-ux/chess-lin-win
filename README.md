# ChessQt

Кроссплатформенные шахматы на C++17/20 + Qt 6 (Windows 10 x64, Ubuntu 24.04).
Встроенный движок, внешние UCI-движки, анализ партий, ru/en-интерфейс.

> **Статус: часть 1 из 6 (каркас).** Собирается и запускается окно-заглушка с меню,
> темой, сменой языка на лету, настройками и логированием. Ядро, движок и доска — в частях 2–5.

## Архитектура (коротко)

| Слой | Каталог | Зависимости | Назначение |
|---|---|---|---|
| core | `src/core` | только QtCore (сигналы) | правила, Position, MoveGen, SAN/PGN/FEN |
| engine | `src/engine` | core, QtCore | `IEngine`; `BuiltinEngine` (QThread) и `UciEngine` (QProcess) |
| config | `src/config` | QtCore | `AppSettings` (QSettings), `AppPaths`, `Logging` |
| gui | `src/gui` | Widgets/Svg | `MainWindow`, `BoardView`, диалоги; говорит с движком только через `IEngine` |
| i18n | `src/i18n` | QtCore | `LanguageManager`, `chess_*.ts` |

Решения:

- **Библиотека + exe.** Все `.cpp` кроме `main.cpp` собираются в статическую `chess_lib`; её линкуют и приложение, и тесты. `app.qrc` подключён к exe, чтобы линкер не выбросил ресурсы.
- **Qt ≥ 6.4, а не 6.5.** Ubuntu 24.04 поставляет в apt Qt 6.4.2; с установщиком Qt (6.5+) тоже работает.
- **Исходные строки — английские**, русский — перевод (`chess_ru.ts`), по умолчанию выбран `ru`.
- **Нет глобального изменяемого состояния**, кроме файла лога внутри `Logging.cpp` (message handler Qt — свободная функция, это вынужденно; доступ под мьютексом).
- **Ресурсы:** `AppPaths::resolveResource()` сначала смотрит `<exe>/resources/…` (свои наборы фигур/звуки), затем встроенный QRC.
- **Аргументы и опции движков** хранятся в QSettings как JSON — устойчиво к пробелам и запятым в путях.

## Сборка

### Ubuntu 24.04

```bash
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-svg-dev \
     qt6-tools-dev qt6-tools-dev-tools qt6-l10n-tools libgl1-mesa-dev libxkbcommon-dev
build/build_linux.sh            # release; также: debug | asan
./build/linux-gcc-release/chess_app
```

Режим `asan` включает AddressSanitizer + UBSan (`ASAN_OPTIONS=detect_leaks=1` для тестов).

### Windows 10 x64 (MSVC 2022)

```bat
set QT_ROOT=C:\Qt\6.7.2\msvc2019_64
build\build_windows.bat Release deploy
build\windows-msvc\Release\chess_app.exe
```

`deploy` запускает `windeployqt`; без него exe работает только при Qt в `PATH`.

### Вручную через пресеты

```bash
cmake --preset linux-gcc-release && cmake --build --preset linux-gcc-release
ctest --preset linux-gcc-release
```

### Тесты

Catch2 v3 берётся из системы (`sudo apt install catch2`) либо скачивается через `FetchContent` при конфигурации (нужен доступ к GitHub). Отключить тесты: `-DCHESS_BUILD_TESTS=OFF`. Сейчас: `tests/test_config.cpp` (настройки, roundtrip профилей движков, пути).

## Логи

Файл `chess.log` (ротация 1 МБ × 3) в `QStandardPaths::AppDataLocation/logs`
(Linux: `~/.local/share/ChessQt/logs`, Windows: `%APPDATA%\ChessQt\logs`).
Уровень: `CHESS_LOG_LEVEL=debug|info|warning|critical` (по умолчанию `info`).

## AppImage (подробный скрипт — в части 6)

```bash
cmake --install build/linux-gcc-release --prefix AppDir/usr
linuxdeploy --appdir AppDir --plugin qt --output appimage
```

## План выдачи

2 — ядро и perft-тесты · 3 — движок и анализ · 4 — UCI и менеджер движков · 5 — GUI · 6 — локализация, деплой, чек-лист.
