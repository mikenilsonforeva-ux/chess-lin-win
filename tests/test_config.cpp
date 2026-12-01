// Smoke-тесты каркаса: AppSettings (валидация, roundtrip профилей движков) и AppPaths.
#include <catch2/catch_test_macros.hpp>

#include "config/AppPaths.h"
#include "config/AppSettings.h"

#include <QCoreApplication>
#include <QSignalSpy>
#include <QTemporaryDir>

using namespace chess;

namespace {
QString iniIn(QTemporaryDir &dir) { return dir.filePath(QStringLiteral("settings.ini")); }
}

TEST_CASE("AppSettings: defaults", "[config]")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    AppSettings s(iniIn(dir));

    CHECK(s.language() == QStringLiteral("ru"));
    CHECK(s.theme() == Theme::Light);
    CHECK(s.boardSize() == 640);
    CHECK(s.showCoordinates());
    CHECK(s.animationEnabled());
    CHECK(s.soundEnabled());
    CHECK(s.pieceSet() == QStringLiteral("classic"));
    CHECK(s.builtinLevel() == 7);
    CHECK(s.moveTimeMs() == 0);
    CHECK(s.activePlayEngineId() == kBuiltinEngineId);
    CHECK(s.engines().isEmpty());
}

TEST_CASE("AppSettings: validation and persistence", "[config]")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    {
        AppSettings s(iniIn(dir));
        s.setBuiltinLevel(99);                       // clamp -> 15
        s.setBoardSize(10);                          // clamp -> 320
        s.setLanguage(QStringLiteral("xx"));         // отклоняется
        s.setLanguage(QStringLiteral("en"));
        s.setTheme(Theme::Dark);
        s.setPieceSet(QStringLiteral("merida"));
        s.sync();
        CHECK(s.builtinLevel() == 15);
        CHECK(s.boardSize() == 320);
        CHECK(s.language() == QStringLiteral("en"));
    }
    AppSettings again(iniIn(dir));
    CHECK(again.language() == QStringLiteral("en"));
    CHECK(again.theme() == Theme::Dark);
    CHECK(again.pieceSet() == QStringLiteral("merida"));
    CHECK(again.builtinLevel() == 15);
}

TEST_CASE("AppSettings: signals fire only on real change", "[config]")
{
    QTemporaryDir dir;
    AppSettings s(iniIn(dir));
    QSignalSpy langSpy(&s, &AppSettings::languageChanged);

    s.setLanguage(QStringLiteral("ru")); // уже ru
    CHECK(langSpy.count() == 0);
    s.setLanguage(QStringLiteral("en"));
    CHECK(langSpy.count() == 1);
}

TEST_CASE("AppSettings: engine profiles roundtrip (spaces, commas, options)", "[config]")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());

    EngineProfile p;
    p.id = QStringLiteral("11111111-2222-3333-4444-555555555555");
    p.name = QStringLiteral("Stockfish 16");
    p.path = QStringLiteral("C:/Program Files/Stock, fish/stockfish.exe");
    p.arguments = {QStringLiteral("--flag"), QStringLiteral("two words")};
    p.options = {{QStringLiteral("Threads"), 4}, {QStringLiteral("Hash"), 256}};

    {
        AppSettings s(iniIn(dir));
        s.setEngines({p});
        s.sync();
    }
    AppSettings again(iniIn(dir));
    const auto list = again.engines();
    REQUIRE(list.size() == 1);
    CHECK(list[0].id == p.id);
    CHECK(list[0].name == p.name);
    CHECK(list[0].path == p.path);
    CHECK(list[0].arguments == p.arguments);
    CHECK(list[0].options.value(QStringLiteral("Threads")).toInt() == 4);
    CHECK(list[0].options.value(QStringLiteral("Hash")).toInt() == 256);
}

TEST_CASE("AppPaths: resource resolution falls back to QRC", "[config]")
{
    // applicationDirPath() требует экземпляр QCoreApplication.
    int argc = 1;
    char name[] = "chess_tests";
    char *argv[] = {name, nullptr};
    QCoreApplication app(argc, argv);

    // Файла рядом с exe нет -> путь должен вести в QRC.
    const QString r = AppPaths::resolveResource(QStringLiteral("pieces/classic/wK.svg"));
    CHECK(r.endsWith(QStringLiteral("pieces/classic/wK.svg")));
}
