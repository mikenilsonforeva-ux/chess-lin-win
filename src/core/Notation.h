#pragma once
/**
 * @file Notation.h
 * @brief Запись ходов: SAN и UCI (координатная нотация), имена клеток.
 */
#include "core/MoveGen.h"
#include "core/Position.h"

#include <optional>
#include <string>

namespace chess {

/** "e4" для клетки 28; пустая строка для kNoSquare. */
std::string squareName(Square s);
/** "e4" -> 28; kNoSquare при ошибке. */
Square squareFromName(const std::string &name);

/** Ход в UCI: "e2e4", "e7e8q". Null-ход -> "0000". */
std::string moveToUci(Move m);
/** Разбирает UCI-ход и проверяет его легальность в позиции. */
std::optional<Move> moveFromUci(const Position &pos, const std::string &uci);

/**
 * SAN легального хода: дизамбигуация, взятие, превращение, '+' / '#'.
 * Перегрузка с Position& делает make/unmake для суффикса шаха; const-версия копирует позицию.
 */
std::string moveToSan(Position &pos, Move m);
std::string moveToSan(const Position &pos, Move m);

/**
 * Разбор SAN (терпимый): допускает "0-0", лишние '+', '#', '!', '?', "e.p.",
 * превращение без '=' ("e8Q") и строчную фигуру превращения, а также UCI-запись.
 * @return ход или std::nullopt, если нотация не соответствует ни одному легальному ходу.
 */
std::optional<Move> moveFromSan(const Position &pos, const std::string &san);

} // namespace chess
