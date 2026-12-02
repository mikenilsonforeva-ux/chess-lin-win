#include "engine/builtin/Analyzer.h"

#include "core/Notation.h"

#include <algorithm>

namespace chess {

const char *moveClassName(MoveClass c)
{
    switch (c) {
    case MoveClass::Brilliant:  return "brilliant";
    case MoveClass::Best:       return "best";
    case MoveClass::Good:       return "good";
    case MoveClass::Inaccuracy: return "inaccuracy";
    case MoveClass::Mistake:    return "mistake";
    case MoveClass::Blunder:    return "blunder";
    }
    return "good";
}

Analyzer::Analyzer(std::size_t hashMb) : m_search(hashMb) {}

void Analyzer::requestStop() noexcept
{
    m_search.requestStop();
}

void Analyzer::clearStop() noexcept
{
    m_search.clearStop();
}

int Analyzer::clampScore(int s)
{
    return std::clamp(s, -kEvalClampCp, kEvalClampCp);
}

MoveClass Analyzer::classify(int cpLoss, bool isBest, bool sacrifice, int moverBefore, int moverAfter)
{
    if ((isBest || cpLoss <= kBestMaxLoss)) {
        // «Блестящий»: лучший ход с жертвой материала, после которого позиция не хуже,
        // а до хода победа ещё не была очевидной.
        if (sacrifice && moverAfter >= -150 && moverBefore < 700)
            return MoveClass::Brilliant;
        return MoveClass::Best;
    }
    if (cpLoss <= kGoodMaxLoss)
        return MoveClass::Good;
    if (cpLoss <= kInaccuracyMaxLoss)
        return MoveClass::Inaccuracy;
    if (cpLoss <= kMistakeMaxLoss)
        return MoveClass::Mistake;
    return MoveClass::Blunder;
}

std::vector<MoveAnalysis> Analyzer::analyze(const std::string &startFen, const std::vector<Move> &line,
                                            const AnalyzerConfig &cfg, const Progress &progress)
{
    std::vector<MoveAnalysis> result;
    Position pos;
    if (!pos.setFen(startFen))
        return result;

    m_search.setHashSizeMb(cfg.hashMb);
    m_search.clear();
    m_search.setNoise(0);

    SearchLimits lim;
    lim.maxDepth = std::max(1, cfg.depth);
    lim.moveTimeMs = cfg.movetimeMs;

    // Поиск по позициям 0..N: pos_i = позиция перед ходом i (для i = N — финальная).
    struct Eval { Move best; int score = 0; };
    const int n = int(line.size());
    std::vector<Eval> evals;
    std::vector<Position> positions; // копии нужны для SAN и SEE
    positions.reserve(size_t(n) + 1);

    int reliable = 0; // сколько позиций оценено полностью (не прерваны пользователем)
    for (int i = 0; i <= n; ++i) {
        if (m_search.stopRequested())
            break;
        positions.push_back(pos);
        const SearchResult r = m_search.search(pos, lim);
        if (r.interrupted && m_search.stopRequested())
            break; // прервано пользователем — результат недостоверен
        evals.push_back({r.best, r.score});
        ++reliable;
        if (progress)
            progress(reliable, n + 1);
        if (i < n) {
            if (!isLegalMove(pos, line[size_t(i)]))
                break;
            pos.makeMove(line[size_t(i)]);
        }
    }

    // Ход i можно оценить, если надёжно оценены позиции i и i+1.
    const int usable = std::max(0, std::min(n, reliable - 1));
    for (int i = 0; i < usable; ++i) {
        const Position &before = positions[size_t(i)];
        const Move played = line[size_t(i)];
        const Color mover = before.sideToMove();

        MoveAnalysis a;
        a.ply = i + 1;
        a.mover = mover;
        a.move = played;
        a.san = moveToSan(before, played);
        a.bestMove = evals[size_t(i)].best;
        if (!a.bestMove.isNull())
            a.bestSan = moveToSan(before, a.bestMove);

        const int scoreBefore = evals[size_t(i)].score;       // с точки зрения mover
        const int scoreAfter = -evals[size_t(i + 1)].score;   // перевод к mover
        const int moverBefore = clampScore(scoreBefore);
        const int moverAfter = clampScore(scoreAfter);
        a.evalBefore = mover == White ? moverBefore : -moverBefore;
        a.evalAfter = mover == White ? moverAfter : -moverAfter;
        a.cpLoss = std::max(0, moverBefore - moverAfter);

        const bool isBest = played == a.bestMove;
        const bool sacrifice = played.promotion() == NoPieceType && see(before, played) <= -250;
        a.classification = classify(a.cpLoss, isBest, sacrifice, moverBefore, moverAfter);
        result.push_back(std::move(a));
    }
    return result;
}

std::vector<MoveAnalysis> Analyzer::analyze(const Game &game, const AnalyzerConfig &cfg, const Progress &progress)
{
    return analyze(game.startFen(), game.line(), cfg, progress);
}

std::vector<int> Analyzer::evalSeries(const std::vector<MoveAnalysis> &analysis)
{
    std::vector<int> s;
    s.reserve(analysis.size() + 1);
    for (const auto &a : analysis)
        s.push_back(a.evalBefore);
    if (!analysis.empty())
        s.push_back(analysis.back().evalAfter);
    return s;
}

AnalysisSummary Analyzer::summarize(const std::vector<MoveAnalysis> &analysis)
{
    AnalysisSummary sum;
    std::array<long long, 2> loss{};
    for (const auto &a : analysis) {
        const int c = a.mover;
        ++sum.counts[size_t(c)][size_t(a.classification)];
        ++sum.moves[size_t(c)];
        loss[size_t(c)] += a.cpLoss;
    }
    for (int c = 0; c < 2; ++c)
        sum.averageLossCp[size_t(c)] = sum.moves[size_t(c)] ? double(loss[size_t(c)]) / sum.moves[size_t(c)] : 0.0;
    return sum;
}

} // namespace chess
