#include "engine/builtin/Search.h"

#include "engine/builtin/Evaluator.h"

#include <algorithm>
#include <cstdlib>

namespace chess {
namespace {

constexpr int kHistoryLimit = 60000;

// Параметры отсечений подобраны на тактических позициях: более агрессивные LMR и
// null-move на малых глубинах пропускали тихие жертвы с матом в 2 (zugzwang-подобные позиции).
constexpr int kLmrMinMoves = 8;      ///< с какого по счёту хода начинается LMR
constexpr int kLmrMoreMoves = 16;    ///< +1 к редукции
constexpr int kLmrMuchMoreMoves = 24;///< ещё +1 (при depth >= 6)
constexpr int kNullMinDepth = 4;     ///< null-move только с этой глубины
constexpr int kNullDepthDiv = 6;     ///< R = 2 + depth / kNullDepthDiv

constexpr int pieceIndex(PieceType t) { return int(t); } // P=1 .. K=6

bool isEnPassant(const Position &pos, Move m)
{
    return typeOf(pos.pieceOn(m.from())) == Pawn && m.to() == pos.epSquare()
           && fileOf(m.from()) != fileOf(m.to());
}

bool isCapture(const Position &pos, Move m)
{
    return pos.pieceOn(m.to()) != NoPiece || isEnPassant(pos, m);
}

bool hasNonPawnMaterial(const Position &pos, Color c)
{
    return (pos.pieces(c) & ~(pos.pieces(Pawn) | pos.pieces(King))) != 0;
}

/** splitmix64 — быстрый детерминированный хэш для шума. */
std::uint64_t mix(std::uint64_t x)
{
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

int toTT(int score, int ply)
{
    if (score >= kMateBound) return score + ply;
    if (score <= -kMateBound) return score - ply;
    return score;
}

int fromTT(int score, int ply)
{
    if (score >= kMateBound) return score - ply;
    if (score <= -kMateBound) return score + ply;
    return score;
}

} // namespace

// ---------------------------------------------------------------- SEE

int see(const Position &pos, Move m)
{
    const Square from = m.from(), to = m.to();
    const Piece mover = pos.pieceOn(from);
    const Color us = colorOf(mover);

    int gain[40];
    int d = 0;
    Bitboard occ = pos.occupied();

    int captured = pos.pieceOn(to) != NoPiece ? pieceValue(typeOf(pos.pieceOn(to))) : 0;
    if (isEnPassant(pos, m)) {
        captured = pieceValue(Pawn);
        occ &= ~bit(us == White ? to - 8 : to + 8);
    }
    gain[0] = captured;

    PieceType attackerType = typeOf(mover);
    if (m.promotion() != NoPieceType) { // превращение: фигура, которую будут бить, — новая
        gain[0] += pieceValue(m.promotion()) - pieceValue(Pawn);
        attackerType = m.promotion();
    }

    const Bitboard bishopsQueens = pos.pieces(Bishop) | pos.pieces(Queen);
    const Bitboard rooksQueens = pos.pieces(Rook) | pos.pieces(Queen);

    Bitboard fromSet = bit(from);
    occ &= ~fromSet;
    Bitboard attackers = pos.attackersTo(to, occ) & occ;
    Color side = !us;

    // gain[d] — выигрыш стороны, делающей d-е взятие, если она его делает
    // (d = 0 — первоначальный ход). Каждая запись соответствует реально возможному взятию.
    while (true) {
        // Наименее ценный атакующий стороны `side`.
        const Bitboard sideAtt = attackers & pos.pieces(side);
        if (!sideAtt)
            break;
        PieceType pt = Pawn;
        Bitboard b = 0;
        for (pt = Pawn; pt <= King; pt = PieceType(pt + 1)) {
            b = sideAtt & pos.pieces(pt);
            if (b)
                break;
        }
        ++d;
        gain[d] = pieceValue(attackerType) - gain[d - 1];

        // Фигура pt берёт на `to`; удаляем её и открываем «рентген».
        const Bitboard bSet = b & (~b + 1); // младший бит
        occ &= ~bSet;
        attackers &= ~bSet;
        attackers |= (bishopAttacks(to, occ) & bishopsQueens) | (rookAttacks(to, occ) & rooksQueens);
        attackers &= occ;
        attackerType = pt;
        side = !side;
        if (d >= 38)
            break;
    }

    // Каждая сторона вправе остановить обмен, если продолжение невыгодно.
    // Король как взявшая фигура стоит так дорого, что «защищённое» поле он не берёт.
    for (; d > 0; --d)
        gain[d - 1] = -std::max(-gain[d - 1], gain[d]);
    return gain[0];
}

// ---------------------------------------------------------------- Search

Search::Search(std::size_t hashMb) : m_tt(hashMb)
{
    clear();
}

void Search::setHashSizeMb(std::size_t mb)
{
    if (mb != m_tt.sizeMb())
        m_tt.resize(mb);
}

void Search::clear()
{
    m_tt.clear();
    for (auto &row : m_killers)
        row[0] = row[1] = Move();
    for (auto &side : m_history)
        for (auto &from : side)
            for (int &v : from)
                v = 0;
}

std::int64_t Search::elapsedMs() const
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - m_start).count();
}

