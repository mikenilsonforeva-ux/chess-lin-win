#pragma once
/**
 * @file Analyzer.h
 * @brief Анализ партии: оценка каждой позиции встроенным движком, потеря сантипешек
 *        на каждом ходу и классификация (brilliant/best/good/inaccuracy/mistake/blunder).
 *        Чистый C++ — Qt-обёртка (GameAnalyzer) запускает его в рабочем потоке.
 */
#include "core/Game.h"
#include "core/Position.h"
#include "engine/builtin/Search.h"

#include <array>
#include <functional>
#include <string>
#include <vector>

namespace chess {

enum class MoveClass { Brilliant, Best, Good, Inaccuracy, Mistake, Blunder };

/** Английское имя класса ("brilliant", "best", ...) — для логов и файлов; в GUI переводится отдельно. */
const char *moveClassName(MoveClass c);

/** Один проанализированный ход. Оценки — с точки зрения БЕЛЫХ, сантипешки, мат ограничен ±kEvalClampCp. */
struct MoveAnalysis
{
    int ply = 0;               ///< номер полухода, 1-based
    Color mover = White;       ///< кто сделал ход
    std::string san;           ///< сыгранный ход в SAN
    Move move;
    int evalBefore = 0;        ///< оценка позиции до хода
    int evalAfter = 0;         ///< оценка позиции после хода
    MoveClass classification = MoveClass::Good;
    Move bestMove;             ///< лучший ход движка в позиции до хода
    std::string bestSan;
    int cpLoss = 0;            ///< потеря сыгравшей стороны, >= 0
};

struct AnalyzerConfig
{
    int depth = 12;            ///< максимальная глубина на позицию
    int movetimeMs = 1000;     ///< лимит времени на позицию (0 = только по глубине)
    std::size_t hashMb = 32;
};

/** Ограничение оценки при классификации и построении графика (мат -> ±kEvalClampCp). */
inline constexpr int kEvalClampCp = 1000;

/** Пороги потери (сантипешки): Best ≤ 10, Good ≤ 50, Inaccuracy ≤ 100, Mistake ≤ 250, иначе Blunder. */
inline constexpr int kBestMaxLoss = 10;
inline constexpr int kGoodMaxLoss = 50;
inline constexpr int kInaccuracyMaxLoss = 100;
inline constexpr int kMistakeMaxLoss = 250;

/** Итог по классам для каждой стороны. */
struct AnalysisSummary
{
    std::array<std::array<int, 6>, 2> counts{};  ///< [цвет][MoveClass]
    std::array<double, 2> averageLossCp{};       ///< средняя потеря на ход
    std::array<int, 2> moves{};
};

class Analyzer
{
public:
    /** Вызывается после каждой оценённой позиции: (сделано, всего). */
    using Progress = std::function<void(int done, int total)>;

    explicit Analyzer(std::size_t hashMb = 32);

    /**
     * Анализирует линию ходов из стартовой позиции. Выполняет len+1 поисков.
     * При requestStop() возвращает уже готовую часть. Исключений не бросает для
     * корректных входных данных; нелегальный ход в линии прерывает анализ.
     */
    std::vector<MoveAnalysis> analyze(const std::string &startFen, const std::vector<Move> &line,
                                      const AnalyzerConfig &cfg = {}, const Progress &progress = {});
    std::vector<MoveAnalysis> analyze(const Game &game, const AnalyzerConfig &cfg = {},
                                      const Progress &progress = {});

    /**
     * Потокобезопасно: прервать текущий analyze(). Флаг остаётся взведённым (следующий
     * analyze() сразу вернёт пустой результат), пока не вызван clearStop() — так отмена,
     * пришедшая до старта задачи в другом потоке, не теряется.
     */
    void requestStop() noexcept;
    void clearStop() noexcept;
    bool stopRequested() const noexcept { return m_search.stopRequested(); }

    /** Оценки позиций 0..N для графика (с точки зрения белых): evalBefore каждого хода + evalAfter последнего. */
    static std::vector<int> evalSeries(const std::vector<MoveAnalysis> &analysis);

    /**
     * Классификация по потере и контексту.
     * @param cpLoss потеря сыгравшей стороны (>= 0)
     * @param isBest ход совпал с лучшим ходом движка
     * @param sacrifice ход жертвует материал (SEE <= -250) и не является превращением
     * @param moverBefore оценка позиции до хода для ходящего (ограниченная)
     * @param moverAfter оценка после хода для ходящего (ограниченная)
     */
    static MoveClass classify(int cpLoss, bool isBest, bool sacrifice, int moverBefore, int moverAfter);

    static AnalysisSummary summarize(const std::vector<MoveAnalysis> &analysis);

    /** Оценка из значения поиска (с точки зрения стороны на ходу) в ограниченные сантипешки. */
    static int clampScore(int searchScore);

private:
    Search m_search;
};

} // namespace chess
