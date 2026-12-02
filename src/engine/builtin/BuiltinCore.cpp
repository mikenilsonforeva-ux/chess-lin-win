#include "engine/builtin/BuiltinCore.h"

#include <algorithm>

namespace chess {

BuiltinCore::BuiltinCore(std::size_t hashMb)
    : m_search(hashMb), m_rng(std::random_device{}()), m_noiseSeed(std::random_device{}())
{
}

int BuiltinCore::allocateTimeMs(const Position &pos, const GoParams &go, const LevelConfig &cfg) const
{
    if (go.movetimeMs > 0)
        return go.movetimeMs;

    int cap = cfg.maxMoveTimeMs;
    if (go.purpose == SearchPurpose::Play && m_moveTimeOverrideMs > 0)
        cap = m_moveTimeOverrideMs;

    const bool white = pos.sideToMove() == White;
    const int remaining = white ? go.wtime : go.btime;
    if (remaining >= 0) {
        const int inc = white ? go.winc : go.binc;
        const int moves = go.movestogo > 0 ? go.movestogo : 30;
        int alloc = remaining / moves + inc * 3 / 4;
        alloc = std::min(alloc, remaining * 4 / 10); // не больше 40% остатка
        alloc = std::max(alloc, 10);
        return std::min(alloc, cap);
    }
    return go.infinite ? 0 : cap;
}

BestMoveInfo BuiltinCore::think(const Position &pos, const GoParams &go, const InfoCallback &onInfo)
{
    const bool play = go.purpose == SearchPurpose::Play;
    // Подсказка и анализ идут с максимальной силой уровня 15.
    const LevelConfig &cfg = levelConfig(play ? (go.level > 0 ? go.level : m_level) : kMaxLevel);

    SearchLimits lim;
    lim.maxDepth = go.depth > 0 ? go.depth : (go.purpose == SearchPurpose::Hint ? kHintDepth : cfg.depth);
    if (go.infinite && go.depth == 0 && go.movetimeMs == 0)
        lim.maxDepth = kMaxPly - 2;
    lim.moveTimeMs = go.infinite && go.movetimeMs == 0 ? 0 : allocateTimeMs(pos, go, cfg);
    lim.maxNodes = go.nodes;
    lim.stopOnSingleMove = play;

    m_search.setNoise(play ? cfg.noiseCp : 0, m_noiseSeed);
    const SearchResult r = m_search.search(pos, lim, onInfo);
    m_search.setNoise(0, m_noiseSeed);

    BestMoveInfo out;
    out.move = r.best;
    out.ponder = r.ponder;
    out.score = r.score;
    out.mateIn = mateInFromScore(r.score);
    out.pv = r.pv;
    out.depth = r.depth;
    out.seldepth = r.seldepth;
    out.nodes = r.nodes;
    out.timeMs = r.timeMs;

    // Намеренный «зевок»: слабый, но не абсурдный ход (не хуже лучшего более чем на 300 cp
    // по оценке «1 ход + quiescence»; если таких нет — любой другой легальный).
    if (play && cfg.blunderPct > 0.0 && !r.best.isNull() && !r.interrupted) {
        std::uniform_real_distribution<double> dist(0.0, 100.0);
        if (dist(m_rng) < cfg.blunderPct) {
            auto scored = m_search.shallowRootScores(pos);
            scored.erase(std::remove_if(scored.begin(), scored.end(),
                                        [&](const auto &p) { return p.first == r.best; }),
                         scored.end());
            if (!scored.empty()) {
                int top = -kInfinity;
                for (const auto &p : scored)
                    top = std::max(top, p.second);
                std::vector<Move> plausible;
                for (const auto &p : scored)
                    if (p.second >= top - 300)
                        plausible.push_back(p.first);
                if (plausible.empty())
                    for (const auto &p : scored)
                        plausible.push_back(p.first);
                std::uniform_int_distribution<size_t> pick(0, plausible.size() - 1);
                out.move = plausible[pick(m_rng)];
                out.ponder = Move();
                out.pv.assign(1, out.move);
            }
        }
    }
    return out;
}

BestMoveInfo BuiltinCore::getHint(const Position &pos, int movetimeMs, const InfoCallback &onInfo)
{
    GoParams go;
    go.purpose = SearchPurpose::Hint;
    go.movetimeMs = movetimeMs > 0 ? movetimeMs : kHintTimeMs;
    return think(pos, go, onInfo);
}

} // namespace chess
