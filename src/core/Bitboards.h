#pragma once
/**
 * @file Bitboards.h
 * @brief Таблицы атак: конь, король, пешки; скользящие фигуры через лучи
 *        (ray[dir][sq] ^ ray[blocker][dir]) — без магических битбордов, но быстро.
 */
#include "core/types.h"

namespace chess {

/** Неизменяемые таблицы, строятся один раз при старте (конструктор constexpr-подобный). */
struct AttackTables
{
    Bitboard knight[64];
    Bitboard king[64];
    Bitboard pawn[2][64]; ///< pawn[c][s] — клетки, которые атакует пешка цвета c, стоящая на s
    /// Лучи: 0=N(+8) 1=NE(+9) 2=E(+1) 3=NW(+7) — «положительные»; 4=S 5=SW 6=W 7=SE — «отрицательные».
    Bitboard ray[8][64];

    AttackTables();
};

extern const AttackTables kAttackTables;

inline Bitboard knightAttacks(Square s) { return kAttackTables.knight[s]; }
inline Bitboard kingAttacks(Square s) { return kAttackTables.king[s]; }
inline Bitboard pawnAttacks(Color c, Square s) { return kAttackTables.pawn[c][s]; }

/** Атака вдоль одного луча с учётом первой блокирующей фигуры (включая её). */
inline Bitboard rayAttacks(int dir, Square s, Bitboard occ)
{
    Bitboard a = kAttackTables.ray[dir][s];
    const Bitboard blockers = a & occ;
    if (blockers) {
        const Square blk = dir < 4 ? lsb(blockers) : msb(blockers);
        a ^= kAttackTables.ray[dir][blk];
    }
    return a;
}

inline Bitboard rookAttacks(Square s, Bitboard occ)
{
    return rayAttacks(0, s, occ) | rayAttacks(2, s, occ) | rayAttacks(4, s, occ) | rayAttacks(6, s, occ);
}

inline Bitboard bishopAttacks(Square s, Bitboard occ)
{
    return rayAttacks(1, s, occ) | rayAttacks(3, s, occ) | rayAttacks(5, s, occ) | rayAttacks(7, s, occ);
}

inline Bitboard queenAttacks(Square s, Bitboard occ) { return rookAttacks(s, occ) | bishopAttacks(s, occ); }

/** Атаки фигуры типа pt (не пешки) с клетки s. */
inline Bitboard attacksOf(PieceType pt, Square s, Bitboard occ)
{
    switch (pt) {
    case Knight: return knightAttacks(s);
    case Bishop: return bishopAttacks(s, occ);
    case Rook:   return rookAttacks(s, occ);
    case Queen:  return queenAttacks(s, occ);
    case King:   return kingAttacks(s);
    default:     return 0;
    }
}

} // namespace chess
