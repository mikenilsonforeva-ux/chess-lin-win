cmake_minimum_required(VERSION 3.21)
project(chess_app VERSION 0.1.0 LANGUAGES CXX)

# --- Стандарт языка: C++20, если toolchain умеет, иначе C++17 ---------------
if("cxx_std_20" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
    set(CMAKE_CXX_STANDARD 20)
else()
    set(CMAKE_CXX_STANDARD 17)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(CHESS_BUILD_TESTS "Build unit tests (Catch2 + CTest)" ON)
option(CHESS_ENABLE_ASAN "Enable AddressSanitizer + UBSan (GCC/Clang)" OFF)

# Решение: минимум Qt 6.4 (а не 6.5), потому что Ubuntu 24.04 поставляет
# в apt именно Qt 6.4.2. Рекомендуется Qt 6.5+ (установщик Qt / aqtinstall).
# Svg + SvgWidgets нужны для QGraphicsSvgItem (фигуры из SVG).
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Svg SvgWidgets LinguistTools)
qt_standard_project_setup()   # AUTOMOC / AUTOUIC / AUTORCC

if(CHESS_ENABLE_ASAN AND NOT MSVC)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

# --- Все исходники, кроме main.cpp, собираются в статическую библиотеку ------
# (её же линкуют юнит-тесты)
file(GLOB_RECURSE CHESS_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h")
list(FILTER CHESS_SOURCES EXCLUDE REGEX "/src/main\\.cpp$")

add_library(chess_lib STATIC ${CHESS_SOURCES})
target_include_directories(chess_lib PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(chess_lib PUBLIC
    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Svg Qt6::SvgWidgets)
target_compile_definitions(chess_lib PUBLIC CHESS_VERSION_STR="${PROJECT_VERSION}")
# Запасной путь к SVG при запуске из каталога сборки (см. PieceSet.cpp); в установке не используется.
target_compile_definitions(chess_lib PRIVATE CHESS_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

if(MSVC)
    target_compile_options(chess_lib PUBLIC /W4 /permissive- /utf-8)
else()
    target_compile_options(chess_lib PUBLIC -Wall -Wextra -Wpedantic)
endif()

# --- Приложение -------------------------------------------------------------
# app.qrc подключается к исполняемому файлу (а не к статической библиотеке),
# чтобы линкер не отбросил ресурсы.
qt_add_executable(chess_app
    src/main.cpp
    resources/app.qrc)
target_link_libraries(chess_app PRIVATE chess_lib)
set_target_properties(chess_app PROPERTIES
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON)

# --- Локализация: .ts -> .qm -> встраивается в ресурсы (:/i18n/chess_xx.qm) --
qt_add_translations(chess_app
    TS_FILES
        src/i18n/chess_ru.ts
        src/i18n/chess_en.ts
    SOURCES ${CHESS_SOURCES} src/main.cpp
    RESOURCE_PREFIX "/i18n")
# Цели: update_translations (lupdate), release_translations (lrelease).

# --- Установка --------------------------------------------------------------
include(GNUInstallDirs)
install(TARGETS chess_app RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(UNIX AND NOT APPLE)
    # Нужно для AppImage и обычной установки в /usr.
    install(FILES packaging/chessqt.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES packaging/chessqt.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
endif()

# --- Тесты ------------------------------------------------------------------
if(CHESS_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