bool Search::stopCheck()
{
    if (m_stopped)
        return true;
    if (!m_stopAllowed || (m_nodes & 1023) != 0)
        return false;
    if (m_stop.load(std::memory_order_relaxed)
        || (m_maxNodes && m_nodes >= m_maxNodes)
        || (m_deadlineMs > 0 && elapsedMs() >= m_deadlineMs)) {
        m_stopped = true;
        return true;
    }
    return false;
}

int Search::evalPos() const
{
    int e = Evaluator::evaluate(m_pos);
    if (m_noise > 0) {
        const std::uint64_t h = mix(m_pos.key() ^ m_noiseSeed);
        e += int(h % std::uint64_t(2 * m_noise + 1)) - m_noise;
    }
    return e;
}

int Search::scoreMove(const Move m, Move ttMove, int ply) const
{
    if (m == ttMove)
        return 2'000'000;
    const Piece mover = m_pos.pieceOn(m.from());
    const Piece victim = m_pos.pieceOn(m.to());
    const bool ep = isEnPassant(m_pos, m);
    if (victim != NoPiece || ep) {
        const int v = ep ? pieceIndex(Pawn) : pieceIndex(typeOf(victim));
        return 1'000'000 + v * 16 - pieceIndex(typeOf(mover)) + (m.promotion() == Queen ? 500 : 0);
    }
    if (m.promotion() == Queen)
        return 950'000;
    if (m.promotion() != NoPieceType)
        return -100'000; // слабые превращения — в конец
    if (m == m_killers[ply][0])
        return 900'000;
    if (m == m_killers[ply][1])
        return 800'000;
    return m_history[colorOf(mover)][m.from()][m.to()];
}

void Search::updateQuietStats(Move m, int depth, int ply)
{
    if (m != m_killers[ply][0]) {
        m_killers[ply][1] = m_killers[ply][0];
        m_killers[ply][0] = m;
    }
    const Color us = m_pos.sideToMove();
    int &h = m_history[us][m.from()][m.to()];
    h += depth * depth;
    if (h > kHistoryLimit) {
        for (auto &side : m_history)
            for (auto &from : side)
                for (int &v : from)
                    v /= 2;
    }
}

void Search::updatePv(int ply, Move m)
{
    m_pv[ply][ply] = m;
    int n = m_pvLen[ply + 1];
    for (int i = ply + 1; i < n; ++i)
        m_pv[ply][i] = m_pv[ply + 1][i];
    m_pvLen[ply] = std::max(n, ply + 1);
}

int Search::qsearch(int alpha, int beta, int ply)
{
    m_pvLen[ply] = ply;
    ++m_nodes;
    m_seldepth = std::max(m_seldepth, ply);
    if (stopCheck())
        return 0;
    if (ply >= kMaxPly - 1)
        return evalPos();

    const bool inCheck = m_pos.inCheck();
    int best = -kInfinity;
    int standPat = 0;

    MoveList list;
    if (inCheck) {
        list = generateLegalMoves(m_pos);
        if (list.empty())
            return -kMateScore + ply;
    } else {
        standPat = evalPos();
        if (standPat >= beta)
            return standPat;
        alpha = std::max(alpha, standPat);
        best = standPat;
        list = generateLegalMoves(m_pos, GenType::Captures);
    }

    int scores[MoveList::kCapacity];
    for (int i = 0; i < list.size(); ++i)
        scores[i] = scoreMove(list[i], Move(), ply);

    for (int i = 0; i < list.size(); ++i) {
        int bi = i;
        for (int j = i + 1; j < list.size(); ++j)
            if (scores[j] > scores[bi])
                bi = j;
        std::swap(list.moves[i], list.moves[bi]);
        std::swap(scores[i], scores[bi]);
        const Move m = list[i];

        if (!inCheck && m.promotion() == NoPieceType) {
            // Delta-pruning: даже со взятием оценка не дотянет до alpha.
            const Piece victim = m_pos.pieceOn(m.to());
            const int gain = victim != NoPiece ? pieceValue(typeOf(victim)) : pieceValue(Pawn);
            if (standPat + gain + 200 <= alpha)
                continue;
        }

        m_pos.makeMove(m);
        const int score = -qsearch(-beta, -alpha, ply + 1);
        m_pos.unmakeMove();
        if (m_stopped)
            return 0;

        if (score > best) {
            best = score;
            if (score > alpha) {
                alpha = score;
                updatePv(ply, m);
                if (alpha >= beta)
                    break;
            }
        }
    }
    return best;
}

