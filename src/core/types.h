#pragma once
/**
 * @file types.h
 * @brief Базовые типы шахматного ядра: Square, Color, Piece, Move, CastlingRights,
 *        битборды и битовые операции.
 *
 * Ядро (src/core) не зависит ни от Qt, ни от GUI: только стандартная библиотека.
 * Нумерация клеток: a1 = 0, b1 = 1, ..., h1 = 7, a2 = 8, ..., h8 = 63.
 */
#include <cstdint>
#include <cstdlib>

#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
#endif

namespace chess {

using Bitboard = std::uint64_t;

/** Клетка 0..63 или kNoSquare. */
using Square = int;
constexpr Square kNoSquare = 64;

constexpr Square SqA1 = 0, SqB1 = 1, SqC1 = 2, SqD1 = 3, SqE1 = 4, SqF1 = 5, SqG1 = 6, SqH1 = 7;
constexpr Square SqA8 = 56, SqB8 = 57, SqC8 = 58, SqD8 = 59, SqE8 = 60, SqF8 = 61, SqG8 = 62, SqH8 = 63;

constexpr int fileOf(Square s) { return s & 7; }
constexpr int rankOf(Square s) { return s >> 3; }
constexpr Square makeSquare(int file, int rank) { return rank * 8 + file; }
constexpr bool isValidSquare(Square s) { return s >= 0 && s < 64; }

enum Color : int { White = 0, Black = 1, ColorNB = 2 };
constexpr Color operator!(Color c) { return Color(int(c) ^ 1); }

enum PieceType : int {
    NoPieceType = 0, Pawn = 1, Knight = 2, Bishop = 3, Rook = 4, Queen = 5, King = 6,
    PieceTypeNB = 7
};

/** Фигура = (цвет << 3) | тип. NoPiece = 0. */
enum Piece : int {
    NoPiece = 0,
    WhitePawn = 1, WhiteKnight, WhiteBishop, WhiteRook, WhiteQueen, WhiteKing,
    BlackPawn = 9, BlackKnight, BlackBishop, BlackRook, BlackQueen, BlackKing,
    PieceNB = 16
};

constexpr Piece makePiece(Color c, PieceType t) { return Piece((int(c) << 3) | int(t)); }
constexpr PieceType typeOf(Piece p) { return PieceType(int(p) & 7); }
/** Цвет фигуры; определён только для p != NoPiece. */
constexpr Color colorOf(Piece p) { return Color(int(p) >> 3); }

/** Права на рокировку — битовая маска. */
using CastlingRights = int;
constexpr CastlingRights WhiteOO = 1, WhiteOOO = 2, BlackOO = 4, BlackOOO = 8;
constexpr CastlingRights NoCastling = 0, AllCastling = 15;

/**
 * Ход, упакованный в 16 бит: from (6) | to (6) << 6 | promotion (3) << 12.
 * Рокировка кодируется ходом короля на две клетки, взятие на проходе — ходом
 * пешки на en-passant-клетку; их распознаёт Position::makeMove().
 * Move() == "нет хода" (a1a1 — невозможный ход).
 */
struct Move
{
    std::uint16_t data = 0;

    constexpr Move() = default;
    constexpr Move(Square from, Square to, PieceType promo = NoPieceType)
        : data(std::uint16_t(from | (to << 6) | (int(promo) << 12))) {}

    constexpr Square from() const { return data & 63; }
    constexpr Square to() const { return (data >> 6) & 63; }
    constexpr PieceType promotion() const { return PieceType((data >> 12) & 7); }
    constexpr bool isNull() const { return data == 0; }

    constexpr bool operator==(Move o) const { return data == o.data; }
    constexpr bool operator!=(Move o) const { return data != o.data; }
};

// --- Битовые операции -------------------------------------------------------

constexpr Bitboard bit(Square s) { return Bitboard(1) << s; }

inline int popcount(Bitboard b)
{
#if defined(_MSC_VER) && !defined(__clang__)
    return int(__popcnt64(b));
#else
    return __builtin_popcountll(b);
#endif
}

/** Индекс младшего установленного бита (b != 0). */
inline Square lsb(Bitboard b)
{
#if defined(_MSC_VER) && !defined(__clang__)
    unsigned long idx;
    _BitScanForward64(&idx, b);
    return Square(idx);
#else
    return Square(__builtin_ctzll(b));
#endif
}

/** Индекс старшего установленного бита (b != 0). */
inline Square msb(Bitboard b)
{
#if defined(_MSC_VER) && !defined(__clang__)
    unsigned long idx;
    _BitScanReverse64(&idx, b);
    return Square(idx);
#else
    return Square(63 ^ __builtin_clzll(b));
#endif
}

/** Извлекает и сбрасывает младший бит. */
inline Square popLsb(Bitboard &b)
{
    const Square s = lsb(b);
    b &= b - 1;
    return s;
}

/** Тёмные клетки (a1 тёмная). */
constexpr Bitboard kDarkSquares = 0xAA55AA55AA55AA55ULL;

} // namespace chess
