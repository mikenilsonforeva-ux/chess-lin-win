#pragma once
/**
 * @file Search.h
 * @brief Поиск: negamax + alpha-beta (PVS), итеративное углубление с окнами
 *        ожидания, quiescence, таблица транспозиций, упорядочивание ходов
 *        (PV/TT-ход, MVV-LVA, killer, history), null-move, LMR, check extension.
 *
 * Класс не потокобезопасен, кроме requestStop()/clearStop() (std::atomic<bool>):
 * их можно вызывать из любого потока, пока в другом идёт search().
 */
#include "core/MoveGen.h"
#include "core/Position.h"
#include "engine/EngineTypes.h"
#include "engine/builtin/TranspositionTable.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

namespace chess {

constexpr int kMaxPly = 128;
constexpr int kInfinity = 32000;
constexpr int kMateScore = 31000;
constexpr int kMateBound = kMateScore - kMaxPly - 8; ///< |score| >= bound — это мат

constexpr bool isMateScore(int s) { return s >= kMateBound || s <= -kMateBound; }

/** Мат в N ходах из оценки: >0 — ставим мы, <0 — ставят нам, 0 — не мат. */
constexpr int mateInFromScore(int s)
{
    return s >= kMateBound ? (kMateScore - s + 1) / 2
                           : (s <= -kMateBound ? -((kMateScore + s + 1) / 2) : 0);
}

/**
 * Статический обмен (SEE) на клетке назначения хода, сантипешки с точки зрения
 * ходящего. Отрицательное значение — ход теряет материал при лучшей защите соперника.
 */
int see(const Position &pos, Move m);

struct SearchLimits
{
    int maxDepth = 64;
    std::int64_t moveTimeMs = 0;     ///< 0 = без ограничения по времени
    std::uint64_t maxNodes = 0;      ///< 0 = без ограничения
    bool stopOnSingleMove = false;   ///< единственный ход: остановиться после глубины 1
};

struct SearchResult
{
    Move best;                       ///< Move() — ходов нет
    Move ponder;
    int score = 0;                   ///< с точки зрения стороны на ходу
    int depth = 0;                   ///< последняя завершённая глубина
    int seldepth = 0;
    std::uint64_t nodes = 0;
    std::int64_t timeMs = 0;
    std::vector<Move> pv;
    bool interrupted = false;        ///< поиск остановлен по stop/времени/узлам
};

using InfoCallback = std::function<void(const EngineInfo &)>;

class Search
{
public:
    explicit Search(std::size_t hashMb = 64);

    void setHashSizeMb(std::size_t mb);
    std::size_t hashSizeMb() const { return m_tt.sizeMb(); }
    /** Очищает TT, killer- и history-таблицы (новая партия). */
    void clear();

    /** Амплитуда случайного шума оценки в листьях (0 = выключен). Детерминирован по позиции и seed. */
    void setNoise(int cp, std::uint64_t seed = 0x5DEECE66DULL)
    {
        m_noise = cp < 0 ? 0 : cp;
        m_noiseSeed = seed;
    }

    /** Асинхронная остановка (можно вызывать из другого потока). */
    void requestStop() noexcept { m_stop.store(true, std::memory_order_relaxed); }
    void clearStop() noexcept { m_stop.store(false, std::memory_order_relaxed); }
    bool stopRequested() const noexcept { return m_stop.load(std::memory_order_relaxed); }

    /**
     * Ищет лучший ход. Глубина 1 завершается всегда. После каждой завершённой
     * итерации вызывается `onInfo`. При остановке возвращается лучшее из найденного.
     */
    SearchResult search(const Position &pos, const SearchLimits &limits, const InfoCallback &onInfo = {});

    /** Оценка каждого легального хода «1 ход + quiescence», с точки зрения ходящего. */
    std::vector<std::pair<Move, int>> shallowRootScores(const Position &pos);

private:
    int negamax(int alpha, int beta, int depth, int ply, bool nullOk);
    int qsearch(int alpha, int beta, int ply);
    int evalPos() const;
    bool stopCheck();
    std::int64_t elapsedMs() const;
    int scoreMove(const Move m, Move ttMove, int ply) const;
    void updateQuietStats(Move m, int depth, int ply);
    void updatePv(int ply, Move m);

    Position m_pos;
    TranspositionTable m_tt;

    std::atomic<bool> m_stop{false};
    bool m_stopped = false;
    bool m_stopAllowed = false;
    std::uint64_t m_nodes = 0;
    std::uint64_t m_maxNodes = 0;
    std::int64_t m_deadlineMs = 0;
    int m_seldepth = 0;
    int m_rootScore = 0;
    std::chrono::steady_clock::time_point m_start;

    int m_noise = 0;
    std::uint64_t m_noiseSeed = 0;

    Move m_pv[kMaxPly + 2][kMaxPly + 2];
    int m_pvLen[kMaxPly + 2] = {};
    Move m_killers[kMaxPly + 2][2];
    int m_history[2][64][64] = {};
};

} // namespace chess
