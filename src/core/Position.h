#pragma once
/**
 * @file Position.h
 * @brief Позиция: bitboard'ы + mailbox, make/unmake, Zobrist-хэш, FEN, повторения.
 */
#include "core/Bitboards.h"
#include "core/types.h"

#include <cstdint>
#include <string>
#include <vector>

namespace chess {

/** Откат одного хода (хранится в стеке истории Position). */
struct StateInfo
{
    Move move;               ///< сделанный ход (Move() для null-хода)
    Piece captured = NoPiece;///< взятая фигура (для en passant — пешка)
    CastlingRights castling = 0; ///< права ДО хода
    Square ep = kNoSquare;   ///< en-passant клетка ДО хода
    int halfmove = 0;        ///< счётчик 50 ходов ДО хода
    std::uint64_t key = 0;   ///< Zobrist-ключ ДО хода (используется и для повторений)
};

/**
 * Шахматная позиция вместе со стеком истории.
 *
 * Пешка, прошедшая два поля, всегда выставляет epSquare (как в FEN), но в
 * Zobrist-ключ en passant входит только если взятие возможно псевдолегально —
 * поэтому позиции, отличающиеся лишь «мнимым» ep, получают одинаковый ключ
 * (это важно для правила троекратного повторения).
 */
class Position
{
public:
    static constexpr const char *kStartFen =
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

    /** Начальная позиция. */
    Position();

    /**
     * Загружает FEN (4–6 полей). Очищает историю.
     * При ошибке позиция не изменяется, причина — в *error.
     */
    bool setFen(const std::string &fen, std::string *error = nullptr);
    /** Сериализует в FEN (полные 6 полей). */
    std::string fen() const;

    // --- Доступ ---------------------------------------------------------
    Piece pieceOn(Square s) const { return m_board[s]; }
    Bitboard occupied() const { return m_byColor[White] | m_byColor[Black]; }
    Bitboard pieces(Color c) const { return m_byColor[c]; }
    Bitboard pieces(PieceType t) const { return m_byType[t]; }
    Bitboard pieces(Color c, PieceType t) const { return m_byColor[c] & m_byType[t]; }
    Square kingSquare(Color c) const { return lsb(pieces(c, King)); }

    Color sideToMove() const { return m_stm; }
    CastlingRights castlingRights() const { return m_castling; }
    Square epSquare() const { return m_ep; }
    int halfmoveClock() const { return m_halfmove; }
    int fullmoveNumber() const { return m_fullmove; }
    std::uint64_t key() const { return m_key; }

    // --- Атаки и шахи ------------------------------------------------------
    /** Все фигуры обоих цветов, атакующие клетку s при заданной занятости. */
    Bitboard attackersTo(Square s, Bitboard occ) const;
    /** Атакует ли цвет `by` клетку s (текущая занятость). */
    bool isAttacked(Square s, Color by) const;
    /** Фигуры противника, дающие шах стороне, чей ход. */
    Bitboard checkers() const;
    bool inCheck() const { return checkers() != 0; }

    /**
     * Легален ли псевдолегальный ход (король не остаётся под шахом).
     * Проверка без make/unmake. Рокировка: пути/поля проверяет генератор.
     */
    bool isLegal(Move m) const;

    // --- Ходы -----------------------------------------------------------
    /** Делает (псевдо)легальный ход и кладёт запись в историю. */
    void makeMove(Move m);
    /** Откатывает последний makeMove(). */
    void unmakeMove();
    /** Пропуск хода (для null-move pruning). Откат — unmakeNullMove(). */
    void makeNullMove();
    void unmakeNullMove();

    // --- История и правила ничьих ------------------------------------------
    const std::vector<StateInfo> &history() const { return m_history; }
    /** Число полуходов, сделанных с момента setFen(). */
    int plyFromSetup() const { return int(m_history.size()); }
    Move lastMove() const { return m_history.empty() ? Move() : m_history.back().move; }

    /** Сколько раз текущая позиция встречалась (включая текущую; >=1). */
    int repetitionCount() const;
    /** Правило 50 ходов (100 полуходов без взятия и хода пешки). */
    bool isFiftyMoveDraw() const { return m_halfmove >= 100; }
    /** K vs K, K+B vs K, K+N vs K, все слоны (без прочих фигур) на клетках одного цвета. */
    bool hasInsufficientMaterial() const;

    /** Пересчитывает ключ с нуля (для отладки/тестов). */
    std::uint64_t computeKey() const;

    bool operator==(const Position &o) const; ///< равенство позиций без истории

private:
    void clear();
    void put(Square s, Piece p);
    void remove(Square s);
    bool epCapturable() const;

    Piece m_board[64];
    Bitboard m_byType[PieceTypeNB];
    Bitboard m_byColor[ColorNB];
    Color m_stm = White;
    CastlingRights m_castling = 0;
    Square m_ep = kNoSquare;
    int m_halfmove = 0;
    int m_fullmove = 1;
    std::uint64_t m_key = 0;
    std::vector<StateInfo> m_history;
};

/** Символ фигуры для FEN ('P','n',...). */
char pieceToChar(Piece p);

} // namespace chess
