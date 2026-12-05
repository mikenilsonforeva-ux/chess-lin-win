# ChessQt

Кроссплатформенные шахматы на C++17/20 + Qt 6 (Windows 10 x64, Ubuntu 24.04).
Встроенный движок, внешние UCI-движки, анализ партий, ru/en-интерфейс.

> **Статус: все 6 частей выданы.** Чистая логика (ядро, поиск, UCI-клиент, математика интерфейса) покрыта тестами и проверена под ASan/UBSan.
> Qt-часть (`src/gui`, `UciEngine`, `EngineManager`, `src/config`, `src/i18n`) писалась без возможности собрать её в среде автора —
> первая сборка на вашей машине может показать мелкие ошибки компиляции; пришлите вывод, и они будут исправлены.

## Возможности

- Полные правила: рокировка, взятие на проходе, превращение, мат/пат, трёхкратное повторение, 50 ходов, недостаточный материал, сдача, ничья по соглашению.
- Биты-доски + Zobrist, генератор легальных ходов (perft-проверка), FEN, SAN, PGN (комментарии, NAG, варианты RAV).
- Встроенный движок: 15 уровней, подсказка, анализ партии (классификация ходов, график оценки).
- Внешние UCI-движки (Stockfish и др.): автопоиск, профили, проверка соединения, опции, защита от зависаний и падений процесса.
- Интерфейс: перетаскивание и «клик–клик», подсветки, стрелка подсказки, анимация, 4 набора фигур, тёмная тема, шкала и график оценки, RU/EN без перезапуска.

## Управление

| Действие | Как |
|---|---|
| Ход | перетащить фигуру или кликнуть фигуру, затем клетку |
| Перейти к ходу | клик в списке ходов / на графике, кнопки ⏮ ◀ ▶ ⏭, стрелки ←/→ |
| Подсказка | `H` (меню «Анализ») |
| Перевернуть доску | `F` |
| Новая партия / PGN | `Ctrl+N` / `Ctrl+O` / `Ctrl+S` |
| Отмена / повтор хода | `Ctrl+Z` / `Ctrl+Y` |

## Как добавить внешний UCI-движок

