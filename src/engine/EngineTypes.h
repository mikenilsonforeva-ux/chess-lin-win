#pragma once
/**
 * @file EngineTypes.h
 * @brief Общие типы движков (встроенного и внешних). Чистый C++ — без Qt, чтобы
 *        логику можно было тестировать и переиспользовать вне GUI.
 */
#include "core/types.h"

#include <cstdint>
#include <vector>

namespace chess {

/** Для чего запущен поиск. */
enum class SearchPurpose {
    Play,     ///< выбрать ход в партии (учитываются уровень, шум, «зевки»)
    Hint,     ///< подсказка: максимальная сила, фиксированное время (≈1.5 с)
    Analysis  ///< анализ позиции: максимальная сила, без шума
};

/** Параметры запуска поиска (аналог команды UCI `go`). Нулевые значения = «не задано». */
struct GoParams
{
    SearchPurpose purpose = SearchPurpose::Play;
    int depth = 0;          ///< ограничение глубины
    int movetimeMs = 0;     ///< фиксированное время на ход
    int wtime = -1;         ///< остаток времени белых, мс (-1 = не задано)
    int btime = -1;
    int winc = 0;           ///< прибавка за ход, мс
    int binc = 0;
    int movestogo = 0;
    std::uint64_t nodes = 0;
    bool infinite = false;  ///< искать до stop()
    int level = 0;          ///< уровень встроенного движка 1..15 (0 = текущий из настроек)
};

/** Промежуточная информация о поиске (UCI `info`). */
struct EngineInfo
{
    std::uint64_t requestId = 0;
    int depth = 0;
    int seldepth = 0;
    int multipv = 1;
    int scoreCp = 0;           ///< сантипешки с точки зрения стороны, чей ход
    int mateIn = 0;            ///< != 0: мат в N ходов (N>0 — ставит сторона на ходу, N<0 — ей ставят)
    std::uint64_t nodes = 0;
    std::uint64_t nps = 0;
    std::int64_t timeMs = 0;
    std::vector<Move> pv;
};

/** Итог поиска для выбора хода. */
struct BestMoveInfo
{
    std::uint64_t requestId = 0;
    Move move;                 ///< Move() — ходов нет (мат/пат)
    Move ponder;
    int score = 0;             ///< сантипешки с точки зрения стороны на ходу
    int mateIn = 0;            ///< см. EngineInfo::mateIn
    std::vector<Move> pv;
    int depth = 0;
    int seldepth = 0;
    std::uint64_t nodes = 0;
    std::int64_t timeMs = 0;
};

/** Итог анализа позиции. Совпадает по полям с EngineInfo; `final` — результат завершён. */
struct AnalysisInfo : EngineInfo
{
    Move bestMove;
    bool final = true;
};

} // namespace chess
