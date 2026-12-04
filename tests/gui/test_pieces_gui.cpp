// Фигуры и доска: ресурсы QRC, валидность SVG, загрузка наборов, отрисовка стартовой позиции,
// обновление после хода (в т.ч. с анимацией), смена наборов, изменение размера, закрытие.
#include <catch2/catch_test_macros.hpp>

#include "config/AppPaths.h"
#include "core/Notation.h"
#include "core/Position.h"
#include "gui/BoardView.h"
#include "gui/GuiLogic.h"
#include "gui/PieceSet.h"

#include <QApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QImage>
#include <QSvgRenderer>
#include <QTimer>

#include <cstdlib>
#include <memory>

using namespace chess;

namespace {

const char kLetters[] = {'K', 'Q', 'R', 'B', 'N', 'P'};

void wait(int ms)
{
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}

QImage snapshot(BoardView &view)
{
    QApplication::processEvents();
    return view.grab().toImage();
}

/** Есть ли в центре клетки хоть один пиксель, отличный от цвета самой клетки. */
bool squareHasPiece(const QImage &img, Square s)
{
    gui::BoardGeometry g;
    g.size = img.width();
    double cx, cy;
    g.center(s, cx, cy);
    const QColor board = ((fileOf(s) + rankOf(s)) & 1) ? QColor(0xf0, 0xd9, 0xb5) : QColor(0xb5, 0x88, 0x63);
    // Фон клетки: чистый цвет или с жёлтой подсветкой последнего хода (alpha 130/150 в BoardView).
    QColor backgrounds[3] = {board, board, board};
    const QColor yellow(246, 246, 105);
    const double alphas[2] = {130 / 255.0, 150 / 255.0};
    for (int i = 0; i < 2; ++i)
        backgrounds[i + 1] = QColor(int(board.red() + (yellow.red() - board.red()) * alphas[i] + 0.5),
                                    int(board.green() + (yellow.green() - board.green()) * alphas[i] + 0.5),
                                    int(board.blue() + (yellow.blue() - board.blue()) * alphas[i] + 0.5));
    const double step = g.cell() * 0.12;
    for (int dy = -2; dy <= 2; ++dy)
        for (int dx = -2; dx <= 2; ++dx) {
            const QColor c = img.pixelColor(int(cx + dx * step), int(cy + dy * step));
            bool isBackground = false;
            for (const QColor &bg : backgrounds)
                if (std::abs(c.red() - bg.red()) + std::abs(c.green() - bg.green()) + std::abs(c.blue() - bg.blue()) <= 40)
                    isBackground = true;
            if (!isBackground)
                return true;
        }
    return false;
}

void checkOccupancy(BoardView &view, const Position &pos)
{
    const QImage img = snapshot(view);
    REQUIRE_FALSE(img.isNull());
    for (Square s = 0; s < 64; ++s) {
        INFO("square " << int(s));
        CHECK(squareHasPiece(img, s) == (pos.pieceOn(s) != NoPiece));
    }
}

Position startPos()
{
    Position p;
    REQUIRE(p.setFen(Position::kStartFen));
    return p;
}

std::unique_ptr<BoardView> makeView(int px = 480)
{
    auto v = std::make_unique<BoardView>();
    v->setAnimationEnabled(false);
    v->resize(px, px);
    v->show();
    QApplication::processEvents();
    return v;
}

} // namespace

TEST_CASE("QRC: все 36 SVG на месте, валидны и имеют размер", "[gui][pieces][qrc]")
{
    for (const QString &set : PieceSet::availableSets())
        for (const char color : {'w', 'b'})
            for (const char letter : kLetters) {
                const QString path = QStringLiteral(":/pieces/%1/%2%3.svg").arg(set).arg(QLatin1Char(color)).arg(QLatin1Char(letter));
                INFO(path.toStdString());
                REQUIRE(QFile::exists(path));
                QSvgRenderer r(path);
                REQUIRE(r.isValid());
                CHECK(r.defaultSize().width() > 0);
                CHECK(r.defaultSize().height() > 0);
                CHECK(r.defaultSize() == QSize(45, 45));
            }
}

