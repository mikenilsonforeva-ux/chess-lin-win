// Чистая логика интерфейса: геометрия доски, шкала оценки, нумерация ходов.
#include <catch2/catch_test_macros.hpp>

#include "gui/GuiLogic.h"

#include <cmath>

using namespace chess;
using namespace chess::gui;

TEST_CASE("BoardGeometry: клетки и координаты", "[gui]")
{
    BoardGeometry g;
    g.size = 800;
    CHECK(g.squareAt(5, 5) == SqA8);
    CHECK(g.squareAt(795, 795) == SqH1);
    CHECK(g.squareAt(5, 795) == SqA1);
    CHECK(g.squareAt(795, 5) == SqH8);
    CHECK(g.squareAt(-1, 10) == kNoSquare);
    CHECK(g.squareAt(800, 10) == kNoSquare);
    double x, y;
    g.origin(SqE1, x, y);
    CHECK(x == 400);
    CHECK(y == 700);

    g.flipped = true;
    CHECK(g.squareAt(5, 5) == SqH1);
    CHECK(g.squareAt(795, 795) == SqA8);
    g.origin(SqE1, x, y);
    CHECK(x == 300);
    CHECK(y == 0);

    // Круговая проверка на всех клетках в обоих ориентациях.
    for (bool f : {false, true}) {
        g.flipped = f;
        g.size = 640;
        for (Square s = 0; s < 64; ++s) {
            g.center(s, x, y);
            CHECK(g.squareAt(x, y) == s);
        }
    }
}

TEST_CASE("Шкала оценки", "[gui]")
{
    CHECK(evalFraction(0) == 0.5);
    CHECK(evalFraction(300) > 0.5);
    CHECK(evalFraction(-300) < 0.5);
    CHECK(std::fabs(evalFraction(300) + evalFraction(-300) - 1.0) < 1e-12);
    CHECK(evalFraction(0, 3) == 1.0);
    CHECK(evalFraction(0, -2) == 0.0);
    CHECK(formatEval(35) == "+0.35");
    CHECK(formatEval(-120) == "-1.20");
    CHECK(formatEval(0, 3) == "M3");
    CHECK(formatEval(0, -2) == "-M2");
    CHECK(graphY(0) == 0.5);
    CHECK(graphY(5000) == 0.0);
    CHECK(graphY(-5000) == 1.0);
}

TEST_CASE("Список ходов: ply <-> ячейка", "[gui]")
{
    int r, c;
    plyToCell(1, false, r, c);
    CHECK((r == 0 && c == 0));
    plyToCell(2, false, r, c);
    CHECK((r == 0 && c == 1));
    plyToCell(3, false, r, c);
    CHECK((r == 1 && c == 0));
    plyToCell(1, true, r, c); // партия началась с хода чёрных
    CHECK((r == 0 && c == 1));
    plyToCell(2, true, r, c);
    CHECK((r == 1 && c == 0));
    for (bool fb : {false, true})
        for (int ply = 1; ply <= 9; ++ply) {
            plyToCell(ply, fb, r, c);
            CHECK(cellToPly(r, c, fb, 9) == ply);
        }
    CHECK(cellToPly(0, 0, true, 9) == 0);  // пустая ячейка
    CHECK(cellToPly(5, 0, false, 9) == 0); // за пределами
}
