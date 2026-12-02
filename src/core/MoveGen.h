#pragma once
/**
 * @file MoveGen.h
 * @brief Генерация ходов: псевдолегальные + фильтр «король под шахом»,
 *        состояния партии (мат/пат) и perft.
 */
#include "core/Position.h"

#include <cstdint>
#include <utility>
#include <vector>

namespace chess {

/** Список ходов фиксированной ёмкости (в любой позиции легальных ходов ≤ 218). */
struct MoveList
{
    static constexpr int kCapacity = 320;
    Move moves[kCapacity];
    int count = 0;

    void push(Move m) { moves[count++] = m; }
    int size() const { return count; }
    bool empty() const { return count == 0; }
    Move operator[](int i) const { return moves[i]; }
    Move *begin() { return moves; }
    Move *end() { return moves + count; }
    const Move *begin() const { return moves; }
    const Move *end() const { return moves + count; }
    bool contains(Move m) const
    {
        for (int i = 0; i < count; ++i)
            if (moves[i] == m)
                return true;
        return false;
    }
};

/** Что генерировать. */
enum class GenType {
    All,      ///< все ходы
    Captures  ///< «шумные»: взятия (включая en passant) и превращения в ферзя
};

/** Псевдолегальные ходы (могут оставлять собственного короля под шахом). */
void generatePseudoLegal(const Position &pos, MoveList &out, GenType type = GenType::All);

/** Строго легальные ходы. */
MoveList generateLegalMoves(const Position &pos, GenType type = GenType::All);

/** Есть ли `m` среди легальных ходов позиции. */
bool isLegalMove(const Position &pos, Move m);

bool isInCheck(const Position &pos);
bool isCheckmate(const Position &pos);
bool isStalemate(const Position &pos);

/** Число листовых узлов на глубине depth (depth >= 0). */
std::uint64_t perft(Position &pos, int depth);
/** Perft с разбивкой по первым ходам. */
std::vector<std::pair<Move, std::uint64_t>> perftDivide(Position &pos, int depth);

} // namespace chess