TEST_CASE("PieceSet: имена файлов соответствуют фигурам", "[gui][pieces]")
{
    CHECK(PieceSet::fileName(WhiteKing) == QStringLiteral("wK"));
    CHECK(PieceSet::fileName(WhitePawn) == QStringLiteral("wP"));
    CHECK(PieceSet::fileName(BlackKnight) == QStringLiteral("bN"));
    CHECK(PieceSet::fileName(BlackQueen) == QStringLiteral("bQ"));
    CHECK(PieceSet::fileName(NoPiece).isEmpty());
    CHECK(PieceSet::relativePath(QStringLiteral("merida"), BlackRook) == QStringLiteral("pieces/merida/bR.svg"));
}

TEST_CASE("PieceSet: каждый набор загружает все 12 фигур и рисует их", "[gui][pieces]")
{
    for (const QString &set : PieceSet::availableSets()) {
        INFO(set.toStdString());
        PieceSet ps(set);
        CHECK(ps.name() == set);
        CHECK(ps.problems().isEmpty());
        REQUIRE(ps.isComplete());
        int count = 0;
        for (int c = 0; c < 2; ++c)
            for (int t = Pawn; t <= King; ++t) {
                const Piece p = makePiece(Color(c), PieceType(t));
                INFO("piece " << PieceSet::fileName(p).toStdString());
                CHECK(ps.isLoaded(p));
                CHECK(ps.defaultSize(p) == QSize(45, 45));
                CHECK_FALSE(ps.sourcePath(p).isEmpty());
                const QPixmap pm = ps.pixmap(p, 64);
                REQUIRE_FALSE(pm.isNull());
                CHECK(pm.width() == 64);
                CHECK(pm.height() == 64);
                CHECK(PieceSet::hasVisiblePixels(pm.toImage()));
                ++count;
            }
        CHECK(count == 12);
    }
}

TEST_CASE("PieceSet: фигуры различимы, чёрные и белые отличаются", "[gui][pieces]")
{
    PieceSet ps(QStringLiteral("classic"));
    const QImage wK = ps.pixmap(WhiteKing, 64).toImage();
    const QImage wQ = ps.pixmap(WhiteQueen, 64).toImage();
    const QImage bK = ps.pixmap(BlackKing, 64).toImage();
    CHECK(wK != wQ);
    CHECK(wK != bK);
}

TEST_CASE("PieceSet: неизвестный набор -> classic; запасной значок виден", "[gui][pieces]")
{
    PieceSet ps(QStringLiteral("does-not-exist"));
    CHECK(ps.name() == QStringLiteral("classic"));
    CHECK(PieceSet::normalized(QString()) == QStringLiteral("classic"));
    // NoPiece не загружен -> рисуется запасной значок, пустого изображения быть не должно.
    const QPixmap fb = ps.pixmap(NoPiece, 48);
    CHECK_FALSE(fb.isNull());
    CHECK(PieceSet::hasVisiblePixels(fb.toImage()));
}

TEST_CASE("PieceSet: повреждённый внешний файл заменяется встроенным ресурсом", "[gui][pieces][override]")
{
    const QString dir = AppPaths::resolveResource(QString()); // ":/" или <exe>/resources/
    Q_UNUSED(dir);
    const QString base = QCoreApplication::applicationDirPath() + QStringLiteral("/resources/pieces/classic");
    REQUIRE(QDir().mkpath(base));
    const QString file = base + QStringLiteral("/wK.svg");
    {
        QFile f(file);
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write("this is not an svg");
    }
    PieceSet ps(QStringLiteral("classic"));
    CHECK(ps.isLoaded(WhiteKing));
    CHECK(ps.sourcePath(WhiteKing).startsWith(QStringLiteral(":/")));
    CHECK(ps.isComplete());

    // Корректный внешний файл имеет приоритет.
    {
        QFile::remove(file);
        QFile builtin(QStringLiteral(":/pieces/classic/wQ.svg"));
        REQUIRE(builtin.open(QIODevice::ReadOnly));
        QFile f(file);
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write(builtin.readAll());
    }
    PieceSet ps2(QStringLiteral("classic"));
    CHECK(ps2.sourcePath(WhiteKing) == file);

    QFile::remove(file);
    QDir(QCoreApplication::applicationDirPath() + QStringLiteral("/resources")).removeRecursively();
}

