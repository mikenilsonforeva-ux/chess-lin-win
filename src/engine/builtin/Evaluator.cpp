#include "engine/builtin/Evaluator.h"

#include <algorithm>

namespace chess {
namespace {

// ---- PST: Tomasz Michniewski "Simplified Evaluation Function" (общеизвестные
// ---- таблицы). Записаны с точки зрения белых, 8-й ранг — первая строка.
// ---- Индекс для белой фигуры на клетке s: s ^ 56; для чёрной: s.

constexpr int kPawnMg[64] = {
     0,  0,  0,  0,  0,  0,  0,  0,
    50, 50, 50, 50, 50, 50, 50, 50,
    10, 10, 20, 30, 30, 20, 10, 10,
     5,  5, 10, 25, 25, 10,  5,  5,
     0,  0,  0, 20, 20,  0,  0,  0,
     5, -5,-10,  0,  0,-10, -5,  5,
     5, 10, 10,-20,-20, 10, 10,  5,
     0,  0,  0,  0,  0,  0,  0,  0};

// В эндшпиле важна только продвинутость пешки.
constexpr int kPawnEg[64] = {
     0,  0,  0,  0,  0,  0,  0,  0,
    70, 70, 70, 70, 70, 70, 70, 70,
    45, 45, 45, 45, 45, 45, 45, 45,
    25, 25, 25, 25, 25, 25, 25, 25,
    12, 12, 12, 12, 12, 12, 12, 12,
     5,  5,  5,  5,  5,  5,  5,  5,
     0,  0,  0,  0,  0,  0,  0,  0,
     0,  0,  0,  0,  0,  0,  0,  0};

constexpr int kKnight[64] = {
   -50,-40,-30,-30,-30,-30,-40,-50,
   -40,-20,  0,  0,  0,  0,-20,-40,
   -30,  0, 10, 15, 15, 10,  0,-30,
   -30,  5, 15, 20, 20, 15,  5,-30,
   -30,  0, 15, 20, 20, 15,  0,-30,
   -30,  5, 10, 15, 15, 10,  5,-30,
   -40,-20,  0,  5,  5,  0,-20,-40,
   -50,-40,-30,-30,-30,-30,-40,-50};

constexpr int kBishop[64] = {
   -20,-10,-10,-10,-10,-10,-10,-20,
   -10,  0,  0,  0,  0,  0,  0,-10,
   -10,  0,  5, 10, 10,  5,  0,-10,
   -10,  5,  5, 10, 10,  5,  5,-10,
   -10,  0, 10, 10, 10, 10,  0,-10,
   -10, 10, 10, 10, 10, 10, 10,-10,
   -10,  5,  0,  0,  0,  0,  5,-10,
   -20,-10,-10,-10,-10,-10,-10,-20};

constexpr int kRook[64] = {
     0,  0,  0,  0,  0,  0,  0,  0,
     5, 10, 10, 10, 10, 10, 10,  5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
     0,  0,  0,  5,  5,  0,  0,  0};

constexpr int kQueen[64] = {
   -20,-10,-10, -5, -5,-10,-10,-20,
   -10,  0,  0,  0,  0,  0,  0,-10,
   -10,  0,  5,  5,  5,  5,  0,-10,
    -5,  0,  5,  5,  5,  5,  0, -5,
     0,  0,  5,  5,  5,  5,  0, -5,
   -10,  5,  5,  5,  5,  5,  0,-10,
   -10,  0,  5,  0,  0,  0,  0,-10,
   -20,-10,-10, -5, -5,-10,-10,-20};

constexpr int kKingMg[64] = {
   -30,-40,-40,-50,-50,-40,-40,-30,
   -30,-40,-40,-50,-50,-40,-40,-30,
   -30,-40,-40,-50,-50,-40,-40,-30,
   -30,-40,-40,-50,-50,-40,-40,-30,
   -20,-30,-30,-40,-40,-30,-30,-20,
   -10,-20,-20,-20,-20,-20,-20,-10,
    20, 20,  0,  0,  0,  0, 20, 20,
    20, 30, 10,  0,  0, 10, 30, 20};

constexpr int kKingEg[64] = {
   -50,-40,-30,-20,-20,-30,-40,-50,
   -30,-20,-10,  0,  0,-10,-20,-30,
   -30,-10, 20, 30, 30, 20,-10,-30,
   -30,-10, 30, 40, 40, 30,-10,-30,
   -30,-10, 30, 40, 40, 30,-10,-30,
   -30,-10, 20, 30, 30, 20,-10,-30,
   -30,-30,  0,  0,  0,  0,-30,-30,
   -50,-30,-30,-30,-30,-30,-30,-50};

constexpr int kValue[PieceTypeNB] = {0, 100, 320, 330, 500, 900, 20000};

// Пешечная структура / прочие веса (середина, эндшпиль).
constexpr int kPassedMg[8] = {0, 0, 5, 10, 20, 35, 60, 0};
constexpr int kPassedEg[8] = {0, 5, 10, 25, 45, 75, 110, 0};
constexpr int kDoubledMg = 10, kDoubledEg = 20;
constexpr int kIsolatedMg = 12, kIsolatedEg = 18;
constexpr int kBishopPairMg = 30, kBishopPairEg = 40;
constexpr int kRookOpenMg = 15, kRookOpenEg = 10;
constexpr int kRookSemiMg = 8, kRookSemiEg = 5;
constexpr int kTempo = 10;

// Мобильность: вес за поле сверх «базового» числа ходов.
struct MobWeights { int base, mg, eg; };
constexpr MobWeights kMob[PieceTypeNB] = {
    {0, 0, 0}, {0, 0, 0}, {4, 4, 4}, {6, 5, 5}, {7, 2, 4}, {12, 1, 2}, {0, 0, 0}};

// Вес атакующей фигуры в зоне короля.
constexpr int kAttackUnit[PieceTypeNB] = {0, 0, 2, 2, 3, 5, 0};

struct Tables
{
    int pst[PieceTypeNB][2][64]; ///< [тип][0=mg,1=eg][индекс]
    Bitboard fileMask[8];
    Bitboard adjFiles[8];
    Bitboard passedMask[2][64];  ///< клетки впереди (включая соседние вертикали)

