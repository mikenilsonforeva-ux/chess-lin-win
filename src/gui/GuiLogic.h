#pragma once
/**
 * @file GuiLogic.h
 * @brief Чистая (без Qt) логика интерфейса: геометрия доски, шкала оценки, нумерация
 *        ходов в списке, форматирование оценки. Вынесена, чтобы покрываться юнит-тестами.
 */
#include "core/types.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace chess {
namespace gui {

/** Соответствие клеток и координат внутри квадрата доски (начало — верхний левый угол). */
struct BoardGeometry
{
    double size = 800.0;
    bool flipped = false; ///< true — вид со стороны чёрных

    double cell() const { return size / 8.0; }

    /** Клетка под точкой (x, y) или kNoSquare, если точка вне доски. */
    Square squareAt(double x, double y) const
    {
        if (x < 0 || y < 0 || x >= size || y >= size)
            return kNoSquare;
        const int col = std::min(7, int(x / cell()));
        const int row = std::min(7, int(y / cell()));
        return flipped ? makeSquare(7 - col, row) : makeSquare(col, 7 - row);
    }
    /** Верхний левый угол клетки. */
    void origin(Square s, double &x, double &y) const
    {
        const int f = fileOf(s), r = rankOf(s);
        x = (flipped ? 7 - f : f) * cell();
        y = (flipped ? r : 7 - r) * cell();
    }
    void center(Square s, double &x, double &y) const
    {
        origin(s, x, y);
        x += cell() / 2;
        y += cell() / 2;
    }
};

/** Доля белой части шкалы оценки, 0..1 (0.5 — равенство). Мат — крайние значения. */
inline double evalFraction(int cpWhite, int mateWhite = 0)
{
    if (mateWhite > 0) return 1.0;
    if (mateWhite < 0) return 0.0;
    return 0.5 + 0.5 * std::tanh(double(cpWhite) / 400.0);
}

/** "+0.35", "-1.20", "M3", "-M2" — с точки зрения белых. */
inline std::string formatEval(int cpWhite, int mateWhite = 0)
{
    char buf[32];
    if (mateWhite != 0) {
        std::snprintf(buf, sizeof buf, "%sM%d", mateWhite < 0 ? "-" : "", std::abs(mateWhite));
        return buf;
    }
    std::snprintf(buf, sizeof buf, "%+.2f", cpWhite / 100.0);
    return buf;
}

/** Номер строки и столбца (0 — белые, 1 — чёрные) для полухода ply (1-based). */
inline void plyToCell(int ply, bool firstMoveBlack, int &row, int &col)
{
    const int idx = (ply - 1) + (firstMoveBlack ? 1 : 0);
    row = idx / 2;
    col = idx % 2;
}
/** Обратное преобразование; 0, если в клетке нет хода. */
inline int cellToPly(int row, int col, bool firstMoveBlack, int totalPlies)
{
    const int ply = row * 2 + col + 1 - (firstMoveBlack ? 1 : 0);
    return (ply >= 1 && ply <= totalPlies) ? ply : 0;
}

/** Масштаб значения оценки (±clamp) в координату графика: 0 — верх, 1 — низ. */
inline double graphY(int cp, int clampCp = 1000)
{
    const int c = std::clamp(cp, -clampCp, clampCp);
    return 0.5 - 0.5 * double(c) / double(clampCp);
}

} // namespace gui
} // namespace chess