int Search::negamax(int alpha, int beta, int depth, int ply, bool nullOk)
{
    m_pvLen[ply] = ply;
    if (ply >= kMaxPly - 1)
        return evalPos();

    const bool root = ply == 0;
    const bool pvNode = beta - alpha > 1;

    if (!root) {
        if (m_pos.hasInsufficientMaterial() || m_pos.isFiftyMoveDraw()
            || (m_pos.halfmoveClock() >= 4 && m_pos.repetitionCount() >= 2))
            return 0;
        // Mate-distance pruning.
        alpha = std::max(alpha, -kMateScore + ply);
        beta = std::min(beta, kMateScore - ply - 1);
        if (alpha >= beta)
            return alpha;
    }

    const bool inCheck = m_pos.inCheck();
    if (inCheck)
        ++depth; // расширение шахом
    if (depth <= 0)
        return qsearch(alpha, beta, ply);

    ++m_nodes;
    m_seldepth = std::max(m_seldepth, ply);
    if (stopCheck())
        return 0;

    const Color us = m_pos.sideToMove();
    const std::uint64_t key = m_pos.key();
    Move ttMove;
    TTEntry e;
    if (m_tt.probe(key, e)) {
        ttMove.data = e.move;
        if (!pvNode && !root && e.depth >= depth) {
            const int s = fromTT(e.score, ply);
            if (e.flag() == TTExact
                || (e.flag() == TTLower && s >= beta)
                || (e.flag() == TTUpper && s <= alpha))
                return s;
        }
    }

    if (!inCheck && !pvNode && !root) {
        const int staticEval = evalPos();
        // Reverse futility pruning.
        if (depth <= 3 && !isMateScore(beta) && staticEval - 110 * depth >= beta)
            return staticEval - 110 * depth;
        // Null-move pruning.
        if (nullOk && depth >= kNullMinDepth && staticEval >= beta && hasNonPawnMaterial(m_pos, us)) {
            const int r = 2 + depth / kNullDepthDiv;
            m_pos.makeNullMove();
            const int s = -negamax(-beta, -beta + 1, depth - 1 - r, ply + 1, false);
            m_pos.unmakeNullMove();
            if (m_stopped)
                return 0;
            if (s >= beta)
                return isMateScore(s) ? beta : s;
        }
    }

    MoveList list = generateLegalMoves(m_pos);
    if (list.empty())
        return inCheck ? -kMateScore + ply : 0;

    int scores[MoveList::kCapacity];
    for (int i = 0; i < list.size(); ++i)
        scores[i] = scoreMove(list[i], ttMove, ply);

    const int origAlpha = alpha;
    int bestScore = -kInfinity;
    Move bestMove;
    int moveCount = 0;

    for (int i = 0; i < list.size(); ++i) {
        int bi = i;
        for (int j = i + 1; j < list.size(); ++j)
            if (scores[j] > scores[bi])
                bi = j;
        std::swap(list.moves[i], list.moves[bi]);
        std::swap(scores[i], scores[bi]);
        const Move m = list[i];

        const bool quiet = !isCapture(m_pos, m) && m.promotion() == NoPieceType;
        m_pos.makeMove(m);
        const bool givesCheck = m_pos.inCheck();
        ++moveCount;

        const int newDepth = depth - 1;
        int score;
        if (moveCount == 1) {
            score = -negamax(-beta, -alpha, newDepth, ply + 1, true);
        } else {
            int reduction = 0;
            if (depth >= 3 && moveCount >= kLmrMinMoves && quiet && !inCheck && !givesCheck) {
                reduction = 1 + (moveCount >= kLmrMoreMoves) + (depth >= 6 && moveCount >= kLmrMuchMoreMoves);
                reduction = std::min(reduction, newDepth);
            }
            score = -negamax(-alpha - 1, -alpha, newDepth - reduction, ply + 1, true);
            if (score > alpha && reduction > 0)
                score = -negamax(-alpha - 1, -alpha, newDepth, ply + 1, true);
            if (score > alpha && score < beta)
                score = -negamax(-beta, -alpha, newDepth, ply + 1, true);
        }
        m_pos.unmakeMove();
        if (m_stopped)
            return 0;

        if (score > bestScore) {
            bestScore = score;
            bestMove = m;
            if (score > alpha) {
                alpha = score;
                updatePv(ply, m);
                if (root)
                    m_rootScore = score;
                if (alpha >= beta) {
                    if (quiet)
                        updateQuietStats(m, depth, ply);
                    break;
                }
            }
        }
    }

    const TTFlag flag = bestScore >= beta ? TTLower : (bestScore > origAlpha ? TTExact : TTUpper);
    m_tt.store(key, toTT(bestScore, ply), bestMove, depth, flag);
    return bestScore;
}