    Tables()
    {
        const int *mg[PieceTypeNB] = {nullptr, kPawnMg, kKnight, kBishop, kRook, kQueen, kKingMg};
        const int *eg[PieceTypeNB] = {nullptr, kPawnEg, kKnight, kBishop, kRook, kQueen, kKingEg};
        for (int t = 0; t < PieceTypeNB; ++t)
            for (int i = 0; i < 64; ++i) {
                pst[t][0][i] = mg[t] ? mg[t][i] : 0;
                pst[t][1][i] = eg[t] ? eg[t][i] : 0;
            }
        for (int f = 0; f < 8; ++f) {
            fileMask[f] = 0;
            for (int r = 0; r < 8; ++r)
                fileMask[f] |= bit(makeSquare(f, r));
        }
        for (int f = 0; f < 8; ++f) {
            adjFiles[f] = (f > 0 ? fileMask[f - 1] : 0) | (f < 7 ? fileMask[f + 1] : 0);
        }
        for (int s = 0; s < 64; ++s) {
            const int f = fileOf(s), r = rankOf(s);
            passedMask[White][s] = passedMask[Black][s] = 0;
            for (int rr = 0; rr < 8; ++rr) {
                const Bitboard files = fileMask[f] | adjFiles[f];
                Bitboard row = 0;
                for (int ff = 0; ff < 8; ++ff)
                    row |= bit(makeSquare(ff, rr));
                if (rr > r) passedMask[White][s] |= files & row;
                if (rr < r) passedMask[Black][s] |= files & row;
            }
        }
    }
};

const Tables kT;

/** Накопитель оценки одной стороны. */
struct Acc
{
    int mg = 0, eg = 0;
    int attackUnits = 0;  ///< суммарный вес наших фигур, бьющих зону короля соперника
    int attackers = 0;
};

Bitboard pawnAttackSet(const Position &pos, Color c)
{
    Bitboard b = pos.pieces(c, Pawn), r = 0;
    while (b)
        r |= pawnAttacks(c, popLsb(b));
    return r;
}

/** Клетки строго «впереди» короля по его вертикали (в сторону хода пешек цвета c). */
Bitboard ranksAhead(Color c, int kingRank)
{
    if (c == White)
        return kingRank >= 7 ? 0 : (~Bitboard(0)) << (8 * (kingRank + 1));
    return kingRank <= 0 ? 0 : (Bitboard(1) << (8 * kingRank)) - 1;
}

} // namespace

int pieceValue(PieceType t) { return kValue[t]; }

int Evaluator::gamePhase(const Position &pos)
{
    const int p = popcount(pos.pieces(Knight)) + popcount(pos.pieces(Bishop))
                  + 2 * popcount(pos.pieces(Rook)) + 4 * popcount(pos.pieces(Queen));
    return std::min(p, 24);
}

int Evaluator::evaluateWhite(const Position &pos)
{
    Acc acc[2];
    const Bitboard occ = pos.occupied();
    const Bitboard allPawns = pos.pieces(Pawn);

    // --- Проход 1: материал, PST, мобильность, пешки, ладьи ---
    for (Color c : {White, Black}) {
        const Color them = !c;
        Acc &a = acc[c];
        const Bitboard ownPawns = pos.pieces(c, Pawn), theirPawns = pos.pieces(them, Pawn);
        const Bitboard theirPawnAtt = pawnAttackSet(pos, them);
        const Bitboard own = pos.pieces(c);
        const Square enemyKing = pos.kingSquare(them);
        const Bitboard zone = kingAttacks(enemyKing) | bit(enemyKing);

        for (PieceType pt : {Pawn, Knight, Bishop, Rook, Queen, King}) {
            Bitboard bb = pos.pieces(c, pt);
            while (bb) {
                const Square s = popLsb(bb);
                const int idx = c == White ? (s ^ 56) : s;
                a.mg += kValue[pt] + kT.pst[pt][0][idx];
                a.eg += kValue[pt] + kT.pst[pt][1][idx];

                if (pt >= Knight && pt <= Queen) {
                    const Bitboard att = attacksOf(pt, s, occ);
                    const int mob = popcount(att & ~own & ~theirPawnAtt) - kMob[pt].base;
                    a.mg += mob * kMob[pt].mg;
                    a.eg += mob * kMob[pt].eg;
                    if (att & zone) {
                        a.attackUnits += kAttackUnit[pt];
                        ++a.attackers;
                    }
                }
                if (pt == Rook) {
                    const int f = fileOf(s);
                    if (!(allPawns & kT.fileMask[f])) {
                        a.mg += kRookOpenMg;
                        a.eg += kRookOpenEg;
                    } else if (!(ownPawns & kT.fileMask[f])) {
                        a.mg += kRookSemiMg;
                        a.eg += kRookSemiEg;
                    }
                }
                if (pt == Pawn) {
                    const int f = fileOf(s), r = rankOf(s);
                    if (!(ownPawns & kT.adjFiles[f])) {
                        a.mg -= kIsolatedMg;
                        a.eg -= kIsolatedEg;
                    }
                    if (!(theirPawns & kT.passedMask[c][s])) {
                        const int rel = c == White ? r : 7 - r;
                        a.mg += kPassedMg[rel];
                        a.eg += kPassedEg[rel];
                    }
                }
            }
        }

        for (int f = 0; f < 8; ++f) {
            const int n = popcount(ownPawns & kT.fileMask[f]);
            if (n > 1) {
                a.mg -= (n - 1) * kDoubledMg;
                a.eg -= (n - 1) * kDoubledEg;
            }
        }
        if (popcount(pos.pieces(c, Bishop)) >= 2) {
            a.mg += kBishopPairMg;
            a.eg += kBishopPairEg;
        }
    }

    // --- Проход 2: безопасность короля (только середина игры) ---
    for (Color c : {White, Black}) {
        const Acc &enemy = acc[!c];
        Acc &a = acc[c];
        const Square k = pos.kingSquare(c);
        const int kf = fileOf(k), kr = rankOf(k);
        const Bitboard ownPawns = pos.pieces(c, Pawn);
        const Bitboard ahead = ranksAhead(c, kr);

        for (int f = std::max(0, kf - 1); f <= std::min(7, kf + 1); ++f) {
            const Bitboard pawns = ownPawns & kT.fileMask[f] & ahead;
            if (!pawns) {
                a.mg -= 18; // нет пешечного щита на этой вертикали
            } else {
                const int dist = c == White ? rankOf(lsb(pawns)) - kr : kr - rankOf(msb(pawns));
                a.mg += dist == 1 ? 10 : dist == 2 ? 5 : 0;
            }
        }
        if (enemy.attackers >= 2)
            a.mg -= std::min(enemy.attackUnits * enemy.attackUnits / 2, 300);
    }

    const int phase = gamePhase(pos);
    const int mg = acc[White].mg - acc[Black].mg;
    const int eg = acc[White].eg - acc[Black].eg;
    return (mg * phase + eg * (24 - phase)) / 24;
}

int Evaluator::evaluate(const Position &pos)
{
    const int w = evaluateWhite(pos);
    return (pos.sideToMove() == White ? w : -w) + kTempo;
}

} // namespace chess