TEST_CASE("BoardView: стартовая позиция — видны все 32 фигуры", "[gui][board]")
{
    auto view = makeView();
    CHECK(view->pieceItemCount() == 32);
    CHECK(view->pieceSetProblems().isEmpty());
    checkOccupancy(*view, startPos());
}

TEST_CASE("BoardView: обновление после хода (без анимации)", "[gui][board]")
{
    auto view = makeView();
    Position p = startPos();
    const auto m = moveFromUci(p, "e2e4");
    REQUIRE(m);
    p.makeMove(*m);
    view->setPosition(p, *m, false);
    CHECK(view->pieceItemCount() == 32);
    checkOccupancy(*view, p);
}

TEST_CASE("BoardView: обновление после хода с анимацией и рокировка", "[gui][board]")
{
    auto view = makeView();
    view->setAnimationEnabled(true);
    Position p;
    REQUIRE(p.setFen("r3k2r/pppppppp/8/8/8/8/PPPPPPPP/R3K2R w KQkq - 0 1"));
    view->setPosition(p, Move(), false);
    CHECK(view->pieceItemCount() == 22); // 2*(king + 2 rooks + 8 pawns)
    const auto m = moveFromUci(p, "e1g1");
    REQUIRE(m);
    p.makeMove(*m);
    view->setPosition(p, *m, true);
    wait(450); // анимация 170 мс
    CHECK(view->pieceItemCount() == 22);
    checkOccupancy(*view, p);
}

TEST_CASE("BoardView: смена набора фигур не теряет фигуры", "[gui][board][sets]")
{
    auto view = makeView();
    const Position p = startPos();
    for (int round = 0; round < 2; ++round)
        for (const QString &set : PieceSet::availableSets()) {
            INFO(set.toStdString());
            view->setPieceSet(set);
            CHECK(view->pieceSetName() == set);
            CHECK(view->pieceItemCount() == 32);
            CHECK(view->pieceSetProblems().isEmpty());
            checkOccupancy(*view, p);
        }
    view->setPieceSet(QStringLiteral("bogus"));
    CHECK(view->pieceSetName() == QStringLiteral("classic"));
    CHECK(view->pieceItemCount() == 32);
}

TEST_CASE("BoardView: смена размера и переворот сохраняют фигуры", "[gui][board]")
{
    auto view = makeView(480);
    const Position p = startPos();
    for (int size : {320, 900, 480}) {
        view->resize(size, size);
        QApplication::processEvents();
        CHECK(view->pieceItemCount() == 32);
        checkOccupancy(*view, p);
    }
    view->setFlipped(true);
    CHECK(view->pieceItemCount() == 32);
    checkOccupancy(*view, p);
    view->setFlipped(false);
    CHECK(view->pieceItemCount() == 32);
}

TEST_CASE("BoardView: закрытие после смены набора и во время анимации", "[gui][board][shutdown]")
{
    {
        auto view = makeView();
        view->setPieceSet(QStringLiteral("merida"));
        view->setPieceSet(QStringLiteral("minimalist"));
        view->close();
        view.reset();
        QApplication::processEvents();
    }
    {
        auto view = makeView();
        view->setAnimationEnabled(true);
        Position p = startPos();
        const auto m = moveFromUci(p, "g1f3");
        REQUIRE(m);
        p.makeMove(*m);
        view->setPosition(p, *m, true);      // анимация запущена
        view->setPieceSet(QStringLiteral("merida")); // смена набора посреди анимации
        view.reset();                        // и сразу уничтожение
        wait(300);                           // «хвост» событий не должен падать
    }
    SUCCEED();
}
