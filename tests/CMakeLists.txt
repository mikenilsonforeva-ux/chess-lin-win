# Юнит-тесты (Catch2 v3 + CTest). Все test_*.cpp собираются в один исполняемый файл;
# в следующих частях просто добавляются новые файлы test_perft.cpp, test_fen.cpp и т.д.
find_package(Catch2 3 QUIET)
if(NOT Catch2_FOUND)
    # Нет системного Catch2 (Windows / Ubuntu без catch2-пакета) -> скачиваем.
    # На Ubuntu 24.04 можно вместо этого: sudo apt install catch2
    include(FetchContent)
    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG        v3.5.2)
    FetchContent_MakeAvailable(Catch2)
    list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")
endif()

file(GLOB CHESS_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/test_*.cpp")

# QSignalSpy (test_config.cpp) живёт в Qt6::Test (пакет qt6-base-dev).
find_package(Qt6 REQUIRED COMPONENTS Test)

add_executable(chess_tests ${CHESS_TEST_SOURCES})
target_link_libraries(chess_tests PRIVATE chess_lib Qt6::Test Catch2::Catch2WithMain)

include(Catch)
catch_discover_tests(chess_tests)

# Полнота переводов: каждая tr()-строка есть в chess_ru.ts/chess_en.ts (нужен Python 3).
find_package(Python3 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME translations_complete
             COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tools/check_translations.py)
endif()

# GUI-тесты фигур и доски: свой main с QApplication (платформа offscreen), ресурсы app.qrc
# подключаются прямо к тестовому exe — проверяется именно встроенный QRC.
add_executable(chess_gui_tests
    gui/gui_main.cpp
    gui/test_pieces_gui.cpp
    ${PROJECT_SOURCE_DIR}/resources/app.qrc)
target_link_libraries(chess_gui_tests PRIVATE chess_lib Catch2::Catch2)
add_test(NAME gui_tests COMMAND chess_gui_tests)
set_tests_properties(gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