SearchResult Search::search(const Position &pos, const SearchLimits &lim, const InfoCallback &onInfo)
{
    m_pos = pos;
    m_nodes = 0;
    m_maxNodes = lim.maxNodes;
    m_seldepth = 0;
    m_stopped = false;
    m_stopAllowed = false;
    m_start = std::chrono::steady_clock::now();
    m_deadlineMs = lim.moveTimeMs > 0 ? std::max<std::int64_t>(1, lim.moveTimeMs - 3) : 0;
    m_tt.newSearch();
    for (auto &row : m_killers)
        row[0] = row[1] = Move();
    for (auto &side : m_history)
        for (auto &from : side)
            for (int &v : from)
                v /= 4; // «старение» history между поисками

    SearchResult res;
    const MoveList rootMoves = generateLegalMoves(m_pos);
    if (rootMoves.empty()) {
        res.score = m_pos.inCheck() ? -kMateScore : 0;
        return res;
    }
    res.best = rootMoves[0];

    const int maxDepth = std::clamp(lim.maxDepth, 1, kMaxPly - 2);
    int prevScore = 0;

    for (int depth = 1; depth <= maxDepth; ++depth) {
        m_stopAllowed = depth > 1;
        int alpha = -kInfinity, beta = kInfinity, delta = 30;
        if (depth >= 5 && !isMateScore(prevScore)) {
            alpha = std::max(prevScore - delta, -kInfinity);
            beta = std::min(prevScore + delta, kInfinity);
        }

        int score = 0;
        while (true) {
            m_pvLen[0] = 0;
            score = negamax(alpha, beta, depth, 0, false);
            if (m_stopped)
                break;
            if (score <= alpha) {
                alpha = std::max(alpha - delta, -kInfinity);
            } else if (score >= beta) {
                beta = std::min(beta + delta, kInfinity);
            } else {
                break;
            }
            delta *= 2;
            if (delta >= 400) {
                alpha = -kInfinity;
                beta = kInfinity;
            }
        }

        if (m_stopped) {
            // Берём результат недоделанной итерации, только если корневой ход уже был
            // полностью просчитан (m_pvLen[0] > 0 выставляется лишь после завершённого хода).
            res.interrupted = true;
            if (depth > 1 && m_pvLen[0] > 0) {
                res.best = m_pv[0][0];
                res.score = m_rootScore;
                res.pv.assign(m_pv[0], m_pv[0] + m_pvLen[0]);
            }
            break;
        }

        res.best = m_pv[0][0];
        res.score = score;
        res.depth = depth;
        res.pv.assign(m_pv[0], m_pv[0] + m_pvLen[0]);
        prevScore = score;

        if (onInfo) {
            EngineInfo info;
            info.depth = depth;
            info.seldepth = m_seldepth;
            info.scoreCp = score;
            info.mateIn = mateInFromScore(score);
            info.nodes = m_nodes;
            info.timeMs = elapsedMs();
            info.nps = std::uint64_t(m_nodes * 1000 / std::uint64_t(std::max<std::int64_t>(1, info.timeMs)));
            info.pv = res.pv;
            onInfo(info);
        }

        if (isMateScore(score) && kMateScore - std::abs(score) <= depth)
            break; // мат найден и доказан в пределах глубины
        if (lim.stopOnSingleMove && rootMoves.size() == 1 && depth >= 2)
            break;
        if (m_deadlineMs > 0 && elapsedMs() * 2 > m_deadlineMs)
            break; // следующая итерация вряд ли успеет завершиться
    }

    res.nodes = m_nodes;
    res.seldepth = m_seldepth;
    res.timeMs = elapsedMs();
    if (res.pv.size() > 1)
        res.ponder = res.pv[1];
    if (res.pv.empty())
        res.pv.push_back(res.best);
    return res;
}

std::vector<std::pair<Move, int>> Search::shallowRootScores(const Position &pos)
{
    m_pos = pos;
    m_nodes = 0;
    m_stopped = false;
    m_stopAllowed = false;
    const int savedNoise = m_noise; // оценка без шума
    m_noise = 0;
    std::vector<std::pair<Move, int>> out;
    const MoveList moves = generateLegalMoves(m_pos);
    for (const Move m : moves) {
        m_pos.makeMove(m);
        const int s = -qsearch(-kInfinity, kInfinity, 1);
        m_pos.unmakeMove();
        out.emplace_back(m, s);
    }
    m_noise = savedNoise;
    return out;
}

} // namespace chess
