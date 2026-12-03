#pragma once
/**
 * @file MoveListWidget.h
 * @brief Список ходов в SAN (две колонки: белые/чёрные), подсветка текущего полухода,
 *        переход по клику, отметки качества ходов после анализа (!!, ?!, ?, ??).
 */
#include "engine/builtin/Analyzer.h"

#include <QTableWidget>

#include <string>
#include <vector>

namespace chess {

class MoveListWidget : public QTableWidget
{
    Q_OBJECT
public:
    explicit MoveListWidget(QWidget *parent = nullptr);

    /** SAN всей линии; firstMoveBlack — партия начата с хода чёрных (FEN). */
    void setMoves(const std::vector<std::string> &san, bool firstMoveBlack, int firstMoveNumber = 1);
    /** Подсвечивает полуход (0 — до первого хода). */
    void setCurrentPly(int ply);
    /** Результаты анализа (пустой список — убрать отметки). */
    void setAnalysis(const std::vector<MoveAnalysis> &analysis);
    void clearAnalysis() { setAnalysis({}); }

    /** Символ отметки: "!!" / "" / "?!" / "?" / "??". */
    static QString classSymbol(MoveClass c);
    static QString className(MoveClass c); ///< переведённое название

signals:
    void plySelected(int ply);

private:
    void refreshCell(int ply);
    void rebuild();

    std::vector<std::string> m_san;
    std::vector<MoveAnalysis> m_analysis;
    bool m_firstBlack = false;
    int m_firstNumber = 1;
    int m_currentPly = 0;
};

} // namespace chess