1. Скачайте движок, например Stockfish (<https://stockfishchess.org/download/>), или `sudo apt install stockfish` (Ubuntu).
2. **Настройки → Движки → Автопоиск** — найдёт известные движки в `PATH` и типичных каталогах (`/usr/games`, `/opt`, `~/engines`, `C:\Engines`, `Program Files`…).
   Если не нашёл — **Добавить…** и выберите исполняемый файл (на Linux у файла должен быть бит исполнения: `chmod +x`).
3. Выделите движок в списке → **Проверить соединение**. Зелёный статус с именем движка означает, что рукопожатие `uci/uciok/isready/readyok` прошло.
4. В нижней части диалога выберите «Движок для игры» и «Движок для анализа» (они могут быть разными) → **OK**.
5. Для внешних движков действует лимит времени на ход из этого же диалога; ползунок уровня относится только к встроенному движку.
   Опции движка (Hash, Threads, Skill Level…) хранятся в профиле и отправляются при каждом запуске; неизвестные движку опции пропускаются.

Если процесс движка не стартует, зависает или падает, приложение показывает сообщение, переключается на встроенный движок и продолжает партию.

## Архитектура (коротко)

| Слой | Каталог | Зависимости | Назначение |
|---|---|---|---|
| core | `src/core` | только стандартная библиотека | правила, Position, MoveGen, SAN/PGN/FEN |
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

```bash
ctest --preset linux-gcc-release            # все тесты
ctest --preset linux-gcc-release -R perft   # только perft
build/linux-gcc-release/tests/chess_tests "[perft]"   # напрямую, по тегу Catch2
```

GUI-тесты (отдельный exe `chess_gui_tests`, платформа `offscreen`, CTest `gui_tests`): QRC, валидность SVG, 3 набора × 12 фигур, стартовая позиция (32 фигуры), ход, смена набора, закрытие.
Теги: `[perft]`, `[fen]`, `[zobrist]`, `[position]`, `[movegen]`, `[san]`, `[uci]`, `[session]`, `[discovery]`, `[game]`, `[pgn]`, `[rav]`, `[eval]`, `[search]`, `[gui]`, `[config]`. Дополнительно CTest-тест `translations_complete`.
Perft: startpos d1–5, Kiwipete, позиции 3–6 из CPW (в том числе зеркальная 4) — всё сходится с эталонными числами.

Catch2 v3 берётся из системы (`sudo apt install catch2`) либо скачивается через `FetchContent` при конфигурации (нужен доступ к GitHub). Отключить тесты: `-DCHESS_BUILD_TESTS=OFF`. Сейчас: `tests/test_config.cpp` (настройки, roundtrip профилей движков, пути).

## Встроенный движок

- Поиск: negamax + alpha-beta (PVS), итеративное углубление с окнами ожидания, quiescence, таблица транспозиций (по умолчанию 64 МБ), MVV-LVA / killer / history, null-move, LMR, расширение шахом.
- Оценка: материал, PST (середина/эндшпиль), мобильность, безопасность короля, пешечная структура, пара слонов, ладьи на линиях.
- 15 уровней: `src/engine/EngineConfig.h` (`kLevels`): глубина, шум оценки, вероятность «зевка», предел времени. Подсказка и анализ всегда идут на полную силу.
- Остановка: `std::atomic<bool>` (`Search::requestStop`), реакция в пределах ~1000 узлов.
- UCI-слой без Qt: `src/engine/builtin/UciFrontend.*` (`parsePosition`, `parseGo`, `handleLine`) — основа для будущего выноса движка в отдельный процесс.
- Анализ партии: `Analyzer` (классы brilliant/best/good/inaccuracy/mistake/blunder по потере сантипешек, график оценок) и асинхронная обёртка `GameAnalyzer`.

Чистая логика (ядро, оценка, поиск, UCI-слой, анализатор) не зависит от Qt и проверена тестами; Qt-обёртки (`BuiltinEngine`, `GameAnalyzer`) тонкие.

## Логи

Файл `chess.log` (ротация 1 МБ × 3) в `QStandardPaths::AppDataLocation/logs`
(Linux: `~/.local/share/ChessQt/logs`, Windows: `%APPDATA%\ChessQt\logs`).
Уровень: `CHESS_LOG_LEVEL=debug|info|warning|critical` (по умолчанию `info`).

## Дистрибутивы

### Windows (папка + zip)

```bat
set QT_ROOT=C:\Qt\6.7.2\msvc2019_64
build\build_windows.bat Release deploy
```

Результат: `build\windows-msvc\Release\` (exe + Qt DLL, `windeployqt`) и `build\ChessQt-windows-x64.zip`.

### Linux AppImage

1. Скачайте `linuxdeploy-x86_64.AppImage` и `linuxdeploy-plugin-qt-x86_64.AppImage`
   (<https://github.com/linuxdeploy/linuxdeploy/releases>, <https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases>),
   положите в `tools-bin/` или в `PATH`, `chmod +x`. Без FUSE: `export APPIMAGE_EXTRACT_AND_RUN=1`.
2. `build/build_linux.sh release && build/deploy_linux_appimage.sh` → `ChessQt-*.AppImage`.

Скрипт делает `cmake --install` в `build/AppDir` (бинарник, `.desktop`, иконка) и запускает linuxdeploy с Qt-плагином.
Вручную: `cmake --install build/linux-gcc-release --prefix AppDir/usr && linuxdeploy --appdir AppDir --plugin qt --output appimage`.

## Локализация

Исходные строки — английские (`tr("…")`), русский — в `src/i18n/chess_ru.ts` (язык по умолчанию), английский — `chess_en.ts`.
`qt_add_translations` компилирует их в `.qm` и встраивает в ресурсы. Язык переключается на лету (`LanguageChange` → `retranslateUi()`).
Добавили строку? `cmake --build <dir> --target update_translations`, переведите в Linguist, затем проверьте:
`python3 tools/check_translations.py` (то же делает тест `translations_complete` в CTest).

## Наборы фигур

`resources/pieces/{classic,minimalist,merida}/{wK..bP}.svg` — оригинальные силуэты проекта; генератор: `python3 tools/gen_pieces.py`.
Набор `glossy` — растровый лист, предоставленный автором проекта (`tools/assets/glossy_sheet.png`); `python3 tools/slice_pieces.py` режет его на 12 SVG-обёрток с встроенным PNG, затем `python3 tools/gen_pieces.py --qrc-only` обновляет `app.qrc`
(перезаписывает также `resources/app.qrc`). Фигуры рисуются как растровые элементы из SVG (`PieceSet::pixmap`); если файл набора повреждён, берётся встроенный ресурс, а при его порче — запасной значок (диск с буквой) и запись в журнале (категория `gui`: имя фигуры и фактический путь). Любой файл можно подменить своим: положите `<exe>/resources/pieces/<набор>/<wK>.svg` — он имеет приоритет над встроенным (`AppPaths::resolveResource`).
Новый набор целиком: добавьте его в `tools/gen_pieces.py` (или в `resources/pieces/` и `app.qrc`) и имя — в `PieceSet::availableSets()` и `SettingsDialog::retranslateUi`.

## Ручное тестирование

См. [`docs/MANUAL_TEST_CHECKLIST.md`](docs/MANUAL_TEST_CHECKLIST.md).

## Принятые решения и ограничения

- Qt ≥ 6.4 (apt в Ubuntu 24.04); основной язык C++20, откат на C++17.
- Звук — только системный сигнал по окончании партии (QtMultimedia сознательно не подключён, чтобы не усложнять деплой).
- Шахматных часов нет; PGN с вариантами загружается основной линией (варианты разбираются и сохраняются парсером, но в списке ходов не показываются).
- Анализ партии и подсказки встроенного движка идут на полной силе, независимо от выбранного уровня.
- Зависимости: Qt 6 (LGPLv3), Catch2 v3 (BSL-1.0). Лицензию проекта выберите сами (файл `LICENSE` не добавлен).

## Журнал выдачи

1 — каркас · 2 — ядро и perft · 3 — движок и анализ · 4 — UCI и менеджер движков · 5 — GUI · 6 — локализация, деплой, README, чек-лист.
